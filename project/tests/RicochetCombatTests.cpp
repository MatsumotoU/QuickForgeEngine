#include "game/shooting/SlimeShotGame.h"
#include "game/shooting/combat/DamageMotionComponent.h"
#include "game/shooting/combat/RicochetCombatComponent.h"
#include "game/shooting/combat/StatusComponent.h"
#include "game/shooting/enemy/EnemyAttackComponent.h"
#include "game/shooting/room/RoomComponent.h"
#include "game/shooting/combat/RicochetCombatSystem.h"
#include "game/shooting/movement/MovementSystem.h"
#include "game/shooting/collision/CollisionSystem.h"
#include "framework/application/WindowsEngineFramework.h"
#include "components/AllComponent.h"
#include "ecs/entity/EntityManager.h"
#include "framework/scene/SceneCoreFramework.h"
#include "framework/scene/CollisionGroupConfig.h"
#include "ecs/component/JsonArchive.h"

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
	registry->RegisterComponent<STG::RoomComponent>("RoomComponent");
	registry->RegisterComponent<STG::RicochetCombatComponent>("RicochetCombatComponent");
	registry->RegisterComponent<STG::RicochetBallComponent>("RicochetBallComponent");
	registry->RegisterComponent<STG::RicochetLandingMarkerComponent>("RicochetLandingMarkerComponent");
	registry->RegisterComponent<STG::EnemyBulletComponent>("EnemyBulletComponent");
	registry->RegisterComponent<STG::DamageMotionComponent>("DamageMotionComponent");
	registry->Freeze();
	FRAMEWORK::WindowsQuickForgeEngineSystems systems;
	systems.componentRegistry = registry;
	systems.sceneManager = std::make_unique<SCENE::SceneManager>(registry);
	auto& entities = FRAMEWORK::GetSceneEntities(*systems.sceneManager);
	SCENE::CollisionGroupSettings groups;
	assert(FRAMEWORK::LoadCollisionGroups("game-projects/slime-shot/project.json", groups));
	// All は必ず判定し、未設定の組み合わせも判定する。
	assert(groups.Allows("All", 0, "EnemyProjectile", 0));
	assert(groups.Allows("FriendlyProjectile", 0, "Wall", 0));
	assert(!groups.Allows("EnemyProjectile", 0, "FriendlyProjectile", 0));
	assert(!groups.Allows("", 1, "", 1));
	SCENE::SphereColliderComponent legacy{};
	nlohmann::json oldData = { { "radius", 0.5f }, { "mask", 1u } };
	QFE::JsonArchive oldArchive(oldData, true);
	legacy.Reflect(oldArchive);
	assert(legacy.collisionGroup.empty() && legacy.mask == 1);
	nlohmann::json savedLegacy = nlohmann::json::object();
	QFE::JsonArchive saveArchive(savedLegacy, false);
	legacy.Reflect(saveArchive);
	assert(savedLegacy["collisionGroup"] == "" && savedLegacy["mask"] == 1);
	assert(SCENE::SphereColliderComponent{}.collisionGroup == "All");
	// 旧データに上昇時間が残っていても、保存し直すと全体時間だけになる。
	STG::RicochetCombatComponent legacyCombat;
	nlohmann::json oldCombatData = { { "landingDuration", 1.6f }, { "landingRiseDuration", 1.4f } };
	QFE::JsonArchive oldCombatArchive(oldCombatData, true);
	legacyCombat.Reflect(oldCombatArchive);
	nlohmann::json savedCombat = nlohmann::json::object();
	QFE::JsonArchive saveCombatArchive(savedCombat, false);
	legacyCombat.Reflect(saveCombatArchive);
	assert(std::abs(savedCombat["landingDuration"].get<float>() - 1.6f) < 1.0e-4f);
	assert(!savedCombat.contains("landingRiseDuration"));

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
	auto& combat = entities.AddDefaultComponent<STG::RicochetCombatComponent>(player);
	combat.ballCollisionGroup = "FriendlyProjectile";
	combat.landingDuration = 0.8f;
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
	auto& room = entities.AddDefaultComponent<STG::RoomComponent>(roomId);
	room.roomType = "Enemy";
	room.ballLandingOffset.x = 1.0f;
	room.ballLandingHalfExtents = {};
	room.player.uuid = playerUuid; room.combatStarted = true;
	room.enemyIds.push_back(fartherEnemy); room.enemyIds.push_back(enemy);

	// 初弾は敵を向き、体が広がりきった姿を見せてから発射する。
	const auto& playerPose = entities.GetComponent<SCENE::TransformComponent>(player).transform;
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.1f);
	GAMESYSTEM::RicochetCombatSystem(systems, 0.1f, groups);
	assert(combat.preparing && !room.combatBallLaunched);
	assert(std::abs(playerPose.rotate.y - MATH::DegreesToRadians(90.0f)) < 1.0e-4f);
	assert(std::abs(playerPose.scale.x - 1.5f) < 1.0e-4f);

	// 発射前に戦闘が終わったら構えを解き、次の遭遇で最初から構えられる。
	room.cleared = true;
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.1f);
	GAMESYSTEM::RicochetCombatSystem(systems, 0.1f, groups);
	assert(!combat.preparing && !room.combatBallLaunched);
	assert(std::abs(playerPose.scale.x - 1.0f) < 1.0e-4f);
	room.cleared = false;
	for (int frame = 0; frame < 2; ++frame) {
		GAMESYSTEM::PrepareRicochetPlayers(systems, 0.1f);
		GAMESYSTEM::RicochetCombatSystem(systems, 0.1f, groups);
		assert(!room.combatBallLaunched);
	}
	assert(std::abs(playerPose.scale.x - 2.0f) < 1.0e-4f);
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.01f);
	GAMESYSTEM::RicochetCombatSystem(systems, 0.01f, groups);
	assert(room.combatBallLaunched && combat.spinning);
	uint32_t ballId = UINT32_MAX;
	entities.Each<STG::RicochetBallComponent>([&](uint32_t id, STG::RicochetBallComponent&) {
		assert(ballId == UINT32_MAX);
		ballId = id;
	});
	assert(ballId != UINT32_MAX);
	assert(entities.GetComponent<STG::RicochetBallComponent>(ballId).direction.x > 0.0f);

	// 発射後は体を広げたまま一回転し、回り終わってから元の幅へ戻る。
	const auto& spinningPose = entities.GetComponent<SCENE::TransformComponent>(player).transform;
	const float firstShotRotation = spinningPose.rotate.y;
	const float halfSpin = combat.spinDuration * 0.5f;
	GAMESYSTEM::PrepareRicochetPlayers(systems, halfSpin);
	GAMESYSTEM::RicochetCombatSystem(systems, halfSpin, groups);
	assert(combat.spinning && std::abs(spinningPose.scale.x - 2.0f) < 1.0e-4f);
	assert(std::abs(spinningPose.rotate.y - firstShotRotation - MATH::DegreesToRadians(180.0f)) < 1.0e-4f);
	GAMESYSTEM::PrepareRicochetPlayers(systems, halfSpin);
	GAMESYSTEM::RicochetCombatSystem(systems, halfSpin, groups);
	assert(!combat.spinning && std::abs(spinningPose.scale.x - 2.0f) < 1.0e-4f);
	assert(std::abs(spinningPose.rotate.y - firstShotRotation - MATH::DegreesToRadians(360.0f)) < 1.0e-4f);
	GAMESYSTEM::PrepareRicochetPlayers(systems, combat.deformationDuration);
	assert(std::abs(spinningPose.scale.x - 1.0f) < 1.0e-4f);

	// 最初の命中は通常ダメージで着地点へ跳ね上がる。
	GAMESYSTEM::RicochetCombatSystem(systems, 0.49f - combat.spinDuration, groups);
	auto& ball = entities.GetComponent<STG::RicochetBallComponent>(ballId);
	auto& ballTransform = entities.GetComponent<SCENE::TransformComponent>(ballId).transform;
	assert(entities.GetComponent<STG::StatusComponent>(enemy).health == 2);
	assert(ball.phase == STG::RicochetBallPhase::Landing && !ball.empowered);
	assert(std::abs(ball.landingPosition.x - 1.0f) < 1.0e-4f);
	assert(ballTransform.translate.y > ball.landingPosition.y);
	// 全体時間 0.8 秒の半分で最高点に達してから下り始める。
	const float peakHeight = ball.landingPosition.y + combat.landingArcHeight;
	assert(ballTransform.translate.y < peakHeight);
	GAMESYSTEM::RicochetCombatSystem(systems, 0.4f - ball.landingElapsed, groups);
	assert(std::abs(ballTransform.translate.y - peakHeight) < 1.0e-4f);
	GAMESYSTEM::RicochetCombatSystem(systems, 0.125f, groups);
	assert(ball.phase == STG::RicochetBallPhase::Landing && ballTransform.translate.y < peakHeight);

	const auto savedBall = ball;
	const auto savedTransform = ballTransform;
	FRAMEWORK::WindowsEngineResources resources;
	const auto& requests = resources.modelDrawQueue.GetRequests();
	// 位置だけを指定した場合の姿勢と、同じモデルを複数回登録できることを確認する。
	resources.modelDrawQueue.DrawModel({ 1.0f, 2.0f, 3.0f }, { 1.0f, 0.0f, 0.0f, 1.0f }, "Primitive/Sphere");
	const auto testPipeline = static_cast<FRAMEWORK::PSOHandle>(7);
	resources.modelDrawQueue.DrawModel({ 4.0f, 5.0f, 6.0f }, { 0.0f, 1.0f, 0.0f, 1.0f }, "Primitive/Sphere", testPipeline);
	assert(requests.size() == 2 && requests[0].transform.translate.x == 1.0f && requests[1].transform.translate.x == 4.0f);
	assert(requests[0].transform.scale.x == 1.0f && requests[0].transform.rotate.x == 0.0f);
	assert(requests[0].color.x == 1.0f && requests[1].color.y == 1.0f);
	// 省略時の既定指定と、指定された PSO の ID は描画要求の中で区別する。
	assert(requests[0].pipeline == FRAMEWORK::PSOHandle::Invalid && requests[1].pipeline == testPipeline);
	assert(FRAMEWORK::CreateModelPSO(systems, resources, resources.modelShaderPair) == FRAMEWORK::PSOHandle::Invalid);

	// 画像と文字も登録時点の値を持ち、サイズが無効な要求を受け付けない。
	auto& screen = resources.screenDrawQueue;
	const MATH::Vector4 white{ 1.0f, 1.0f, 1.0f, 1.0f };
	std::string label = "START";
	screen.DrawImage({ 10.0f, 20.0f }, { 200.0f, 50.0f }, white, "images/title-start.png");
	screen.DrawImage({ 10.0f, 20.0f }, { 0.0f, 50.0f }, white, "images/title-start.png");
	screen.DrawText2D({ 10.0f, 80.0f }, 24.0f, white, label, "TitleTest");
	screen.DrawText2D({ 10.0f, 80.0f }, 0.0f, white, label, "TitleTest");
	label.clear();
	assert(screen.GetImages().size() == 1 && screen.GetImages()[0].imageName == "images/title-start.png");
	assert(screen.GetImages()[0].position.y == 20.0f && screen.GetImages()[0].size.x == 200.0f);
	assert(screen.GetTexts().size() == 1 && screen.GetTexts()[0].text == "START");
	assert(screen.GetTexts()[0].fontSize == 24.0f && screen.GetTexts()[0].fontName == "TitleTest");
	FRAMEWORK::EnginePostDraw(systems, resources);
	assert(requests.empty());
	assert(screen.GetImages().empty() && screen.GetTexts().empty());
	// Runtime と同じ描画前処理で、落下地点の目印が 1 フレーム分だけ登録される。
	GAME::SlimeShotGame game(systems, resources);
	const auto entityCount = entities.GetActiveEntityIds().size();
	game.PreDraw();
	assert(requests.size() == 1 && requests[0].modelName == "Primitive/Ring");
	// GPU のないテストでも描画終了時に要求を破棄する。
	FRAMEWORK::EnginePostDraw(systems, resources);
	assert(requests.empty());
	game.PreDraw();
	assert(requests.size() == 1 && entities.GetActiveEntityIds().size() == entityCount);
	assert(!requests[0].castShadow && !requests[0].receiveShadow);
	const auto& ringTransform = requests[0].transform;
	assert(std::abs(ringTransform.translate.x - savedBall.landingPosition.x) < 1.0e-4f);
	assert(std::abs(ringTransform.translate.y - 0.02f) < 1.0e-4f);
	assert(std::abs(ringTransform.scale.x - combat.returnDistance) < 1.0e-4f);
	assert(std::abs(ringTransform.scale.y - combat.returnDistance) < 1.0e-4f);
	FRAMEWORK::EnginePostDraw(systems, resources);

	// 発射中の味方球は、既存の衝突設定に従って敵弾を通過する。
	const uint32_t hostile = FRAMEWORK::LoadSceneEntity(*systems.sceneManager, "game-projects/slime-shot/assets/entities/EnemyBullet.entity");
	assert(hostile != UINT32_MAX);
	const auto& enemyBallCollider = entities.GetComponent<SCENE::SphereColliderComponent>(hostile);
	const auto& friendlyBallCollider = entities.GetComponent<SCENE::SphereColliderComponent>(ballId);
	assert(!groups.Allows(friendlyBallCollider.collisionGroup, friendlyBallCollider.mask, enemyBallCollider.collisionGroup, enemyBallCollider.mask));
	auto& activeBall = entities.GetComponent<STG::RicochetBallComponent>(ballId);
	auto& activeTransform = entities.GetComponent<SCENE::TransformComponent>(ballId).transform;
	activeBall.phase = STG::RicochetBallPhase::Flying;
	activeBall.direction = { 0.0f, 0.0f, 1.0f };
	activeTransform.translate = { 0.0f, 0.0f, 10.0f };
	entities.GetComponent<SCENE::TransformComponent>(hostile).transform.translate = { 0.0f, 0.0f, 12.0f };
	GAMESYSTEM::RicochetCombatSystem(systems, 0.5f, groups);
	assert(std::abs(activeTransform.translate.z - 14.0f) < 1.0e-4f);
	assert(entities.IsActiveEntity(hostile));
	entities.RemoveEntity(hostile);
	entities.EndFrame();
	activeTransform = savedTransform;
	activeBall = savedBall;

	// 打ち返し半径 1.5 の 1.3 倍は 1.95。着地に向かう球がそこへ入ったら構える。
	activeTransform.translate = { 1.96f, 0.0f, 0.0f };
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.05f);
	assert(!combat.preparing);
	activeTransform.translate = { 1.94f, 0.0f, 0.0f };
	activeBall.landingPosition.x = 3.0f;
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.05f);
	assert(!combat.preparing);
	activeBall.landingPosition = savedBall.landingPosition;
	activeBall.landingElapsed = combat.landingDuration * 0.25f;
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.05f);
	assert(!combat.preparing);
	activeBall.landingElapsed = savedBall.landingElapsed;
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.05f);
	assert(entities.GetComponent<STG::RicochetCombatComponent>(player).preparing);
	assert(std::abs(entities.GetComponent<SCENE::OBBColliderComponent>(player).halfExtents.x - 0.5625f) < 1.0e-4f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(player).transform.rotate.y - 1.5707963f) < 1.0e-4f);
	// 構えの範囲に入っていても、着地後の打ち返しには従来の半径を使う。
	activeBall.phase = STG::RicochetBallPhase::Grounded;
	GAMESYSTEM::RicochetCombatSystem(systems, 0.01f, groups);
	assert(activeBall.phase == STG::RicochetBallPhase::Grounded);
	activeBall = savedBall;
	activeTransform = savedTransform;

	// 着地した瞬間に範囲内なら最も近い敵へ飛び、同じフレームの残り時間から加速する。
	const float timeUntilLanding = entities.GetComponent<STG::RicochetCombatComponent>(player).landingDuration - activeBall.landingElapsed;
	GAMESYSTEM::RicochetCombatSystem(systems, timeUntilLanding + 0.06f, groups);
	assert(activeBall.phase == STG::RicochetBallPhase::Flying && activeBall.empowered);
	assert(activeBall.direction.x > 0.0f && activeTransform.translate.x > activeBall.landingPosition.x);
	assert(entities.GetComponent<STG::RicochetCombatComponent>(player).spinning);
	assert(std::abs(activeBall.hitSpeedRemaining - 0.94f) < 1.0e-4f);
	game.PreDraw();
	assert(requests.empty());

	// 強化した球が次に当たると通常の 2 倍のダメージを与え、再び跳ね上がる。
	room.ballLandingOffset = { 40.0f, 0.0f, -40.0f };
	GAMESYSTEM::RicochetCombatSystem(systems, 0.3f, groups);
	assert(entities.GetComponent<STG::StatusComponent>(enemy).health == 0);
	assert(activeBall.phase == STG::RicochetBallPhase::Landing && !activeBall.empowered);
	const auto landingPosition = activeBall.landingPosition;
	assert(std::abs(landingPosition.x - 9.7f) < 1.0e-4f && std::abs(landingPosition.z + 9.7f) < 1.0e-4f);

	// 落下中に円へ入っても打ち返さず、着地前に円を出ると球は停止する。
	auto& movedPlayer = entities.GetComponent<SCENE::TransformComponent>(player).transform;
	movedPlayer.translate = landingPosition;
	GAMESYSTEM::RicochetCombatSystem(systems, 0.1f, groups);
	assert(activeBall.phase == STG::RicochetBallPhase::Landing);
	movedPlayer.translate = {};
	GAMESYSTEM::RicochetCombatSystem(systems, 1.0f, groups);
	assert(activeBall.phase == STG::RicochetBallPhase::Grounded);
	assert((activeTransform.translate - landingPosition).LengthSq() == 0.0f);
	// 近づくまではその場に残り、クリア済みの部屋では再発射しない。
	GAMESYSTEM::RicochetCombatSystem(systems, 2.0f, groups);
	assert(activeBall.phase == STG::RicochetBallPhase::Grounded);
	assert((activeTransform.translate - landingPosition).LengthSq() == 0.0f);
	room.cleared = true;
	movedPlayer.translate = landingPosition;
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.2f);
	assert(!entities.GetComponent<STG::RicochetCombatComponent>(player).preparing);
	GAMESYSTEM::RicochetCombatSystem(systems, 1.0f, groups);
	entities.EndFrame();
	assert(entities.IsActiveEntity(ballId) && activeBall.phase == STG::RicochetBallPhase::Grounded);

	// 戦闘中に止まった球へ近づくと、通常速度で最寄りの敵へ飛び、等倍のダメージを与える。
	room.cleared = false;
	movedPlayer.translate = landingPosition + MATH::Vector3{ -1.0f, 0.0f, 0.0f };
	auto& enemyTransform = entities.GetComponent<SCENE::TransformComponent>(enemy).transform;
	enemyTransform.translate = landingPosition + MATH::Vector3{ -2.0f, 0.0f, 0.0f };
	entities.GetComponent<STG::StatusComponent>(enemy).health = 2;
	GAMESYSTEM::RicochetCombatSystem(systems, 0.0625f, groups);
	assert(activeBall.phase == STG::RicochetBallPhase::Flying && !activeBall.empowered);
	assert(activeBall.hitSpeedRemaining == 0.0f && activeBall.direction.x < 0.0f);
	assert(std::abs(activeTransform.translate.x - (landingPosition.x - 0.5f)) < 1.0e-4f);
	GAMESYSTEM::RicochetCombatSystem(systems, 0.15f, groups);
	assert(entities.GetComponent<STG::StatusComponent>(enemy).health == 1);
	assert(activeBall.phase == STG::RicochetBallPhase::Landing);
	enemyTransform.translate = { 4.0f, 0.0f, 0.0f };
	entities.GetComponent<STG::StatusComponent>(enemy).health = 2;
	movedPlayer.translate = {};

	// 加速がフレーム途中で切れた場合は、残り時間を通常速度で進む。
	activeBall.phase = STG::RicochetBallPhase::Flying;
	activeBall.direction = { 0.0f, 0.0f, 1.0f };
	activeBall.hitSpeedRemaining = 0.5f;
	activeTransform.translate = { 0.0f, 0.0f, 10.0f };
	GAMESYSTEM::RicochetCombatSystem(systems, 1.25f, groups);
	assert(std::abs(activeTransform.translate.z - 22.0f) < 1.0e-4f);
	assert(activeBall.hitSpeedRemaining == 0.0f);
	// 高速の球が壁を通り抜けず、跳ね返ることを確認する。
	const uint32_t wall = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(wall).transform.translate = { -2.2f, 0.0f, 0.0f };
	entities.AddDefaultComponent<SCENE::AABBColliderComponent>(wall).halfExtents = { 0.1f, 1.0f, 1.0f };
	entities.GetComponent<STG::RicochetCombatComponent>(player).ballSpeed = 4.0f;
	entities.GetComponent<STG::RicochetCombatComponent>(player).returnDistance = 0.1f;
	entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate = { -1.0f, 0.0f, 0.0f };
	entities.GetComponent<STG::RicochetBallComponent>(ballId).direction = { -1.0f, 0.0f, 0.0f };
	entities.GetComponent<STG::RicochetBallComponent>(ballId).hitSpeedRemaining = 0.0f;
	GAMESYSTEM::RicochetCombatSystem(systems, 0.4f, groups);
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
	entities.GetComponent<SCENE::OBBColliderComponent>(player).collisionGroup = "Player";
	entities.GetComponent<SCENE::SphereColliderComponent>(enemy).collisionGroup = "Enemy";
	resources.collisionGroups.ignoredPairs = { { "Player", "Enemy" } };
	GAMESYSTEM::CollisionSystem(systems, resources, 0.016f);
	assert(entities.GetComponent<STG::StatusComponent>(player).health == 8);
	resources.collisionGroups.ignoredPairs.clear();
	GAMESYSTEM::CollisionSystem(systems, resources, 0.016f);
	assert(entities.GetComponent<STG::StatusComponent>(player).health == 6);
	assert(entities.GetComponent<STG::StatusComponent>(enemy).health == enemyHealth);
	assert(entities.GetComponent<COMPONENTS::PhysicsComponent>(player).velocity.x < 0.0f);
	GAMESYSTEM::ApplyRicochetPlayerContact(entities, player, enemy);
	assert(entities.GetComponent<STG::StatusComponent>(player).health == 6);
	GAMESYSTEM::PhysicsComponentSystem(systems, resources, 0.05f);
	assert(entities.GetComponent<SCENE::TransformComponent>(player).transform.translate.x < 0.0f);

	// クリア後は即座に消えず、プレイヤーまで戻ってから削除される。
	const auto nearbyLanding = entities.GetComponent<SCENE::TransformComponent>(player).transform.translate
		+ MATH::Vector3{ 0.25f, 0.0f, 0.0f };
	entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate = nearbyLanding;
	auto& returningBall = entities.GetComponent<STG::RicochetBallComponent>(ballId);
	returningBall.phase = STG::RicochetBallPhase::Landing;
	returningBall.landingPosition = nearbyLanding;
	returningBall.landingElapsed = combat.landingDuration * 0.75f;
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.2f);
	assert(entities.GetComponent<STG::RicochetCombatComponent>(player).deformed);
	entities.GetComponent<STG::RoomComponent>(roomId).cleared = true;
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.1f);
	assert(entities.GetComponent<STG::RicochetCombatComponent>(player).deformed);
	GAMESYSTEM::PrepareRicochetPlayers(systems, 0.1f);
	assert(!entities.GetComponent<STG::RicochetCombatComponent>(player).deformed);
	entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate = { 5.0f, 0.0f, 0.0f };
	GAMESYSTEM::RicochetCombatSystem(systems, 0.1f, groups);
	assert(entities.IsActiveEntity(ballId));
	assert(entities.GetComponent<SCENE::TransformComponent>(ballId).transform.translate.x < 5.0f);
	GAMESYSTEM::RicochetCombatSystem(systems, 1.0f, groups);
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

	// 球が着地前に削除されたり、シーンが非表示になったりしたら、次の描画では目印を登録しない。
	entities.GetComponent<SCENE::DeathScreenComponent>(player).active = false;
	entities.GetComponent<STG::RicochetCombatComponent>(player).enabled = true;
	auto& markerRoom = entities.GetComponent<STG::RoomComponent>(roomId);
	markerRoom.cleared = false;
	const uint32_t markerOwner = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::SphereColliderComponent>(markerOwner);
	auto& landingBall = entities.AddDefaultComponent<STG::RicochetBallComponent>(markerOwner);
	landingBall.ownerId = player;
	landingBall.roomId = roomId;
	landingBall.phase = STG::RicochetBallPhase::Landing;
	const uint32_t oldMarker = entities.CreateEntity();
	entities.AddDefaultComponent<STG::RicochetLandingMarkerComponent>(oldMarker);
	entities.AddDefaultComponent<SCENE::ModelRenderComponent>(oldMarker);
	game.PreDraw();
	assert(requests.size() == 1 && requests[0].modelName == "Primitive/Ring");
	assert(!entities.HasComponent<SCENE::ModelRenderComponent>(oldMarker));
	entities.EndFrame();
	assert(!entities.IsActiveEntity(oldMarker));
	FRAMEWORK::EnginePostDraw(systems, resources);
	assert(systems.sceneManager->SetSceneVisible(SCENE::MainSceneId, false));
	game.PreDraw();
	assert(requests.empty());
	assert(systems.sceneManager->SetSceneVisible(SCENE::MainSceneId, true));
	game.PreDraw();
	assert(requests.size() == 1);
	FRAMEWORK::EnginePostDraw(systems, resources);
	entities.RemoveEntity(markerOwner);
	entities.EndFrame();
	game.PreDraw();
	assert(requests.empty());
}
