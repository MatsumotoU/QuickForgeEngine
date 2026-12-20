#include "game/shooting/combat/RicochetCombatSystem.h"
#include "framework/application/WindowsEngineFramework.h"
#include "game/shooting/collision/CollisionShapes.h"

#include "components/AllComponent.h"
#include "components/TransformHierarchy.h"
#include "game/shooting/components/combat/DamageMotionComponent.h"
#include "game/shooting/components/combat/RicochetCombatComponent.h"
#include "game/shooting/components/combat/StatusComponent.h"
#include "game/shooting/components/room/RoomComponent.h"
#include "framework/scene/SceneCoreFramework.h"
#include "ecs/entity/EntityManager.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_set>
#include <vector>

namespace {
	using namespace QFE;
	using namespace QFE::GAMESYSTEM::CollisionShapes;
	using MATH::Vector3;
	using STG::RicochetBallPhase;

	bool HasTag(const EntityManager& entities, uint32_t id, const char* tag) {
		const auto* info = entities.GetComponentPtr<SCENE::ObjectInfoComponent>(id);
		return info && std::find(info->tags.begin(), info->tags.end(), tag) != info->tags.end();
	}

	const SCENE::TransformComponent* FindNearestEnemy(const EntityManager& entities,
		const STG::RoomComponent& room, const Vector3& origin) {
		float bestDistance = (std::numeric_limits<float>::max)();
		const SCENE::TransformComponent* nearest = nullptr;
		for (uint32_t id : room.enemyIds) {
			if (!entities.IsActiveEntity(id)) continue;
			const auto* status = entities.GetComponentPtr<STG::StatusComponent>(id);
			const auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(id);
			if (!transform || (status && status->health == 0)) continue;
			Vector3 difference = transform->transform.translate - origin;
			difference.y = 0.0f; // 床に沿って移動し、上下へ飛び出さない。
			const float distance = difference.LengthSq();
			if (distance < bestDistance) {
				bestDistance = distance;
				nearest = transform;
			}
		}
		return nearest;
	}

	float LandingAxis(float roomHalfExtent, float offset, float landingHalfExtent, float ballRadius) {
		// 指定範囲を部屋の内側に切り詰め、球の半径分も端から離す。
		const float limit = (std::max)(std::abs(roomHalfExtent) - ballRadius, 0.0f);
		const float half = std::abs(landingHalfExtent);
		const float minimum = std::clamp(offset - half, -limit, limit);
		const float maximum = std::clamp(offset + half, -limit, limit);
		return minimum == maximum ? minimum : MATH::Rand(minimum, maximum);
	}

	void StartLanding(const EntityManager& entities, const STG::RoomComponent& room, STG::RicochetBallComponent& ball,
		const Vector3& position, float radius) {
		const auto world = SCENE::GetWorldMatrix(entities, ball.roomId);
		const Vector3 center{ world.m[3][0], world.m[3][1], world.m[3][2] };
		const float halfHeight = std::abs(room.halfExtents.y);
		ball.landingPosition = center + Vector3{
			LandingAxis(room.halfExtents.x, room.ballLandingOffset.x, room.ballLandingHalfExtents.x, radius),
			std::clamp(room.ballLandingOffset.y + radius, -halfHeight, halfHeight),
			LandingAxis(room.halfExtents.z, room.ballLandingOffset.z, room.ballLandingHalfExtents.y, radius)
		};
		ball.landingStart = position;
		ball.landingElapsed = 0.0f;
		ball.phase = RicochetBallPhase::Landing;
		++ball.landingSequence;
		ball.hitSpeedRemaining = 0.0f;
		ball.empowered = false;
	}

	float LandingReturnRadius(const STG::RicochetCombatComponent& combat, const SCENE::SphereColliderComponent& sphere) {
		return (std::max)(combat.returnDistance, sphere.radius);
	}

	bool IsInReturnRange(const Vector3& offset, float radius) {
		// 打ち返しと予備動作で同じ水平方向・高さの判定を使う。
		return std::abs(offset.y) <= radius && offset.x * offset.x + offset.z * offset.z <= radius * radius;
	}

