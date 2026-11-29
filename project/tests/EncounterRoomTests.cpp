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
	room.movePlayerOnEntry = true;
	room.playerEntryTargetOffset = { 2.0f, 0.0f, 0.0f };
	room.playerEntryMoveSpeed = 1.0f;

	// 入室中は入力ロックと扉の閉鎖が先に始まり、敵の射撃タイマーは進まない。
	GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
	assert(room.entryInputLocked && !room.combatStarted);
	assert(GAMESYSTEM::HasGameSpecificInputLock(entities));
	GAMESYSTEM::UpdateCinematicInputLocks(*systems.sceneManager);
	assert(entities.GetComponent<SCENE::CinematicBarsComponent>(playerId).gameInputLocked);
	assert(entities.GetComponent<COMPONENTS::PhysicsComponent>(playerId).velocity.LengthSq() == 0.0f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(playerId).transform.translate.x - 0.25f) < 1.0e-4f);
	assert(entities.GetComponent<SCENE::TransformComponent>(doorId).transform.translate.y < 4.0f);
	GAMESYSTEM::ShootingEnemySystem(systems, resources, 0.25f);
	assert(entities.GetComponent<STG::EnemyAIComponent>(enemyId).shotTimer == 1.0f);
	GAMESYSTEM::PhysicsComponentSystem(systems, resources, 0.25f);
	assert(entities.GetComponent<SCENE::TransformComponent>(enemyId).transform.translate.x == 20.0f);
	for (int i = 0; i < 7; ++i) GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.25f);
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
	sphere.radius = 0.5f; sphere.mask = 0;
	const auto wall = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(wall).transform.translate = { 11.5f, 0.0f, 0.0f };
	entities.AddDefaultComponent<SCENE::AABBColliderComponent>(wall);
	const auto secondRoomId = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(secondRoomId).transform.translate = { 10.0f, 0.0f, 0.0f };
	auto& secondRoom = entities.AddDefaultComponent<STG::EncounterRoomComponent>(secondRoomId);
	secondRoom.player.uuid = secondPlayerUuid;
	secondRoom.movePlayerOnEntry = true;
	secondRoom.playerEntryTargetOffset = { 4.0f, 0.0f, 0.0f };
	secondRoom.playerEntryMoveSpeed = 1.0f;
	for (int i = 0; i < 10; ++i) GAMESYSTEM::EncounterRoomSystem(systems, resources, 0.5f);
	assert(secondRoom.entryInputLocked && !secondRoom.combatStarted);
	assert(entities.GetComponent<SCENE::TransformComponent>(secondPlayer).transform.translate.x < 11.0f);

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
}
