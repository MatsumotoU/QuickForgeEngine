#include "SceneDataEditor.h"
#ifdef USE_IMGUI
#include "SceneLines.h"
#include "framework/application/built-in/RenderingFramework.h"
#include "framework/application/built-in/ImGuiUtilityFramework.h"
#include <ImGuizmo-1.83/ImGuizmo.h>
#include <algorithm>

namespace QFE::EDITOR {
	void SceneDataEditor::SceneViewer() {
		ImGui::Checkbox("Paint", &paint_);
		ImGui::SameLine();
		ImGui::Checkbox("Grid Snap", &grid_.enabled);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(70);
		int plane = static_cast<int>(grid_.plane);
		if (ImGui::Combo("Plane", &plane, "XZ\0XY\0YZ\0")) grid_.plane = static_cast<GridPlane>(plane);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(65);
		ImGui::DragFloat("Spacing", &grid_.spacing, 0.05f, 0.01f, 1000.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(60);
		ImGui::DragInt("Layer", &grid_.layer, 1.f, -1000, 1000, "%d", ImGuiSliderFlags_AlwaysClamp);
		if (paint_) {
			ImGui::SetNextItemWidth(85);
			ImGui::DragFloat("Erase radius", &radius_, 0.05f, 0.01f, 1000.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
			ImGui::SameLine();
			ImGui::Text("RMB place / LMB erase / Wheel: %s", brush_.empty() ? "No brush" : Utf8(brush_.filename()).c_str());
		} else {
			ImGui::SetNextItemWidth(150);
			ImGui::Combo("Gizmo", &operation_, "Move (W)\0Rotate (E)\0Scale (R)\0");
			ImGui::SameLine();
			ImGui::Checkbox("Local (X)", &local_);
			ImGui::SameLine();
			ImGui::TextDisabled("Camera: MMB + WASD");
		}
		const auto size = ImGui::GetContentRegionAvail();
		const float width = std::min(size.x, size.y * 16.f / 9.f);
		if (width <= 0) return;
		const ImVec2 imageSize(width, width * 9.f / 16.f);
		const auto origin = ImGui::GetCursorScreenPos();
		const auto& io = ImGui::GetIO();
		auto& camera = camera_.transform;
		const auto view = MATH::Matrix4x4::MakeAffineMatrix(camera).Inverse();
		const auto projection = MATH::Matrix4x4::MakePerspectiveFovMatrix(camera_.fov, camera_.aspect(), camera_.nearClip, camera_.farClip);
		const auto vp = MATH::Matrix4x4::Multiply(view, projection);
		// 編集カメラでサブシーンの配置を確認する
		FRAMEWORK::DrawScene(&engine_, scene_, camera_, sceneView_.color, sceneView_.depth, &previewContext_);
		FRAMEWORK::DrawImGuiImage(engine_, sceneView_.color, imageSize.x, imageSize.y);
		const bool hover = ImGui::IsItemHovered();
		if (showGrid_ || showColliders_ || showCameraFrustums_) {
			SceneLines lines{ *ImGui::GetWindowDrawList(), vp, origin, imageSize };
			lines.draw.PushClipRect(origin, { origin.x + imageSize.x, origin.y + imageSize.y }, true);
			if (showGrid_) lines.DrawGrid(grid_);
			if (showCameraFrustums_) lines.DrawCameraFrustums(Entities());
			if (showColliders_) lines.DrawColliders(Entities(), selectedCollidersOnly_ ? &selection_ : nullptr);
			lines.draw.PopClipRect();
		}
		const auto mouse = ImGui::GetMousePos();
		const float x = (mouse.x - origin.x) / imageSize.x;
		const float y = (mouse.y - origin.y) / imageSize.y;
		MATH::Vector3 point{};
		const bool hit = IntersectGrid(grid_, vp, x, y, point, paint_ || grid_.enabled);
		Path drop;
		if (ImGui::BeginDragDropTarget()) {
			if (const auto* payload = ImGui::AcceptDragDropPayload("QFE_ASSET")) {
				const auto* key = static_cast<const char*>(payload->Data);
				for (const auto& asset : assets_) if (Utf8(asset) == key) drop = asset;
			}
			ImGui::EndDragDropTarget();
		}
		if (!drop.empty()) {
			if (engine_.GetImage(Utf8(drop.filename())) != GRAPHIC::TextureHandle::Invalid)
				Place(drop, { x * camera_.width, y * camera_.height, 0 });
			else if (hit) Place(drop, point);
			else status_ = "Choose a visible placement plane";
			return;
		}
		if (hover && ImGui::IsMouseDown(ImGuiMouseButton_Middle)) {
			camera.rotate.y += io.MouseDelta.x * 0.005f;
			camera.rotate.x = std::clamp(camera.rotate.x + io.MouseDelta.y * 0.005f, -1.56f, 1.56f);
			const auto axis = [](ImGuiKey positive, ImGuiKey negative) {
				return (ImGui::IsKeyDown(positive) ? 1.f : 0.f) - (ImGui::IsKeyDown(negative) ? 1.f : 0.f);
			};
			const MATH::Vector3 move{ axis(ImGuiKey_D, ImGuiKey_A), axis(ImGuiKey_Space, ImGuiKey_LeftCtrl), axis(ImGuiKey_W, ImGuiKey_S) };
			camera.translate += MATH::Vector3::EulerTransform(move, MATH::Matrix4x4::MakeRotateXYZMatrix(camera.rotate))
				* (10.f * engine_.GetDeltaTime());
			lastPaint_.reset();
			return;
		}
		if (paint_) {
			if (!hover || !hit || ImGui::GetDragDropPayload()) { lastPaint_.reset(); return; }
			if (!brushes_.empty() && io.MouseWheel != 0) {
				const size_t count = brushes_.size();
				const auto index = static_cast<size_t>(std::find(brushes_.begin(), brushes_.end(), brush_) - brushes_.begin());
				brush_ = brushes_[(index + (io.MouseWheel > 0 ? count - 1 : 1)) % count];
				// ホイールで切り替えたブラシを一覧でも選択する
				selectedAsset_ = brush_;
				lastPaint_.reset();
			}
			const auto clip = MATH::Vector4::EulerTransform({point.x, point.y, point.z, 1}, vp);
			if (clip.w > 0) {
				const ImVec2 marker(origin.x + (1 + clip.x / clip.w) * imageSize.x * 0.5f,
					origin.y + (1 - clip.y / clip.w) * imageSize.y * 0.5f);
				ImGui::GetWindowDrawList()->AddCircleFilled(marker, 5, IM_COL32(255, 200, 55, 245));
			}
			const bool placing = ImGui::IsMouseDown(ImGuiMouseButton_Right);
			const bool erasing = ImGui::IsMouseDown(ImGuiMouseButton_Left);
			if (!placing && !erasing) {
				lastPaint_.reset();
				Preview(point);
				return;
			}
			if (lastPaint_ && *lastPaint_ == point && !ImGui::IsMouseClicked(0) && !ImGui::IsMouseClicked(1)) return;
			lastPaint_ = point;
			if (placing) {
				if (!brush_.empty()) Place(brush_, point);
			} else {
				// ブラシでカメラやライトや範囲外の子を巻き込まない
				std::vector<uint32_t> erase;
				for (const auto& [id, item] : data_) {
					if (!item.contains("TransformComponent") || item.contains("CameraComponent") ||
						item.contains("DirectionalLightComponent") || item.contains("SkyBoxComponent")) continue;
					if ((Pose(item).translate - point).LengthSq() <= radius_ * radius_ &&
						Entities().GetDescendantEntityIds(id).empty()) erase.push_back(id);
				}
				for (auto id : erase) Remove(id);
			}
			return;
		}

		if (hover && !io.WantTextInput) {
			if (ImGui::IsKeyPressed(ImGuiKey_W)) operation_ = 0;
			if (ImGui::IsKeyPressed(ImGuiKey_E)) operation_ = 1;
			if (ImGui::IsKeyPressed(ImGuiKey_R)) operation_ = 2;
			if (ImGui::IsKeyPressed(ImGuiKey_X, false)) local_ = !local_;
		}
		if (selection_.size() != 1 || !data_.at(selected_).contains("TransformComponent")) return;
		auto& item = data_.at(selected_);
		auto pose = Pose(item);
		auto world = MATH::Matrix4x4::MakeAffineMatrix(pose);
		ImGuizmo::SetDrawlist();
		ImGuizmo::SetOrthographic(false);
		ImGuizmo::SetRect(origin.x, origin.y, imageSize.x, imageSize.y);
		const ImGuizmo::OPERATION tools[] = { ImGuizmo::TRANSLATE, ImGuizmo::ROTATE, ImGuizmo::SCALE };
		if (ImGuizmo::Manipulate(&view.m[0][0], &projection.m[0][0], tools[operation_],
			local_ || operation_ == 2 ? ImGuizmo::LOCAL : ImGuizmo::WORLD, &world.m[0][0])) {
			BeforeEdit();
			pose.FromMatrix(world);
			if (grid_.enabled && operation_ == 0) pose.translate = SnapGridPosition(pose.translate, grid_.spacing);
			SetPose(item, pose);
			Entities().DeserializeEntityComponents(selected_, { { "TransformComponent", item.at("TransformComponent") } });
			item = Entities().SerializeEntityComponents(selected_);
		}
	}
}
#endif
