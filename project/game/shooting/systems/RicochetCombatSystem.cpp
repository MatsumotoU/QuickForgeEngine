#include "ShootingSystem.h"
#include "CollisionShapes.h"

#include "components/AllComponent.h"
#include "components/TransformHierarchy.h"
#include "game/shooting/components/AllShootingComponents.h"
#include "framework/scene/SceneCoreFramework.h"
#include "ecs/entity/EntityManager.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace {
	using namespace QFE;
	using namespace QFE::GAMESYSTEM::CollisionShapes;
	using MATH::Vector3;

	bool HasTag(const EntityManager& entities, uint32_t id, const char* tag) {
		const auto* info = entities.GetComponentPtr<SCENE::ObjectInfoComponent>(id);
		return info && std::find(info->tags.begin(), info->tags.end(), tag) != info->tags.end();
	}

	Vector3 DirectionToNearestEnemy(EntityManager& entities, const STG::EncounterRoomComponent& room,
		const Vector3& origin, const Vector3& fallback) {
		float bestDistance = (std::numeric_limits<float>::max)();
		Vector3 result = fallback;
		for (uint32_t id : room.enemyIds) {
			if (!entities.IsActiveEntity(id)) continue;
			const auto* status = entities.GetComponentPtr<STG::StatusComponent>(id);
			const auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(id);
			if (!transform || (status && status->health == 0)) continue;
			Vector3 difference = transform->transform.translate - origin;
			difference.y = 0.0f; // 床に沿って移動し、上下へ飛び出さない。
			const float distance = difference.LengthSq();
			if (distance > 1.0e-8f && distance < bestDistance) {
				bestDistance = distance;
				result = difference * (1.0f / std::sqrt(distance));
			}
		}
		return result;
	}

	// 移動区間と球の交点を使い、高速の球でも小さな敵を通り抜けないようにする。
	bool SweepSphere(const Vector3& origin, const Vector3& movement, const Vector3& center,
		float radius, float& time, Vector3& normal) {
		const Vector3 offset = origin - center;
		const float a = Dot(movement, movement);
		if (a <= 1.0e-12f) return false;
		const float b = Dot(offset, movement);
		const float c = Dot(offset, offset) - radius * radius;
		if (b >= 0.0f) return false;
		const float discriminant = b * b - a * c;
		if (discriminant < 0.0f) return false;
		time = c <= 0.0f ? 0.0f : (-b - std::sqrt(discriminant)) / a;
		if (time < 0.0f || time > 1.0f) return false;
		const Vector3 hitOffset = offset + movement * time;
		const float length = hitOffset.Length();
		normal = length > 1.0e-6f ? hitOffset * (1.0f / length) : movement * (-1.0f / std::sqrt(a));
		return true;
	}

	void UpdateDeformation(EntityManager& entities, uint32_t playerId, STG::RicochetCombatComponent& combat,
		bool enabled, float deltaTime) {
		auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(playerId);
		if (!transform) return;
		if (enabled && !combat.deformed) {
			// 元の幅を一度だけ記録し、途中で方向が反転しても滑らかに戻す。
			combat.originalScaleX = transform->transform.scale.x;
			if (auto* box = entities.GetComponentPtr<SCENE::OBBColliderComponent>(playerId)) {
				combat.originalColliderX = box->halfExtents.x;
				combat.hasBoxCollider = true;
			} else if (auto* aabb = entities.GetComponentPtr<SCENE::AABBColliderComponent>(playerId)) {
				combat.originalColliderX = aabb->halfExtents.x;
				combat.hasBoxCollider = true;
			}
			combat.deformed = true;
		}
		if (!combat.deformed) return;
		if (combat.deformationDuration <= 0.0f) combat.deformationProgress = enabled ? 1.0f : 0.0f;
		else {
			const float step = (std::max)(deltaTime, 0.0f) / combat.deformationDuration;
			combat.deformationProgress = std::clamp(combat.deformationProgress + (enabled ? step : -step), 0.0f, 1.0f);
		}
		const float width = 1.0f + MATH::EaseInOut(0.0f, 1.0f, combat.deformationProgress);
		transform->transform.scale.x = combat.originalScaleX * width;
		// 箱コライダーは拡縮を自動適用しないため、見た目と同じ割合で補間する。
		if (combat.hasBoxCollider) {
			if (auto* box = entities.GetComponentPtr<SCENE::OBBColliderComponent>(playerId)) box->halfExtents.x = combat.originalColliderX * width;
			else if (auto* aabb = entities.GetComponentPtr<SCENE::AABBColliderComponent>(playerId)) aabb->halfExtents.x = combat.originalColliderX * width;
		}
		if (!enabled && combat.deformationProgress <= 0.0f) {
			combat.hasBoxCollider = false;
			combat.deformed = false;
		}
	}

	// ローカル +Z を球へ向け、ローカル X の幅が球に対して横向きになるようにする。
	void FaceBall(SCENE::TransformComponent& transform, const Vector3& offset) {
		if (offset.x * offset.x + offset.z * offset.z > 1.0e-8f)
			transform.transform.rotate.y = std::atan2(offset.x, offset.z);
	}

	void BeginSpin(EntityManager& entities, uint32_t playerId, STG::RicochetCombatComponent& combat,
		const Vector3& impactOffset, const Vector3& outgoingDirection) {
		auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(playerId);
		if (!transform) return;
		const float radius = (std::max)(combat.deformationDistance, 0.0f);
		if (radius > 0.0f && impactOffset.LengthSq() <= radius * radius) {
			UpdateDeformation(entities, playerId, combat, true, 0.0f);
			if (!combat.spinning) FaceBall(*transform, impactOffset);
		}
		if (combat.spinning || combat.spinDuration <= 0.0f) return;
		// 球が触れた位置から発射方向へ押し出す向きに回す。真正面では球がある側を基準にする。
		const float torque = impactOffset.z * outgoingDirection.x - impactOffset.x * outgoingDirection.z;
		const float impactSide = std::abs(impactOffset.x) >= std::abs(impactOffset.z) ? impactOffset.x : impactOffset.z;
		combat.spinDirection = std::abs(torque) > 1.0e-6f ? (torque > 0.0f ? 1.0f : -1.0f)
			: (impactSide >= 0.0f ? 1.0f : -1.0f);
		combat.spinStartRotation = transform->transform.rotate.y;
		combat.spinElapsed = 0.0f;
		combat.spinning = true;
	}

	void UpdateSpin(EntityManager& entities, uint32_t id, STG::RicochetCombatComponent& combat, float deltaTime) {
		combat.cooldownRemaining = (std::max)(0.0f, combat.cooldownRemaining - deltaTime);
		if (!combat.spinning) return;
		auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(id);
		if (!transform) { combat.spinning = false; return; }
		combat.spinElapsed += deltaTime;
		const float progress = !combat.enabled || combat.spinDuration <= 0.0f ? 1.0f :
			std::clamp(combat.spinElapsed / combat.spinDuration, 0.0f, 1.0f);
		transform->transform.rotate.y = combat.spinStartRotation + combat.spinDirection * 6.28318530718f * progress;
		if (progress < 1.0f) return;
		combat.spinning = false;
	}
}

