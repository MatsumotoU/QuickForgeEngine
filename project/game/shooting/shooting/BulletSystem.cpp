#include "game/shooting/shooting/BulletSystem.h"

#include "framework/application/WindowsEngineFramework.h"
#include "framework/scene/SceneCoreFramework.h"
#include "components/AllComponent.h"
#include "framework/input/InputFrameWork.h"
#include "framework/assets/AssetsCoreFramework.h"
#include "components/TransformHierarchy.h"
#include "game/shooting/room/RoomSystem.h"
#include "game/shooting/components/shooting/BulletComponent.h"
#include "game/shooting/components/shooting/BulletEmitterComponent.h"
#include "game/shooting/components/shooting/InputBulletEmitterTriggerComponent.h"
#include "game/shooting/components/shooting/PeriodicBulletEmitterTriggerComponent.h"
#include "game/shooting/components/shooting/ShootingPlayerComponent.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace {
	void RequestBulletEmitterPattern(
		QFE::EntityManager& entityManager,
		uint32_t entityId,
		uint32_t patternIndex) {
		if (entityManager.HasComponent<QFE::STG::BulletEmitterComponent>(entityId)) {
			entityManager.GetComponent<QFE::STG::BulletEmitterComponent>(entityId)
				.RequestEmit(patternIndex);
		}
	}
}

bool QFE::GAMESYSTEM::ShootingPlayerSystem(
	QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime) {

	// マネージャの取得
	QFE::SCENE::SceneManager* sceneManager = systems.sceneManager.get();
	QFE::EntityManager& entityManager = QFE::FRAMEWORK::GetSceneEntities(*sceneManager);
	QFE::INPUT::InputInterface* inputInterface = systems.inputInterface.get();
	const auto pressed = [&](const std::string& action) {
		return QFE::FRAMEWORK::IsGameActionEnabled(*sceneManager, action) &&
			QFE::FRAMEWORK::GetActionPress(inputInterface, resources.inputActions, action);
	};
	const auto triggered = [&](const std::string& action) {
		return QFE::FRAMEWORK::IsGameActionEnabled(*sceneManager, action) &&
			QFE::FRAMEWORK::GetActionTrigger(inputInterface, resources.inputActions, action);
	};

	// シューティングプレイヤーの実行
	entityManager.Each<QFE::STG::ShootingPlayerComponent>([&](uint32_t entityId, QFE::STG::ShootingPlayerComponent& shootingPlayerComp) {
		if (!shootingPlayerComp.inputEnabled || IsEncounterPlayerInputLocked(entityManager, entityId)) {
			shootingPlayerComp.velocity = QFE::MATH::Vector3::Zero();
			return;
		}
		if (entityManager.HasComponent<QFE::SCENE::TransformComponent>(entityId)) {
			QFE::MATH::EulerTransform& playerTransform = entityManager.GetComponent<QFE::SCENE::TransformComponent>(entityId).transform;
			float speed = shootingPlayerComp.speed;
			float targetRotateZ = 0.0f;
			float rotatePower = 1.0f;

			if (pressed("Slow")) {
				speed *= 0.5f;
				rotatePower *= 0.5f;
			}

			// プレイヤーの移動処理
			if (pressed("Up")) {
				shootingPlayerComp.velocity.z = speed * deltaTime;
			}
			if (pressed("Down")) {
				shootingPlayerComp.velocity.z = -speed * deltaTime;
			}
			if (pressed("Left")) {

				targetRotateZ = 0.7f;
				shootingPlayerComp.velocity.x = -speed * deltaTime;
			}
			if (pressed("Right")) {
				targetRotateZ = -0.7f;
				shootingPlayerComp.velocity.x = speed * deltaTime;
			}

			if (triggered("Left")) {
				if (playerTransform.rotate.z < -0.6f) {
					playerTransform.rotate.z = -3.0f;
				}
			}
			if (triggered("Right")) {
				if (playerTransform.rotate.z > 0.6f) {
					playerTransform.rotate.z = 3.0f;
				}
			}

			// プレイヤーの位置を更新
			playerTransform.translate += shootingPlayerComp.velocity;
			shootingPlayerComp.velocity.x *= shootingPlayerComp.damping; // 減衰を適用
			shootingPlayerComp.velocity.z *= shootingPlayerComp.damping; // 減衰を適用

			// プレイヤーの回転処理（Z軸回転）
			playerTransform.rotate.z = QFE::MATH::SimpleEaseIn(playerTransform.rotate.z, targetRotateZ * rotatePower, 0.1f);
			const QFE::MATH::Matrix4x4 playerWorldMatrix =
				QFE::SCENE::GetWorldMatrix(entityManager, entityId);
		}
		});
	return false;
}

