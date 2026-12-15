#include "game/shooting/movement/MovementSystem.h"

#include "framework/application/WindowsEngineFramework.h"
#include "framework/scene/SceneCoreFramework.h"
#include "components/AllComponent.h"
#include "framework/input/InputFrameWork.h"
#include "components/TransformHierarchy.h"
#include "game/shooting/collision/CollisionShapes.h"
#include "game/shooting/room/RoomSystem.h"
#include "game/shooting/combat/RicochetCombatComponent.h"
#include "game/shooting/movement/AutoScrollComponent.h"
#include "game/shooting/movement/MoveLimitComponent.h"
#include "game/shooting/movement/DashComponent.h"
#include "game/shooting/movement/PlayerTrackingComponent.h"
#include "game/shooting/shooting/ShootingPlayerComponent.h"
#include "game/shooting/treasure/ItemComponent.h"

#include <algorithm>
#include <cmath>
#include <vector>

QFE::MATH::Vector3 QFE::GAMESYSTEM::MoveInputCollider(QFE::EntityManager& entities, uint32_t id,
	const QFE::MATH::Vector3& movement, const QFE::SCENE::CollisionGroupSettings& groups, QFE::MATH::Vector3* velocity) {
	using namespace QFE::GAMESYSTEM::CollisionShapes;
	auto* transform = entities.GetComponentPtr<QFE::SCENE::TransformComponent>(id);
	if (!transform) return movement;
	Shape moving{};
	if (const auto* sphere = entities.GetComponentPtr<QFE::SCENE::SphereColliderComponent>(id)) {
		if (sphere->radius <= 0.0f) return movement;
		moving = { id, sphere->mask, true, transform->transform.translate, sphere->radius, {}, {}, sphere->collisionGroup };
	} else if (const auto* box = entities.GetComponentPtr<QFE::SCENE::AABBColliderComponent>(id)) {
		moving = MakeBox(id, box->mask, transform->transform, box->halfExtents, false, box->collisionGroup);
	} else if (const auto* orientedBox = entities.GetComponentPtr<QFE::SCENE::OBBColliderComponent>(id)) {
		moving = MakeBox(id, orientedBox->mask, transform->transform, orientedBox->halfExtents, true, orientedBox->collisionGroup);
	} else return movement;
	std::vector<Shape> walls;
	const auto addWall = [&](uint32_t wallId, uint32_t mask, const std::string& group, const QFE::MATH::Vector3& extents, bool oriented) {
		if (wallId == id || !groups.Allows(moving.group, moving.mask, group, mask) ||
			entities.HasComponent<QFE::SCENE::CollisionTriggerComponent>(wallId) ||
			entities.HasComponent<QFE::COMPONENTS::InputMovementComponent>(wallId)) return;
		const auto* physics = entities.GetComponentPtr<QFE::COMPONENTS::PhysicsComponent>(wallId);
		if (physics && physics->mass > 0.0f) return;
		const auto* wallTransform = entities.GetComponentPtr<QFE::SCENE::TransformComponent>(wallId);
		if (wallTransform) walls.push_back(MakeBox(wallId, mask, wallTransform->transform, extents, oriented, group));
	};
	entities.Each<QFE::SCENE::AABBColliderComponent>([&](uint32_t wallId, QFE::SCENE::AABBColliderComponent& wall) {
		addWall(wallId, wall.mask, wall.collisionGroup, wall.halfExtents, false);
	});
	entities.Each<QFE::SCENE::OBBColliderComponent>([&](uint32_t wallId, QFE::SCENE::OBBColliderComponent& wall) {
		addWall(wallId, wall.mask, wall.collisionGroup, wall.halfExtents, true);
	});
	QFE::MATH::Vector3 position = transform->transform.translate;
	QFE::MATH::Vector3 remaining = movement;
	if (!moving.sphere) {
		// 回転した OBB の角が壁に入った場合も、掃引する前に壁の外へ戻す。
		for (int iteration = 0; iteration < 8; ++iteration) {
			bool corrected = false;
			for (const auto& wall : walls) {
				moving.center = position;
				float depth = 0.0f;
				QFE::MATH::Vector3 normal{};
				if (!BoxPenetration(moving, wall, depth, normal)) continue;
				position += normal * (depth + 1.0e-5f);
				if (Dot(remaining, normal) < 0.0f) remaining = remaining - normal * Dot(remaining, normal);
				if (velocity && Dot(*velocity, normal) < 0.0f) *velocity = *velocity - normal * Dot(*velocity, normal);
				corrected = true;
			}
			if (!corrected) break;
		}
	}
	// 複数の壁が交わる場所でも、それぞれの壁に向かう成分を取り除く。
	for (int iteration = 0; iteration < 4; ++iteration) {
		moving.center = position;
		float firstTime = 1.0f;
		QFE::MATH::Vector3 normal{};
		bool hit = false;
		for (const auto& wall : walls) {
			float time;
			QFE::MATH::Vector3 candidateNormal{};
			const bool hitWall = moving.sphere
				? SweepSphereBox(position, moving.radius, remaining, wall, time, candidateNormal)
				: SweepBoxBox(moving, remaining, wall, time, candidateNormal);
			if (hitWall && time <= firstTime) {
				firstTime = time; normal = candidateNormal; hit = true;
			}
		}
		position += remaining * firstTime;
		if (!hit) break;
		remaining = remaining * (1.0f - firstTime);
		remaining = remaining - normal * Dot(remaining, normal);
		if (velocity && Dot(*velocity, normal) < 0.0f) *velocity = *velocity - normal * Dot(*velocity, normal);
	}
	return position - transform->transform.translate;
}

