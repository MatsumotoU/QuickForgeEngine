#include "GameSceneManager.h"
#include "framework/application/built-in/SceneFramework.h"
#include "framework/application/built-in/RenderingFramework.h"

#include "player/PlayerSystems.h"
#include "physics/PhysicsSystems.h"
#include "camera/CameraSystems.h"

namespace {

	const std::map<std::string, QFE::APPLICATION::SceneList> kSceneList{
	{ "TitleScene.scene",  QFE::APPLICATION::SceneList::TitleScene },
	{ "GameScene.scene",   QFE::APPLICATION::SceneList::GameScene },
	{ "ResultScene.scene", QFE::APPLICATION::SceneList::ResultScene },
	{ "MenuScene.scene",   QFE::APPLICATION::SceneList::MenuScene },
	{ "LoadScene.scene",   QFE::APPLICATION::SceneList::LoadScene },
	{ "MainScene.scene",   QFE::APPLICATION::SceneList::MainScene },
	{ "Player.scene", QFE::APPLICATION::SceneList::PlayerScene },
	};

	const uint32_t kScreenWidth = 1280;
	const uint32_t kScreenHeight = 720;

	const size_t kRenderingScenePoolMax = 20;

	/// @brief シーンのインスタンスを個別にゲーム依存のすべてのコンポーネントを処理する
	void UpdareSceneInstance(QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle handle) {
		QFE::APPLICATION::PlayerMoveUpdate(engine, handle);
		QFE::APPLICATION::UpdateRigitBodyComponent(engine, handle);
		QFE::APPLICATION::BlurryUpdate(engine, handle);
		QFE::APPLICATION::UpdateCameraLocater(engine, handle);
		QFE::APPLICATION::UpdateCameraMovement(engine, handle);
	}
}

void QFE::APPLICATION::GameSceneManager::SetUp(QFE::FRAMEWORK::IQuickForgeEngine& engine) {
	// シーンを登録
	for (const auto& [sceneName, kind] : kSceneList) {
		mainSceneMap_[kind] = QFE::FRAMEWORK::CreateScene(engine, sceneName);
		drawContext_.sceneInstanceMap[sceneName] = mainSceneMap_[kind];
	}
	// ゲーム管理のシーンを優先し 追加の配置用アセットは更新対象に含めず共有する
	if (auto* scenes = engine.GetSceneInterface()) {
		for (const auto& entry : mainSceneMap_) {
			drawContext_.RegisterSubScenes(*scenes, entry.second);
		}
	}

	// 生成に失敗したハンドルを後続フレームで再利用しない
	for (size_t i = 0; i < kRenderingScenePoolMax; i++) {
		const auto target = FRAMEWORK::CreateOffscreen(&engine, kScreenWidth, kScreenHeight);
		const auto depth = FRAMEWORK::CreateDepth(&engine, kScreenWidth, kScreenHeight);
		if (target != GRAPHIC::RenderTargetHandle::Invalid) drawContext_.offscreenPool.Register(target);
		if (depth != GRAPHIC::DepthStencilHandle::Invalid) drawContext_.depthPool.Register(depth);
	}

	// スワップチェインに描画されるシーンを選択
	finalRendingSceneKind_ = SceneList::TitleScene;
}

void QFE::APPLICATION::GameSceneManager::UpdateScenes(QFE::FRAMEWORK::IQuickForgeEngine& engine) {
	// 現在アクティブなシーンを更新処理する
	for (SceneList kind : activeScene_) {
		// 存在確認
		if (mainSceneMap_.find(kind) == mainSceneMap_.end()) {
			continue;
		}
		// 更新処理
		UpdareSceneInstance(engine, mainSceneMap_[kind]);
	}
}

void QFE::APPLICATION::GameSceneManager::DrawGameField(QFE::FRAMEWORK::IQuickForgeEngine& engine) {
	// 依存先から最終シーンまで同じフレームの描画結果を共有する
	drawContext_.ResetFrame();
	const auto scene = mainSceneMap_.find(finalRendingSceneKind_);
	if (scene == mainSceneMap_.end()) return;
	FRAMEWORK::DrawScene(&engine, scene->second, drawContext_);
}

void QFE::APPLICATION::GameSceneManager::ResetScene(QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::APPLICATION::SceneList sceneKind) {
	// 存在確認
	if (mainSceneMap_.find(sceneKind) == mainSceneMap_.end()) {
		return;
	}
	// シーンリセット処理
	QFE::FRAMEWORK::ResetScene(engine, mainSceneMap_[sceneKind]);
}

void QFE::APPLICATION::GameSceneManager::ActivateScene(SceneList sceneKind) {
	// 存在確認
	activeScene_.insert(sceneKind);
}

void QFE::APPLICATION::GameSceneManager::DeactivaScene(SceneList sceneKind) {
	// 存在確認
	activeScene_.erase(sceneKind);
}

void QFE::APPLICATION::GameSceneManager::SetFinalRendingScene(SceneList sceneKind) {
	finalRendingSceneKind_ = sceneKind;
}

const std::set<QFE::APPLICATION::SceneList>& QFE::APPLICATION::GameSceneManager::GetActiveScenes() const {
	return activeScene_;
}

const QFE::APPLICATION::SceneList& QFE::APPLICATION::GameSceneManager::GetFinalRendingScene() const {
	return finalRendingSceneKind_;
}

uint32_t QFE::APPLICATION::GameSceneManager::GetInstanceId(SceneList sceneKind) const {
	// 存在確認
	if (mainSceneMap_.find(sceneKind) == mainSceneMap_.end()) {
		return UINT32_MAX;
	}
	return static_cast<uint32_t>(mainSceneMap_.at(sceneKind));
}
