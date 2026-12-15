#include "game/shooting/treasure/TreasureSystem.h"
#include "framework/application/WindowsEngineFramework.h"
#include "game/shooting/collision/CollisionShapes.h"
#include "game/shooting/combat/RicochetCombatSystem.h"
#include "components/AllComponent.h"
#include "components/TransformHierarchy.h"
#include "game/shooting/combat/StatusComponent.h"
#include "game/shooting/treasure/ItemComponent.h"
#include "game/shooting/treasure/TreasureChestComponent.h"
#include "framework/assets/AssetsCoreFramework.h"
#include "framework/scene/SceneCoreFramework.h"
#include "ecs/entity/EntityManager.h"
#include "core/logger/MyDebugLog.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <limits>
#include <unordered_map>
#include <vector>

namespace {
	using namespace QFE;
	using MATH::Vector3;
	using namespace GAMESYSTEM::CollisionShapes;

	Vector3 WorldPosition(const EntityManager& entities, uint32_t id) {
		const auto world = SCENE::GetWorldMatrix(entities, id);
		return { world.m[3][0], world.m[3][1], world.m[3][2] };
	}
	void SetWorldPosition(EntityManager& entities, uint32_t id, const Vector3& position) {
		auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(id);
		if (!transform) return;
		const auto inverseParent = SCENE::GetParentWorldMatrix(entities, id).Inverse();
		transform->transform.translate = MATH::Vector4::EulerTransform(
			{ position.x, position.y, position.z, 1.0f }, inverseParent).xyz();
	}
	bool IsLivingPlayer(const EntityManager& entities, uint32_t id) {
		const auto* info = entities.GetComponentPtr<SCENE::ObjectInfoComponent>(id);
		const auto* status = entities.GetComponentPtr<STG::StatusComponent>(id);
		return info && status && status->health > 0 && entities.HasComponent<SCENE::TransformComponent>(id) &&
			std::find(info->tags.begin(), info->tags.end(), "Player") != info->tags.end();
	}
	uint32_t ApplyValue(uint32_t current, const std::string& operation, uint32_t amount) {
		if (operation == "Set") return amount;
		if (operation == "Subtract") return amount >= current ? 0 : current - amount;
		if (operation == "Add") {
			const uint64_t sum = static_cast<uint64_t>(current) + amount;
			return static_cast<uint32_t>((std::min)(sum, static_cast<uint64_t>(UINT32_MAX)));
		}
		return current;
	}
	void GrantPickupComponent(EntityManager& entities, const STG::ItemComponent& item, uint32_t collector) {
		if (item.pickupComponent.empty()) return;
		uint32_t target = collector;
		if (!item.pickupComponentTarget.IsEmpty() &&
			!SCENE::TryGetEntityIdByUuid(entities, item.pickupComponentTarget.uuid, target)) {
			QFE_LOG("Item pickup component target is missing: " + item.pickupComponentTarget.uuid, QFE::LogLevel::Warning);
			return;
		}
		// ItemComponent 自体も追加できるため、ストレージが移動する前に型名をコピーする。
		const std::string component = item.pickupComponent;
		// 既にあるコンポーネントをデフォルト値で上書きしない。
		if (entities.GetComponentRaw(target, component.c_str())) return;
		entities.AddDefaultComponent(target, component);
		if (!entities.GetComponentRaw(target, component.c_str())) {
			QFE_LOG("Item pickup component is not registered: " + component, QFE::LogLevel::Warning);
		}
	}