bool QFE::GAMESYSTEM::InputMovementSystem(
	QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime) {

	QFE::EntityManager& entityManager = QFE::FRAMEWORK::GetSceneEntities(*systems.sceneManager);
	QFE::INPUT::InputInterface* inputInterface = systems.inputInterface.get();
	if (inputInterface == nullptr || deltaTime <= 0.0f) {
		return false;
	}

	entityManager.Each<QFE::COMPONENTS::InputMovementComponent>(
		[&](uint32_t entityId, QFE::COMPONENTS::InputMovementComponent& movement) {
			auto* dash = entityManager.GetComponentPtr<QFE::STG::DashComponent>(entityId);
			if (!movement.enabled || IsEncounterPlayerInputLocked(entityManager, entityId) ||
				IsEncounterEnemyWaiting(entityManager, entityId) ||
				(entityManager.HasComponent<QFE::STG::ShootingPlayerComponent>(entityId) &&
					!entityManager.GetComponent<QFE::STG::ShootingPlayerComponent>(entityId).inputEnabled)) {
				// 入室演出などをまたいで直前の入力や移動を再開させない。
				if (dash) {
					dash->remaining = 0.0f;
					for (auto& timer : dash->tapRemaining) timer = 0.0f;
				}
				return;
			}

			float horizontalInput = 0.0f;
			float verticalInput = 0.0f;
			const auto allowed = [&](const std::string& action) {
				const bool configured = action.empty() || std::any_of(resources.inputActions.begin(), resources.inputActions.end(),
					[&](const auto& item) { return item.name == action; });
				return configured && QFE::FRAMEWORK::IsGameActionEnabled(*systems.sceneManager, action);
			};
			const auto pressed = [&](const std::string& action) { return allowed(action) && QFE::FRAMEWORK::GetActionPress(inputInterface, resources.inputActions, action); };
			if (dash) {
				// 押した瞬間だけを方向ごとに数え、長押しや左右の交互入力を除く。
				const std::string* actions[] = { &movement.rightActionName, &movement.leftActionName,
					&movement.forwardActionName, &movement.backwardActionName };
				for (int i = 0; i < 4; ++i) {
					auto& timer = dash->tapRemaining[i];
					timer = (std::max)(0.0f, timer - deltaTime);
					if (!allowed(*actions[i])) {
						timer = 0.0f;
						continue;
					}
					if (dash->remaining > 0.0f || !QFE::FRAMEWORK::GetActionTrigger(inputInterface, resources.inputActions, *actions[i])) continue;
					if (timer <= 0.0f) {
						timer = dash->tapWindow;
						continue;
					}
					timer = 0.0f;
					dash->direction = (i < 2 ? movement.horizontalAxis : movement.verticalAxis) * (i % 2 ? -1.0f : 1.0f);
					dash->remaining = dash->duration;
				}
				// 追加移動も通常と同じ壁判定を通し、最終フレームは残り時間分だけ進める。
				if (dash->remaining > 0.0f) {
					const float step = (std::min)(deltaTime, dash->remaining);
					dash->remaining -= step;
					if (auto* transform = entityManager.GetComponentPtr<QFE::SCENE::TransformComponent>(entityId)) {
						transform->transform.translate += MoveInputCollider(entityManager, entityId,
							dash->direction * dash->speed * step, resources.collisionGroups);
					}
				}
			}
			if (pressed(movement.rightActionName)) {
				horizontalInput += 1.0f;
			}
			if (pressed(movement.leftActionName)) {
				horizontalInput -= 1.0f;
			}
			if (pressed(movement.forwardActionName)) {
				verticalInput += 1.0f;
			}
			if (pressed(movement.backwardActionName)) {
				verticalInput -= 1.0f;
			}
			if (movement.useGamePadLeftStick) {
				const QFE::MATH::Vector2 stickInput = QFE::FRAMEWORK::GetGamePadLeftStickDir(inputInterface);
				// スティックも対応する方向アクションの禁止を守る。
				if (stickInput.x > 0.0f && allowed(movement.rightActionName)) horizontalInput += stickInput.x;
				if (stickInput.x < 0.0f && allowed(movement.leftActionName)) horizontalInput += stickInput.x;
				if (stickInput.y > 0.0f && allowed(movement.forwardActionName)) verticalInput += stickInput.y;
				if (stickInput.y < 0.0f && allowed(movement.backwardActionName)) verticalInput += stickInput.y;
			}

			horizontalInput = std::clamp(horizontalInput, -1.0f, 1.0f);
			verticalInput = std::clamp(verticalInput, -1.0f, 1.0f);
			QFE::MATH::Vector3 direction =
				movement.horizontalAxis * horizontalInput + movement.verticalAxis * verticalInput;

			const auto* combat = entityManager.GetComponentPtr<QFE::STG::RicochetCombatComponent>(entityId);
			if (combat && combat->enabled && (combat->spinning || combat->preparing)) {
				// 球を見ている間と打ち返し中は、移動入力で向きを上書きしない。
				movement.rotatingToTarget = false;
			} else if (!movement.alignRotationToMovement) {
				movement.rotatingToTarget = false;
			} else if (auto* transform = entityManager.GetComponentPtr<QFE::SCENE::TransformComponent>(entityId)) {
				if (direction.LengthSq() > 0.0f) {
					// 移動軸と位置は同じ親ローカル座標なので、前方をその入力方向に合わせる。
					movement.activeTargetRotation = QFE::MATH::Vector3::LookAt(QFE::MATH::Vector3::Zero(), direction);
					movement.rotatingToTarget = true;
				}
				if (movement.rotatingToTarget) {
					// 各軸を最短方向に進め、フレーム時間に応じて速度を一定にする。
					const auto advance = [&](float& current, float target) {
						constexpr float fullTurn = 6.28318530717958647692f;
						const float difference = std::remainder(target - current, fullTurn);
						const float step = movement.rotationSpeed * deltaTime;
						if (movement.rotationSpeed <= 0.0f || std::abs(difference) <= step) {
							current = target;
							return true;
						}
						current += std::copysign(step, difference);
						return false;
					};
					auto& rotation = transform->transform.rotate;
					const bool xDone = advance(rotation.x, movement.activeTargetRotation.x);
					const bool yDone = advance(rotation.y, movement.activeTargetRotation.y);
					const bool zDone = advance(rotation.z, movement.activeTargetRotation.z);
					movement.rotatingToTarget = !(xDone && yDone && zDone);
				}
			}

			if (movement.amount == 0.0f || direction.LengthSq() == 0.0f) {
				const auto* physics = entityManager.GetComponentPtr<QFE::COMPONENTS::PhysicsComponent>(entityId);
				if (!physics || physics->mass <= 0.0f) {
					if (auto* transform = entityManager.GetComponentPtr<QFE::SCENE::TransformComponent>(entityId)) {
						// 入力を離した後も回転が続くため、位置を動かさないフレームでも重なりを解消する。
						transform->transform.translate += MoveInputCollider(entityManager, entityId, QFE::MATH::Vector3::Zero(), resources.collisionGroups);
					}
				}
				return;
			}
			if (movement.normalizeInput && direction.LengthSq() > 1.0f) {
				direction = direction.Normalize();
			}

			// 物理がある場合は直接位置を変更せず、速度に慣性を残す。
			if (auto* physics = entityManager.GetComponentPtr<QFE::COMPONENTS::PhysicsComponent>(entityId)) {
				if (physics->mass > 0.0f) {
					physics->acceleration += direction * (movement.amount / physics->mass);
				}
				return;
			}

			if (entityManager.HasComponent<QFE::SCENE::TransformComponent>(entityId)) {
				const auto displacement = direction * movement.amount * deltaTime;
				entityManager.GetComponent<QFE::SCENE::TransformComponent>(entityId).transform.translate +=
					MoveInputCollider(entityManager, entityId, displacement, resources.collisionGroups);
			}
		});

	return true;
}

