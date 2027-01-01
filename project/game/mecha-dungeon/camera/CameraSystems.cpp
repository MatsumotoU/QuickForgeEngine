#include "CameraSystems.h"
#include "components/AllComponent.h"
#include "BlurryComponent.h"

namespace {
	QFE::EntityManager* GetEntitymanager(
		QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle) {
		return engine.GetSceneInterface()->GetEntityManager(sceneHandle);
	}
}

void QFE::APPLICATION::BlurryUpdate(QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle) {
	// エンティティマネージャを呼び出す
	QFE::EntityManager* entityManager = GetEntitymanager(engine, sceneHandle);
	if (!entityManager) {
		QFE_LOG("PlayerMoveUpdate: Invalid SceneHandle.");
		return;
	}
	// DeltaTimeを取得する
	float delaTime = engine.GetDeltaTime();
	// 移動できるコンポーネントを更新処理
	entityManager->Each<QFE::SCENE::TransformComponent, QFE::APPLICATION::BlurryComponent>(
		[&](uint32_t, QFE::SCENE::TransformComponent& transform, QFE::APPLICATION::BlurryComponent& blurry) {
			blurry.count += delaTime * blurry.speed;

			transform.transform.rotate.x += sinf(blurry.count*2.0f) * blurry.power * 0.1f;
			transform.transform.rotate.y += sinf(blurry.count) * blurry.power * 0.1f;

			
			return;
		});
}
