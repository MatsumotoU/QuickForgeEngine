#include "MechaDungeon.h"
#include "MechaDungeonComponentRegister.h"

#include "physics/PhysicsSystems.h"
#include "player/PlayerSystems.h"

#ifdef USE_IMGUI
#include <magic_enum/magic_enum.hpp>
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
	ImGui::End();
}
#endif