bool QFE::GAMESYSTEM::PhysicsComponentSystem(
	QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime) {
	(void)resources;

	QFE::EntityManager& entityManager = QFE::FRAMEWORK::GetSceneEntities(*systems.sceneManager);
	if (deltaTime <= 0.0f) {
		return false;
	}

	entityManager.Each<QFE::COMPONENTS::PhysicsComponent>(
		[&](uint32_t entityId, QFE::COMPONENTS::PhysicsComponent& physics) {
			// アイテムは排出時の放物線を専用処理で進めるため、二重に移動しない。
			if (entityManager.HasComponent<QFE::STG::ItemComponent>(entityId)) return;
			// 戦闘開始待ちの敵は速度を保持したまま更新を止める。
			if (IsEncounterEnemyWaiting(entityManager, entityId)) return;
			if (physics.mass <= 0.0f ||
				!entityManager.HasComponent<QFE::SCENE::TransformComponent>(entityId)) {
				physics.acceleration = QFE::MATH::Vector3::Zero();
				return;
			}

			physics.velocity += physics.acceleration * deltaTime;
			const float damping = std::clamp(1.0f - physics.friction * deltaTime, 0.0f, 1.0f);
			physics.velocity = physics.velocity * damping;
			const auto displacement = physics.velocity * deltaTime;
			// 力による入力移動も同じ壁判定を通し、壁に向かう速度を残さない。
			entityManager.GetComponent<QFE::SCENE::TransformComponent>(entityId).transform.translate +=
				entityManager.HasComponent<QFE::COMPONENTS::InputMovementComponent>(entityId)
					? MoveInputCollider(entityManager, entityId, displacement, resources.collisionGroups, &physics.velocity) : displacement;
			physics.acceleration = QFE::MATH::Vector3::Zero();
		});

	return true;
}

