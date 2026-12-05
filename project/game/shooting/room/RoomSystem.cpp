#include "game/shooting/room/RoomSystem.h"

#include "framework/application/WindowsEngineFramework.h"
#include "framework/assets/AssetsCoreFramework.h"
#include "framework/scene/SceneCoreFramework.h"
#include "components/AllComponent.h"
#include "components/TransformHierarchy.h"
#include "ecs/component/StaticComponentRegistry.h"
#include "game/shooting/movement/MovementSystem.h"
#include "game/shooting/room/RoomComponent.h"
#include "game/shooting/shooting/ShootingPlayerComponent.h"

#include <algorithm>
#include <cmath>
#include <utility>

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

bool QFE::GAMESYSTEM::IsEncounterPlayerInputLocked(QFE::EntityManager& entities, uint32_t id) {
	const auto* info = entities.GetComponentPtr<QFE::SCENE::ObjectInfoComponent>(id);
	if (!info) return false;
	bool locked = false;
	entities.Each<QFE::STG::RoomComponent>([&](uint32_t, QFE::STG::RoomComponent& room) {
		if (room.IsEncounterEnabled() && room.entryInputLocked && room.player.uuid == info->uuid) locked = true;
	});
	return locked;
}

bool QFE::GAMESYSTEM::IsEncounterEnemyWaiting(QFE::EntityManager& entities, uint32_t id) {
	const auto* info = entities.GetComponentPtr<QFE::SCENE::ObjectInfoComponent>(id);
	bool waiting = false;
	entities.Each<QFE::STG::RoomComponent>([&](uint32_t, QFE::STG::RoomComponent& room) {
		if (!room.IsEncounterEnabled() || !room.movePlayerOnEntry || room.combatStarted || room.cleared) return;
		if (std::find(room.enemyIds.begin(), room.enemyIds.end(), id) != room.enemyIds.end()) waiting = true;
		if (info && std::any_of(room.enemies.begin(), room.enemies.end(), [&](const auto& enemy) {
			return !enemy.entity.uuid.empty() && enemy.entity.uuid == info->uuid;
		})) waiting = true;
	});
	return waiting;
}

bool QFE::GAMESYSTEM::HasGameSpecificInputLock(QFE::EntityManager& entityManager) {
	bool locked = false;
	entityManager.Each<QFE::STG::RoomComponent>([&](uint32_t, QFE::STG::RoomComponent& room) {
		if (room.IsEncounterEnabled() && room.entryInputLocked) locked = true;
	});
	entityManager.Each<QFE::STG::ShootingPlayerComponent>([&](uint32_t, QFE::STG::ShootingPlayerComponent& player) {
		if (!player.inputEnabled) locked = true;
	});
	return locked;
}

void QFE::GAMESYSTEM::UpdateCinematicInputLocks(QFE::SCENE::SceneManager& sceneManager) {
	// 入力禁止の原因と黒帯の設定が別シーンにあっても、同じ状態を表示する。
	bool locked = false;
	QFE::FRAMEWORK::ForEachSceneEntities(sceneManager, [&](QFE::EntityManager& entities) {
		locked |= HasGameSpecificInputLock(entities);
	});
	QFE::FRAMEWORK::ForEachSceneEntities(sceneManager, [&](QFE::EntityManager& entities) {
		entities.Each<QFE::SCENE::CinematicBarsComponent>([&](uint32_t, QFE::SCENE::CinematicBarsComponent& bars) {
			bars.gameInputLocked = locked;
		});
	});
}