void QFE::GAMESYSTEM::TriggerDamageMotion(EntityManager& entities, uint32_t entityId) {
	auto* motion = entities.GetComponentPtr<STG::DamageMotionComponent>(entityId);
	if (!motion || !motion->enabled || motion->duration <= 0.0f) return;
	auto* material = entities.GetComponentPtr<SCENE::MaterialComponent>(entityId);
	auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(entityId);
	if (!material && !transform) return;
	if (!motion->active) {
		// 連続で被弾しても、点滅中の赤色や傾きを元の値として保存しない。
		motion->hasMaterial = material != nullptr;
		motion->hasTransform = transform != nullptr;
		if (material) motion->originalColor = material->albedoColor;
		if (transform) motion->originalRotationX = transform->transform.rotate.x;
	}
	motion->elapsed = 0.0f;
	motion->active = true;
	if (material && motion->hasMaterial)
		material->albedoColor = { 1.0f, 0.0f, 0.0f, motion->originalColor.w };
}

void QFE::GAMESYSTEM::RecordPlayerDeath(EntityManager& entities, uint32_t playerId, uint32_t causeId, uint32_t attackerId) {
	// 死亡画面の描画対象はランタイム ID で保持し、シーン保存には含めない。
	auto* death = entities.GetComponentPtr<SCENE::DeathScreenComponent>(playerId);
	if (!death && entities.HasComponentStorage<SCENE::DeathScreenComponent>())
		death = &entities.AddDefaultComponent<SCENE::DeathScreenComponent>(playerId);
	if (death && death->enabled && !death->active) {
		death->active = true;
		// 再利用されたコンポーネントでも演出を初めから再生する。
		death->elapsed = 0.0f;
		death->transitionFailed = false;
		death->playerId = playerId;
		death->causeId = causeId;
		death->attackerId = attackerId;
	}
}