bool QFE::GAMESYSTEM::AutoScrollSystem(
	QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime) {
	(void)resources;

	QFE::EntityManager& entityManager = QFE::FRAMEWORK::GetSceneEntities(*systems.sceneManager);
	// AutoScrollComponentを持つエンティティに対して処理を行う
	entityManager.Each<QFE::STG::AutoScrollComponent>([&](uint32_t entityId, QFE::STG::AutoScrollComponent& autoScrollComp) {
		if (IsEncounterEnemyWaiting(entityManager, entityId)) return;
		if (entityManager.HasComponent<QFE::SCENE::TransformComponent>(entityId)) {
			QFE::MATH::EulerTransform& transform = entityManager.GetComponent<QFE::SCENE::TransformComponent>(entityId).transform;
			if (autoScrollComp.distance > 0.0f) {
				autoScrollComp.distance -= autoScrollComp.speed * deltaTime;
				transform.translate.z += autoScrollComp.speed * deltaTime;
			}
		}
		});

	return true;
}

bool QFE::GAMESYSTEM::PlayerTrackingSystem(
	QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime) {
	(void)resources;
	(void)deltaTime;

	QFE::SCENE::SceneManager* sceneManager = systems.sceneManager.get();
	QFE::EntityManager& entityManager = QFE::FRAMEWORK::GetSceneEntities(*sceneManager);

	// プレイヤー自動トラッキング処理
	std::vector<uint32_t> playerEntityIds;
	std::vector<QFE::MATH::Vector3> playerPositions;
	entityManager.Each<QFE::STG::ShootingPlayerComponent>([&](uint32_t entityId, QFE::STG::ShootingPlayerComponent&) {
		if (entityManager.HasComponent<QFE::SCENE::TransformComponent>(entityId)) {
			QFE::MATH::EulerTransform& playerTransform = entityManager.GetComponent<QFE::SCENE::TransformComponent>(entityId).transform;
			playerPositions.push_back(playerTransform.translate);
			playerEntityIds.push_back(entityId);
		}
		});
	entityManager.Each<QFE::STG::PlayerTrackingComponent>([&](uint32_t entityId, QFE::STG::PlayerTrackingComponent& autoTrackComp) {
		if (IsEncounterEnemyWaiting(entityManager, entityId)) return;
		if (entityManager.HasComponent<QFE::SCENE::TransformComponent>(entityId)) {
			QFE::MATH::EulerTransform& transform = entityManager.GetComponent<QFE::SCENE::TransformComponent>(entityId).transform;
			if (!playerPositions.empty()) {
				// プレイヤーの平均位置を計算
				QFE::MATH::Vector3 averagePosition = { 0.0f, 0.0f, 0.0f };
				for (const auto& pos : playerPositions) {
					averagePosition += pos;
				}
				averagePosition.x /= static_cast<float>(playerPositions.size());
				averagePosition.y /= static_cast<float>(playerPositions.size());
				averagePosition.z /= static_cast<float>(playerPositions.size());
				// オブジェクトの位置をプレイヤーの平均位置に
				if (autoTrackComp.isTrackingX)
				{
					transform.translate.x = averagePosition.x + autoTrackComp.trackingOffsetPos.x;
				}
				if (autoTrackComp.isTrackingY)
				{
					transform.translate.y = averagePosition.y + autoTrackComp.trackingOffsetPos.y;
				}
				if (autoTrackComp.isTrackingZ)
				{
					transform.translate.z = averagePosition.z + autoTrackComp.trackingOffsetPos.z;
				}
			}
			// 回転のトラッキング
			if (autoTrackComp.isTrackingRotation) {
				// プレイヤーの平均位置を計算
				QFE::MATH::Vector3 averagePosition = { 0.0f, 0.0f, 0.0f };
				for (const auto& pos : playerPositions) {
					averagePosition += pos;
				}
				averagePosition.x /= static_cast<float>(playerPositions.size());
				averagePosition.y /= static_cast<float>(playerPositions.size());
				averagePosition.z /= static_cast<float>(playerPositions.size());
				QFE::MATH::Vector3 directionToPlayer = averagePosition - transform.translate;
				directionToPlayer = directionToPlayer.Normalize();
				float targetYaw = atan2f(directionToPlayer.x, directionToPlayer.z);
				float targetPitch = asinf(-directionToPlayer.y);
				targetYaw = std::lerp(targetYaw, autoTrackComp.trackingRotationOffset.y, autoTrackComp.trackingRotationTranspose);
				targetPitch = std::lerp(targetPitch, autoTrackComp.trackingRotationOffset.x, autoTrackComp.trackingRotationTranspose);

				transform.rotate.x = targetPitch;
			}
		}
		});
	return true;
}

