#include "game/shooting/enemy/EnemySystem.h"
#include "framework/application/WindowsEngineFramework.h"
#include "game/shooting/combat/RicochetCombatSystem.h"
#include "game/shooting/collision/CollisionShapes.h"

#include "components/AllComponent.h"
#include "game/shooting/components/combat/StatusComponent.h"
#include "game/shooting/components/enemy/EnemyAttackComponent.h"
#include "game/shooting/components/room/RoomComponent.h"
#include "framework/assets/AssetsCoreFramework.h"
#include "framework/scene/SceneCoreFramework.h"
#include "ecs/entity/EntityManager.h"
#include "core/logger/MyDebugLog.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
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

	bool SweepSphere(const Vector3& origin, const Vector3& movement, const Vector3& center, float radius, float& time) {
		const Vector3 offset = origin - center;
		const float c = Dot(offset, offset) - radius * radius;
		if (c <= 0.0f) { time = 0.0f; return true; }
		const float a = Dot(movement, movement);
		const float b = Dot(offset, movement);
		if (a <= 1.0e-12f || b >= 0.0f) return false;
		const float discriminant = b * b - a * c;
		if (discriminant < 0.0f) return false;
		time = (-b - std::sqrt(discriminant)) / a;
		return time >= 0.0f && time <= 1.0f;
	}

	// 掃引開始時の重なりも被弾とし、箱の内側から発生した弾を見逃さない。
	bool SweepPlayer(const EntityManager& entities, uint32_t playerId, const Vector3& origin,
		const Vector3& movement, float radius, float& time, const SCENE::SphereColliderComponent& bulletCollider,
		const SCENE::CollisionGroupSettings& groups) {
		const auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(playerId);
		if (!transform) return false;
		if (const auto* sphere = entities.GetComponentPtr<SCENE::SphereColliderComponent>(playerId);
			sphere && groups.Allows(bulletCollider.collisionGroup, bulletCollider.mask, sphere->collisionGroup, sphere->mask))
			return SweepSphere(origin, movement, transform->transform.translate, radius + sphere->radius, time);
		Shape box{};
		if (const auto* obb = entities.GetComponentPtr<SCENE::OBBColliderComponent>(playerId);
			obb && groups.Allows(bulletCollider.collisionGroup, bulletCollider.mask, obb->collisionGroup, obb->mask))
			box = MakeBox(playerId, obb->mask, transform->transform, obb->halfExtents, true);
		else if (const auto* aabb = entities.GetComponentPtr<SCENE::AABBColliderComponent>(playerId);
			aabb && groups.Allows(bulletCollider.collisionGroup, bulletCollider.mask, aabb->collisionGroup, aabb->mask))
			box = MakeBox(playerId, aabb->mask, transform->transform, aabb->halfExtents, false);
		else return false;
		const Shape bullet{ UINT32_MAX, 0, true, origin, radius, {}, {} };
		if (SphereBox(bullet, box)) { time = 0.0f; return true; }
		Vector3 normal{};
		return SweepSphereBox(origin, radius, movement, box, time, normal);
	}

	void SaveAttackerSnapshot(EntityManager& entities, STG::EnemyBulletComponent& bullet) {
		if (!entities.IsActiveEntity(bullet.ownerId)) return;
		const auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(bullet.ownerId);
		const auto* model = entities.GetComponentPtr<SCENE::ModelRenderComponent>(bullet.ownerId);
		if (!transform || !model) return;
		bullet.attackerTransform = transform->transform;
		bullet.attackerModel = model->modelName;
		bullet.attackerTexture = model->textureName;
		bullet.hasAttackerSnapshot = true;
	}

	uint32_t CreateAttackerSnapshot(EntityManager& entities, const STG::EnemyBulletComponent& bullet) {
		if (!bullet.hasAttackerSnapshot) return UINT32_MAX;
		// 攻撃した敵が既に消えている場合は、最後に存在した位置の見た目を死亡画面に残す。
		const auto transform = bullet.attackerTransform;
		const auto modelName = bullet.attackerModel;
		const auto textureName = bullet.attackerTexture;
		const uint32_t id = entities.CreateEntity();
		entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(id).name = "LastAttacker";
		entities.AddDefaultComponent<SCENE::TransformComponent>(id).transform = transform;
		auto& model = entities.AddDefaultComponent<SCENE::ModelRenderComponent>(id);
		model.modelName = modelName; model.textureName = textureName;
		entities.AddDefaultComponent<SCENE::MaterialComponent>(id);
		entities.AddDefaultComponent<SCENE::ShaderComponent>(id);
		return id;
	}
}