bool QFE::GAMESYSTEM::EncounterRoomSystem(
	QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime) {
	auto& entities = QFE::FRAMEWORK::GetSceneEntities(*systems.sceneManager);
	std::vector<uint32_t> roomIds;
	entities.Each<QFE::STG::RoomComponent>([&](uint32_t id, QFE::STG::RoomComponent&) {
		roomIds.push_back(id);
	});
	const auto updateOpening = [&](QFE::STG::RoomComponent& room, float dt) {
		if (room.doorOpeningFinished) return;
		// 開き始めの位置を保持し、閉じきる前に敵が全滅しても扉が飛ばないようにする。
		room.doorOpenElapsed += std::isfinite(dt) ? (std::max)(dt, 0.0f) : 0.0f;
		const float progress = room.doorOpenDuration > 0.0f
			? std::clamp(room.doorOpenElapsed / room.doorOpenDuration, 0.0f, 1.0f) : 1.0f;
		const float eased = QFE::MATH::EaseInOut(0.0f, 1.0f, progress);
		for (size_t i = 0; i < room.doorIds.size() && i < room.openingDoorPositions.size(); ++i) {
			if (auto* door = entities.GetComponentPtr<QFE::SCENE::TransformComponent>(room.doorIds[i])) {
				const auto target = room.closedDoorPositions[i] + room.doors[i].openOffset;
				door->transform.translate = room.openingDoorPositions[i] + (target - room.openingDoorPositions[i]) * eased;
			}
		}
		room.doorOpeningFinished = progress >= 1.0f;
	};
	// 生成中はコンポーネントの格納領域が変わり得るため、部屋の列挙を先に終える。
	for (const uint32_t roomId : roomIds) {
		auto* room = entities.GetComponentPtr<QFE::STG::RoomComponent>(roomId);
		if (!room || !room->IsEncounterEnabled()) continue;
		if (room->releaseEntryInputNextFrame) {
			// 到着したフレームの残りの入力処理まで無効にし、次のフレームから操作を戻す。
			room->entryInputLocked = false;
			room->releaseEntryInputNextFrame = false;
		}
		if (room->cleared) {
			// 到着とクリアが重なっても入力を戻し、開始済みの開放動作は最後まで進める。
			updateOpening(*room, deltaTime);
			continue;
		}
		const auto* roomTransform = entities.GetComponentPtr<QFE::SCENE::TransformComponent>(roomId);
		uint32_t playerId = UINT32_MAX;
		if (!roomTransform || !QFE::SCENE::TryGetEntityIdByUuid(entities, room->player.uuid, playerId) ||
			!entities.HasComponent<QFE::SCENE::TransformComponent>(playerId)) continue;
		const auto center = GetWorldPosition(entities, roomId);

		if (!room->initialized) {
			std::vector<uint32_t> doors;
			std::vector<QFE::MATH::Vector3> positions;
			std::vector<uint32_t> enemies;
			bool valid = true;
			for (const auto& door : room->doors) {
				uint32_t id = UINT32_MAX;
				if (!QFE::SCENE::TryGetEntityIdByUuid(entities, door.entity.uuid, id) ||
					!entities.HasComponent<QFE::SCENE::TransformComponent>(id)) { valid = false; break; }
				doors.push_back(id);
				positions.push_back(entities.GetComponent<QFE::SCENE::TransformComponent>(id).transform.translate);
			}
			for (const auto& enemy : room->enemies) {
				uint32_t id = UINT32_MAX;
				if (!QFE::SCENE::TryGetEntityIdByUuid(entities, enemy.entity.uuid, id)) { valid = false; break; }
				enemies.push_back(id);
			}
			if (!valid) continue;
			room->doorIds = std::move(doors);
			room->closedDoorPositions = std::move(positions);
			room->enemyIds = std::move(enemies);
			room->initialized = true;
			// エディターで配置した閉位置を基準に、開始前は通れる位置へ移す。
			for (size_t i = 0; i < room->doorIds.size(); ++i) {
				entities.GetComponent<QFE::SCENE::TransformComponent>(room->doorIds[i]).transform.translate =
					room->closedDoorPositions[i] + room->doors[i].openOffset;
			}
		}
		if (!room->started) {
			// カメラと同じ境界の上でも入室として扱う。
			const auto playerPosition = GetWorldPosition(entities, playerId);
			if (!QFE::FRAMEWORK::IsInsideRoomBounds(playerPosition, center, room->halfExtents)) continue;
			room->started = true;
			room->doorCloseElapsed = 0.0f;
			room->entryInputLocked = room->movePlayerOnEntry;
			room->combatStarted = !room->movePlayerOnEntry;
			room->playerEntryStartPosition = playerPosition;
			room->playerEntryTargetPosition = center + room->playerEntryTargetOffset;
			room->playerEntryElapsed = 0.0f;
		}
		if (!room) continue;
		// 待機時間を超えた分だけ閉鎖を進め、フレームをまたぐ時間の端数も失わない。
		room->doorCloseElapsed += (std::max)(deltaTime, 0.0f);
		const float delay = (std::max)(room->doorCloseDelay, 0.0f);
		const float progress = room->doorCloseElapsed < delay ? 0.0f :
			(room->doorCloseDuration > 0.0f
				? std::clamp((room->doorCloseElapsed - delay) / room->doorCloseDuration, 0.0f, 1.0f) : 1.0f);
		const float eased = QFE::MATH::EaseInOut(0.0f, 1.0f, progress);
		for (size_t i = 0; i < room->doorIds.size(); ++i) {
			if (auto* door = entities.GetComponentPtr<QFE::SCENE::TransformComponent>(room->doorIds[i]))
				door->transform.translate = room->closedDoorPositions[i] + room->doors[i].openOffset * (1.0f - eased);
		}
		if (!room->combatStarted) {
			auto* player = entities.GetComponentPtr<QFE::SCENE::TransformComponent>(playerId);
			if (!player) continue;
			// 既存の慣性や旧プレイヤー速度で自動移動後に流されないようにする。
			if (auto* physics = entities.GetComponentPtr<QFE::COMPONENTS::PhysicsComponent>(playerId)) {
				physics->velocity = QFE::MATH::Vector3::Zero();
				physics->acceleration = QFE::MATH::Vector3::Zero();
			}
			if (auto* shootingPlayer = entities.GetComponentPtr<QFE::STG::ShootingPlayerComponent>(playerId))
				shootingPlayer->velocity = QFE::MATH::Vector3::Zero();
			const auto target = room->playerEntryTargetPosition;
			const auto current = GetWorldPosition(entities, playerId);
			const float nextElapsed = room->playerEntryElapsed + (std::max)(deltaTime, 0.0f);
			const float moveProgress = room->playerEntryMoveDuration > 0.0f
				? std::clamp(nextElapsed / room->playerEntryMoveDuration, 0.0f, 1.0f) : 1.0f;
			const float moveEased = QFE::MATH::EaseInOut(0.0f, 1.0f, moveProgress);
			const auto nextWorld = room->playerEntryStartPosition + (target - room->playerEntryStartPosition) * moveEased;
			if ((nextWorld - current).LengthSq() > 1.0e-8f) {
				const auto parentInverse = QFE::SCENE::GetParentWorldMatrix(entities, playerId).Inverse();
				const auto nextLocal = QFE::MATH::Vector4::EulerTransform(
					{ nextWorld.x, nextWorld.y, nextWorld.z, 1.0f }, parentInverse).xyz();
				// 通常移動と同じ壁判定を使い、障害物を通り抜けて開始しない。
				player->transform.translate += MoveInputCollider(entities, playerId, nextLocal - player->transform.translate, resources.collisionGroups);
			}
			// 壁に阻まれた時間を蓄積しないことで、通行可能になった瞬間の飛び移りを防ぐ。
			if ((nextWorld - GetWorldPosition(entities, playerId)).LengthSq() <= 1.0e-8f)
				room->playerEntryElapsed = nextElapsed;
			if ((target - GetWorldPosition(entities, playerId)).LengthSq() > 1.0e-8f) continue;
			room->combatStarted = true;
			room->releaseEntryInputNextFrame = true;
		}
		if (!room->spawnAttempted) {
			room->spawnAttempted = true;
			const auto spawns = room->spawns;
			for (const auto& spawn : spawns) {
				const std::filesystem::path relativePath(std::u8string(
					reinterpret_cast<const char8_t*>(spawn.entityPath.data()), spawn.entityPath.size()));
				const std::filesystem::path base(std::u8string(
					reinterpret_cast<const char8_t*>(resources.assetDir.data()), resources.assetDir.size()));
				const auto path = base / relativePath;
				uint32_t spawnedId = UINT32_MAX;
				if (!relativePath.empty() && !relativePath.is_absolute() &&
					QFE::FRAMEWORK::ASSETS::IsPathWithin(path, base)) {
					const auto utf8 = path.generic_u8string();
					spawnedId = QFE::FRAMEWORK::LoadSceneEntity(*systems.sceneManager,
						std::string(reinterpret_cast<const char*>(utf8.data()), utf8.size()));
				}
				room = entities.GetComponentPtr<QFE::STG::RoomComponent>(roomId);
				if (!room) break;
				if (spawnedId == UINT32_MAX) {
					// 生成失敗を全滅と誤認して扉を開かない。
					room->spawnFailed = true;
					QFE_LOG("Encounter room enemy spawn failed: " + spawn.entityPath);
					continue;
				}
				room->enemyIds.push_back(spawnedId);
				if (auto* transform = entities.GetComponentPtr<QFE::SCENE::TransformComponent>(spawnedId))
					transform->transform.translate = center + spawn.offset;
			}
		}
		if (!room) continue;
		if (room->spawnFailed) continue;
		const bool hasEnemy = std::any_of(room->enemyIds.begin(), room->enemyIds.end(),
			[&](uint32_t id) { return entities.IsActiveEntity(id); });
		if (!hasEnemy) {
			room->cleared = true;
			room->doorOpenElapsed = 0.0f;
			room->doorOpeningFinished = false;
			room->openingDoorPositions.clear();
			for (size_t i = 0; i < room->doorIds.size(); ++i) {
				if (auto* door = entities.GetComponentPtr<QFE::SCENE::TransformComponent>(room->doorIds[i]))
					room->openingDoorPositions.push_back(door->transform.translate);
				else room->openingDoorPositions.push_back(room->closedDoorPositions[i] + room->doors[i].openOffset);
			}
			// 0 秒設定だけはクリアしたフレームに即座に開く。
			updateOpening(*room, 0.0f);
			// 全滅を確定したときだけ要求し、未設定や敵のいないボス部屋では再生しない。
			if (room->roomType == "Boss" && !room->enemyIds.empty() && !room->clearMovie.IsEmpty()) {
				uint32_t movieId = UINT32_MAX;
				if (QFE::SCENE::TryGetEntityIdByUuid(entities, room->clearMovie.uuid, movieId)) {
					auto* movie = entities.GetComponentPtr<QFE::SCENE::MovieComponent>(movieId);
					if (movie && movie->enabled) {
						movie->request = true;
						return true;
					}
				}
			}
		}
	}
	return true;
}