	bool TouchesPlayer(const EntityManager& entities, uint32_t itemId, const STG::ItemComponent& item,
		uint32_t playerId, const SCENE::CollisionGroupSettings& groups) {
		const Vector3 position = WorldPosition(entities, itemId);
		const float radius = (std::max)(0.0f, item.pickupRadius);
		if (radius <= 0.0f) return false;
		const auto* itemCollider = entities.GetComponentPtr<SCENE::SphereColliderComponent>(itemId);
		const std::string itemGroup = itemCollider ? itemCollider->collisionGroup : "All";
		const uint32_t itemMask = itemCollider ? itemCollider->mask : 0;
		const auto world = SCENE::GetWorldMatrix(entities, playerId);
		const Vector3 center{ world.m[3][0], world.m[3][1], world.m[3][2] };
		if (const auto* sphere = entities.GetComponentPtr<SCENE::SphereColliderComponent>(playerId)) {
			if (groups.Allows(itemGroup, itemMask, sphere->collisionGroup, sphere->mask)) {
				const float combined = radius + (std::max)(0.0f, sphere->radius);
				if ((position - center).LengthSq() <= combined * combined) return true;
			}
		}
		const Shape pickup{ itemId, itemMask, true, position, radius, {}, {}, itemGroup };
		if (const auto* box = entities.GetComponentPtr<SCENE::AABBColliderComponent>(playerId)) {
			if (groups.Allows(itemGroup, itemMask, box->collisionGroup, box->mask)) {
				MATH::EulerTransform transform{}; transform.translate = center;
				if (SphereBox(pickup, MakeBox(playerId, box->mask, transform, box->halfExtents, false))) return true;
			}
		}
		if (const auto* box = entities.GetComponentPtr<SCENE::OBBColliderComponent>(playerId)) {
			if (groups.Allows(itemGroup, itemMask, box->collisionGroup, box->mask)) {
				MATH::EulerTransform transform{}; transform.translate = center;
				auto shape = MakeBox(playerId, box->mask, transform, box->halfExtents, false);
				// 親子関係を含む回転を使い、コライダーの大きさは既存仕様どおりワールド単位にする。
				for (int axis = 0; axis < 3; ++axis) {
					Vector3 direction{ world.m[axis][0], world.m[axis][1], world.m[axis][2] };
					if (direction.LengthSq() > 1.0e-10f) shape.axes[axis] = direction.Normalize();
				}
				if (SphereBox(pickup, shape)) return true;
			}
		}
		return false;
	}
}

