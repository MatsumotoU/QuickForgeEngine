#include "../editor/window/SceneLines.h"

/// @brief 当たり判定とグリッドとカメラの補助線が意図した位置に投影されることを確認する
int SceneLinesTests() {
	using namespace QFE;
	using EDITOR::SceneLines;
	StaticComponentRegistry registry;
	if (!registry.Regist<SCENE::CameraComponent>()) return 10;
	if (!registry.Regist<SCENE::TransformComponent>() || !registry.Regist<SCENE::SphereColliderComponent>()
		|| !registry.Regist<SCENE::AABBColliderComponent>() || !registry.Regist<SCENE::OBBColliderComponent>()) return 1;
	EntityManager entities(registry);
	const auto id = entities.CreateEntity();
	auto& pose = entities.AddDefaultComponent<SCENE::TransformComponent>(id).transform;
	pose.translate = { 0, 0, 0.5f };
	pose.scale = { 5, 5, 5 };
	pose.rotate = { 0, 0, std::numbers::pi_v<float> / 2 };
	entities.AddDefaultComponent<SCENE::SphereColliderComponent>(id).radius = 0.3f;

	ImGui::CreateContext();
	auto& io = ImGui::GetIO();
	io.IniFilename = nullptr;
	io.DisplaySize = { 200, 200 };
	io.Fonts->Build();
	ImGui::NewFrame();
	auto& draw = *ImGui::GetForegroundDrawList();
	const auto vp = MATH::Matrix4x4::MakeIdentity4x4();
	SceneLines lines{ draw, vp, { 0, 0 }, io.DisplaySize };
	std::set<uint32_t> selected;
	lines.DrawColliders(entities, &selected);
	if (!draw.VtxBuffer.empty()) return 2;
	selected.insert(id);
	// 各形状を単独で描き 共通の緑色で描画された頂点の範囲を確認する
	const auto extent = [&] {
		const int start = draw.VtxBuffer.Size;
		lines.DrawColliders(entities, &selected);
		float width = 0;
		for (int i = start; i < draw.VtxBuffer.Size; ++i) {
			const auto& vertex = draw.VtxBuffer[i];
			if (vertex.col == SceneLines::ColliderColor) width = std::max(width, std::abs(vertex.pos.x - 100.f));
		}
		return width;
	};
	if (std::abs(extent() - 30.f) > 2.f) return 3;
	entities.DeleteComponent(id, "SphereColliderComponent");
	entities.AddDefaultComponent<SCENE::AABBColliderComponent>(id).halfExtents = { 0.4f, 0.2f, 0.1f };
	if (std::abs(extent() - 40.f) > 2.f) return 6;
	entities.DeleteComponent(id, "AABBColliderComponent");
	entities.AddDefaultComponent<SCENE::OBBColliderComponent>(id).halfExtents = { 0.4f, 0.2f, 0.1f };
	if (std::abs(extent() - 20.f) > 2.f) return 7;
	const int count = draw.VtxBuffer.Size;
	pose.translate.z = -2.f;
	lines.DrawColliders(entities, nullptr);
	if (draw.VtxBuffer.Size != count) return 4;
	// 近面をまたぐ線は手前側だけを切り取る
	lines.Draw({ -0.5f, 0, -1 }, { 0.5f, 0, 1 }, SceneLines::ColliderColor);
	if (draw.VtxBuffer.Size == count) return 5;
	// 表示中心を10マスずらしても原点の縦軸が画面中央へ追従しないことを確認する
	EDITOR::GridPlacement grid;
	grid.plane = EDITOR::GridPlane::XY;
	grid.spacing = 0.05f;
	grid.layer = 1;
	const auto shifted = MATH::Matrix4x4::MakeTranslateMatrix({ -0.5f, 0, 0 });
	const int start = draw.VtxBuffer.Size;
	SceneLines{ draw, shifted, { 0, 0 }, io.DisplaySize }.DrawGrid(grid);
	bool foundAxis = false;
	for (int i = start; i < draw.VtxBuffer.Size; ++i) {
		const auto& vertex = draw.VtxBuffer[i];
		if (vertex.col != IM_COL32(120, 190, 80, 220)) continue;
		if (std::abs(vertex.pos.x - 50.f) > 2.f) return 8;
		foundAxis = true;
	}
	if (!foundAxis) return 9;
	// 垂直画角90度で画面比2の場合は遠面の半幅が奥行きの2倍になる
	const auto cameraId = entities.CreateEntity();
	auto& camera = entities.AddDefaultComponent<SCENE::CameraComponent>(cameraId);
	camera.fovY_ = std::numbers::pi_v<float> / 2;
	camera.right_ = 2;
	camera.top_ = 1;
	camera.nearZ_ = 0.1f;
	camera.farZ_ = 0.3f;
	camera.transform.translate.x = 0.1f;
	const int cameraStart = draw.VtxBuffer.Size;
	lines.DrawCameraFrustums(entities);
	bool nearCorner = false, farCorner = false;
	for (int i = cameraStart; i < draw.VtxBuffer.Size; ++i) {
		const auto& vertex = draw.VtxBuffer[i];
		if (vertex.col != SceneLines::CameraColor) continue;
		nearCorner |= std::abs(vertex.pos.x - 130.f) < 2.f && std::abs(vertex.pos.y - 90.f) < 2.f;
		farCorner |= std::abs(vertex.pos.x - 170.f) < 2.f && std::abs(vertex.pos.y - 70.f) < 2.f;
	}
	if (!nearCorner || !farCorner) return 11;
	// Transform がある場合はカメラ自身の位置より優先して背面に移す
	const int cameraEnd = draw.VtxBuffer.Size;
	auto& cameraPose = entities.AddDefaultComponent<SCENE::TransformComponent>(cameraId).transform;
	cameraPose.translate.z = -1.f;
	lines.DrawCameraFrustums(entities);
	if (draw.VtxBuffer.Size != cameraEnd) return 12;
	cameraPose.translate.z = 0.f;
	camera.farZ_ = camera.nearZ_;
	lines.DrawCameraFrustums(entities);
	if (draw.VtxBuffer.Size != cameraEnd) return 13;
	ImGui::EndFrame();
	ImGui::DestroyContext();
	return 0;
}
