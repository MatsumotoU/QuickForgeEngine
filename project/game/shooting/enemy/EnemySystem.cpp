#include "game/shooting/enemy/EnemySystem.h"

#include "framework/application/WindowsEngineFramework.h"
#include "framework/scene/SceneCoreFramework.h"
#include "components/AllComponent.h"
#include "components/TransformHierarchy.h"
#include "game/shooting/room/RoomSystem.h"
#include "game/shooting/components/combat/StatusComponent.h"
#include "game/shooting/components/enemy/EnemyAIComponent.h"
#include "game/shooting/components/enemy/EntitySpawnerComponent.h"
#include "game/shooting/components/enemy/SpawnTriggerComponent.h"
#include "game/shooting/components/shooting/BulletComponent.h"
#include "game/shooting/components/shooting/ShootingPlayerComponent.h"

#include <algorithm>
#include <vector>

namespace {
	QFE::MATH::Vector3 GetWorldPositionFromMatrix(const QFE::MATH::Matrix4x4& worldMatrix) {
		return {
			worldMatrix.m[3][0],
			worldMatrix.m[3][1],
			worldMatrix.m[3][2]
		};
	}

	QFE::MATH::Vector3 GetWorldPosition(
		const QFE::EntityManager& entityManager,
		uint32_t entityId) {
		return GetWorldPositionFromMatrix(QFE::SCENE::GetWorldMatrix(entityManager, entityId));
	}
}

void QFE::GAMESYSTEM::RemoveDefeatedEnemies(QFE::EntityManager& entityManager) {
	std::vector<uint32_t> defeated;
	entityManager.Each<QFE::STG::StatusComponent>([&](uint32_t id, QFE::STG::StatusComponent& status) {
		if (status.health != 0) return;
		const auto* info = entityManager.GetComponentPtr<QFE::SCENE::ObjectInfoComponent>(id);
		// ステータスはプレイヤーにも使うため、敵タグがあるエンティティだけを消す。
		if (info && std::find(info->tags.begin(), info->tags.end(), "Enemy") != info->tags.end())
			defeated.push_back(id);
	});
	// 列挙中の削除を避け、既存のフレーム終了時の削除処理に委ねる。
	for (const uint32_t id : defeated) entityManager.RemoveEntity(id);
}

bool QFE::GAMESYSTEM::EnemySpawnerSystem(
	QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime) {
	(void)resources;
	(void)deltaTime;

	// マネージャの取得
	QFE::SCENE::SceneManager* sceneManager = systems.sceneManager.get();
	QFE::EntityManager& entityManager = QFE::FRAMEWORK::GetSceneEntities(*sceneManager);

	entityManager.Each<QFE::STG::EntitySpawnerComponent>([&](uint32_t entityId, QFE::STG::EntitySpawnerComponent& enemySpawnerComp) {
		if (IsEncounterEnemyWaiting(entityManager, entityId)) return;
		
		// スポーントリガーオブジェクトの位置を取得
		entityManager.Each<QFE::STG::SpawnTriggerComponent>([&](uint32_t triggerEntityId, QFE::STG::SpawnTriggerComponent& spawnerTriggerComp) {
			// マスクの判定
			if ((enemySpawnerComp.spawnMask.value & spawnerTriggerComp.spawnMask.value) == 0) {
				return;
			}
			// トリガーオブジェクトの位置を取得
			float triggerDistance = 9999999.9f;
			if (entityManager.HasComponent<QFE::SCENE::TransformComponent>(triggerEntityId)) {
				QFE::MATH::EulerTransform& triggerTransform = entityManager.GetComponent<QFE::SCENE::TransformComponent>(triggerEntityId).transform;
				// スポーントリガー距離の判定
				if (entityManager.HasComponent<QFE::SCENE::TransformComponent>(entityId)) {
					QFE::MATH::EulerTransform& spawnerTransform = entityManager.GetComponent<QFE::SCENE::TransformComponent>(entityId).transform;
					triggerDistance = (triggerTransform.translate - spawnerTransform.translate).Length();
					if (triggerDistance <= enemySpawnerComp.spawnTriggerDistance) {
						// エンティティをスポーン
						uint32_t spawnedEntityId =
							QFE::FRAMEWORK::LoadSceneEntity(*sceneManager, resources.assetDir + enemySpawnerComp.entityPrefabName);
						// スポーンしたエンティティの位置をスポナーの位置に設定
						if (entityManager.HasComponent<QFE::SCENE::TransformComponent>(spawnedEntityId)) {
							QFE::MATH::EulerTransform& spawnedTransform = entityManager.GetComponent<QFE::SCENE::TransformComponent>(spawnedEntityId).transform;
							spawnedTransform.translate = spawnerTransform.translate;
						}
						// スポーン後、スポナーを削除する
						entityManager.RemoveEntity(entityId);
					}
				}
			}
		});
		});

	return true;
}

bool QFE::GAMESYSTEM::ShootingEnemySystem(
	QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime) {

	// マネージャの取得
	QFE::SCENE::SceneManager* sceneManager = systems.sceneManager.get();
	QFE::EntityManager& entityManager = QFE::FRAMEWORK::GetSceneEntities(*sceneManager);

	// 敵の処理
	std::vector<QFE::MATH::Vector3> playerPositionsE;
	entityManager.Each<QFE::STG::ShootingPlayerComponent>([&](uint32_t entityId, QFE::STG::ShootingPlayerComponent&) {
		if (entityManager.HasComponent<QFE::SCENE::TransformComponent>(entityId)) {
			playerPositionsE.push_back(GetWorldPosition(entityManager, entityId));
		}
		});
	entityManager.Each<QFE::STG::EnemyAIComponent>([&](uint32_t entityId, QFE::STG::EnemyAIComponent& enemyAIComp) {
		if (IsEncounterEnemyWaiting(entityManager, entityId)) return;
		enemyAIComp.shotTimer -= deltaTime;
		if (enemyAIComp.shotTimer <= 0.0f) {
			enemyAIComp.shotTimer = enemyAIComp.shotInterval;
			uint32_t bulletEntityId =
				QFE::FRAMEWORK::LoadSceneEntity(*sceneManager, resources.assetDir + enemyAIComp.bulletName);
			const QFE::MATH::Vector3 enemyWorldPosition = GetWorldPosition(entityManager, entityId);
			if (entityManager.HasComponent<QFE::SCENE::TransformComponent>(bulletEntityId) &&
				entityManager.HasComponent<QFE::SCENE::TransformComponent>(entityId)) {
				QFE::MATH::EulerTransform& bulletTransform = entityManager.GetComponent<QFE::SCENE::TransformComponent>(bulletEntityId).transform;
				bulletTransform.translate = enemyWorldPosition;
			}
			// プレイヤーの位置に向かって弾丸を発射する
			if (!playerPositionsE.empty()) {
				QFE::MATH::Vector3 targetPosition = playerPositionsE[0]; // 最初のプレイヤーの位置をターゲットにする
				if (entityManager.HasComponent<QFE::STG::BulletComponent>(bulletEntityId) &&
					entityManager.HasComponent<QFE::SCENE::TransformComponent>(bulletEntityId)) {
					QFE::STG::BulletComponent& bulletComp = entityManager.GetComponent<QFE::STG::BulletComponent>(bulletEntityId);
					bulletComp.dir = (targetPosition - enemyWorldPosition).Normalize();
				}
			}
		}
		});
	return false;
}
