#include "PhysicsSystems.h"
#include "RigitBodyComponent.h"
#include "components/AllComponent.h"

namespace {
	QFE::EntityManager* GetEntitymanager(
		QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle) {
		return engine.GetSceneInterface()->GetEntityManager(sceneHandle);
	}
}

void QFE::APPLICATION::UpdateRigitBodyComponent(QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle) {
	// エンティティマネージャを呼び出す
	QFE::EntityManager* entityManager = GetEntitymanager(engine, sceneHandle);
	if (!entityManager) {
		QFE_LOG("PlayerMoveUpdate: Invalid SceneHandle.");
		return;
	}
	// DeltaTimeを取得する
	float delaTime = engine.GetDeltaTime();
	// 移動できるコンポーネントを更新処理
	entityManager->Each<QFE::SCENE::TransformComponent, QFE::APPLICATION::RigitBodyComponent>(
		[&](uint32_t, QFE::SCENE::TransformComponent& transform, QFE::APPLICATION::RigitBodyComponent& rigit) {
			// 加算
			if (rigit.mass <= 0.0f) {
				rigit.reqestForce = {};
				return;
			}
			rigit.acceleation = rigit.reqestForce / rigit.mass;
			rigit.velocity += rigit.acceleation * delaTime;
			transform.transform.translate += rigit.velocity * delaTime;
			// 減速
			const float damping = std::exp(-rigit.damping / rigit.mass * delaTime);
			rigit.velocity.x *= damping;
			rigit.velocity.y *= damping;

			// 初期化
			rigit.acceleation = { 0.0f,0.0f,0.0f };
			rigit.reqestForce = { 0.0f,0.0f,0.0f };
			return;
		});
	
}