bool QFE::GAMESYSTEM::MoveLimitSystem(
	QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime) {
	(void)resources;

	QFE::SCENE::SceneManager* sceneManager = systems.sceneManager.get();
	QFE::EntityManager& entityManager = QFE::FRAMEWORK::GetSceneEntities(*sceneManager);

	// 移動制限コンポーネントの処理
	entityManager.Each<QFE::STG::MoveLimitComponent>([&](uint32_t entityId, QFE::STG::MoveLimitComponent& moveLimitComp) {
		if (moveLimitComp.autoScrollDistance > 0.0f) {
			float scrollAmount = moveLimitComp.autoScrollSpeed.Length() * deltaTime;
			moveLimitComp.center += moveLimitComp.autoScrollSpeed * deltaTime;
			moveLimitComp.autoScrollDistance -= scrollAmount;
		}

		if (!entityManager.HasComponent<QFE::SCENE::TransformComponent>(entityId)) {
			return;
		}
		QFE::MATH::EulerTransform& transform = entityManager.GetComponent<QFE::SCENE::TransformComponent>(entityId).transform;
		QFE::MATH::Vector3 minLimit = moveLimitComp.center + moveLimitComp.minLimit;
		QFE::MATH::Vector3 maxLimit = moveLimitComp.center + moveLimitComp.maxLimit;
		transform.translate.x = std::clamp(transform.translate.x, minLimit.x, maxLimit.x);
		transform.translate.y = std::clamp(transform.translate.y, minLimit.y, maxLimit.y);
		transform.translate.z = std::clamp(transform.translate.z, minLimit.z, maxLimit.z);
		});
	return false;
}
