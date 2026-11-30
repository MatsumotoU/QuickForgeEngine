#include "game/shooting/systems/ShootingSystem.h"
#include "game/shooting/ShootingGame.h"
#include "game/shooting/components/ShootingComponentRegistration.h"
#include "components/EngineComponentRegistration.h"
#include "components/AllComponent.h"
#include "components/TransformHierarchy.h"
#include "framework/assets/AssetsCoreFramework.h"
#include "framework/scene/SceneCoreFramework.h"
#include "ecs/entity/EntityManager.h"
#include <cassert>
#include <cmath>
#include <limits>
#include <memory>

int main() {
	using namespace QFE;
	auto registry = std::make_shared<StaticComponentRegistry>();
	assert(RegisterEngineComponents(*registry));
	assert(GAME::RegisterShootingGameComponents(*registry));
	registry->Freeze();
	FRAMEWORK::WindowsQuickForgeEngineSystems systems;
	systems.componentRegistry = registry;
	systems.sceneManager = std::make_unique<SCENE::SceneManager>(registry);
	FRAMEWORK::WindowsEngineResources resources;
	FRAMEWORK::ASSETS::SetProjectRoot("game-projects/slime-shot");
	auto& entities = FRAMEWORK::GetSceneEntities(*systems.sceneManager);
	const auto player = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(player).tags = { "Player" };
	entities.AddDefaultComponent<SCENE::TransformComponent>(player).transform.translate = { 10.0f, 0.0f, 0.0f };
	entities.AddDefaultComponent<SCENE::OBBColliderComponent>(player);
	auto& status = entities.AddDefaultComponent<STG::StatusComponent>(player);
	status.health = 3; status.attackPower = 4;
	// シーン配置と同じスポナー経由で生成し、開閉から取得までを確認する。
	const auto spawner = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(spawner);
	entities.AddDefaultComponent<SCENE::TransformComponent>(spawner);
	entities.AddDefaultComponent<SCENE::SceneEntitySpawnerComponent>(spawner).entityAsset = "entities/TreasureChest.entity";
	FRAMEWORK::UpdateSceneEntitySpawners(*systems.sceneManager);
	uint32_t chest = UINT32_MAX;
	entities.Each<STG::TreasureChestComponent>([&](uint32_t id, auto&) { chest = id; });
	assert(chest != UINT32_MAX);
	uint32_t lid = UINT32_MAX;
	assert(SCENE::TryGetEntityIdByUuid(entities, entities.GetComponent<STG::TreasureChestComponent>(chest).lid.uuid, lid));
	assert(entities.GetComponent<SCENE::ParentComponent>(lid).parent.uuid == entities.GetComponent<SCENE::ObjectInfoComponent>(chest).uuid);
	GAMESYSTEM::TreasureSystem(systems, resources, 1.0f);
	assert(!entities.GetComponent<STG::TreasureChestComponent>(chest).opening);
	entities.GetComponent<SCENE::TransformComponent>(player).transform.translate = { 0.0f, 0.0f, -1.9f };
	GAMESYSTEM::TreasureSystem(systems, resources, 0.25f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(lid).transform.rotate.x - 0.785f) < 0.001f);
	uint32_t itemId = UINT32_MAX;
	entities.Each<STG::ItemComponent>([&](uint32_t id, STG::ItemComponent&) { itemId = id; });
	assert(itemId == UINT32_MAX);
	GAMESYSTEM::TreasureSystem(systems, resources, 0.25f);
	entities.Each<STG::ItemComponent>([&](uint32_t id, STG::ItemComponent&) { itemId = id; });
	assert(itemId != UINT32_MAX && entities.GetComponent<STG::ItemComponent>(itemId).airborne);
	assert(entities.GetComponent<STG::TreasureChestComponent>(chest).opened);
	// 空中で重なっても取得せず、床に着くまで待つ。
	entities.GetComponent<SCENE::TransformComponent>(player).transform.translate = { 0.0f, 0.8f, 0.0f };
	GAMESYSTEM::TreasureSystem(systems, resources, 0.01f);
	assert(entities.GetComponent<STG::ItemComponent>(itemId).airborne && status.health == 3);
	entities.GetComponent<SCENE::TransformComponent>(player).transform.translate = { 10.0f, 0.0f, 0.0f };
	GAMESYSTEM::TreasureSystem(systems, resources, 0.3f);
	const auto flying = entities.GetComponent<SCENE::TransformComponent>(itemId).transform.translate;
	assert(flying.y > 0.8f && flying.z < 0.0f);
	GAMESYSTEM::TreasureSystem(systems, resources, 3.0f);
	assert(!entities.GetComponent<STG::ItemComponent>(itemId).airborne);
	const auto landed = entities.GetComponent<SCENE::TransformComponent>(itemId).transform.translate;
	assert(std::abs(landed.y + 0.3f) < 0.0001f);
	entities.GetComponent<SCENE::TransformComponent>(player).transform.translate = { landed.x, 0.0f, landed.z };
	GAMESYSTEM::TreasureSystem(systems, resources, 0.0f);
	assert(status.health == 4 && entities.GetComponent<STG::ItemComponent>(itemId).consumed);
	entities.EndFrame();
	assert(!entities.IsActiveEntity(itemId));
	GAMESYSTEM::TreasureSystem(systems, resources, 1.0f);
	uint32_t count = 0;
	entities.Each<STG::ItemComponent>([&](uint32_t, STG::ItemComponent&) { ++count; });
	assert(count == 0);

	// グループで接触を無効にでき、HP の加算は上限・攻撃力の減算は 0 に収まる。
	const auto other = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(other).transform.translate = { landed.x, 0.0f, landed.z };
	auto& collider = entities.AddDefaultComponent<SCENE::SphereColliderComponent>(other);
	collider.collisionGroup = "Item";
	auto& effect = entities.AddDefaultComponent<STG::ItemComponent>(other);
	effect.healthValue = 5; effect.attackOperation = "Subtract"; effect.attackValue = 10;
	entities.GetComponent<SCENE::OBBColliderComponent>(player).collisionGroup = "Player";
	resources.collisionGroups.ignoredPairs = { { "Player", "Item" } };
	status.health = (std::numeric_limits<uint32_t>::max)() - 1;
	GAMESYSTEM::TreasureSystem(systems, resources, 0.0f);
	assert(!effect.consumed && status.attackPower == 4);
	resources.collisionGroups.ignoredPairs.clear();
	GAMESYSTEM::TreasureSystem(systems, resources, 0.0f);
	assert(effect.consumed && status.health == (std::numeric_limits<uint32_t>::max)() && status.attackPower == 0);
	entities.EndFrame();
	const auto fixed = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(fixed).transform.translate = { landed.x, 0.0f, landed.z };
	auto& fixedEffect = entities.AddDefaultComponent<STG::ItemComponent>(fixed);
	fixedEffect.healthOperation = "Set"; fixedEffect.healthValue = 2;
	fixedEffect.attackOperation = "Set"; fixedEffect.attackValue = 9;
	GAMESYSTEM::TreasureSystem(systems, resources, 0.0f);
	assert(status.health == 2 && status.attackPower == 9);
	entities.EndFrame();
	const auto harmful = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::TransformComponent>(harmful).transform.translate = { landed.x, 0.0f, landed.z };
	auto& harmfulEffect = entities.AddDefaultComponent<STG::ItemComponent>(harmful);
	harmfulEffect.healthOperation = "Subtract"; harmfulEffect.healthValue = 5;
	GAMESYSTEM::TreasureSystem(systems, resources, 0.0f);
	assert(status.health == 0);
	assert(entities.GetComponent<SCENE::DeathScreenComponent>(player).active);
	// 取得直後にシーンを切り替えても、旧アイテムの削除予約で新しい同じ ID を消さない。
	const nlohmann::json nextScene = { { "entities", nlohmann::json::array({
		{ { "id", harmful }, { "components", { { "ObjectInfoComponent", { { "name", "NewSceneObject" } } } } } }
	}) } };
	assert(FRAMEWORK::LoadScene(*systems.sceneManager, nextScene));
	assert(entities.IsActiveEntity(harmful));
	entities.EndFrame();
	assert(entities.IsActiveEntity(harmful));

	// 実際の本編に配置した宝箱も、フタの参照とアイテムアセットを解決できる。
	assert(systems.sceneManager->ReplaceScene(SCENE::MainSceneId, "game-projects/slime-shot/assets/scenes/MainGameScene.scene"));
	// ランタイムと同じく、ゲーム更新前にスポナーを展開する。
	FRAMEWORK::UpdateSceneEntitySpawners(*systems.sceneManager);
	uint32_t sceneChest = UINT32_MAX, scenePlayer = UINT32_MAX;
	entities.Each<SCENE::ObjectInfoComponent>([&](uint32_t id, SCENE::ObjectInfoComponent& info) {
		if (info.name == "TreasureChest") sceneChest = id;
		if (info.name == "Player") scenePlayer = id;
	});
	assert(sceneChest != UINT32_MAX && scenePlayer != UINT32_MAX);
	entities.GetComponent<SCENE::TransformComponent>(scenePlayer).transform.translate = { 2.0f, 0.0f, 0.0f };
	entities.Each<SCENE::MovieComponent>([](uint32_t, SCENE::MovieComponent& movie) {
		movie.initialized = true; movie.playing = false; movie.completed = true;
	});
	// 本編の更新順でも宝箱が処理され、操作禁止中は処理を進めない。
	entities.Each<STG::PauseMenuComponent>([](uint32_t, STG::PauseMenuComponent& menu) { menu.open = true; });
	resources.gamePaused = true;
	GAME::UpdateGame(systems, resources, 0.5f);
	assert(!entities.GetComponent<STG::TreasureChestComponent>(sceneChest).opening);
	entities.Each<STG::PauseMenuComponent>([](uint32_t, STG::PauseMenuComponent& menu) { menu.open = false; });
	resources.gamePaused = false;
	GAME::UpdateGame(systems, resources, 0.5f);
	assert(entities.GetComponent<STG::TreasureChestComponent>(sceneChest).opened);
	uint32_t sceneItem = UINT32_MAX;
	entities.Each<STG::ItemComponent>([&](uint32_t id, STG::ItemComponent&) { sceneItem = id; });
	assert(sceneItem != UINT32_MAX && entities.GetComponent<STG::ItemComponent>(sceneItem).airborne);
}
