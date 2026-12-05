#include "game/shooting/treasure/TreasureChestComponent.h"
#include "game/shooting/SlimeShotGame.h"
#include "framework/application/WindowsEngineFramework.h"
#include "components/EngineComponentRegistration.h"
#include "components/SceneEntitySpawnerComponent.h"
#include "components/TransformHierarchy.h"
#include "framework/assets/AssetsCoreFramework.h"
#include "framework/scene/SceneCoreFramework.h"
#include <cassert>
#include <cmath>
#include <memory>

int main() {
	using namespace QFE;
	FRAMEWORK::WindowsQuickForgeEngineSystems systems;
	FRAMEWORK::WindowsEngineResources resources;
	// 起動時と同じゲームクラスにコンポーネントを登録させる。
	GAME::SlimeShotGame game(systems, resources);
	auto registry = std::make_shared<StaticComponentRegistry>();
	assert(RegisterEngineComponents(*registry));
	assert(game.RegisterGameComponents(*registry));
	registry->Freeze();
	SCENE::SceneManager scene(registry);
	FRAMEWORK::ASSETS::SetProjectRoot("game-projects/slime-shot");
	auto& entities = scene.GetCurrentSceneEntityManager();
	const auto spawn = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(spawn);
	auto& transform = entities.AddDefaultComponent<SCENE::TransformComponent>(spawn).transform;
	transform.translate = {10.0f, 2.0f, -4.0f};
	transform.rotate.y = 1.5707963f;
	transform.scale = {2.0f, 2.0f, 2.0f};
	entities.AddDefaultComponent<SCENE::SceneEntitySpawnerComponent>(spawn).entityAsset = "entities/TreasureChest.entity";
	const auto missing = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::SceneEntitySpawnerComponent>(missing).entityAsset = "entities/does-not-exist.entity";
	FRAMEWORK::UpdateSceneEntitySpawners(scene);
	assert(!entities.HasComponent<SCENE::SceneEntitySpawnerComponent>(spawn));
	assert(entities.GetComponent<SCENE::SceneEntitySpawnerComponent>(missing).attempted);
	uint32_t chest = UINT32_MAX;
	entities.Each<STG::TreasureChestComponent>([&](uint32_t id, auto&) { chest = id; });
	assert(chest != UINT32_MAX);
	const auto& placed = entities.GetComponent<SCENE::TransformComponent>(chest).transform;
	assert(std::abs(placed.translate.x - 10.0f) < 0.001f && std::abs(placed.translate.y - 2.0f) < 0.001f);
	assert(std::abs(placed.rotate.y - 1.5707963f) < 0.001f && std::abs(placed.scale.x - 2.0f) < 0.001f);
	uint32_t lid = UINT32_MAX;
	assert(SCENE::TryGetEntityIdByUuid(entities, entities.GetComponent<STG::TreasureChestComponent>(chest).lid.uuid, lid));
	const auto lidWorld = SCENE::GetWorldMatrix(entities, lid);
	// 宝箱とフタの参照を保ち、回転・拡縮した相対位置に出現する。
	assert(std::abs(lidWorld.m[3][0] - 10.8f) < 0.001f && std::abs(lidWorld.m[3][1] - 2.6f) < 0.001f);
	const auto count = entities.GetActiveEntityIds().size();
	FRAMEWORK::UpdateSceneEntitySpawners(scene);
	assert(entities.GetActiveEntityIds().size() == count);

	// 本編の保存データにも直接配置ではなくスポナーがあり、元の位置に一つだけ出る。
	scene.LoadCurrentSceneFromJson(std::string("game-projects/slime-shot/assets/scenes/MainGameScene.scene"));
	unsigned chestCount = 0;
	entities.Each<STG::TreasureChestComponent>([&](uint32_t, auto&) { ++chestCount; });
	assert(chestCount == 0);
	FRAMEWORK::UpdateSceneEntitySpawners(scene);
	entities.Each<STG::TreasureChestComponent>([&](uint32_t id, auto&) { chest = id; ++chestCount; });
	assert(chestCount == 1);
	const auto& sceneChest = entities.GetComponent<SCENE::TransformComponent>(chest).transform.translate;
	assert(std::abs(sceneChest.x - 2.0f) < 0.001f && std::abs(sceneChest.y) < 0.001f && std::abs(sceneChest.z - 1.5f) < 0.001f);
}
