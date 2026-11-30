#include "framework/application/WindowsEngineFramework.h"
#include "framework/assets/AssetsCoreFramework.h"
#include "framework/scene/SceneCoreFramework.h"
#include "components/AllComponent.h"
#include "components/EngineComponentRegistration.h"
#include "game/shooting/ShootingGame.h"
#include "game/shooting/components/ShootingComponentRegistration.h"
#include <dinput.h>
#include "ecs/component/StaticComponentRegistry.h"
#include <cassert>
#include <cmath>
#include <memory>

class MovieTestInput final : public QFE::INPUT::InputInterface {
public:
	bool skip = false;
	uint32_t key = UINT32_MAX;
	void Update() override {} void EndFrame() override {}
	uint32_t GetKeyCodeTrigger() override { return 0; } bool IsAnyKeyPressed() override { return skip; }
	bool GetKeyPress(uint32_t code) override { return skip || code == key; } bool GetKeyTrigger(uint32_t code) override { return skip || code == key; }
	bool GetKeyRelease(uint32_t) override { return false; }
	bool GetKeyPress(const std::string&) override { return false; } bool GetKeyTrigger(const std::string&) override { return false; }
	bool GetKeyRelease(const std::string&) override { return false; }
	QFE::MATH::Vector2 GetKeyMoveDir() override { return {}; }
	bool GetMousePress(int8_t) override { return false; } bool GetMouseTrigger(int8_t) override { return false; }
	bool GetMouseRelease(int8_t) override { return false; }
	QFE::MATH::Vector2 GetMouseMove() override { return {}; } QFE::MATH::Vector2 GetMouseScreenPos() override { return {}; }
	float GetMouseWheelDir() override { return 0.0f; }
	bool GetGamePadPress(uint16_t) override { return false; } bool GetGamePadTrigger(uint16_t) override { return false; }
	bool GetGamePadRelease(uint16_t) override { return false; }
	QFE::MATH::Vector2 GetGamePadLeftStickDir() override { return {}; } QFE::MATH::Vector2 GetGamePadRightStickDir() override { return {}; }
};

