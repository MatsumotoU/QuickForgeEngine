#include "GameSceneManager.h"
#include "framework/application/built-in/SceneFramework.h"
#include "framework/application/built-in/RenderingFramework.h"

#include "player/PlayerSystems.h"
#include "physics/PhysicsSystems.h"

namespace {
	const std::string kTitleSceneName = "TitleScene.scene";
	const std::string kGameSceneName = "GameScene.scene";
	const std::string kResultSceneName = "ResultScene.scene";

	const std::string kMenuSceneName = "MenuScene.scene";
	const std::string kLoadSceneName = "LoadScene.scene";

	const std::string kMainSceneName = "MainScene.scene";

	const uint32_t kDepthWidth = 1280;
	const uint32_t kDepthHeight = 720;
}

void QFE::APPLICATION::GameSceneManager::SetUp(QFE::FRAMEWORK::IQuickForgeEngine& engine) {
	mainSceneMap_[SceneList::TitleScene] = QFE::FRAMEWORK::CreateScene(engine, kTitleSceneName);
	mainSceneMap_[SceneList::GameScene] = QFE::FRAMEWORK::CreateScene(engine, kGameSceneName);
	mainSceneMap_[SceneList::ResultScene] = QFE::FRAMEWORK::CreateScene(engine, kResultSceneName);
	mainSceneMap_[SceneList::MenuScene] = QFE::FRAMEWORK::CreateScene(engine, kMenuSceneName);
	mainSceneMap_[SceneList::LoadScene] = QFE::FRAMEWORK::CreateScene(engine, kLoadSceneName);
	mainSceneMap_[SceneList::MainScene] = QFE::FRAMEWORK::CreateScene(engine, kMainSceneName);

	// 深度値をmainSceneMapに登録されている分作る
	for (const auto& [scene, handle] : mainSceneMap_) {
		depthMap_[scene] = QFE::FRAMEWORK::CreateDepth(
			&engine, kDepthWidth, kDepthHeight);
	}
}

void QFE::APPLICATION::GameSceneManager::UpdateScenes(QFE::FRAMEWORK::IQuickForgeEngine& engine) {
	PlayerMoveUpdate(engine, mainSceneMap_[SceneList::GameScene]);
	UpdateRigitBodyComponent(engine, mainSceneMap_[SceneList::GameScene]);
}

void QFE::APPLICATION::GameSceneManager::DrawGameField(QFE::FRAMEWORK::IQuickForgeEngine& engine) {
	QFE::FRAMEWORK::DrawScene(
		&engine, mainSceneMap_[SceneList::GameScene],
		QFE::GRAPHIC::RenderTargetHandle::SwapChain,
		depthMap_[SceneList::GameScene]);
}
