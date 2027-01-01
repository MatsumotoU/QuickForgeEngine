#include "MechaDungeon.h"
#include "MechaDungeonComponentRegister.h"

#include "physics/PhysicsSystems.h"
#include "player/PlayerSystems.h"

#ifdef USE_IMGUI
#include "camera/CameraLocaterComponent.h"
#include "camera/CameraMovementComponent.h"
#include "camera/CameraSystems.h"
#include "components/TransformComponent.h"
#include <magic_enum/magic_enum.hpp>

namespace {
	/// @brief 最終描画シーンの各ロケータに登録された点だけを移動先として提示する
	void DrawCameraLocators(QFE::EntityManager& entities) {
		using namespace QFE::APPLICATION;
		bool found = false;
		entities.Each<CameraLocaterComponent>([&](uint32_t id, const CameraLocaterComponent& locator) {
			found = true;
			ImGui::PushID(static_cast<int>(id));
			ImGui::SeparatorText(("Entity " + std::to_string(id)).c_str());
			if (!entities.HasComponent<CameraMovementComponent>(id) || !entities.HasComponent<QFE::SCENE::TransformComponent>(id)) {
				ImGui::TextDisabled("Requires CameraMovement and Transform");
			} else if (locator.points.empty()) {
				ImGui::TextDisabled("No points registered");
			} else {
				if (locator.moving) {
					ImGui::Text("Moving to %zu (%.2f s)", locator.nextPointIndex, locator.currentTime);
				}
				// エディタの表示番号は 1 始まりなので実際の添字と併記する
				if (ImGui::BeginCombo("Move to index", "Select a point")) {
					for (size_t i = 0; i < locator.points.size(); ++i) {
						const auto label = std::to_string(i) + "  (Point " + std::to_string(i + 1) + ")";
						if (ImGui::Selectable(label.c_str(), locator.moving && locator.nextPointIndex == i)) {
							SetCameraLocater(entities, id, i);
						}
					}
					ImGui::EndCombo();
				}
			}
			ImGui::PopID();
		});
		if (!found) ImGui::TextDisabled("No camera locator in this scene");
	}
}
#endif

QFE::APPLICATION::MechaDungeon::MechaDungeon(HINSTANCE instance) {
	try {
		engine_ = std::make_unique<QFE::FRAMEWORK::WindowsQuickForgeEngine>(instance);
	}
	catch (const std::exception&) {
	}
}

void QFE::APPLICATION::MechaDungeon::SetUpGameEngine() {
	QFE::FRAMEWORK::QuickForgeEngineConfig config{};
	config.wakeUpWindowName_ = "Mecha_Dungeon";
	config.wakeUpWindowWidth_ = 1280;
	config.wakeUpWindowHeight_ = 720;
	config.resourceRootDirectoryPath_ = L"resource";
	config.registerGameComponentsFunc_ = QFE::APPLICATION::CreateRegistFunction();
	engine_->SetUp(config);

	gameSceneManager_.SetUp(*engine_.get());
}

void QFE::APPLICATION::MechaDungeon::GameLoop() {
	// メインループ
	while (engine_->ProcessWindowMessages()) {
		engine_->StartFrame();

		gameSceneManager_.UpdateScenes(*engine_.get());

		engine_->PreDraw();

		gameSceneManager_.DrawGameField(*engine_.get());

#ifdef USE_IMGUI
		DebugLoop();
#endif

		engine_->PostDraw();
		engine_->EndFrame();
	}
}

void QFE::APPLICATION::MechaDungeon::Finalize() {
	// 終了処理
	engine_->Finalize();
}

#ifdef USE_IMGUI
void QFE::APPLICATION::MechaDungeon::DebugLoop() {
	// 表示切り替え
	if (ImGui::IsKeyPressed(ImGuiKey_F1, false)) {
		showDebugWindow = !showDebugWindow;
	}

	// 表示されないなら終わる
	if (!showDebugWindow) {
		return;
	}

	// デバッグ用
	ImGui::Begin("GameDebugWindow");
	// 最終描画シーン決定
	const auto current = gameSceneManager_.GetFinalRendingScene();
	if (ImGui::BeginCombo("FinalRenderingScene", magic_enum::enum_name(current).data())) {
		for (const auto kind : magic_enum::enum_values<SceneList>()) {
			const bool selected = current == kind;

			if (ImGui::Selectable(magic_enum::enum_name(kind).data(), selected)) {
				gameSceneManager_.SetFinalRendingScene(kind);
			}

			// 開いた際に現在の選択項目へフォーカスする
			if (selected) {
				ImGui::SetItemDefaultFocus();
			}
		}
		ImGui::EndCombo();
	}
	// アクティブなシーン
	ImGui::BeginChild("ActiveSceneList", ImVec2(0, 200), ImGuiChildFlags_Borders);
	for (const auto kind : magic_enum::enum_values<SceneList>()) {
		ImGui::PushID(static_cast<int>(kind));

		bool active = gameSceneManager_.GetActiveScenes().contains(kind);

		if (ImGui::Checkbox(magic_enum::enum_name(kind).data(), &active)) {
			if (active) {
				gameSceneManager_.ActivateScene(kind);
			} else {
				gameSceneManager_.DeactivaScene(kind);
			}
		}
		ImGui::SameLine(180.0f);
		ImGui::Text("ID: %u", gameSceneManager_.GetInstanceId(kind));

		ImGui::SameLine(300.0f);
		if (ImGui::Button("Reset")) {
			gameSceneManager_.ResetScene(*engine_, kind);
		}

		ImGui::PopID();
	}
	ImGui::EndChild();

	if (ImGui::CollapsingHeader("Camera Locator")) {
		// 同じフレームで描画シーンが切り替わった場合も新しい対象を使う
		const auto scene = gameSceneManager_.GetFinalRendingScene();
		const auto handle = static_cast<SCENE::SceneInstanceHandle>(gameSceneManager_.GetInstanceId(scene));
		auto* entities = handle == SCENE::SceneInstanceHandle::Invalid
			? nullptr : engine_->GetSceneInterface()->GetEntityManager(handle);
		ImGui::PushID(static_cast<int>(scene));
		ImGui::Text("Scene: %s", magic_enum::enum_name(scene).data());
		if (!entities) {
			ImGui::TextDisabled("Scene unavailable");
		} else if (!gameSceneManager_.GetActiveScenes().contains(scene)) {
			// 非アクティブなシーンには移動指示だけを残さない
			if (ImGui::Button("Activate Scene")) gameSceneManager_.ActivateScene(scene);
		} else {
			DrawCameraLocators(*entities);
		}
		ImGui::PopID();
	}
	ImGui::End();
}
#endif
