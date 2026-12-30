#include "MechaDungeon.h"
#include "MechaDungeonComponentRegister.h"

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
}

void QFE::APPLICATION::MechaDungeon::GameLoop() {
	// メインループ
	while (engine_->ProcessWindowMessages()) {
		engine_->StartFrame();
		engine_->PreDraw();

		engine_->PostDraw();
		engine_->EndFrame();
	}
}

void QFE::APPLICATION::MechaDungeon::Finalize() {
	// 終了処理
	engine_->Finalize();
}