bool QFE::GAMESYSTEM::ApplyPlayerDamage(EntityManager& entities, uint32_t playerId, uint32_t damage,
	uint32_t causeId, uint32_t attackerId) {
	auto* status = entities.GetComponentPtr<STG::StatusComponent>(playerId);
	if (!status || status->health == 0 || damage == 0) return false;
	status->health = damage >= status->health ? 0 : status->health - damage;
	TriggerDamageMotion(entities, playerId);
	if (status->health != 0) return false;
	RecordPlayerDeath(entities, playerId, causeId, attackerId);
	return true;
}

void QFE::GAMESYSTEM::UpdateDamageMotions(FRAMEWORK::WindowsQuickForgeEngineSystems& systems, float deltaTime) {
	if (!systems.sceneManager) return;
	auto& entities = FRAMEWORK::GetSceneEntities(*systems.sceneManager);
	entities.Each<STG::DamageMotionComponent>([&](uint32_t id, STG::DamageMotionComponent& motion) {
		if (!motion.active) return;
		auto* material = entities.GetComponentPtr<SCENE::MaterialComponent>(id);
		auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(id);
		motion.elapsed += (std::max)(deltaTime, 0.0f);
		if (!motion.enabled || motion.duration <= 0.0f || motion.elapsed >= motion.duration) {
			if (material && motion.hasMaterial) material->albedoColor = motion.originalColor;
			if (transform && motion.hasTransform) transform->transform.rotate.x = motion.originalRotationX;
			motion.active = false;
			return;
		}
		const float progress = std::clamp(motion.elapsed / motion.duration, 0.0f, 1.0f);
		// 色と傾きのどちらも演出前の値を基準にし、終了時に自然に戻す。
		if (material && motion.hasMaterial) {
			const bool red = motion.flashFrequency <= 0.0f ||
				std::fmod(motion.elapsed * motion.flashFrequency, 1.0f) < 0.5f;
			material->albedoColor = red ? MATH::Vector4{ 1.0f, 0.0f, 0.0f, motion.originalColor.w } : motion.originalColor;
		}
		if (transform && motion.hasTransform)
			transform->transform.rotate.x = motion.originalRotationX + motion.recoilAngle * std::sin(3.14159265359f * progress);
	});
}

void QFE::GAMESYSTEM::PrepareRicochetPlayers(FRAMEWORK::WindowsQuickForgeEngineSystems& systems, float deltaTime) {
	if (!systems.sceneManager) return;
	auto& entities = FRAMEWORK::GetSceneEntities(*systems.sceneManager);
	entities.Each<STG::RicochetCombatComponent>([&](uint32_t playerId, STG::RicochetCombatComponent& combat) {
		auto* player = entities.GetComponentPtr<SCENE::TransformComponent>(playerId);
		float nearest = (std::numeric_limits<float>::max)();
		Vector3 offset{};
		if (combat.enabled && player) {
			entities.Each<STG::RicochetBallComponent>([&](uint32_t ballId, STG::RicochetBallComponent& ball) {
				const auto* room = entities.GetComponentPtr<STG::EncounterRoomComponent>(ball.roomId);
				const auto* ballTransform = entities.GetComponentPtr<SCENE::TransformComponent>(ballId);
				// クリア後に戻る球には反応せず、戦闘中は球が近い間ずっと向きを合わせる。
				if (ball.ownerId != playerId || !room || room->cleared || !ballTransform) return;
				const Vector3 difference = ballTransform->transform.translate - player->transform.translate;
				const float distance = difference.LengthSq();
				if (distance < nearest) { nearest = distance; offset = difference; }
			});
		}
		const float radius = (std::max)(combat.deformationDistance, 0.0f);
		combat.preparing = player && radius > 0.0f && nearest <= radius * radius;
		UpdateDeformation(entities, playerId, combat, combat.preparing, deltaTime);
		if (combat.preparing && !combat.spinning) FaceBall(*player, offset);
	});
}