	void SpawnLandingRing(EntityManager& entities, uint32_t ballId) {
		const auto& ball = entities.GetComponent<STG::RicochetBallComponent>(ballId);
		const auto* combat = entities.GetComponentPtr<STG::RicochetCombatComponent>(ball.ownerId);
		const auto* sphere = entities.GetComponentPtr<SCENE::SphereColliderComponent>(ballId);
		if (!combat || !sphere) return;

		const uint32_t id = entities.CreateEntity();
		entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(id).name = "RicochetLandingRing";
		auto& transform = entities.AddDefaultComponent<SCENE::TransformComponent>(id).transform;
		// XY 平面のリングを上向きに寝かせ、床との重なりを避けて少し浮かせる。
		transform.translate = ball.landingPosition + Vector3{ 0.0f, 0.02f - sphere->radius, 0.0f };
		transform.rotate.x = MATH::DegreesToRadians(90.0f);
		// 外周を打ち返し判定の半径に合わせ、表示と実際の距離を揃える。
		const float radius = LandingReturnRadius(*combat, *sphere);
		transform.scale = { radius, radius, 1.0f };
		entities.AddDefaultComponent<SCENE::ModelRenderComponent>(id).modelName = "Primitive/Ring";
		entities.AddDefaultComponent<SCENE::MaterialComponent>(id).albedoColor = { 0.2f, 0.95f, 1.0f, 1.0f };
		auto& shader = entities.AddDefaultComponent<SCENE::ShaderComponent>(id);
		shader.castShadow = false;
		shader.receiveShadow = false;
		auto& marker = entities.AddDefaultComponent<STG::RicochetLandingMarkerComponent>(id);
		marker.ballId = ballId;
		marker.landingSequence = ball.landingSequence;
	}