bool QFE::GAMESYSTEM::BulletUpdateSystem(
	QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime) {
	(void)resources;

	// マネージャの取得
	QFE::SCENE::SceneManager* sceneManager = systems.sceneManager.get();
	QFE::EntityManager& entityManager = QFE::FRAMEWORK::GetSceneEntities(*sceneManager);

	// 弾丸の処理
	entityManager.Each<QFE::STG::BulletComponent>([&](uint32_t entityId, QFE::STG::BulletComponent& bulletComp) {
		if (entityManager.HasComponent<QFE::SCENE::TransformComponent>(entityId)) {
			QFE::MATH::EulerTransform& bulletTransform = entityManager.GetComponent<QFE::SCENE::TransformComponent>(entityId).transform;
			bulletTransform.translate += bulletComp.dir * bulletComp.speed * deltaTime;
			bulletComp.lifeTimeMax -= deltaTime;
			if (bulletComp.lifeTimeMax <= 0.0f) {
				entityManager.RemoveEntity(entityId);
			}
		}
		});
	return true;
}

bool QFE::GAMESYSTEM::BulletEmitterSystem(
	QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime) {
	(void)deltaTime;

	QFE::SCENE::SceneManager* sceneManager = systems.sceneManager.get();
	QFE::EntityManager& entityManager = QFE::FRAMEWORK::GetSceneEntities(*sceneManager);

	entityManager.Each<QFE::STG::BulletEmitterComponent>(
		[&](uint32_t entityId, QFE::STG::BulletEmitterComponent& bulletEmitterComp) {
			if (IsEncounterEnemyWaiting(entityManager, entityId)) return;
			std::vector<uint32_t> requestedPatterns;
			requestedPatterns.swap(bulletEmitterComp.requestedPatternIndices);
			if (bulletEmitterComp.emitRequest) {
				requestedPatterns.push_back(0);
				bulletEmitterComp.emitRequest = false;
			}
			if (requestedPatterns.empty()) {
				return;
			}

			if (!entityManager.HasComponent<QFE::SCENE::TransformComponent>(entityId)) {
				return;
			}

			const QFE::MATH::Matrix4x4 emitterWorldMatrix =
				QFE::SCENE::GetWorldMatrix(entityManager, entityId);
			QFE::MATH::Vector3 worldAxisX = {
				emitterWorldMatrix.m[0][0], emitterWorldMatrix.m[0][1], emitterWorldMatrix.m[0][2]
			};
			QFE::MATH::Vector3 worldAxisY = {
				emitterWorldMatrix.m[1][0], emitterWorldMatrix.m[1][1], emitterWorldMatrix.m[1][2]
			};
			QFE::MATH::Vector3 worldAxisZ = {
				emitterWorldMatrix.m[2][0], emitterWorldMatrix.m[2][1], emitterWorldMatrix.m[2][2]
			};
			worldAxisX = worldAxisX.Normalize();
			worldAxisY = worldAxisY.Normalize();
			worldAxisZ = worldAxisZ.Normalize();
			const QFE::MATH::Vector3 emitterWorldPosition = {
				emitterWorldMatrix.m[3][0], emitterWorldMatrix.m[3][1], emitterWorldMatrix.m[3][2]
			};

			for (const uint32_t patternIndex : requestedPatterns) {
				if (patternIndex >= bulletEmitterComp.patterns.size()) {
					continue;
				}
				const QFE::STG::BulletEmitterPattern& pattern = bulletEmitterComp.patterns[patternIndex];
				if (pattern.emitBulletName.empty() || pattern.emitCount == 0) {
					continue;
				}

				// エミッターや親の拡縮率は、発射半径とオフセットへ影響させない。
				const QFE::MATH::Vector3 sphereCenter = emitterWorldPosition +
					worldAxisX * pattern.emitPos.x +
					worldAxisY * pattern.emitPos.y +
					worldAxisZ * pattern.emitPos.z;

				QFE::MATH::Vector3 localBaseDirection = pattern.emitDir;
				if (localBaseDirection.LengthSq() == 0.0f) {
					localBaseDirection = { 0.0f, 0.0f, 1.0f };
				}
				QFE::MATH::Vector3 worldBaseDirection =
					(worldAxisX * localBaseDirection.x +
					 worldAxisY * localBaseDirection.y +
					 worldAxisZ * localBaseDirection.z).Normalize();
				if (worldBaseDirection.LengthSq() == 0.0f) {
					worldBaseDirection = { 0.0f, 0.0f, 1.0f };
				}

				const QFE::MATH::Vector3 baseSpherical =
					QFE::MATH::Vector3::CartesianToSpherical(worldBaseDirection);
				const float radius = pattern.emitRadius > 0.0f ? pattern.emitRadius : 0.0f;

				for (uint32_t bulletIndex = 0; bulletIndex < pattern.emitCount; ++bulletIndex) {
					// 球座標は x=半径、y=極角theta、z=方位角phi。
					const QFE::MATH::Vector3 bulletSpherical = {
						1.0f,
						baseSpherical.y + pattern.bulletAngleX * static_cast<float>(bulletIndex),
						baseSpherical.z + pattern.bulletAngleY * static_cast<float>(bulletIndex)
					};
					const QFE::MATH::Vector3 bulletDirection =
						QFE::MATH::Vector3::SphericalToCartesian(bulletSpherical).Normalize();
					const QFE::MATH::Vector3 bulletPosition = sphereCenter + bulletDirection * radius;

					const uint32_t bulletEntityId = QFE::FRAMEWORK::LoadSceneEntity(*sceneManager,
						resources.assetDir + pattern.emitBulletName);
					if (bulletEntityId == UINT32_MAX) {
						continue;
					}

					if (entityManager.HasComponent<QFE::SCENE::TransformComponent>(bulletEntityId)) {
						QFE::MATH::EulerTransform& bulletTransform =
							entityManager.GetComponent<QFE::SCENE::TransformComponent>(bulletEntityId).transform;
						bulletTransform.translate = bulletPosition;
						bulletTransform.rotate = QFE::MATH::Vector3::LookAt(
							bulletPosition, bulletPosition + bulletDirection);
					}
					if (entityManager.HasComponent<QFE::STG::BulletComponent>(bulletEntityId)) {
						entityManager.GetComponent<QFE::STG::BulletComponent>(bulletEntityId).dir = bulletDirection;
					}
				}
			}
		});

	return false;
}

