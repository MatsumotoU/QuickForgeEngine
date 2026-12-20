#include "game/shooting/collision/CollisionSystem.h"

#include "framework/application/WindowsEngineFramework.h"
#include "framework/assets/AssetsCoreFramework.h"
#include "framework/scene/SceneCoreFramework.h"
#include "components/AllComponent.h"
#include "framework/scene/CollisionTriggerSystem.h"
#include "components/TransformHierarchy.h"
#include "game/shooting/collision/CollisionShapes.h"
#include "game/shooting/combat/RicochetCombatSystem.h"
#include "game/shooting/room/RoomSystem.h"
#include "game/shooting/components/combat/RicochetCombatComponent.h"
#include "game/shooting/components/combat/StatusComponent.h"
#include "game/shooting/components/enemy/EnemyAttackComponent.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace {
	void ApplyGameCollisionAction(QFE::EntityManager& entities,
		const QFE::FRAMEWORK::CollisionTriggerCommand& command) {
		const auto& action = command.action;
		const std::string type = action.value("type", std::string{});
		if (type != "IncreaseHealth" && type != "DecreaseHealth") return;
		uint32_t target = command.selfEntityId;
		const auto targetType = QFE::FRAMEWORK::ParameterTargetFromString(action.value("target", std::string("Self")));
		if (targetType == QFE::FRAMEWORK::ParameterTarget::Other) target = command.otherEntityId;
		else if (targetType == QFE::FRAMEWORK::ParameterTarget::EntityReference &&
			!QFE::SCENE::TryGetEntityIdByUuid(entities, action.value("targetUuid", std::string{}), target)) return;
		if (!entities.IsActiveEntity(target)) return;
		auto* status = entities.GetComponentPtr<QFE::STG::StatusComponent>(target);
		if (!status) return;
		uint32_t amount = 0;
		if (action.value("amountSource", std::string("Fixed")) == "OtherAttackPower") {
			// 接触相手の攻撃力を使用し、相手がいない・ステータスを持たない場合は何もしない。
			if (!entities.IsActiveEntity(command.otherEntityId)) return;
			const auto* other = entities.GetComponentPtr<QFE::STG::StatusComponent>(command.otherEntityId);
			if (!other) return;
			amount = other->attackPower;
		} else if (action.contains("amount") && action["amount"].is_number_integer()) {
			const int64_t value = action["amount"].get<int64_t>();
			if (value < 0 || static_cast<uint64_t>(value) > UINT32_MAX) return;
			amount = static_cast<uint32_t>(value);
		}
		if (type == "DecreaseHealth") {
			const auto* info = entities.GetComponentPtr<QFE::SCENE::ObjectInfoComponent>(target);
			const bool isPlayer = info && std::find(info->tags.begin(), info->tags.end(), "Player") != info->tags.end();
			if (isPlayer) {
				// 接触トリガー経由のダメージも、原因と攻撃元を死亡画面へ渡す。
				const uint32_t cause = target == command.selfEntityId ? command.otherEntityId : command.selfEntityId;
				uint32_t attacker = cause;
				if (const auto* bullet = entities.GetComponentPtr<QFE::STG::EnemyBulletComponent>(cause)) attacker = bullet->ownerId;
				QFE::GAMESYSTEM::ApplyPlayerDamage(entities, target, amount, cause, attacker);
			} else {
				const uint32_t previousHealth = status->health;
				status->health = amount >= status->health ? 0 : status->health - amount;
				if (status->health < previousHealth) QFE::GAMESYSTEM::TriggerDamageMotion(entities, target);
			}
		} else {
			const uint64_t increased = static_cast<uint64_t>(status->health) + amount;
			status->health = static_cast<uint32_t>((std::min)(increased, static_cast<uint64_t>(UINT32_MAX)));
		}
	}
}

