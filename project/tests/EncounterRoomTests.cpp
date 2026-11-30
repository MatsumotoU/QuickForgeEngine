#include "game/shooting/systems/ShootingSystem.h"
#include "game/shooting/components/EncounterRoomComponent.h"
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
	registry->RegisterComponent<STG::EncounterRoomComponent>("EncounterRoomComponent");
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
	auto& room = entities.AddDefaultComponent<STG::EncounterRoomComponent>(roomId);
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
	auto& secondRoom = entities.AddDefaultComponent<STG::EncounterRoomComponent>(secondRoomId);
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
	auto& legacy = entities.AddDefaultComponent<STG::EncounterRoomComponent>(legacyRoomId);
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
	auto& instantRoom = entities.AddDefaultComponent<STG::EncounterRoomComponent>(instantRoomId);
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
	auto& earlyRoom = entities.AddDefaultComponent<STG::EncounterRoomComponent>(earlyRoomId);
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
}
