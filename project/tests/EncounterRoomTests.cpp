#include "game/shooting/systems/ShootingSystem.h"
#include "game/shooting/components/RoomComponent.h"
#include "game/shooting/ShootingComponentRegistration.h"
#include "game/shooting/ShootingGameModule.h"
#include "components/RoomCameraComponent.h"
#include "components/MovieComponent.h"
#include "game/shooting/components/EnemyAIComponent.h"
#include "game/shooting/components/ShootingPlayerComponent.h"
#include "components/ObjectInfoComponent.h"
#include "components/TransformComponent.h"
#include "components/PhysicsComponent.h"
#include "components/InputControlComponent.h"
#include "components/CinematicBarsComponent.h"
#include "components/SphereColliderComponent.h"
#include "components/AABBColliderComponent.h"
#include "ecs/entity/EntityManager.h"
#include "framework/application/WindowsEngineFramework.h"
#include "framework/scene/SceneCoreFramework.h"

#include <cassert>
#include <cmath>
#include <memory>

int main() {
	using namespace QFE;
	auto registry = std::make_shared<StaticComponentRegistry>();
	registry->RegisterComponent<SCENE::ObjectInfoComponent>("ObjectInfoComponent");
	registry->RegisterComponent<SCENE::TransformComponent>("TransformComponent");
	registry->RegisterComponent<COMPONENTS::PhysicsComponent>("PhysicsComponent");
	registry->RegisterComponent<COMPONENTS::InputControlComponent>("InputControlComponent");
	registry->RegisterComponent<SCENE::CinematicBarsComponent>("CinematicBarsComponent");
	registry->RegisterComponent<SCENE::SphereColliderComponent>("SphereColliderComponent");
	registry->RegisterComponent<SCENE::AABBColliderComponent>("AABBColliderComponent");
	GAME::RegisterRoomComponent(*registry);
	registry->RegisterComponent<SCENE::RoomCameraComponent>("RoomCameraComponent");
	registry->RegisterComponent<SCENE::MovieComponent>("MovieComponent");
	registry->RegisterComponent<STG::EnemyAIComponent>("EnemyAIComponent");
	registry->RegisterComponent<STG::ShootingPlayerComponent>("ShootingPlayerComponent");
	registry->Freeze();
	FRAMEWORK::WindowsQuickForgeEngineSystems systems;
	systems.componentRegistry = registry;
	systems.sceneManager = std::make_unique<SCENE::SceneManager>(registry);
	FRAMEWORK::WindowsEngineResources resources;
	auto& entities = FRAMEWORK::GetSceneEntities(*systems.sceneManager);
	const auto playerId = entities.CreateEntity();
	const auto playerUuid = entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(playerId).uuid;
	entities.AddDefaultComponent<SCENE::TransformComponent>(playerId);
	entities.AddDefaultComponent<SCENE::CinematicBarsComponent>(playerId);
	auto& inputControl = entities.AddDefaultComponent<COMPONENTS::InputControlComponent>(playerId);
	inputControl.inputEnabled = false;
	inputControl.affectAllActions = false;
	assert(!FRAMEWORK::HasBlockedGameInput(*systems.sceneManager));
	inputControl.actions = { "Shot" };
	assert(FRAMEWORK::HasBlockedGameInput(*systems.sceneManager));
	entities.AddDefaultComponent<COMPONENTS::PhysicsComponent>(playerId).velocity = { 5.0f, 0.0f, 0.0f };
	const auto enemyId = entities.CreateEntity();
	const auto enemyUuid = entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(enemyId).uuid;
	entities.AddDefaultComponent<SCENE::TransformComponent>(enemyId).transform.translate = { 20.0f, 0.0f, 0.0f };
	entities.AddDefaultComponent<COMPONENTS::PhysicsComponent>(enemyId).velocity = { 1.0f, 0.0f, 0.0f };
	entities.AddDefaultComponent<STG::EnemyAIComponent>(enemyId).shotTimer = 1.0f;
	const auto doorId = entities.CreateEntity();
	const auto doorUuid = entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(doorId).uuid;
	entities.AddDefaultComponent<SCENE::TransformComponent>(doorId);
	const auto roomId = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(roomId);
	auto& room = entities.AddDefaultComponent<STG::RoomComponent>(roomId);
	room.roomType = "Enemy";
	room.player.uuid = playerUuid;
	room.enemies.push_back({ { enemyUuid } });
	room.doors.push_back({ { doorUuid }, { 0.0f, 4.0f, 0.0f } });
	room.doorCloseDelay = 0.5f;
	room.doorOpenDuration = 1.0f;
	room.movePlayerOnEntry = true;
	room.playerEntryTargetOffset = { 2.0f, 0.0f, 0.0f };
	room.playerEntryMoveDuration = 2.0f;

	// 扉の待機中も入力ロックとプレイヤーの移動は始まり、敵の射撃タイマーは進まない。
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(room.entryInputLocked && !room.combatStarted);
	assert(GAMESYSTEM::HasGameSpecificInputLock(entities));
	GAMESYSTEM::UpdateCinematicInputLocks(*systems.sceneManager);
	assert(entities.GetComponent<SCENE::CinematicBarsComponent>(playerId).gameInputLocked);
	assert(entities.GetComponent<COMPONENTS::PhysicsComponent>(playerId).velocity.LengthSq() == 0.0f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(playerId).transform.translate.x - 0.0625f) < 1.0e-4f);
	assert(entities.GetComponent<SCENE::TransformComponent>(doorId).transform.translate.y == 4.0f);
	GAMESYSTEM::ShootingEnemySystem(systems, resources, 0.25f);
	assert(entities.GetComponent<STG::EnemyAIComponent>(enemyId).shotTimer == 1.0f);
	GAMESYSTEM::PhysicsComponentSystem(systems, resources, 0.25f);
	assert(entities.GetComponent<SCENE::TransformComponent>(enemyId).transform.translate.x == 20.0f);
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(entities.GetComponent<SCENE::TransformComponent>(doorId).transform.translate.y == 4.0f);
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(doorId).transform.translate.y - 2.0f) < 1.0e-4f);
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(playerId).transform.translate.x - 1.0f) < 1.0e-4f);
	for (int i = 0; i < 4; ++i) GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(room.combatStarted && room.entryInputLocked);
	GAMESYSTEM::PhysicsComponentSystem(systems, resources, 0.25f);
	assert(entities.GetComponent<SCENE::TransformComponent>(enemyId).transform.translate.x > 20.0f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(playerId).transform.translate.x - 2.0f) < 1.0e-4f);
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(!room.entryInputLocked && !room.cleared);
	assert(!GAMESYSTEM::HasGameSpecificInputLock(entities));
	GAMESYSTEM::UpdateCinematicInputLocks(*systems.sceneManager);
	assert(!entities.GetComponent<SCENE::CinematicBarsComponent>(playerId).gameInputLocked);
	assert(!entities.GetComponent<COMPONENTS::InputControlComponent>(playerId).inputEnabled);
	entities.RemoveEntity(enemyId);
	entities.EndFrame();
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(room.cleared);
	assert(entities.GetComponent<SCENE::TransformComponent>(doorId).transform.translate.y == 0.0f);
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(doorId).transform.translate.y - 0.5f) < 1.0e-4f);
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(doorId).transform.translate.y - 2.0f) < 1.0e-4f);
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.5f);
	assert(entities.GetComponent<SCENE::TransformComponent>(doorId).transform.translate.y == 4.0f);
	inputControl.inputEnabled = true;
	assert(!FRAMEWORK::HasBlockedGameInput(*systems.sceneManager));
	auto& shootingPlayer = entities.AddDefaultComponent<STG::ShootingPlayerComponent>(playerId);
	shootingPlayer.inputEnabled = false;
	assert(GAMESYSTEM::HasGameSpecificInputLock(entities));
	GAMESYSTEM::UpdateCinematicInputLocks(*systems.sceneManager);
	assert(entities.GetComponent<SCENE::CinematicBarsComponent>(playerId).gameInputLocked);
	shootingPlayer.inputEnabled = true;
	assert(!GAMESYSTEM::HasGameSpecificInputLock(entities));
	GAMESYSTEM::UpdateCinematicInputLocks(*systems.sceneManager);
	assert(!entities.GetComponent<SCENE::CinematicBarsComponent>(playerId).gameInputLocked);

	// 壁が経路を塞ぐ場合はすり抜けず、到着前に戦闘を開始しない。
	const auto secondPlayer = entities.CreateEntity();
	const auto secondPlayerUuid = entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(secondPlayer).uuid;
	entities.AddDefaultComponent<SCENE::TransformComponent>(secondPlayer).transform.translate = { 10.0f, 0.0f, 0.0f };
	auto& sphere = entities.AddDefaultComponent<SCENE::SphereColliderComponent>(secondPlayer);
	sphere.radius = 0.5f; sphere.mask = 0; sphere.collisionGroup = "Player";
	const auto wall = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(wall).transform.translate = { 11.5f, 0.0f, 0.0f };
	entities.AddDefaultComponent<SCENE::AABBColliderComponent>(wall).collisionGroup = "Wall";
	const auto secondRoomId = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(secondRoomId).transform.translate = { 10.0f, 0.0f, 0.0f };
	auto& secondRoom = entities.AddDefaultComponent<STG::RoomComponent>(secondRoomId);
	secondRoom.roomType = "Enemy";
	secondRoom.player.uuid = secondPlayerUuid;
	secondRoom.movePlayerOnEntry = true;
	secondRoom.playerEntryTargetOffset = { 4.0f, 0.0f, 0.0f };
	secondRoom.playerEntryMoveDuration = 4.0f;
	for (int i = 0; i < 10; ++i) GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.5f);
	assert(secondRoom.entryInputLocked && !secondRoom.combatStarted);
	assert(entities.GetComponent<SCENE::TransformComponent>(secondPlayer).transform.translate.x < 11.0f);
	const float blockedPosition = entities.GetComponent<SCENE::TransformComponent>(secondPlayer).transform.translate.x;
	const float blockedElapsed = secondRoom.playerEntryElapsed;
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.5f);
	assert(secondRoom.playerEntryElapsed == blockedElapsed);
	// グループの組み合わせを無効にすると、壁を残したまま移動を再開する。
	resources.collisionGroups.ignoredPairs = { { "Player", "Wall" } };
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.5f);
	const float resumedPosition = entities.GetComponent<SCENE::TransformComponent>(secondPlayer).transform.translate.x;
	assert(resumedPosition > blockedPosition && resumedPosition < 14.0f);
	for (int i = 0; i < 10 && !secondRoom.combatStarted; ++i) GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.5f);
	assert(secondRoom.combatStarted);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(secondPlayer).transform.translate.x - 14.0f) < 1.0e-4f);
	resources.collisionGroups.ignoredPairs.clear();
	entities.RemoveEntity(wall);
	entities.EndFrame();

	// 追加設定がオフの旧部屋では自動移動や入力ロックを挟まない。
	const auto legacyPlayer = entities.CreateEntity();
	const auto legacyUuid = entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(legacyPlayer).uuid;
	entities.AddDefaultComponent<SCENE::TransformComponent>(legacyPlayer).transform.translate = { -20.0f, 0.0f, 0.0f };
	const auto legacyRoomId = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(legacyRoomId).transform.translate = { -20.0f, 0.0f, 0.0f };
	auto& legacy = entities.AddDefaultComponent<STG::RoomComponent>(legacyRoomId);
	legacy.roomType = "Enemy";
	legacy.player.uuid = legacyUuid;
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(legacy.started && legacy.combatStarted && legacy.cleared && !legacy.entryInputLocked);
	assert(entities.GetComponent<SCENE::TransformComponent>(legacyPlayer).transform.translate.x == -20.0f);

	// 閉鎖時間が 0 でも、待機が終わるまでは開いたままにする。
	const auto instantPlayer = entities.CreateEntity();
	const auto instantPlayerUuid = entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(instantPlayer).uuid;
	entities.AddDefaultComponent<SCENE::TransformComponent>(instantPlayer).transform.translate = { -40.0f, 0.0f, 0.0f };
	const auto instantEnemy = entities.CreateEntity();
	const auto instantEnemyUuid = entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(instantEnemy).uuid;
	const auto instantDoor = entities.CreateEntity();
	const auto instantDoorUuid = entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(instantDoor).uuid;
	entities.AddDefaultComponent<SCENE::TransformComponent>(instantDoor);
	const auto instantRoomId = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(instantRoomId).transform.translate = { -40.0f, 0.0f, 0.0f };
	auto& instantRoom = entities.AddDefaultComponent<STG::RoomComponent>(instantRoomId);
	instantRoom.roomType = "Enemy";
	instantRoom.player.uuid = instantPlayerUuid;
	instantRoom.enemies.push_back({ { instantEnemyUuid } });
	instantRoom.doors.push_back({ { instantDoorUuid }, { 0.0f, 4.0f, 0.0f } });
	instantRoom.doorCloseDelay = 0.5f;
	instantRoom.doorCloseDuration = 0.0f;
	instantRoom.doorOpenDuration = 0.0f;
	instantRoom.movePlayerOnEntry = true;
	instantRoom.playerEntryTargetOffset = { 1.0f, 0.0f, 0.0f };
	instantRoom.playerEntryMoveDuration = 0.0f;
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(entities.GetComponent<SCENE::TransformComponent>(instantPlayer).transform.translate.x == -39.0f);
	assert(entities.GetComponent<SCENE::TransformComponent>(instantDoor).transform.translate.y == 4.0f);
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(entities.GetComponent<SCENE::TransformComponent>(instantDoor).transform.translate.y == 0.0f);
	entities.RemoveEntity(instantEnemy);
	entities.EndFrame();
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.0f);
	assert(instantRoom.cleared && entities.GetComponent<SCENE::TransformComponent>(instantDoor).transform.translate.y == 4.0f);

	// 閉じる途中に全滅しても、その位置から開き始めて途中で飛ばない。
	const auto earlyPlayer = entities.CreateEntity();
	const auto earlyPlayerUuid = entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(earlyPlayer).uuid;
	entities.AddDefaultComponent<SCENE::TransformComponent>(earlyPlayer).transform.translate = { -60.0f, 0.0f, 0.0f };
	const auto earlyEnemy = entities.CreateEntity();
	const auto earlyEnemyUuid = entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(earlyEnemy).uuid;
	const auto earlyDoor = entities.CreateEntity();
	const auto earlyDoorUuid = entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(earlyDoor).uuid;
	entities.AddDefaultComponent<SCENE::TransformComponent>(earlyDoor);
	const auto earlyRoomId = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(earlyRoomId).transform.translate = { -60.0f, 0.0f, 0.0f };
	auto& earlyRoom = entities.AddDefaultComponent<STG::RoomComponent>(earlyRoomId);
	earlyRoom.roomType = "Enemy";
	earlyRoom.player.uuid = earlyPlayerUuid;
	earlyRoom.enemies.push_back({ { earlyEnemyUuid } });
	earlyRoom.doors.push_back({ { earlyDoorUuid }, { 0.0f, 4.0f, 0.0f } });
	earlyRoom.doorCloseDuration = 2.0f;
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.5f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(earlyDoor).transform.translate.y - 3.5f) < 1.0e-4f);
	entities.RemoveEntity(earlyEnemy);
	entities.EndFrame();
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.0f);
	assert(earlyRoom.cleared && std::abs(entities.GetComponent<SCENE::TransformComponent>(earlyDoor).transform.translate.y - 3.5f) < 1.0e-4f);
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(earlyDoor).transform.translate.y - 3.75f) < 1.0e-4f);
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(entities.GetComponent<SCENE::TransformComponent>(earlyDoor).transform.translate.y == 4.0f);

	// 旧形式の範囲が両方あれば旧カメラ範囲を使い、新形式では一つの範囲だけを保存する。
	const auto migratedId = entities.CreateEntity();
	entities.DeserializeEntityComponents(migratedId, {
		{ "CameraRoomComponent", { { "halfExtents", { { "x", 10.0f }, { "y", 11.0f }, { "z", 12.0f } } } } },
		{ "EncounterRoomComponent", { { "halfExtents", { { "x", 3.0f }, { "y", 4.0f }, { "z", 5.0f } } } } },
	});
	const auto& migrated = entities.GetComponent<STG::RoomComponent>(migratedId);
	assert(migrated.roomType == "Enemy" && migrated.cameraEnabled && migrated.IsEncounterEnabled());
	assert(migrated.halfExtents.x == 10.0f);
	const auto saved = entities.SerializeEntityComponents(migratedId);
	assert(saved.size() == 1 && saved.contains("RoomComponent"));
	assert(saved["RoomComponent"].contains("halfExtents"));
	assert(!saved["RoomComponent"].contains("cameraHalfExtents") && !saved["RoomComponent"].contains("encounterHalfExtents"));

	const auto splitRoomId = entities.CreateEntity();
	entities.DeserializeEntityComponents(splitRoomId, {
		{ "RoomComponent", {
			{ "cameraEnabled", false },
			{ "cameraHalfExtents", { { "x", 10.0f }, { "y", 11.0f }, { "z", 12.0f } } },
			{ "encounterHalfExtents", { { "x", 3.0f }, { "y", 4.0f }, { "z", 5.0f } } },
		} },
	});
	assert(entities.GetComponent<STG::RoomComponent>(splitRoomId).halfExtents.x == 3.0f);

	// カメラ設定だけの旧形式は空部屋になり、追従カメラの切り替えに引き続き使える。
	const auto emptyRoomId = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(emptyRoomId).transform.translate.x = 100.0f;
	entities.DeserializeEntityComponents(emptyRoomId, {
		{ "CameraRoomComponent", { { "cameraOffset", { { "x", 2.0f }, { "y", 8.0f }, { "z", -4.0f } } } } },
	});
	const auto& emptyRoom = entities.GetComponent<STG::RoomComponent>(emptyRoomId);
	assert(emptyRoom.roomType == "Empty" && emptyRoom.cameraEnabled && !emptyRoom.IsEncounterEnabled());
	const auto cameraTargetId = entities.CreateEntity();
	const auto cameraTargetUuid = entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(cameraTargetId).uuid;
	entities.AddDefaultComponent<SCENE::TransformComponent>(cameraTargetId).transform.translate.x = 100.0f;
	const auto cameraId = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(cameraId).transform.rotate = { 0.9f, 0.0f, 0.15f };
	auto& camera = entities.AddDefaultComponent<SCENE::RoomCameraComponent>(cameraId);
	camera.target.uuid = cameraTargetUuid;
	FRAMEWORK::UpdateRoomCameras(entities, 10.0f, GAME::CollectRoomRegions(entities));
	assert(camera.currentRoom == emptyRoomId);
	{
		const auto& pose = entities.GetComponent<SCENE::TransformComponent>(cameraId).transform;
		auto& targetPosition = entities.GetComponent<SCENE::TransformComponent>(cameraTargetId).transform.translate;
		const auto regions = GAME::CollectRoomRegions(entities);
		const MATH::Vector3 roomCameraPosition{ 102.0f, 8.0f, -4.0f };
		const float maxFollowAngle = MATH::DegreesToRadians(6.0f);
		constexpr float tolerance = 1.0e-4f;
		assert((pose.translate - roomCameraPosition).LengthSq() < tolerance * tolerance);
		assert(std::abs(pose.rotate.x - 0.9f) < tolerance && std::abs(pose.rotate.y) < tolerance);

		// プレイヤーが動いた方向へ徐々に向き、追従しても位置と傾きは変わらない。
		targetPosition = { 106.0f, 0.0f, 5.0f };
		FRAMEWORK::UpdateRoomCameras(entities, 0.05f, regions);
		assert(pose.rotate.y > 0.0f && pose.rotate.y < maxFollowAngle);
		assert(pose.rotate.x < 0.9f && pose.rotate.x > 0.9f - maxFollowAngle);
		FRAMEWORK::UpdateRoomCameras(entities, 10.0f, regions);
		assert(std::abs(pose.rotate.y - maxFollowAngle) < tolerance);
		FRAMEWORK::UpdateRoomCameras(entities, 10.0f, regions);
		assert(std::abs(pose.rotate.y - maxFollowAngle) < tolerance);

		targetPosition = { 94.0f, 0.0f, -5.0f };
		FRAMEWORK::UpdateRoomCameras(entities, 10.0f, regions);
		assert(std::abs(pose.rotate.y + maxFollowAngle) < tolerance);
		targetPosition = { 130.0f, 0.0f, 0.0f };
		FRAMEWORK::UpdateRoomCameras(entities, 10.0f, regions);
		assert(camera.currentRoom == emptyRoomId);
		assert(std::abs(pose.rotate.x - 0.9f) < tolerance && std::abs(pose.rotate.y) < tolerance);
		assert(std::abs(pose.rotate.z - 0.15f) < tolerance);
		assert((pose.translate - roomCameraPosition).LengthSq() < tolerance * tolerance);
	}

	const auto bossRoomId = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(bossRoomId).transform.translate.x = 300.0f;
	const auto bossEnemy = entities.CreateEntity();
	const auto otherEnemy = entities.CreateEntity();
	const auto movieId = entities.CreateEntity();
	auto& movie = entities.AddDefaultComponent<SCENE::MovieComponent>(movieId);
	movie.playOnStart = false;
	auto& bossRoom = entities.AddDefaultComponent<STG::RoomComponent>(bossRoomId);
	bossRoom.enemies = {
		{ { entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(bossEnemy).uuid } },
		{ { entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(otherEnemy).uuid } },
	};
	bossRoom.halfExtents = { 1.0f, 2.0f, 3.0f };
	bossRoom.player.uuid = cameraTargetUuid;
	entities.GetComponent<SCENE::TransformComponent>(cameraTargetId).transform.translate.x = 301.0f;
	bossRoom.clearMovie.uuid = entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(movieId).uuid;
	// 参照を設定しても、空部屋では戦闘・ムービーを開始しない。
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(!bossRoom.started && !movie.request);

	bossRoom.roomType = "Boss";
	// 同じプレイヤーが境界を越えたフレームに、カメラと戦闘の両方が切り替わる。
	auto& playerPosition = entities.GetComponent<SCENE::TransformComponent>(cameraTargetId).transform.translate;
	playerPosition.x = 301.5f;
	FRAMEWORK::UpdateRoomCameras(entities, 0.25f, GAME::CollectRoomRegions(entities));
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(camera.currentRoom == emptyRoomId && !bossRoom.started);
	playerPosition.x = 301.0f;
	FRAMEWORK::UpdateRoomCameras(entities, 0.25f, GAME::CollectRoomRegions(entities));
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(camera.currentRoom == bossRoomId && bossRoom.started && !movie.request);
	entities.RemoveEntity(bossEnemy);
	entities.EndFrame();
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(!bossRoom.cleared && !movie.request);
	entities.RemoveEntity(otherEnemy);
	entities.EndFrame();
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(bossRoom.cleared && movie.request);
	// 既存のムービー更新が要求を消費し、終了後に同じ部屋から再送しない。
	FRAMEWORK::UpdateMovieComponents(systems, resources, 0.25f);
	assert(movie.playing && !movie.request);
	FRAMEWORK::UpdateMovieComponents(systems, resources, movie.duration);
	assert(movie.completed && !movie.playing);
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(!movie.request);
}