int main() {
	using namespace QFE;
	auto registry = std::make_shared<StaticComponentRegistry>();
	assert(RegisterEngineComponents(*registry));
	assert(GAME::RegisterShootingGameComponents(*registry));
	registry->Freeze();
	FRAMEWORK::WindowsQuickForgeEngineSystems systems;
	systems.componentRegistry = registry;
	systems.sceneManager = std::make_unique<SCENE::SceneManager>(registry);
	auto input = std::make_unique<MovieTestInput>();
	auto* inputPtr = input.get();
	systems.inputInterface = std::move(input);
	FRAMEWORK::WindowsEngineResources resources;
	resources.inputActions = { { "MovieSkip", { "D" } } };
	FRAMEWORK::ASSETS::SetProjectRoot("game-projects/slime-shot");
	auto& entities = FRAMEWORK::GetSceneEntities(*systems.sceneManager);
	const auto target = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(target).uuid = "movie-target";
	entities.AddDefaultComponent<SCENE::TransformComponent>(target);
	const auto victim = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::ObjectInfoComponent>(victim).uuid = "movie-victim";
	const auto director = entities.CreateEntity();
	auto& event = entities.AddDefaultComponent<SCENE::EventComponent>(director);
	event.tracks = nlohmann::json::array({ { { "targetUuid", "movie-target" }, { "component", "TransformComponent" },
		{ "property", "transform.translate.x" }, { "interpolation", "Linear" },
		{ "keyframes", nlohmann::json::array({ { { "time", 0.0f }, { "value", 0.0f } }, { { "time", 2.0f }, { "value", 10.0f } } }) } } });
	event.tracks.push_back({ { "targetUuid", "spawn-wall" }, { "component", "TransformComponent" },
		{ "property", "transform.translate.x" }, { "interpolation", "Linear" },
		{ "keyframes", nlohmann::json::array({ { { "time", 1.5f }, { "value", 3.0f } }, { { "time", 2.0f }, { "value", 9.0f } } }) } });
	auto& movie = entities.AddDefaultComponent<SCENE::MovieComponent>(director);
	movie.duration = 2.0f;
	movie.nextScene = "TitleScene.scene";
	movie.movieCommands = nlohmann::json::array({ { { "time", 1.0f }, { "type", "Destroy" }, { "targetUuid", "movie-victim" } },
		{ { "time", 1.5f }, { "type", "Spawn" }, { "spawnUuid", "spawn-wall" }, { "entityPath", "entities/entity-StaticWall.entity" },
		{ "position", { { "x", 3.0f }, { "y", 4.0f }, { "z", 5.0f } } } } });
	assert(!FRAMEWORK::IsGameActionEnabled(*systems.sceneManager, "Up"));
	FRAMEWORK::UpdateMovieComponents(systems, resources, 0.5f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(target).transform.translate.x - 2.5f) < 0.001f);
	assert(entities.IsActiveEntity(victim));
	inputPtr->skip = true;
	FRAMEWORK::UpdateMovieComponents(systems, resources, 0.1f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(target).transform.translate.x - 10.0f) < 0.001f);
	assert(entities.GetComponent<SCENE::MovieComponent>(director).completed);
	assert(entities.GetComponent<SCENE::SceneChangeComponent>(director).request);
	assert(FRAMEWORK::IsGameActionEnabled(*systems.sceneManager, "Up"));
	entities.EndFrame();
	assert(!entities.IsActiveEntity(victim));
	bool foundSpawn = false;
	entities.Each<SCENE::TransformComponent>([&](uint32_t, SCENE::TransformComponent& transform) {
		if (transform.transform.translate.x == 9.0f && transform.transform.translate.y == 4.0f) foundSpawn = true;
	});
	assert(foundSpawn);
	// 停止中サブシーンに未再生ムービーがあっても、他の操作は塞がない。
	const auto pausedScene = systems.sceneManager->LoadSubScene("PausedMovie", "game-projects/slime-shot/assets/scenes/MainGameScene.scene");
	assert(pausedScene != SCENE::InvalidSceneId);
	systems.sceneManager->SetSceneUpdating(pausedScene, false);
	assert(!FRAMEWORK::HasActiveMovie(*systems.sceneManager));
	assert(FRAMEWORK::IsGameActionEnabled(*systems.sceneManager, "Up"));
	systems.sceneManager->ClearSubScenes();

	// タイトルは設定と開始をアクションで選び、戻る操作も受け付ける。
	inputPtr->skip = false;
	resources.inputActions = { { "MenuUp", { "W" } }, { "MenuDown", { "S" } },
		{ "MenuConfirm", { "D" } }, { "MenuCancel", { "A" } } };
	assert(systems.sceneManager->ReplaceScene(SCENE::MainSceneId, "game-projects/slime-shot/assets/scenes/TitleScene.scene"));
	uint32_t menuId = UINT32_MAX;
	entities.Each<STG::TitleMenuComponent>([&](uint32_t id, STG::TitleMenuComponent&) { menuId = id; });
	assert(menuId != UINT32_MAX);
	inputPtr->key = DIK_S;
	GAME::UpdateGame(systems, resources, 0.016f);
	assert(entities.GetComponent<STG::TitleMenuComponent>(menuId).selected == 1);
	inputPtr->key = DIK_D;
	GAME::UpdateGame(systems, resources, 0.016f);
	assert(entities.GetComponent<STG::TitleMenuComponent>(menuId).settingsOpen);
	inputPtr->key = DIK_A;
	GAME::UpdateGame(systems, resources, 0.016f);
	assert(!entities.GetComponent<STG::TitleMenuComponent>(menuId).settingsOpen);
	inputPtr->key = DIK_W;
	GAME::UpdateGame(systems, resources, 0.016f);
	inputPtr->key = DIK_D;
	GAME::UpdateGame(systems, resources, 0.016f);
	assert(entities.GetComponent<SCENE::SceneChangeComponent>(menuId).request);
}