bool QFE::GAMESYSTEM::CollisionSystem(
	QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime) {
	(void)deltaTime;

	QFE::SCENE::SceneManager* sceneManager = systems.sceneManager.get();
	QFE::EntityManager& entityManager = QFE::FRAMEWORK::GetSceneEntities(*sceneManager);
	QFE::FRAMEWORK::BeginCollisionTriggerFrame(entityManager);
	std::vector<QFE::FRAMEWORK::CollisionTriggerCommand> parameterCommands;

	using namespace CollisionShapes;
	std::vector<Shape> colliders;
	entityManager.Each<QFE::SCENE::SphereColliderComponent>([&](uint32_t id, QFE::SCENE::SphereColliderComponent& collider) {
		// 戦闘球は掃引判定で処理するため、通常のトリガー接触に重複登録しない。
		if (entityManager.HasComponent<QFE::STG::RicochetBallComponent>(id) ||
			entityManager.HasComponent<QFE::STG::EnemyBulletComponent>(id)) return;
		if (auto* transform = entityManager.GetComponentPtr<QFE::SCENE::TransformComponent>(id)) {
			colliders.push_back({ id, collider.mask, true, transform->transform.translate, collider.radius, {}, {}, collider.collisionGroup });
		}
	});
	entityManager.Each<QFE::SCENE::AABBColliderComponent>([&](uint32_t id, QFE::SCENE::AABBColliderComponent& collider) {
		if (auto* transform = entityManager.GetComponentPtr<QFE::SCENE::TransformComponent>(id)) {
			colliders.push_back(MakeBox(id, collider.mask, transform->transform, collider.halfExtents, false, collider.collisionGroup));
		}
	});
	entityManager.Each<QFE::SCENE::OBBColliderComponent>([&](uint32_t id, QFE::SCENE::OBBColliderComponent& collider) {
		if (auto* transform = entityManager.GetComponentPtr<QFE::SCENE::TransformComponent>(id)) {
			colliders.push_back(MakeBox(id, collider.mask, transform->transform, collider.halfExtents, true, collider.collisionGroup));
		}
	});

	// Collect contacts per entity pair so multiple shapes do not emit duplicate Stay actions.
	struct ContactGroups { uint32_t firstMask = 0, secondMask = 0; std::vector<std::string> firstGroups, secondGroups; };
	std::map<std::pair<uint32_t, uint32_t>, ContactGroups> contacts;
	for (size_t i = 0; i < colliders.size(); ++i) {
		for (size_t j = i + 1; j < colliders.size(); ++j) {
			const Shape& a = colliders[i];
			const Shape& b = colliders[j];
			if (a.entityId == b.entityId || !resources.collisionGroups.Allows(a.group, a.mask, b.group, b.mask) || !Intersects(a, b)) continue;
			// 開始待ちの敵との接触イベントで、自動移動中に戦闘が始まらないようにする。
			if (IsEncounterEnemyWaiting(entityManager, a.entityId) || IsEncounterEnemyWaiting(entityManager, b.entityId)) continue;
			const bool ordered = a.entityId < b.entityId;
			auto& contact = contacts[ordered ? std::make_pair(a.entityId, b.entityId) : std::make_pair(b.entityId, a.entityId)];
			contact.firstMask |= ordered ? a.mask : b.mask;
			contact.secondMask |= ordered ? b.mask : a.mask;
			contact.firstGroups.push_back(ordered ? a.group : b.group);
			contact.secondGroups.push_back(ordered ? b.group : a.group);
		}
	}
	for (const auto& [ids, contact] : contacts) {
		QFE::GAMESYSTEM::ApplyRicochetPlayerContact(entityManager, ids.first, ids.second);
		QFE::GAMESYSTEM::ApplyRicochetPlayerContact(entityManager, ids.second, ids.first);
		if (QFE::FRAMEWORK::HasActiveDeathScreen(*sceneManager)) return true;
		QFE::FRAMEWORK::NotifyCollisionTrigger(entityManager, ids.first, ids.second, contact.secondMask, parameterCommands, contact.secondGroups);
		QFE::FRAMEWORK::NotifyCollisionTrigger(entityManager, ids.second, ids.first, contact.firstMask, parameterCommands, contact.firstGroups);
	}
	QFE::FRAMEWORK::EndCollisionTriggerFrame(entityManager, parameterCommands);
	const auto spawn = [&](const std::string& entityPath, uint32_t target) {
			const auto toPath = [](const std::string& value) {
				return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(value.data()), value.size()));
			};
			const auto base = toPath(resources.assetDir);
			const auto relative = toPath(entityPath);
			const auto path = base / relative;
			if (relative.is_absolute() || !QFE::FRAMEWORK::ASSETS::IsPathWithin(path, base)) return;
			QFE::MATH::Vector3 position{};
			const auto* transform = entityManager.GetComponentPtr<QFE::SCENE::TransformComponent>(target);
			const bool hasPosition = transform != nullptr;
			if (hasPosition) position = transform->transform.translate;
			const auto utf8 = path.generic_u8string();
			const uint32_t spawned = QFE::FRAMEWORK::LoadSceneEntity(*sceneManager,
				std::string(reinterpret_cast<const char*>(utf8.data()), utf8.size()));
			if (hasPosition) {
				if (auto* spawnedTransform = entityManager.GetComponentPtr<QFE::SCENE::TransformComponent>(spawned))
					spawnedTransform->transform.translate = position;
			}
		};
	const auto gameAction = [&](const QFE::FRAMEWORK::CollisionTriggerCommand& command) {
		ApplyGameCollisionAction(entityManager, command);
	};
	// パラメーター操作も一件ずつ観察し、最後に HP を減らした接触相手を記録する。
	for (const auto& command : parameterCommands) {
		std::vector<std::pair<uint32_t, uint32_t>> healthBefore;
		entityManager.Each<QFE::STG::StatusComponent>([&](uint32_t id, QFE::STG::StatusComponent& status) {
			const auto* info = entityManager.GetComponentPtr<QFE::SCENE::ObjectInfoComponent>(id);
			if (info && std::find(info->tags.begin(), info->tags.end(), "Player") != info->tags.end())
				healthBefore.emplace_back(id, status.health);
		});
		QFE::FRAMEWORK::ApplyCollisionTriggerCommands(entityManager, { command }, spawn, gameAction);
		for (const auto& [playerId, previousHealth] : healthBefore) {
			const auto* status = entityManager.GetComponentPtr<QFE::STG::StatusComponent>(playerId);
			if (!status || !previousHealth || status->health >= previousHealth) continue;
			QFE::GAMESYSTEM::TriggerDamageMotion(entityManager, playerId);
			if (status->health == 0) {
				const uint32_t cause = playerId == command.selfEntityId ? command.otherEntityId : command.selfEntityId;
				uint32_t attacker = UINT32_MAX;
				if (const auto* bullet = entityManager.GetComponentPtr<QFE::STG::EnemyBulletComponent>(cause)) attacker = bullet->ownerId;
				else if (const auto* info = entityManager.GetComponentPtr<QFE::SCENE::ObjectInfoComponent>(cause);
					info && std::find(info->tags.begin(), info->tags.end(), "Enemy") != info->tags.end()) attacker = cause;
				QFE::GAMESYSTEM::RecordPlayerDeath(entityManager, playerId, cause, attacker);
			}
		}
		if (QFE::FRAMEWORK::HasActiveDeathScreen(*sceneManager)) break;
	}
	return true;
}
