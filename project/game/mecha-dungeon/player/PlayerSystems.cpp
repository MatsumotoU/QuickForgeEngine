#include "PlayerSystems.h"
#include "physics/RigitBodyComponent.h"
#include "components/AllComponent.h"
#include "PlayerMovementComponent.h"

void QFE::APPLICATION::PlayerMoveUpdate(
	QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle) {

	// 入力方向を出す
	QFE::INPUT::InputInterface* input = engine.GetInputInterface();
	QFE::MATH::Vector2 reqestMoveDir = { input->GetVertical(),input->GetHorizontal() };

	// エンティティマネージャを呼び出す
	QFE::EntityManager* entityManager = engine.GetSceneInterface()->GetEntityManager(sceneHandle);
	if (!entityManager) {
		QFE_LOG("PlayerMoveUpdate: Invalid SceneHandle.");
		return;
	}

	// プレイヤーの力学コンポーネントを操作して移動する
	entityManager->Each<QFE::APPLICATION::PlayerMovementComponent, QFE::APPLICATION::RigitBodyComponent>(
		[&](uint32_t, QFE::APPLICATION::PlayerMovementComponent& movement, QFE::APPLICATION::RigitBodyComponent& rigid) {
			// 動かしていなければ止まる方向に動く
			if (reqestMoveDir.Length() == 0.0f) {
				// 1秒あたりの減速割合をフレーム時間に換算する
				const float stopping = std::pow(
					std::clamp(1.0f - movement.stoppingPower, 0.0f, 1.0f),
					engine.GetDeltaTime()
				);

				rigid.velocity.x *= stopping;
				rigid.velocity.z *= stopping;
				return;
			}
			
			// 速度を出す
			float force = movement.speed;
			if (rigid.mass != 0.0f) {
				force /= rigid.mass;
			}
			// x,z方向に動かす
			rigid.reqestForce.x += force * reqestMoveDir.x;
			rigid.reqestForce.z += force * reqestMoveDir.y;
			return;
		});
}
