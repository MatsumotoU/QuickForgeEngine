#include "game/shooting/combat/DamageMotionComponent.h"
#include "game/shooting/combat/StatusComponent.h"
#include "game/shooting/enemy/EnemyAttackComponent.h"
#include "game/shooting/room/RoomComponent.h"
#include "game/shooting/enemy/EnemySystem.h"
#include "game/shooting/combat/RicochetCombatSystem.h"
#include "game/shooting/SlimeShotGame.h"
#include "framework/application/WindowsEngineFramework.h"
#include "components/AllComponent.h"
#include "ecs/entity/EntityManager.h"
#include "framework/scene/SceneCoreFramework.h"
#include "framework/assets/AssetsCoreFramework.h"

#include <cassert>
#include <cmath>
#include <memory>

int main() {
	using namespace QFE;
	auto registry = std::make_shared<StaticComponentRegistry>();
	registry->RegisterComponent<SCENE::ObjectInfoComponent>("ObjectInfoComponent");
	registry->RegisterComponent<SCENE::CameraComponent>("CameraComponent");
	registry->RegisterComponent<SCENE::TransformComponent>("TransformComponent");
	registry->RegisterComponent<SCENE::ModelRenderComponent>("ModelRenderComponent");
	registry->RegisterComponent<SCENE::MaterialComponent>("MaterialComponent");
	registry->RegisterComponent<SCENE::ShaderComponent>("ShaderComponent");
	registry->RegisterComponent<SCENE::SphereColliderComponent>("SphereColliderComponent");
	registry->RegisterComponent<SCENE::OBBColliderComponent>("OBBColliderComponent");
	registry->RegisterComponent<SCENE::AABBColliderComponent>("AABBColliderComponent");
	registry->RegisterComponent<SCENE::DeathScreenComponent>("DeathScreenComponent");
	registry->RegisterComponent<STG::StatusComponent>("StatusComponent");
	registry->RegisterComponent<STG::DamageMotionComponent>("DamageMotionComponent");
	registry->RegisterComponent<STG::EnemyAttackComponent>("EnemyAttackComponent");
	registry->RegisterComponent<STG::EnemyBulletComponent>("EnemyBulletComponent");
	registry->RegisterComponent<STG::RoomComponent>("RoomComponent");
	registry->Freeze();
	FRAMEWORK::WindowsQuickForgeEngineSystems systems;
	systems.componentRegistry = registry;
	systems.sceneManager = std::make_unique<SCENE::SceneManager>(registry);
	FRAMEWORK::WindowsEngineResources resources;
	GAME::SlimeShotGame game(systems, resources);
	resources.assetDir = "game-projects/slime-shot/assets/";
	auto& entities = FRAMEWORK::GetSceneEntities(*systems.sceneManager);
	const uint32_t player = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(player).tags = { "Player" };
	entities.AddDefaultComponent<SCENE::TransformComponent>(player);
	entities.AddDefaultComponent<SCENE::MaterialComponent>(player);
	entities.AddDefaultComponent<SCENE::OBBColliderComponent>(player);
	entities.AddDefaultComponent<SCENE::DeathScreenComponent>(player);
	entities.AddDefaultComponent<STG::DamageMotionComponent>(player);
	entities.AddDefaultComponent<STG::StatusComponent>(player).health = 5;
	const uint32_t enemy = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(enemy).tags = { "Enemy" };
	entities.AddDefaultComponent<SCENE::TransformComponent>(enemy).transform.translate = { 4.0f, 0.0f, 0.0f };
	entities.AddDefaultComponent<SCENE::ModelRenderComponent>(enemy).modelName = "Primitive/Sphere";
	entities.AddDefaultComponent<STG::StatusComponent>(enemy).attackPower = 9;
	entities.AddDefaultComponent<STG::EnemyAttackComponent>(enemy).shotInterval = 0.5f;
	const uint32_t roomId = entities.CreateEntity();
	auto& room = entities.AddDefaultComponent<STG::RoomComponent>(roomId);
	room.roomType = "Enemy";
	room.enemyIds.push_back(enemy);

	// 戦闘開始前は発射せず、開始後は指定間隔でプレイヤーへ発射する。
	GAMESYSTEM::EnemyAttackSystem(systems, resources, 0.5f);
	assert(!entities.GetComponent<STG::EnemyAttackComponent>(enemy).shotTimer);
	room.combatStarted = true;
	GAMESYSTEM::EnemyAttackSystem(systems, resources, 0.25f);
	uint32_t bulletId = UINT32_MAX;
	entities.Each<STG::EnemyBulletComponent>([&](uint32_t id, STG::EnemyBulletComponent&) { bulletId = id; });
	assert(bulletId == UINT32_MAX);
	GAMESYSTEM::EnemyAttackSystem(systems, resources, 0.25f);
	entities.Each<STG::EnemyBulletComponent>([&](uint32_t id, STG::EnemyBulletComponent&) { bulletId = id; });
	assert(bulletId != UINT32_MAX);
	assert(entities.GetComponent<STG::EnemyBulletComponent>(bulletId).ownerId == enemy);
	assert(entities.GetComponent<STG::EnemyBulletComponent>(bulletId).direction.x < 0.0f);
	entities.GetComponent<STG::EnemyBulletComponent>(bulletId).attackPower = 2;
	entities.GetComponent<STG::EnemyAttackComponent>(enemy).enabled = false;
	GAMESYSTEM::EnemyAttackSystem(systems, resources, 0.5f);
	// 敵の攻撃力 9 ではなく、弾自身の攻撃力 2 を使う。
	assert(entities.GetComponent<STG::StatusComponent>(player).health == 3);
	assert(entities.GetComponent<STG::DamageMotionComponent>(player).active);
	entities.EndFrame();
	assert(!entities.IsActiveEntity(bulletId));

	// 最後の弾は削除せず、原因と発射元を死亡画面に記録する。
	entities.GetComponent<STG::StatusComponent>(player).health = 1;
	auto& attack = entities.GetComponent<STG::EnemyAttackComponent>(enemy);
	attack.enabled = true; attack.shotTimer = 0.0f;
	GAMESYSTEM::EnemyAttackSystem(systems, resources, 0.5f);
	attack.enabled = false;
	bulletId = UINT32_MAX;
	entities.Each<STG::EnemyBulletComponent>([&](uint32_t id, STG::EnemyBulletComponent&) { bulletId = id; });
	assert(bulletId != UINT32_MAX);
	GAMESYSTEM::EnemyAttackSystem(systems, resources, 0.2f);
	const auto& death = entities.GetComponent<SCENE::DeathScreenComponent>(player);
	assert(death.active && death.playerId == player && death.causeId == bulletId && death.attackerId == enemy);
	assert(FRAMEWORK::HasActiveDeathScreen(*systems.sceneManager));
	// 死亡したフレームから投影に 30 度を使い、元のカメラ設定は維持する。
	const uint32_t cameraId = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(cameraId);
	auto& camera = entities.AddDefaultComponent<SCENE::CameraComponent>(cameraId);
	camera.isMainCamera = true;
	camera.fovY_ = 0.45f;
	FRAMEWORK::UpdateMainCamera(*systems.sceneManager);
	assert(std::abs(camera.projectionMatrix.m[1][1] - 1.0f / std::tan(0.52359878f * 0.5f)) < 0.001f);
	assert(camera.fovY_ == 0.45f);
	assert(entities.IsActiveEntity(bulletId));
	assert(entities.GetComponent<STG::StatusComponent>(player).health == 0);
	// 最後の被弾による短いモーションも、死亡直後からスローの時間で進む。
	const float initialScale = FRAMEWORK::GetDeathScreenTimeScale(*systems.sceneManager);
	assert(std::abs(initialScale - 0.25f) < 0.0001f);
	game.UpdateGame(0.1f * initialScale);
	assert(std::abs(entities.GetComponent<STG::DamageMotionComponent>(player).elapsed - 0.025f) < 0.0001f);
	const auto finalBulletPosition = entities.GetComponent<SCENE::TransformComponent>(bulletId).transform.translate;
	const float finalShotTimer = entities.GetComponent<STG::EnemyAttackComponent>(enemy).shotTimer;
	game.UpdateGame(1.0f);
	// 死亡後の弾は保持したまま動き、再発射や追加ダメージは起こさない。
	assert(!(entities.GetComponent<SCENE::TransformComponent>(bulletId).transform.translate == finalBulletPosition));
	assert(entities.GetComponent<STG::StatusComponent>(player).health == 0);
	assert(entities.GetComponent<STG::EnemyAttackComponent>(enemy).shotTimer == finalShotTimer);

	// 接触による死亡も原因と攻撃元の両方に敵を記録する。
	entities.RemoveEntity(bulletId);
	entities.EndFrame();
	entities.GetComponent<SCENE::DeathScreenComponent>(player).active = false;
	entities.GetComponent<STG::StatusComponent>(player).health = 1;
	assert(GAMESYSTEM::ApplyPlayerDamage(entities, player, 1, enemy, enemy));
	assert(entities.GetComponent<SCENE::DeathScreenComponent>(player).causeId == enemy);
	assert(entities.GetComponent<SCENE::DeathScreenComponent>(player).attackerId == enemy);

	// 発射元が先に倒れても、最後の姿を死亡画面に表示できる。
	entities.GetComponent<SCENE::DeathScreenComponent>(player).active = false;
	entities.GetComponent<STG::StatusComponent>(player).health = 1;
	const uint32_t lateBullet = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(lateBullet).transform.translate = { 3.0f, 0.0f, 0.0f };
	auto& sphere = entities.AddDefaultComponent<SCENE::SphereColliderComponent>(lateBullet);
	sphere.radius = 0.25f; sphere.mask = 0;
	auto& projectile = entities.AddDefaultComponent<STG::EnemyBulletComponent>(lateBullet);
	projectile.ownerId = enemy; projectile.direction = { -1.0f, 0.0f, 0.0f };
	GAMESYSTEM::EnemyAttackSystem(systems, resources, 0.01f);
	entities.RemoveEntity(enemy);
	entities.EndFrame();
	GAMESYSTEM::EnemyAttackSystem(systems, resources, 1.0f);
	const auto& laterDeath = entities.GetComponent<SCENE::DeathScreenComponent>(player);
	assert(laterDeath.active && laterDeath.causeId == lateBullet);
	assert(laterDeath.attackerId != enemy && entities.IsActiveEntity(laterDeath.attackerId));
	assert(entities.HasComponent<SCENE::ModelRenderComponent>(laterDeath.attackerId));

	// 壁がプレイヤーより手前にある場合は壁で弾を消し、ダメージを与えない。
	entities.GetComponent<SCENE::DeathScreenComponent>(player).active = false;
	entities.GetComponent<STG::StatusComponent>(player).health = 3;
	entities.RemoveEntity(lateBullet);
	entities.EndFrame();
	const uint32_t wall = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(wall).transform.translate = { 2.0f, 0.0f, 0.0f };
	entities.AddDefaultComponent<SCENE::AABBColliderComponent>(wall).halfExtents = { 0.1f, 1.0f, 1.0f };
	const uint32_t blockedBullet = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(blockedBullet).transform.translate = { 4.0f, 0.0f, 0.0f };
	auto& blockedSphere = entities.AddDefaultComponent<SCENE::SphereColliderComponent>(blockedBullet);
	blockedSphere.radius = 0.25f; blockedSphere.mask = 0;
	auto& blocked = entities.AddDefaultComponent<STG::EnemyBulletComponent>(blockedBullet);
	blocked.speed = 10.0f; blocked.direction = { -1.0f, 0.0f, 0.0f };
	GAMESYSTEM::EnemyAttackSystem(systems, resources, 0.5f);
	assert(entities.GetComponent<STG::StatusComponent>(player).health == 3);
	entities.EndFrame();
	assert(!entities.IsActiveEntity(blockedBullet));

	// 敵弾とプレイヤーの組み合わせを無効にすると、掃引判定でも通過する。
	entities.RemoveEntity(wall);
	entities.EndFrame();
	resources.collisionGroups.ignoredPairs = { { "EnemyProjectile", "Player" } };
	entities.GetComponent<SCENE::OBBColliderComponent>(player).collisionGroup = "Player";
	const uint32_t filteredBullet = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(filteredBullet).transform.translate = { 2.0f, 0.0f, 0.0f };
	auto& filteredCollider = entities.AddDefaultComponent<SCENE::SphereColliderComponent>(filteredBullet);
	filteredCollider.radius = 0.25f; filteredCollider.collisionGroup = "EnemyProjectile";
	auto& filtered = entities.AddDefaultComponent<STG::EnemyBulletComponent>(filteredBullet);
	filtered.speed = 10.0f; filtered.direction = { -1.0f, 0.0f, 0.0f }; filtered.attackPower = 1;
	GAMESYSTEM::EnemyAttackSystem(systems, resources, 0.5f);
	assert(entities.IsActiveEntity(filteredBullet));
	assert(entities.GetComponent<SCENE::TransformComponent>(filteredBullet).transform.translate.x < 0.0f);
	assert(entities.GetComponent<STG::StatusComponent>(player).health == 3);
	resources.collisionGroups.ignoredPairs.clear();
	entities.GetComponent<SCENE::TransformComponent>(filteredBullet).transform.translate = { 2.0f, 0.0f, 0.0f };
	GAMESYSTEM::EnemyAttackSystem(systems, resources, 0.5f);
	assert(entities.GetComponent<STG::StatusComponent>(player).health == 2);
	entities.EndFrame();
	assert(!entities.IsActiveEntity(filteredBullet));

	// 別のイベントなどで HP が 0 になった場合も、次の更新で死亡画面へ移る。
	entities.GetComponent<STG::StatusComponent>(player).health = 0;
	GAMESYSTEM::UpdateDamageMotions(systems, 1.0f);
	game.UpdateGame(0.016f);
	assert(entities.GetComponent<SCENE::DeathScreenComponent>(player).active);
	assert(entities.GetComponent<SCENE::DeathScreenComponent>(player).playerId == player);

	// ゲーム時間が遅くなっても実時間で完了し、黒を描くフレームの後でタイトルへ移る。
	FRAMEWORK::ASSETS::SetProjectRoot("game-projects/slime-shot");
	const auto subScene = systems.sceneManager->LoadSubScene("TestRoom", "game-projects/slime-shot/assets/scenes/DefaultScene.scene");
	assert(subScene != SCENE::InvalidSceneId);
	bool sceneChanged = false;
	const float halfwayScale = FRAMEWORK::UpdateDeathScreen(*systems.sceneManager, 1.25f, sceneChanged);
	assert(!sceneChanged && halfwayScale > 0.1f && halfwayScale < 1.0f);
	FRAMEWORK::UpdateDeathScreen(*systems.sceneManager, 1.25f, sceneChanged);
	assert(!sceneChanged);
	FRAMEWORK::UpdateDeathScreen(*systems.sceneManager, 0.016f, sceneChanged);
	assert(sceneChanged && !FRAMEWORK::HasActiveDeathScreen(*systems.sceneManager));
	assert(systems.sceneManager->GetSceneEntityManager(subScene) == nullptr);
	assert(FRAMEWORK::GetScenePath(*systems.sceneManager).find("TitleScene.scene") != std::string::npos);
}