void QFE::GAMESYSTEM::EnemyAttackSystem(FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	FRAMEWORK::WindowsEngineResources& resources, float deltaTime) {
	if (!systems.sceneManager || deltaTime <= 0.0f) return;
	auto& entities = FRAMEWORK::GetSceneEntities(*systems.sceneManager);
	std::vector<uint32_t> shooters;
	entities.Each<STG::EnemyAttackComponent>([&](uint32_t id, STG::EnemyAttackComponent& attack) {
		if (!attack.enabled || attack.shotInterval <= 0.0f || !HasTag(entities, id, "Enemy")) return;
		const auto* status = entities.GetComponentPtr<STG::StatusComponent>(id);
		if (status && status->health == 0) return;
		bool inActiveRoom = false;
		entities.Each<STG::RoomComponent>([&](uint32_t, STG::RoomComponent& room) {
			if (room.IsEncounterEnabled() && room.combatStarted && !room.cleared &&
				std::find(room.enemyIds.begin(), room.enemyIds.end(), id) != room.enemyIds.end()) inActiveRoom = true;
		});
		if (!inActiveRoom) return;
		attack.shotTimer += deltaTime;
		if (attack.shotTimer >= attack.shotInterval) {
			attack.shotTimer = std::fmod(attack.shotTimer, attack.shotInterval);
			shooters.push_back(id);
		}
	});
	for (uint32_t shooterId : shooters) {
		const auto* attack = entities.GetComponentPtr<STG::EnemyAttackComponent>(shooterId);
		const auto* shooter = entities.GetComponentPtr<SCENE::TransformComponent>(shooterId);
		if (!attack || !shooter) continue;
		const Vector3 origin = shooter->transform.translate;
		const std::string asset = attack->bulletAsset;
		uint32_t targetId = UINT32_MAX;
		float closest = (std::numeric_limits<float>::max)();
		Vector3 target{};
		entities.Each<STG::StatusComponent>([&](uint32_t id, STG::StatusComponent& status) {
			const auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(id);
			if (!status.health || !transform || !HasTag(entities, id, "Player")) return;
			const float distance = (transform->transform.translate - origin).LengthSq();
			if (distance < closest) { closest = distance; targetId = id; target = transform->transform.translate; }
		});
		if (targetId == UINT32_MAX) continue;
		const auto toPath = [](const std::string& value) {
			return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(value.data()), value.size()));
		};
		const auto base = toPath(resources.assetDir);
		const auto relative = toPath(asset);
		const auto path = base / relative;
		if (relative.empty() || relative.is_absolute() || !FRAMEWORK::ASSETS::IsPathWithin(path, base)) {
			QFE_LOG("Enemy bullet asset path is invalid: " + asset);
			continue;
		}
		const auto utf8 = path.generic_u8string();
		const uint32_t bulletId = FRAMEWORK::LoadSceneEntity(*systems.sceneManager,
			std::string(reinterpret_cast<const char*>(utf8.data()), utf8.size()));
		if (bulletId == UINT32_MAX) continue;
		auto* bullet = entities.GetComponentPtr<STG::EnemyBulletComponent>(bulletId);
		auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(bulletId);
		if (!bullet || !transform || !entities.HasComponent<SCENE::SphereColliderComponent>(bulletId)) {
			QFE_LOG("Enemy bullet asset needs EnemyBulletComponent, TransformComponent and SphereColliderComponent: " + asset);
			entities.RemoveEntity(bulletId);
			continue;
		}
		transform->transform.translate = origin;
		const Vector3 difference = target - origin;
		bullet->direction = difference.LengthSq() > 1.0e-8f ? difference.Normalize() : Vector3{ 0.0f, 0.0f, 1.0f };
		bullet->ownerId = shooterId;
		bullet->elapsed = 0.0f;
		SaveAttackerSnapshot(entities, *bullet);
	}

	// エンティティの追加や削除を行うため、弾の列挙を先に終える。
	std::vector<uint32_t> bullets;
	entities.Each<STG::EnemyBulletComponent>([&](uint32_t id, STG::EnemyBulletComponent&) { bullets.push_back(id); });
	for (uint32_t bulletId : bullets) {
		auto* bullet = entities.GetComponentPtr<STG::EnemyBulletComponent>(bulletId);
		auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(bulletId);
		const auto* collider = entities.GetComponentPtr<SCENE::SphereColliderComponent>(bulletId);
		if (!bullet || !transform || !collider) continue;
		SaveAttackerSnapshot(entities, *bullet);
		const Vector3 origin = transform->transform.translate;
		const float travelTime = bullet->lifetime > 0.0f ?
			(std::min)(deltaTime, (std::max)(bullet->lifetime - bullet->elapsed, 0.0f)) : deltaTime;
		const Vector3 movement = bullet->direction * ((std::max)(bullet->speed, 0.0f) * travelTime);
		float firstTime = 1.0f;
		uint32_t playerHit = UINT32_MAX;
		bool hitWall = false;
		entities.Each<STG::StatusComponent>([&](uint32_t id, STG::StatusComponent& status) {
			if (!status.health || !HasTag(entities, id, "Player")) return;
			float time = 0.0f;
			// 当たる形状を選んだ上で、掃引とグループ設定の両方を確認する。
			if (SweepPlayer(entities, id, origin, movement, collider->radius, time, *collider, resources.collisionGroups) && time <= firstTime) {
				firstTime = time; playerHit = id;
			}
		});
		const auto checkWall = [&](uint32_t id, const Vector3& extents, uint32_t mask, const std::string& group, bool oriented) {
			if (id == bulletId || id == bullet->ownerId || !resources.collisionGroups.Allows(collider->collisionGroup, collider->mask, group, mask) ||
				HasTag(entities, id, "Enemy") || HasTag(entities, id, "Player") ||
				entities.HasComponent<SCENE::CollisionTriggerComponent>(id)) return;
			const auto* wall = entities.GetComponentPtr<SCENE::TransformComponent>(id);
			if (!wall) return;
			float time = 0.0f; Vector3 normal{};
			if (SweepSphereBox(origin, collider->radius, movement,
				MakeBox(id, mask, wall->transform, extents, oriented), time, normal) && time < firstTime) {
				firstTime = time; playerHit = UINT32_MAX; hitWall = true;
			}
		};
		entities.Each<SCENE::AABBColliderComponent>([&](uint32_t id, SCENE::AABBColliderComponent& box) { checkWall(id, box.halfExtents, box.mask, box.collisionGroup, false); });
		entities.Each<SCENE::OBBColliderComponent>([&](uint32_t id, SCENE::OBBColliderComponent& box) { checkWall(id, box.halfExtents, box.mask, box.collisionGroup, true); });
		transform->transform.translate = origin + movement * firstTime;
		bullet->elapsed += travelTime;
		if (playerHit != UINT32_MAX) {
			const auto* status = entities.GetComponentPtr<STG::StatusComponent>(playerHit);
			uint32_t attackerId = bullet->ownerId;
			const uint32_t power = bullet->attackPower;
			if (status && status->health > 0 && power >= status->health && !entities.IsActiveEntity(attackerId))
				attackerId = CreateAttackerSnapshot(entities, *bullet);
			// 最後の弾は死亡画面に表示するため削除せず、以後はスロー演出側で動かす。
			if (ApplyPlayerDamage(entities, playerHit, power, bulletId, attackerId) &&
				FRAMEWORK::HasActiveDeathScreen(*systems.sceneManager)) return;
			entities.RemoveEntity(bulletId);
		} else if (hitWall || (bullet->lifetime > 0.0f && bullet->elapsed >= bullet->lifetime)) {
			entities.RemoveEntity(bulletId);
		}
	}
}