void QFE::GAMESYSTEM::ApplyRicochetPlayerContact(EntityManager& entities, uint32_t playerId, uint32_t otherId) {
	auto* combat = entities.GetComponentPtr<STG::RicochetCombatComponent>(playerId);
	if (!combat || !combat->enabled || combat->cooldownRemaining > 0.0f || !HasTag(entities, otherId, "Enemy")) return;
	auto* playerStatus = entities.GetComponentPtr<STG::StatusComponent>(playerId);
	const auto* enemyStatus = entities.GetComponentPtr<STG::StatusComponent>(otherId);
	const auto* player = entities.GetComponentPtr<SCENE::TransformComponent>(playerId);
	const auto* enemy = entities.GetComponentPtr<SCENE::TransformComponent>(otherId);
	if (!playerStatus || !enemyStatus || !player || !enemy || enemyStatus->health == 0) return;
	ApplyPlayerDamage(entities, playerId, enemyStatus->attackPower, otherId, otherId);
	combat->cooldownRemaining = (std::max)(combat->contactCooldown, 0.0f);
	Vector3 away = player->transform.translate - enemy->transform.translate;
	away.y = 0.0f;
	if (away.LengthSq() < 1.0e-8f) away = { 0.0f, 0.0f, -1.0f };
	else away = away.Normalize();
	// 既存の物理移動と壁判定を使い、敵にダメージを与えずプレイヤーを押し戻す。
	if (auto* physics = entities.GetComponentPtr<COMPONENTS::PhysicsComponent>(playerId))
		physics->velocity = away * (std::max)(combat->knockbackSpeed, 0.0f);
}