void QFE::GAMESYSTEM::TreasureSystem(FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	FRAMEWORK::WindowsEngineResources& resources, float deltaTime) {
	if (!systems.sceneManager) return;
	auto& scene = *systems.sceneManager;
	auto& entities = FRAMEWORK::GetSceneEntities(scene);
	const float dt = std::isfinite(deltaTime) ? (std::max)(0.0f, deltaTime) : 0.0f;
	std::vector<uint32_t> players, chests;
	entities.Each<STG::StatusComponent>([&](uint32_t id, STG::StatusComponent&) { if (IsLivingPlayer(entities, id)) players.push_back(id); });
	entities.Each<STG::TreasureChestComponent>([&](uint32_t id, STG::TreasureChestComponent&) { chests.push_back(id); });
	std::sort(players.begin(), players.end());
	std::unordered_map<uint32_t, float> spawnedTime;
	for (uint32_t id : chests) {
		auto* chest = entities.GetComponentPtr<STG::TreasureChestComponent>(id);
		if (!chest || !chest->enabled || !entities.HasComponent<SCENE::TransformComponent>(id)) continue;
		// 取得を待たず、フタが開ききった時点から画面下部に案内を出す。
		const auto drawHint = [&]() {
			if (chest->hintSecondsLeft <= 0.0f) return;
			const float width = resources.windowWidth * 0.375f;
			resources.screenDrawQueue.DrawImage({ (resources.windowWidth - width) * 0.5f,
				resources.windowHeight * 0.84f - width / 12.0f }, { width, width / 6.0f },
				{ 1.0f, 1.0f, 1.0f, 1.0f }, chest->openHintImage);
		};
		if (chest->opened) {
			if (chest->hintSecondsLeft > 0.0f) {
				chest->hintSecondsLeft -= dt;
				drawHint();
			}
			continue;
		}
		if (!chest->opening) {
			const Vector3 center = WorldPosition(entities, id);
			const float distance = (std::max)(0.0f, chest->openDistance);
			for (uint32_t player : players) if ((WorldPosition(entities, player) - center).LengthSq() <= distance * distance) {
				chest->opening = true;
				uint32_t lidId = UINT32_MAX;
				if (SCENE::TryGetEntityIdByUuid(entities, chest->lid.uuid, lidId)) {
					if (const auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(lidId)) {
						chest->closedLidAngle = transform->transform.rotate.x;
						chest->lidCaptured = true;
					}
				}
				break;
			}
		}
		if (!chest->opening) continue;
		const float duration = std::isfinite(chest->openDuration) ? (std::max)(0.0f, chest->openDuration) : 0.0f;
		const float remaining = (std::max)(0.0f, duration - chest->elapsed);
		chest->elapsed += dt;
		const float t = duration > 0.0f ? std::clamp(chest->elapsed / duration, 0.0f, 1.0f) : 1.0f;
		uint32_t lidId = UINT32_MAX;
		if (chest->lidCaptured && SCENE::TryGetEntityIdByUuid(entities, chest->lid.uuid, lidId)) {
			if (auto* lid = entities.GetComponentPtr<SCENE::TransformComponent>(lidId)) {
				const float eased = t * t * (3.0f - 2.0f * t);
				lid->transform.rotate.x = chest->closedLidAngle + chest->lidOpenAngle * eased;
			}
		}
		if (t < 1.0f) continue;
		// 生成で ECS のストレージが移動するため、必要な設定を先にコピーする。
		const auto settings = *chest;
		chest->opening = false; chest->opened = true;
		if (!chest->openHintImage.empty()) {
			chest->hintSecondsLeft = 3.0f;
			drawHint();
		}
		const auto world = SCENE::GetWorldMatrix(entities, id);
		const auto origin = MATH::Vector4::EulerTransform({ settings.spawnOffset.x, settings.spawnOffset.y, settings.spawnOffset.z, 1.0f }, world).xyz();
		const auto velocity = MATH::Vector4::EulerTransform({ settings.launchVelocity.x, settings.launchVelocity.y, settings.launchVelocity.z, 0.0f }, world).xyz();
		const float floorY = world.m[3][1] + settings.floorOffset;
		const std::filesystem::path relative(std::u8string(reinterpret_cast<const char8_t*>(settings.itemAsset.data()), settings.itemAsset.size()));
		const auto base = FRAMEWORK::ASSETS::GetProjectAssets();
		const auto path = base / relative;
		if (relative.empty() || relative.is_absolute() || relative.extension() != ".entity" || !FRAMEWORK::ASSETS::IsPathWithin(path, base)) {
			QFE_LOG("Invalid treasure item asset: " + settings.itemAsset, QFE::LogLevel::Error);
			continue;
		}
		const auto utf8 = path.u8string();
		const uint32_t spawned = FRAMEWORK::LoadSceneEntity(scene, std::string(reinterpret_cast<const char*>(utf8.data()), utf8.size()));
		auto* item = entities.GetComponentPtr<STG::ItemComponent>(spawned);
		if (!item || !entities.HasComponent<SCENE::TransformComponent>(spawned)) {
			QFE_LOG("Treasure item requires ItemComponent and TransformComponent: " + settings.itemAsset, QFE::LogLevel::Error);
			if (entities.IsActiveEntity(spawned)) entities.RemoveEntity(spawned);
			continue;
		}
		item->airborne = true; item->consumed = false; item->flightTime = 0.0f;
		item->floorY = floorY + (std::max)(0.0f, item->floorClearance);
		item->flightOrigin = origin; item->flightOrigin.y = (std::max)(origin.y, item->floorY);
		item->flightVelocity = velocity;
		item->gravity = std::isfinite(settings.gravity) && settings.gravity > 0.0f ? settings.gravity : 9.8f;
		const float height = item->flightOrigin.y - item->floorY;
		item->landTime = (velocity.y + std::sqrt(velocity.y * velocity.y + 2.0f * item->gravity * height)) / item->gravity;
		SetWorldPosition(entities, spawned, item->flightOrigin);
		spawnedTime[spawned] = (std::max)(0.0f, dt - remaining);
	}
	std::vector<uint32_t> items;
	entities.Each<STG::ItemComponent>([&](uint32_t id, STG::ItemComponent&) { items.push_back(id); });
	for (uint32_t id : items) {
		auto* item = entities.GetComponentPtr<STG::ItemComponent>(id);
		if (!item || !item->enabled || item->consumed || !entities.HasComponent<SCENE::TransformComponent>(id)) continue;
		if (item->airborne) {
			const auto found = spawnedTime.find(id);
			item->flightTime = (std::min)(item->landTime, item->flightTime + (found == spawnedTime.end() ? dt : found->second));
			const float t = item->flightTime;
			Vector3 position = item->flightOrigin + item->flightVelocity * t;
			position.y -= 0.5f * item->gravity * t * t;
			if (t >= item->landTime) { position.y = item->floorY; item->airborne = false; }
			SetWorldPosition(entities, id, position);
		}
		if (item->airborne) continue;
		for (uint32_t player : players) {
			if (!IsLivingPlayer(entities, player) || !TouchesPlayer(entities, id, *item, player, resources.collisionGroups)) continue;
			auto& status = entities.GetComponent<STG::StatusComponent>(player);
			const uint32_t before = status.health;
			status.health = ApplyValue(status.health, item->healthOperation, item->healthValue);
			status.attackPower = ApplyValue(status.attackPower, item->attackOperation, item->attackValue);
			// HP を減らすアイテムも、ほかの被ダメージと同じモーションを使う。
			if (status.health < before) TriggerDamageMotion(entities, player);
			// 一度の取得で複数プレイヤーに効果を重ねず、死亡時は消えるアイテムを表示対象にしない。
			item->consumed = true;
			if (before > 0 && status.health == 0) RecordPlayerDeath(entities, player, UINT32_MAX, UINT32_MAX);
			// 追加でストレージが移動し得るため、アイテムやステータスを参照する処理の最後に置く。
			GrantPickupComponent(entities, *item, player);
			entities.RemoveEntity(id);
			break;
		}
	}
}