bool QFE::GAME::RegisterRoomComponent(StaticComponentRegistry& registry) {
	// 旧カメラ部屋の範囲を優先し、カメラ部屋がなければ旧戦闘範囲を引き継ぐ。
	return registry.RegisterComponent<STG::RoomComponent>("RoomComponent", "Gameplay",
		[](const nlohmann::json& components) -> nlohmann::json {
			const auto camera = components.find("CameraRoomComponent");
			const auto encounter = components.find("EncounterRoomComponent");
			const bool hasCamera = camera != components.end() && camera->is_object();
			const bool hasEncounter = encounter != components.end() && encounter->is_object();
			if (!hasCamera && !hasEncounter) return nullptr;
			auto room = hasEncounter ? *encounter : nlohmann::json::object();
			room["roomType"] = hasEncounter ? "Enemy" : "Empty";
			room["cameraEnabled"] = hasCamera;
			if (room.contains("enabled")) room["encounterEnabled"] = room["enabled"];
			if (hasCamera) {
				room.erase("halfExtents");
				if (camera->contains("halfExtents")) room["halfExtents"] = (*camera)["halfExtents"];
				if (camera->contains("cameraOffset")) room["cameraOffset"] = (*camera)["cameraOffset"];
			} else if (!room.contains("halfExtents")) {
				// 旧敵部屋で範囲が省略されていた場合は、旧初期値を使う。
				room["halfExtents"] = { { "x", 5.0f }, { "y", 5.0f }, { "z", 5.0f } };
			}
			return room;
		});
}

std::vector<QFE::FRAMEWORK::RoomRegion> QFE::GAME::CollectRoomRegions(const EntityManager& entities) {
	std::vector<FRAMEWORK::RoomRegion> regions;
	entities.Each<STG::RoomComponent, SCENE::TransformComponent>(
		[&](uint32_t id, const STG::RoomComponent& room, const SCENE::TransformComponent&) {
			// 部屋の範囲はワールド軸に沿い、中心の位置だけに親の変換を適用する。
			const auto world = SCENE::GetWorldMatrix(entities, id);
			regions.push_back({ id, { world.m[3][0], world.m[3][1], world.m[3][2] },
				room.halfExtents, room.cameraOffset, room.cameraEnabled });
		});
	return regions;
}