void QFE::GAMESYSTEM::RicochetCombatSystem(FRAMEWORK::WindowsQuickForgeEngineSystems& systems, float deltaTime,
	const SCENE::CollisionGroupSettings& groups) {
	if (!systems.sceneManager) return;
	auto& entities = FRAMEWORK::GetSceneEntities(*systems.sceneManager);
	const float dt = (std::max)(deltaTime, 0.0f);
	entities.Each<STG::RicochetCombatComponent>([&](uint32_t id, STG::RicochetCombatComponent& combat) {
		UpdateSpin(entities, id, combat, dt);
	});

	std::vector<uint32_t> rooms;
	entities.Each<STG::EncounterRoomComponent>([&](uint32_t id, STG::EncounterRoomComponent& room) {
		if (room.enabled && room.combatStarted && !room.cleared && !room.combatBallLaunched) rooms.push_back(id);
	});
	for (uint32_t roomId : rooms) {
		auto* room = entities.GetComponentPtr<STG::EncounterRoomComponent>(roomId);
		uint32_t playerId = UINT32_MAX;
		if (!room || !SCENE::TryGetEntityIdByUuid(entities, room->player.uuid, playerId)) continue;
		const auto* combat = entities.GetComponentPtr<STG::RicochetCombatComponent>(playerId);
		const auto* player = entities.GetComponentPtr<SCENE::TransformComponent>(playerId);
		if (!combat || !combat->enabled || !player || room->enemyIds.empty()) continue;
		const Vector3 position = player->transform.translate;
		const Vector3 direction = DirectionToNearestEnemy(entities, *room, position, { 0.0f, 0.0f, 1.0f });
		const float radius = (std::max)(combat->ballRadius, 0.01f);
		const std::string ballGroup = combat->ballCollisionGroup;
		// 新しいエンティティの追加で各ストレージが移動し得るため、必要な値を先に退避する。
		room->combatBallLaunched = true;
		const uint32_t ballId = entities.CreateEntity();
		auto& info = entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(ballId);
		info.name = "RicochetBall";
		auto& ballTransform = entities.AddDefaultComponent<SCENE::TransformComponent>(ballId);
		ballTransform.transform.translate = position;
		ballTransform.transform.scale = { radius * 2.0f, radius * 2.0f, radius * 2.0f };
		entities.AddDefaultComponent<SCENE::ModelRenderComponent>(ballId).modelName = "Primitive/Sphere";
		entities.AddDefaultComponent<SCENE::MaterialComponent>(ballId).albedoColor = { 1.0f, 0.9f, 0.2f, 1.0f };
		entities.AddDefaultComponent<SCENE::ShaderComponent>(ballId);
		auto& sphere = entities.AddDefaultComponent<SCENE::SphereColliderComponent>(ballId);
		sphere.radius = radius; sphere.mask = ballGroup.empty() ? 1u : 0u; sphere.collisionGroup = ballGroup;
		auto& ball = entities.AddDefaultComponent<STG::RicochetBallComponent>(ballId);
		ball.ownerId = playerId; ball.roomId = roomId; ball.direction = direction;
	}

	entities.Each<STG::RicochetBallComponent>([&](uint32_t ballId, STG::RicochetBallComponent& ball) {
		auto* room = entities.GetComponentPtr<STG::EncounterRoomComponent>(ball.roomId);
		auto* player = entities.GetComponentPtr<SCENE::TransformComponent>(ball.ownerId);
		auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(ballId);
		auto* combat = entities.GetComponentPtr<STG::RicochetCombatComponent>(ball.ownerId);
		const auto* sphere = entities.GetComponentPtr<SCENE::SphereColliderComponent>(ballId);
		if (!room || !player || !transform || !combat || !sphere || !entities.IsActiveEntity(ball.ownerId)) {
			entities.RemoveEntity(ballId); return;
		}
		Vector3& position = transform->transform.translate;
		if (room->cleared) {
			// クリア後は敵や壁との反射を終え、プレイヤーに戻ってから消える。
			const Vector3 toPlayer = player->transform.translate - position;
			const float distance = toPlayer.Length();
			const float step = (std::max)(combat->returnSpeed, 0.01f) * dt;
			if (distance <= step + sphere->radius) entities.RemoveEntity(ballId);
			else if (distance > 0.0f) position += toPlayer * (step / distance);
			return;
		}
		float remainingTime = dt;
		for (int iteration = 0; iteration < 16 && remainingTime > 1.0e-7f; ++iteration) {
			const float baseSpeed = (std::max)(combat->ballSpeed, 0.0f);
			if (baseSpeed <= 0.0f) {
				ball.hitSpeedRemaining = (std::max)(0.0f, ball.hitSpeedRemaining - remainingTime);
				break;
			}
			// 加速が途中で切れるフレームは時間を分け、超過分は通常速度で進める。
			const bool boosted = ball.hitSpeedRemaining > 0.0f;
			const float segmentTime = boosted ? (std::min)(remainingTime, ball.hitSpeedRemaining) : remainingTime;
			const float speed = baseSpeed * (boosted ? (std::max)(combat->hitSpeedMultiplier, 1.0f) : 1.0f);
			const Vector3 movement = ball.direction * (speed * segmentTime);
			float hitTime = 1.0f;
			Vector3 hitNormal{};
			uint32_t hitEnemy = UINT32_MAX;
			bool hit = false;
			for (uint32_t enemyId : room->enemyIds) {
				if (!entities.IsActiveEntity(enemyId)) continue;
				const auto* enemy = entities.GetComponentPtr<SCENE::TransformComponent>(enemyId);
				const auto* status = entities.GetComponentPtr<STG::StatusComponent>(enemyId);
				if (!enemy || (status && status->health == 0)) continue;
				float time = 0.0f; Vector3 normal{}; bool found = false;
				if (const auto* collider = entities.GetComponentPtr<SCENE::SphereColliderComponent>(enemyId);
					collider && groups.Allows(sphere->collisionGroup, sphere->mask, collider->collisionGroup, collider->mask))
					found = SweepSphere(position, movement, enemy->transform.translate, sphere->radius + collider->radius, time, normal);
				else if (const auto* box = entities.GetComponentPtr<SCENE::OBBColliderComponent>(enemyId);
					box && groups.Allows(sphere->collisionGroup, sphere->mask, box->collisionGroup, box->mask))
					found = SweepSphereBox(position, sphere->radius, movement, MakeBox(enemyId, box->mask, enemy->transform, box->halfExtents, true), time, normal);
				else if (const auto* aabb = entities.GetComponentPtr<SCENE::AABBColliderComponent>(enemyId);
					aabb && groups.Allows(sphere->collisionGroup, sphere->mask, aabb->collisionGroup, aabb->mask))
					found = SweepSphereBox(position, sphere->radius, movement, MakeBox(enemyId, aabb->mask, enemy->transform, aabb->halfExtents, false), time, normal);
				if (found && time < hitTime) { hitTime = time; hitNormal = normal; hitEnemy = enemyId; hit = true; }
			}
			const auto checkWall = [&](uint32_t id, const Vector3& extents, uint32_t mask, const std::string& group, bool oriented) {
				if (id == ball.ownerId || id == ballId || std::find(room->enemyIds.begin(), room->enemyIds.end(), id) != room->enemyIds.end() ||
					!groups.Allows(sphere->collisionGroup, sphere->mask, group, mask) || entities.HasComponent<SCENE::CollisionTriggerComponent>(id)) return;
				const auto* wall = entities.GetComponentPtr<SCENE::TransformComponent>(id);
				if (!wall) return;
				float time = 0.0f; Vector3 normal{};
				if (SweepSphereBox(position, sphere->radius, movement, MakeBox(id, mask, wall->transform, extents, oriented), time, normal) && time < hitTime) {
					hitTime = time; hitNormal = normal; hitEnemy = UINT32_MAX; hit = true;
				}
			};
			entities.Each<SCENE::AABBColliderComponent>([&](uint32_t id, SCENE::AABBColliderComponent& box) { checkWall(id, box.halfExtents, box.mask, box.collisionGroup, false); });
			entities.Each<SCENE::OBBColliderComponent>([&](uint32_t id, SCENE::OBBColliderComponent& box) { checkWall(id, box.halfExtents, box.mask, box.collisionGroup, true); });
			// 敵以外の球形コライダーも障害物として反射する。
			entities.Each<SCENE::SphereColliderComponent>([&](uint32_t id, SCENE::SphereColliderComponent& obstacle) {
				if (id == ball.ownerId || id == ballId || !groups.Allows(sphere->collisionGroup, sphere->mask, obstacle.collisionGroup, obstacle.mask) ||
					entities.HasComponent<STG::RicochetBallComponent>(id) ||
					entities.HasComponent<SCENE::CollisionTriggerComponent>(id) ||
					std::find(room->enemyIds.begin(), room->enemyIds.end(), id) != room->enemyIds.end()) return;
				const auto* other = entities.GetComponentPtr<SCENE::TransformComponent>(id);
				if (!other || obstacle.radius <= 0.0f) return;
				float time = 0.0f; Vector3 normal{};
				if (SweepSphere(position, movement, other->transform.translate, sphere->radius + obstacle.radius, time, normal) && time < hitTime) {
					hitTime = time; hitNormal = normal; hitEnemy = UINT32_MAX; hit = true;
				}
			});
			const float returnRadius = (std::max)(combat->returnDistance, sphere->radius);
			if ((position - player->transform.translate).LengthSq() > returnRadius * returnRadius) ball.canReturn = true;
			float returnTime = 0.0f; Vector3 returnNormal{};
			bool returnAllowed = true;
			if (const auto* playerSphere = entities.GetComponentPtr<SCENE::SphereColliderComponent>(ball.ownerId))
				returnAllowed = groups.Allows(sphere->collisionGroup, sphere->mask, playerSphere->collisionGroup, playerSphere->mask);
			else if (const auto* playerBox = entities.GetComponentPtr<SCENE::OBBColliderComponent>(ball.ownerId))
				returnAllowed = groups.Allows(sphere->collisionGroup, sphere->mask, playerBox->collisionGroup, playerBox->mask);
			else if (const auto* playerAabb = entities.GetComponentPtr<SCENE::AABBColliderComponent>(ball.ownerId))
				returnAllowed = groups.Allows(sphere->collisionGroup, sphere->mask, playerAabb->collisionGroup, playerAabb->mask);
			if (returnAllowed && ball.canReturn && SweepSphere(position, movement, player->transform.translate, returnRadius, returnTime, returnNormal) && returnTime <= hitTime) {
				position += movement * returnTime;
				const float elapsed = segmentTime * returnTime;
				remainingTime -= elapsed;
				const Vector3 impactOffset = position - player->transform.translate;
				ball.direction = DirectionToNearestEnemy(entities, *room, player->transform.translate, returnNormal);
				ball.canReturn = false;
				BeginSpin(entities, ball.ownerId, *combat, impactOffset, ball.direction);
				// 連続して打ち返した場合も速度を重ねず、残り時間だけ更新する。
				ball.hitSpeedRemaining = (std::max)(combat->hitSpeedDuration, 0.0f);
				continue;
			}
			position += movement * hitTime;
			const float elapsed = segmentTime * hitTime;
			remainingTime = (std::max)(0.0f, remainingTime - elapsed);
			if (boosted) ball.hitSpeedRemaining = (std::max)(0.0f, ball.hitSpeedRemaining - elapsed);
			if (!hit) continue;
			if (hitEnemy != UINT32_MAX) {
				auto* enemy = entities.GetComponentPtr<STG::StatusComponent>(hitEnemy);
				const auto* owner = entities.GetComponentPtr<STG::StatusComponent>(ball.ownerId);
				if (enemy && owner) {
					const uint32_t previousHealth = enemy->health;
					enemy->health = owner->attackPower >= enemy->health ? 0 : enemy->health - owner->attackPower;
					if (enemy->health < previousHealth) TriggerDamageMotion(entities, hitEnemy);
				}
			}
			ball.direction = ball.direction - hitNormal * (2.0f * Dot(ball.direction, hitNormal));
			position += hitNormal * 1.0e-4f;
		}
	});
}