	bool CanReturnBall(const EntityManager& entities, uint32_t playerId,
		const STG::RicochetCombatComponent& combat, const SCENE::SphereColliderComponent& sphere,
		const Vector3& offset, const SCENE::CollisionGroupSettings& groups) {
		const float radius = LandingReturnRadius(combat, sphere);
		// 着地時と着地後で同じ距離を使い、別の高さにいるプレイヤーは打ち返さない。
		if (!combat.enabled || !IsInReturnRange(offset, radius)) return false;
		const auto* status = entities.GetComponentPtr<STG::StatusComponent>(playerId);
		if (status && status->health == 0) return false;
		if (const auto* playerSphere = entities.GetComponentPtr<SCENE::SphereColliderComponent>(playerId))
			return groups.Allows(sphere.collisionGroup, sphere.mask, playerSphere->collisionGroup, playerSphere->mask);
		if (const auto* playerBox = entities.GetComponentPtr<SCENE::OBBColliderComponent>(playerId))
			return groups.Allows(sphere.collisionGroup, sphere.mask, playerBox->collisionGroup, playerBox->mask);
		if (const auto* playerAabb = entities.GetComponentPtr<SCENE::AABBColliderComponent>(playerId))
			return groups.Allows(sphere.collisionGroup, sphere.mask, playerAabb->collisionGroup, playerAabb->mask);
		return true;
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

	void StartSpin(STG::RicochetCombatComponent& combat, float rotationY, float direction) {
		// 初弾と打ち返しで、回転の開始角度と経過時間を同じ方法で記録する。
		if (combat.spinning || combat.spinDuration <= 0.0f) return;
		combat.spinDirection = direction;
		combat.spinStartRotation = rotationY;
		combat.spinElapsed = 0.0f;
		combat.spinning = true;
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
		// 球が触れた位置から発射方向へ押し出す向きに回す。真正面では球がある側を基準にする。
		const float torque = impactOffset.z * outgoingDirection.x - impactOffset.x * outgoingDirection.z;
		const float impactSide = std::abs(impactOffset.x) >= std::abs(impactOffset.z) ? impactOffset.x : impactOffset.z;
		const float direction = std::abs(torque) > 1.0e-6f ? (torque > 0.0f ? 1.0f : -1.0f)
			: (impactSide >= 0.0f ? 1.0f : -1.0f);
		StartSpin(combat, transform->transform.rotate.y, direction);
	}

	void UpdateSpin(EntityManager& entities, uint32_t id, STG::RicochetCombatComponent& combat, float deltaTime) {
		combat.cooldownRemaining = (std::max)(0.0f, combat.cooldownRemaining - deltaTime);
		if (!combat.spinning) return;
		auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(id);
		if (!transform) {
			combat.spinning = false;
			combat.initialShotSpinning = false;
			return;
		}
		combat.spinElapsed += deltaTime;
		const float progress = !combat.enabled || combat.spinDuration <= 0.0f ? 1.0f :
			std::clamp(combat.spinElapsed / combat.spinDuration, 0.0f, 1.0f);
		transform->transform.rotate.y = combat.spinStartRotation + combat.spinDirection * 6.28318530718f * progress;
		if (progress < 1.0f) return;
		combat.spinning = false;
		combat.initialShotSpinning = false;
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
	constexpr float preparationRangeMultiplier = 1.3f;
	auto& entities = FRAMEWORK::GetSceneEntities(*systems.sceneManager);
	entities.Each<STG::RicochetCombatComponent>([&](uint32_t playerId, STG::RicochetCombatComponent& combat) {
		// 初弾の変形は発射側で進め、発射後も一回転するまでは広げた幅を保つ。
		if (combat.initialShotRoomId != UINT32_MAX || (combat.enabled && combat.initialShotSpinning)) return;
		auto* player = entities.GetComponentPtr<SCENE::TransformComponent>(playerId);
		float nearest = (std::numeric_limits<float>::max)();
		Vector3 offset{};
		const auto* status = entities.GetComponentPtr<STG::StatusComponent>(playerId);
		if (combat.enabled && player && (!status || status->health > 0)) {
			const float landingDuration = (std::max)(combat.landingDuration, 0.01f);
			entities.Each<STG::RicochetBallComponent>([&](uint32_t ballId, const STG::RicochetBallComponent& ball) {
				// 打ち返せる着地へ向かう球を選び、上昇中の球には構えない。
				if (ball.ownerId != playerId || ball.phase != RicochetBallPhase::Landing ||
					ball.landingElapsed < landingDuration * 0.5f) return;
				const auto* room = entities.GetComponentPtr<STG::RoomComponent>(ball.roomId);
				const auto* ballTransform = entities.GetComponentPtr<SCENE::TransformComponent>(ballId);
				const auto* sphere = entities.GetComponentPtr<SCENE::SphereColliderComponent>(ballId);
				if (!room || room->cleared || !ballTransform || !sphere) return;
				const float radius = LandingReturnRadius(combat, *sphere) * preparationRangeMultiplier;
				const auto& playerPosition = player->transform.translate;
				const Vector3 difference = ballTransform->transform.translate - playerPosition;
				// 着地点が近く、球も広げた範囲に入った時点で、球の現在位置を向く。
				if (radius <= 0.0f || !IsInReturnRange(ball.landingPosition - playerPosition, radius) ||
					!IsInReturnRange(difference, radius)) return;
				const float distance = difference.LengthSq();
				if (distance < nearest) { nearest = distance; offset = difference; }
			});
		}
		combat.preparing = nearest < (std::numeric_limits<float>::max)();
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
	entities.Each<STG::RoomComponent>([&](uint32_t id, STG::RoomComponent& room) {
		if (room.IsEncounterEnabled() && room.combatStarted && !room.cleared && !room.combatBallLaunched) rooms.push_back(id);
	});
	std::unordered_set<uint32_t> windingUpPlayers;
	for (uint32_t roomId : rooms) {
		auto* room = entities.GetComponentPtr<STG::RoomComponent>(roomId);
		uint32_t playerId = UINT32_MAX;
		if (!room || !SCENE::TryGetEntityIdByUuid(entities, room->player.uuid, playerId)) continue;
		auto* combat = entities.GetComponentPtr<STG::RicochetCombatComponent>(playerId);
		auto* player = entities.GetComponentPtr<SCENE::TransformComponent>(playerId);
		const auto* status = entities.GetComponentPtr<STG::StatusComponent>(playerId);
		if (!combat || !combat->enabled || !player || combat->spinning || (status && status->health == 0)) continue;
		if (combat->initialShotRoomId != roomId && (combat->initialShotRoomId != UINT32_MAX || combat->preparing)) continue;
		const Vector3 position = player->transform.translate;
		const auto* enemy = FindNearestEnemy(entities, *room, position);
		if (!enemy) continue;
		Vector3 direction = enemy->transform.translate - position;
		direction.y = 0.0f;
		direction = direction.LengthSq() > 1.0e-8f ? direction.Normalize() : Vector3{ 0.0f, 0.0f, 1.0f };
		FaceBall(*player, direction);
		combat->preparing = true;
		// 変形が完了した姿を描画してから発射する。時間が 0 以下ならその場で構えて撃つ。
		const bool ready = combat->deformationDuration <= 0.0f ||
			(combat->initialShotRoomId == roomId && combat->deformationProgress >= 1.0f);
		UpdateDeformation(entities, playerId, *combat, true, dt);
		if (!ready) {
			combat->initialShotRoomId = roomId;
			windingUpPlayers.insert(playerId);
			continue;
		}
		combat->initialShotRoomId = UINT32_MAX;
		// 初弾は打点がないため、敵を向いた姿勢から正方向へ一回転する。
		StartSpin(*combat, player->transform.rotate.y, 1.0f);
		combat->initialShotSpinning = combat->spinning;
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
	entities.Each<STG::RicochetCombatComponent>([&](uint32_t playerId, STG::RicochetCombatComponent& combat) {
		// 発射前に遭遇が終わったり敵がいなくなったりした場合は、球を出さずに構えを解く。
		if (combat.initialShotRoomId == UINT32_MAX || windingUpPlayers.contains(playerId)) return;
		combat.initialShotRoomId = UINT32_MAX;
		combat.preparing = false;
		UpdateDeformation(entities, playerId, combat, false, dt);
	});

	entities.Each<STG::RicochetBallComponent>([&](uint32_t ballId, STG::RicochetBallComponent& ball) {
		auto* room = entities.GetComponentPtr<STG::RoomComponent>(ball.roomId);
		auto* player = entities.GetComponentPtr<SCENE::TransformComponent>(ball.ownerId);
		auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(ballId);
		auto* combat = entities.GetComponentPtr<STG::RicochetCombatComponent>(ball.ownerId);
		const auto* sphere = entities.GetComponentPtr<SCENE::SphereColliderComponent>(ballId);
		if (!room || !player || !transform || !combat || !sphere || !entities.IsActiveEntity(ball.ownerId)) {
			entities.RemoveEntity(ballId); return;
		}
		Vector3& position = transform->transform.translate;
		if (room->cleared) {
			// クリア後は地面にある球を残し、動いている球だけをプレイヤーへ戻す。
			if (ball.phase == RicochetBallPhase::Grounded) return;
			const Vector3 toPlayer = player->transform.translate - position;
			const float distance = toPlayer.Length();
			const float step = (std::max)(combat->returnSpeed, 0.01f) * dt;
			if (distance <= step + sphere->radius) entities.RemoveEntity(ballId);
			else if (distance > 0.0f) position += toPlayer * (step / distance);
			return;
		}
		float remainingTime = dt;
		for (int iteration = 0; iteration < 16 && remainingTime > 1.0e-7f; ++iteration) {
			if (ball.phase != RicochetBallPhase::Flying) {
				const bool landingNow = ball.phase == RicochetBallPhase::Landing;
				if (landingNow) {
					const float duration = (std::max)(combat->landingDuration, 0.01f);
					const float elapsed = (std::min)(remainingTime, (std::max)(duration - ball.landingElapsed, 0.0f));
					ball.landingElapsed += elapsed;
					remainingTime -= elapsed;
					const float progress = std::clamp(ball.landingElapsed / duration, 0.0f, 1.0f);
					// 指定した時間の半分で最高点に達し、残りの半分で着地点まで落ちる。
					position = ball.landingStart + (ball.landingPosition - ball.landingStart) * progress;
					const float peakHeight = (std::max)(ball.landingStart.y, ball.landingPosition.y) + (std::max)(combat->landingArcHeight, 0.0f);
					position.y = progress < 0.5f
						? MATH::EaseOut(ball.landingStart.y, peakHeight, progress * 2.0f)
						: MATH::EaseIn(peakHeight, ball.landingPosition.y, progress * 2.0f - 1.0f);
					if (progress < 1.0f) break;
					position = ball.landingPosition;
				}
				const auto offset = position - player->transform.translate;
				const auto* enemy = CanReturnBall(entities, ball.ownerId, *combat, *sphere, offset, groups)
					? FindNearestEnemy(entities, *room, player->transform.translate) : nullptr;
				if (!enemy) {
					ball.phase = RicochetBallPhase::Grounded;
					break;
				}
				// 敵はプレイヤーを基準に選び、球は着地点から選んだ敵へ飛ばす。
				const auto aim = enemy->transform.translate - position;
				ball.direction = aim.LengthSq() > 1.0e-8f ? aim.Normalize() : ball.direction;
				ball.phase = RicochetBallPhase::Flying;
				// 着地と同時に打ち返せた場合だけ、次の命中と飛び出し速度を強化する。
				ball.empowered = landingNow;
				ball.hitSpeedRemaining = landingNow ? (std::max)(combat->hitSpeedDuration, 0.0f) : 0.0f;
				BeginSpin(entities, ball.ownerId, *combat, offset, ball.direction);
				continue;
			}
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
					// 2 倍してから HP と比較し、大きな攻撃力でも桁あふれを起こさない。
					const uint64_t damage = static_cast<uint64_t>(owner->attackPower) * (ball.empowered ? 2u : 1u);
					enemy->health = damage >= enemy->health ? 0 : enemy->health - static_cast<uint32_t>(damage);
					if (enemy->health < previousHealth) TriggerDamageMotion(entities, hitEnemy);
				}
				StartLanding(entities, *room, ball, position, sphere->radius);
				continue;
			}
			ball.direction = ball.direction - hitNormal * (2.0f * Dot(ball.direction, hitNormal));
			position += hitNormal * 1.0e-4f;
		}
	});
}

void QFE::GAMESYSTEM::UpdateRicochetLandingMarkers(FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	const FRAMEWORK::WindowsEngineResources& resources) {
	if (!systems.sceneManager) return;
	auto& scene = *systems.sceneManager;
	const bool showMarkers = !resources.gamePaused && !FRAMEWORK::HasActiveMovie(scene) && !FRAMEWORK::HasActiveDeathScreen(scene);
	// 非表示シーンも列挙し、表示に戻るまで古い目印が残らないようにする。
	FRAMEWORK::ForEachSceneEntitiesWithVisibility(scene, [&](EntityManager& entities, bool visible) {
		if (!entities.HasComponentStorage<STG::RicochetLandingMarkerComponent>()) return;
		const bool showInScene = showMarkers && visible;
		const auto canShow = [&](const STG::RicochetBallComponent* ball) {
			if (!showInScene || !ball || ball->phase != RicochetBallPhase::Landing) return false;
			const auto* room = entities.GetComponentPtr<STG::RoomComponent>(ball->roomId);
			const auto* combat = entities.GetComponentPtr<STG::RicochetCombatComponent>(ball->ownerId);
			return room && !room->cleared && combat && combat->enabled;
		};
		std::unordered_set<uint32_t> markedBalls;
		entities.Each<STG::RicochetLandingMarkerComponent>([&](uint32_t id, const STG::RicochetLandingMarkerComponent& marker) {
			const auto* ball = entities.GetComponentPtr<STG::RicochetBallComponent>(marker.ballId);
			if (canShow(ball) && ball->landingSequence == marker.landingSequence) {
				markedBalls.insert(marker.ballId);
				return;
			}
			// エンティティ削除はフレーム終了時なので、着地したフレームから描画対象を外す。
			entities.RemoveComponent<SCENE::ModelRenderComponent>(id);
			entities.RemoveEntity(id);
		});
		std::vector<uint32_t> pending;
		entities.Each<STG::RicochetBallComponent>([&](uint32_t ballId, const STG::RicochetBallComponent& ball) {
			if (canShow(&ball) && !markedBalls.contains(ballId)) pending.push_back(ballId);
		});
		// 球の列挙が済んでから描画用エンティティを追加する。
		for (uint32_t ballId : pending) SpawnLandingRing(entities, ballId);
	});
}