bool QFE::GAMESYSTEM::BulletEmitterTriggerSystem(
	QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime) {
	(void)resources;

	QFE::EntityManager& entityManager =
		QFE::FRAMEWORK::GetSceneEntities(*systems.sceneManager);
	QFE::INPUT::InputInterface* inputInterface = systems.inputInterface.get();

	entityManager.Each<QFE::STG::InputBulletEmitterTriggerComponent>(
		[&](uint32_t entityId, QFE::STG::InputBulletEmitterTriggerComponent& triggerComp) {
			if (IsEncounterPlayerInputLocked(entityManager, entityId) || IsEncounterEnemyWaiting(entityManager, entityId) ||
				(entityManager.HasComponent<QFE::STG::ShootingPlayerComponent>(entityId) &&
					!entityManager.GetComponent<QFE::STG::ShootingPlayerComponent>(entityId).inputEnabled)) {
				for (QFE::STG::InputBulletEmitterTriggerSetting& trigger : triggerComp.triggers) {
					trigger.repeatTimer = 0.0f;
				}
				return;
			}

			if (!entityManager.HasComponent<QFE::STG::BulletEmitterComponent>(entityId)) {
				for (QFE::STG::InputBulletEmitterTriggerSetting& trigger : triggerComp.triggers) {
					trigger.repeatTimer = 0.0f;
				}
				return;
			}

			for (QFE::STG::InputBulletEmitterTriggerSetting& trigger : triggerComp.triggers) {
				if (!trigger.enabled || !QFE::FRAMEWORK::IsGameActionEnabled(*systems.sceneManager, trigger.inputActionName)) {
					trigger.repeatTimer = 0.0f;
					continue;
				}

				auto getInput = [&](uint32_t triggerMode) {
					bool active = false;
					if (!trigger.inputActionName.empty()) {
						switch (triggerMode) {
						case QFE::STG::BulletEmitterInputTrigger:
							active |= QFE::FRAMEWORK::GetActionTrigger(inputInterface, resources.inputActions, trigger.inputActionName);
							break;
						case QFE::STG::BulletEmitterInputRelease:
							active |= QFE::FRAMEWORK::GetActionRelease(inputInterface, resources.inputActions, trigger.inputActionName);
							break;
						default:
							active |= QFE::FRAMEWORK::GetActionPress(inputInterface, resources.inputActions, trigger.inputActionName);
							break;
						}
					}
					// DirectInput のマウス状態は 4 ボタンまでなので、範囲外を読まない。
					if (trigger.mouseButton >= 0 && trigger.mouseButton <= 3) {
						const int8_t mouseButton = static_cast<int8_t>(trigger.mouseButton);
						switch (triggerMode) {
						case QFE::STG::BulletEmitterInputTrigger:
							active |= QFE::FRAMEWORK::GetMouseTrigger(inputInterface, mouseButton);
							break;
						case QFE::STG::BulletEmitterInputRelease:
							active |= QFE::FRAMEWORK::GetMouseRelease(inputInterface, mouseButton);
							break;
						default:
							active |= QFE::FRAMEWORK::GetMousePress(inputInterface, mouseButton);
							break;
						}
					}
					if (trigger.gamePadButton != 0 && trigger.gamePadButton <= UINT16_MAX) {
						const uint16_t gamePadButton = static_cast<uint16_t>(trigger.gamePadButton);
						switch (triggerMode) {
						case QFE::STG::BulletEmitterInputTrigger:
							active |= QFE::FRAMEWORK::GetGamePadTrigger(inputInterface, gamePadButton);
							break;
						case QFE::STG::BulletEmitterInputRelease:
							active |= QFE::FRAMEWORK::GetGamePadRelease(inputInterface, gamePadButton);
							break;
						default:
							active |= QFE::FRAMEWORK::GetGamePadPress(inputInterface, gamePadButton);
							break;
						}
					}
					return active;
				};

				const uint32_t triggerMode = trigger.triggerMode;
				const bool inputActive = getInput(triggerMode);
				bool requestEmit = false;
				if (triggerMode == QFE::STG::BulletEmitterInputPress) {
					if (!inputActive) {
						trigger.repeatTimer = 0.0f;
						continue;
					}
					trigger.repeatTimer -= deltaTime;
					if (trigger.repeatTimer <= 0.0f) {
						requestEmit = true;
						trigger.repeatTimer = trigger.repeatInterval > 0.0f
							? trigger.repeatInterval
							: 0.0f;
					}
				} else {
					requestEmit = inputActive;
				}

				if (requestEmit) {
					RequestBulletEmitterPattern(entityManager, entityId, trigger.patternIndex);
				}
			}
		});

	entityManager.Each<QFE::STG::PeriodicBulletEmitterTriggerComponent>(
		[&](uint32_t entityId, QFE::STG::PeriodicBulletEmitterTriggerComponent& triggerComp) {
			if (IsEncounterEnemyWaiting(entityManager, entityId)) return;
			if (!entityManager.HasComponent<QFE::STG::BulletEmitterComponent>(entityId)) {
				for (QFE::STG::PeriodicBulletEmitterTriggerSetting& trigger : triggerComp.triggers) {
					trigger.initialized = false;
					trigger.remainingTime = 0.0f;
				}
				return;
			}

			for (QFE::STG::PeriodicBulletEmitterTriggerSetting& trigger : triggerComp.triggers) {
				if (!trigger.enabled) {
					trigger.initialized = false;
					trigger.remainingTime = 0.0f;
					continue;
				}

				if (!trigger.initialized) {
					trigger.initialized = true;
					trigger.remainingTime = trigger.emitOnStart ? 0.0f : trigger.interval;
				}

				trigger.remainingTime -= deltaTime;
				if (trigger.remainingTime <= 0.0f) {
					RequestBulletEmitterPattern(entityManager, entityId, trigger.patternIndex);
					trigger.remainingTime = trigger.interval > 0.0f ? trigger.interval : 0.0f;
				}
			}
		});

	return true;
}
