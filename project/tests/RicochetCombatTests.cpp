#include "game/shooting/systems/ShootingSystem.h"
#include "game/shooting/components/AllShootingComponents.h"
#include "components/AllComponent.h"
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
	registry->RegisterComponent<SCENE::ModelRenderComponent>("ModelRenderComponent");
	registry->RegisterComponent<SCENE::MaterialComponent>("MaterialComponent");
	registry->RegisterComponent<SCENE::ShaderComponent>("ShaderComponent");
	registry->RegisterComponent<SCENE::SphereColliderComponent>("SphereColliderComponent");
	registry->RegisterComponent<SCENE::AABBColliderComponent>("AABBColliderComponent");
	registry->RegisterComponent<SCENE::OBBColliderComponent>("OBBColliderComponent");
	registry->RegisterComponent<SCENE::DeathScreenComponent>("DeathScreenComponent");
	registry->RegisterComponent<SCENE::CollisionTriggerComponent>("CollisionTriggerComponent");
	registry->RegisterComponent<COMPONENTS::PhysicsComponent>("PhysicsComponent");
	registry->RegisterComponent<STG::StatusComponent>("StatusComponent");
	registry->RegisterComponent<STG::EncounterRoomComponent>("EncounterRoomComponent");
	registry->RegisterComponent<STG::RicochetCombatComponent>("RicochetCombatComponent");
	registry->RegisterComponent<STG::RicochetBallComponent>("RicochetBallComponent");
	registry->RegisterComponent<STG::DamageMotionComponent>("DamageMotionComponent");
	registry->Freeze();
	FRAMEWORK::WindowsQuickForgeEngineSystems systems;
	systems.componentRegistry = registry;
	systems.sceneManager = std::make_unique<SCENE::SceneManager>(registry);
	auto& entities = FRAMEWORK::GetSceneEntities(*systems.sceneManager);

	const uint32_t player = entities.CreateEntity();
	const auto playerUuid = entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(player).uuid;
	entities.GetComponent<SCENE::ObjectInfoComponent>(player).tags = { "Player" };
	entities.AddDefaultComponent<SCENE::TransformComponent>(player);
	entities.AddDefaultComponent<SCENE::MaterialComponent>(player).albedoColor = { 0.2f, 0.7f, 0.3f, 1.0f };
	entities.AddDefaultComponent<STG::DamageMotionComponent>(player);
	entities.AddDefaultComponent<SCENE::OBBColliderComponent>(player);
	entities.AddDefaultComponent<COMPONENTS::PhysicsComponent>(player);
	auto& playerStatus = entities.AddDefaultComponent<STG::StatusComponent>(player);
	playerStatus.health = 10; playerStatus.attackPower = 1;
	entities.AddDefaultComponent<STG::RicochetCombatComponent>(player);
	const uint32_t enemy = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(enemy).tags = { "Enemy" };
	entities.AddDefaultComponent<SCENE::TransformComponent>(enemy).transform.translate = { 4.0f, 0.0f, 0.0f };
	auto& enemyCollider = entities.AddDefaultComponent<SCENE::SphereColliderComponent>(enemy);
	enemyCollider.radius = 0.5f; enemyCollider.mask = 0;
	auto& enemyStatus = entities.AddDefaultComponent<STG::StatusComponent>(enemy);
	enemyStatus.health = 3; enemyStatus.attackPower = 2;
	const uint32_t fartherEnemy = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(fartherEnemy).tags = { "Enemy" };
	entities.AddDefaultComponent<SCENE::TransformComponent>(fartherEnemy).transform.translate = { -7.0f, 0.0f, 0.0f };
	auto& fartherCollider = entities.AddDefaultComponent<SCENE::SphereColliderComponent>(fartherEnemy);
	fartherCollider.radius = 0.5f; fartherCollider.mask = 0;
	entities.AddDefaultComponent<STG::StatusComponent>(fartherEnemy);
	const uint32_t roomId = entities.CreateEntity();
	auto& room = entities.AddDefaultComponent<STG::EncounterRoomComponent>(roomId);
	room.player.uuid = playerUuid; room.combatStarted = true;
	room.enemyIds.push_back(fartherEnemy); room.enemyIds.push_back(enemy);

	// 球はプレイヤーから敵へ飛び、敵の HP を減らして反射する。
	GAMESYSTEM::RicochetCombatSystem(systems, 0.5f);
	uint32_t ballId = UINT32_MAX;
	entities.Each<STG::RicochetBallComponent>([&](uint32_t id, STG::RicochetBallComponent&) { ballId = id; });
	assert(ballId != UINT32_MAX);
	assert(entities.GetComponent<STG::StatusComponent>(enemy).health == 2);
	assert(entities.GetComponent<STG::RicochetBallComponent>(ballId).direction.x < 0.0f);

	// 球を正面に見ながら、見た目と当たり判定をイージングで広げる。
	entities.GetComponent<STG::RicochetBallComponent>(ballId).canReturn = false;
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.05f);
	assert(entities.GetComponent<STG::RicochetCombatComponent>(player).preparing);
	entities.GetComponent<STG::RicochetBallComponent>(ballId).canReturn = true;
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(player).transform.scale.x - 1.125f) < 1.0e-4f);
	assert(std::abs(entities.GetComponent<SCENE::OBBColliderComponent>(player).halfExtents.x - 0.5625f) < 1.0e-4f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(player).transform.rotate.y - 1.5707963f) < 1.0e-4f);
	// 球が境界を出入りしても、途中の幅から滑らかに反転する。
	entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate = { 10.0f, 0.0f, 0.0f };
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.025f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(player).transform.scale.x - 1.03125f) < 1.0e-4f);
	entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate = { 2.4f, 0.0f, 0.0f };
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.025f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(player).transform.scale.x - 1.125f) < 1.0e-4f);
	entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate = { 0.0f, 0.0f, 2.4f };
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.05f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(player).transform.scale.x - 1.5f) < 1.0e-4f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(player).transform.rotate.y) < 1.0e-4f);
	entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate = { 2.4f, 0.0f, 0.0f };
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.1f);

	// 帰ってきた球は自動で打ち返され、幅とコライダーが 2 倍になる。
	GAMESYSTEM::RicochetCombatSystem(systems, 0.2f);
	assert(entities.GetComponent<STG::RicochetBallComponent>(ballId).direction.x > 0.0f);
	assert(entities.GetComponent<STG::RicochetCombatComponent>(player).spinning);
	assert(entities.GetComponent<SCENE::TransformComponent>(player).transform.scale.x == 2.0f);
	assert(entities.GetComponent<SCENE::OBBColliderComponent>(player).halfExtents.x == 1.0f);
	// フレーム途中で打ち返した後の残り時間から加速を適用する。
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate.x - 2.55f) < 1.0e-4f);
	assert(std::abs(entities.GetComponent<STG::RicochetBallComponent>(ballId).hitSpeedRemaining - 0.9125f) < 1.0e-4f);
	// 加速中の再打ち返しは倍率を重ねず、持続時間を更新する。
	entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate = { 2.4f, 0.0f, 0.0f };
	entities.GetComponent<STG::RicochetBallComponent>(ballId).direction = { -1.0f, 0.0f, 0.0f };
	entities.GetComponent<STG::RicochetBallComponent>(ballId).canReturn = true;
	entities.GetComponent<STG::RicochetBallComponent>(ballId).hitSpeedRemaining = 0.1f;
	GAMESYSTEM::RicochetCombatSystem(systems, 0.1f);
	assert(std::abs(entities.GetComponent<STG::RicochetBallComponent>(ballId).hitSpeedRemaining - 0.975f) < 1.0e-4f);
	// 加速の終了がフレーム途中でも、残りの時間は通常速度で進む。
	entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate = { 0.0f, 0.0f, 10.0f };
	entities.GetComponent<STG::RicochetBallComponent>(ballId).direction = { 0.0f, 0.0f, 1.0f };
	entities.GetComponent<STG::RicochetBallComponent>(ballId).hitSpeedRemaining = 0.5f;
	GAMESYSTEM::RicochetCombatSystem(systems, 1.25f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate.z - 22.0f) < 1.0e-4f);
	assert(entities.GetComponent<STG::RicochetBallComponent>(ballId).hitSpeedRemaining == 0.0f);
	// 連続の打ち返しが回転終了の確認と重ならないよう、この間だけ球を止める。
	entities.GetComponent<STG::RicochetCombatComponent>(player).ballSpeed = 0.0f;
	entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate = { 10.0f, 0.0f, 0.0f };
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.1f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(player).transform.scale.x - 1.5f) < 1.0e-4f);
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.1f);
	GAMESYSTEM::RicochetCombatSystem(systems, 0.4f);
	assert(!entities.GetComponent<STG::RicochetCombatComponent>(player).spinning);
	assert(entities.GetComponent<SCENE::TransformComponent>(player).transform.scale.x == 1.0f);
	assert(entities.GetComponent<SCENE::OBBColliderComponent>(player).halfExtents.x == 0.5f);

	// 変形と打ち返しの距離は独立し、打点が左右逆なら回転方向も逆になる。
	entities.GetComponent<STG::RicochetCombatComponent>(player).deformationDistance = 0.5f;
	entities.GetComponent<STG::RicochetCombatComponent>(player).ballSpeed = 8.0f;
	entities.GetComponent<SCENE::TransformComponent>(enemy).transform.translate = { 0.0f, 0.0f, 4.0f };
	entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate = { 2.5f, 0.0f, 0.0f };
	entities.GetComponent<STG::RicochetBallComponent>(ballId).direction = { -1.0f, 0.0f, 0.0f };
	entities.GetComponent<STG::RicochetBallComponent>(ballId).canReturn = true;
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.1f);
	assert(!entities.GetComponent<STG::RicochetCombatComponent>(player).deformed);
	GAMESYSTEM::RicochetCombatSystem(systems, 0.2f);
	assert(entities.GetComponent<STG::RicochetCombatComponent>(player).spinning);
	assert(entities.GetComponent<STG::RicochetCombatComponent>(player).spinDirection == -1.0f);
	assert(!entities.GetComponent<STG::RicochetCombatComponent>(player).deformed);
	entities.GetComponent<STG::RicochetCombatComponent>(player).ballSpeed = 0.0f;
	GAMESYSTEM::RicochetCombatSystem(systems, 0.4f);
	entities.GetComponent<STG::RicochetCombatComponent>(player).ballSpeed = 8.0f;
	entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate = { -2.5f, 0.0f, 0.0f };
	entities.GetComponent<STG::RicochetBallComponent>(ballId).direction = { 1.0f, 0.0f, 0.0f };
	entities.GetComponent<STG::RicochetBallComponent>(ballId).canReturn = true;
	GAMESYSTEM::RicochetCombatSystem(systems, 0.2f);
	assert(entities.GetComponent<STG::RicochetCombatComponent>(player).spinDirection == 1.0f);
	entities.GetComponent<STG::RicochetCombatComponent>(player).ballSpeed = 0.0f;
	GAMESYSTEM::RicochetCombatSystem(systems, 0.4f);
	entities.GetComponent<SCENE::TransformComponent>(enemy).transform.translate = { 4.0f, 0.0f, 0.0f };

	// 高速の球が壁を通り抜けず、跳ね返ることを確認する。
	const uint32_t wall = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(wall).transform.translate = { -2.2f, 0.0f, 0.0f };
	entities.AddDefaultComponent<SCENE::AABBColliderComponent>(wall).halfExtents = { 0.1f, 1.0f, 1.0f };
	entities.GetComponent<STG::RicochetCombatComponent>(player).ballSpeed = 4.0f;
	entities.GetComponent<STG::RicochetCombatComponent>(player).returnDistance = 0.1f;
	entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate = { -1.0f, 0.0f, 0.0f };
	entities.GetComponent<STG::RicochetBallComponent>(ballId).direction = { -1.0f, 0.0f, 0.0f };
	entities.GetComponent<STG::RicochetBallComponent>(ballId).canReturn = false;
	entities.GetComponent<STG::RicochetBallComponent>(ballId).hitSpeedRemaining = 0.0f;
	GAMESYSTEM::RicochetCombatSystem(systems, 0.4f);
	assert(entities.GetComponent<STG::RicochetBallComponent>(ballId).direction.x > 0.0f);
	assert(entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate.x > -1.8f);

	// 敵との接触はプレイヤーだけがダメージを受け、敵と逆方向に吹き飛ぶ。
	const uint32_t enemyHealth = entities.GetComponent<STG::StatusComponent>(enemy).health;
	GAMESYSTEM::ApplyRicochetPlayerContact(entities, player, enemy);
	assert(entities.GetComponent<STG::StatusComponent>(player).health == 8);
	assert(entities.GetComponent<STG::DamageMotionComponent>(player).active);
	assert(entities.GetComponent<SCENE::MaterialComponent>(player).albedoColor.x == 1.0f);
	GAMESYSTEM::UpdateDamageMotions(systems, 0.1f);
	assert(entities.GetComponent<SCENE::TransformComponent>(player).transform.rotate.x > 0.0f);
	GAMESYSTEM::TriggerDamageMotion(entities, player);
	GAMESYSTEM::UpdateDamageMotions(systems, 0.4f);
	assert(!entities.GetComponent<STG::DamageMotionComponent>(player).active);
	assert(std::abs(entities.GetComponent<SCENE::MaterialComponent>(player).albedoColor.x - 0.2f) < 1.0e-4f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(player).transform.rotate.x) < 1.0e-4f);
	// 実際の衝突処理からも、接触を検出して同じダメージ処理が呼ばれる。
	entities.GetComponent<STG::RicochetCombatComponent>(player).cooldownRemaining = 0.0f;
	entities.GetComponent<SCENE::TransformComponent>(enemy).transform.translate = { 0.4f, 0.0f, 0.0f };
	FRAMEWORK::WindowsEngineResources resources;
	GAMESYSTEM::CollisionSystem(systems, resources, 0.016f);
	assert(entities.GetComponent<STG::StatusComponent>(player).health == 6);
	assert(entities.GetComponent<STG::StatusComponent>(enemy).health == enemyHealth);
	assert(entities.GetComponent<COMPONENTS::PhysicsComponent>(player).velocity.x < 0.0f);
	GAMESYSTEM::ApplyRicochetPlayerContact(entities, player, enemy);
	assert(entities.GetComponent<STG::StatusComponent>(player).health == 6);
	GAMESYSTEM::PhysicsComponentSystem(systems, resources, 0.05f);
	assert(entities.GetComponent<SCENE::TransformComponent>(player).transform.translate.x < 0.0f);

	// クリア後は即座に消えず、プレイヤーまで戻ってから削除される。
	entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate =
		entities.GetComponent<SCENE::TransformComponent>(player).transform.translate + MATH::Vector3{ 0.25f, 0.0f, 0.0f };
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.2f);
	assert(entities.GetComponent<STG::RicochetCombatComponent>(player).deformed);
	entities.GetComponent<STG::EncounterRoomComponent>(roomId).cleared = true;
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.1f);
	assert(entities.GetComponent<STG::RicochetCombatComponent>(player).deformed);
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.1f);
	assert(!entities.GetComponent<STG::RicochetCombatComponent>(player).deformed);
	entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate = { 5.0f, 0.0f, 0.0f };
	GAMESYSTEM::RicochetCombatSystem(systems, 0.1f);
	assert(entities.IsActiveEntity(ballId));
	assert(entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate.x < 5.0f);
	GAMESYSTEM::RicochetCombatSystem(systems, 1.0f);
	entities.EndFrame();
	assert(!entities.IsActiveEntity(ballId));

	// 敵との直接接触が最後の一撃なら、原因と敵を死亡画面へ記録する。
	entities.GetComponent<STG::StatusComponent>(player).health = 1;
	entities.GetComponent<STG::RicochetCombatComponent>(player).cooldownRemaining = 0.0f;
	GAMESYSTEM::ApplyRicochetPlayerContact(entities, player, enemy);
	const auto& death = entities.GetComponent<SCENE::DeathScreenComponent>(player);
	assert(death.active && death.playerId == player && death.causeId == enemy && death.attackerId == enemy);

	// 汎用 Parameter トリガーで HP が 0 になった場合も、最後の接触を記録する。
	entities.GetComponent<SCENE::DeathScreenComponent>(player).active = false;
	entities.GetComponent<STG::StatusComponent>(player).health = 1;
	entities.GetComponent<STG::RicochetCombatComponent>(player).enabled = false;
	auto& trigger = entities.AddDefaultComponent<SCENE::CollisionTriggerComponent>(enemy);
	trigger.actions = nlohmann::json::array({ {
		{ "type", "Parameter" }, { "timing", "Enter" }, { "target", "Other" },
		{ "component", "StatusComponent" }, { "property", "health" }, { "operation", "Set" }, { "value", 0 }
	} });
	GAMESYSTEM::CollisionSystem(systems, resources, 0.016f);
	const auto& triggerDeath = entities.GetComponent<SCENE::DeathScreenComponent>(player);
	assert(triggerDeath.active && triggerDeath.causeId == enemy && triggerDeath.attackerId == enemy);
}
