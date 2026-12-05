#include "game/shooting/menu/PauseMenuComponent.h"
#include "game/shooting/menu/TitleMenuComponent.h"
#include "game/shooting/combat/StatusComponent.h"
#include "game/shooting/room/RoomComponent.h"
#include "game/shooting/SlimeShotGame.h"
#include "framework/application/WindowsEngineFramework.h"
#include "framework/assets/AssetsCoreFramework.h"
#include "framework/scene/SceneCoreFramework.h"
#include "components/AllComponent.h"
#include "components/EngineComponentRegistration.h"
#include "components/TextRenderComponent.h"
#include <dinput.h>
#include "ecs/component/StaticComponentRegistry.h"
#include <cassert>
#include <cmath>
#include <memory>

class MovieTestInput final : public QFE::INPUT::InputInterface {
public:
	bool skip = false;
	uint32_t key = UINT32_MAX;
	uint16_t gamepadButton = 0;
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
	bool GetGamePadPress(uint16_t button) override { return button == gamepadButton; } bool GetGamePadTrigger(uint16_t button) override { return button == gamepadButton; }
	bool GetGamePadRelease(uint16_t) override { return false; }
	QFE::MATH::Vector2 GetGamePadLeftStickDir() override { return {}; } QFE::MATH::Vector2 GetGamePadRightStickDir() override { return {}; }
};

int main() {
	using namespace QFE;
	FRAMEWORK::WindowsQuickForgeEngineSystems systems;
	FRAMEWORK::WindowsEngineResources resources;
	// 起動時と同じゲームクラスにコンポーネントを登録させる。
	GAME::SlimeShotGame game(systems, resources);
	auto registry = std::make_shared<StaticComponentRegistry>();
	assert(RegisterEngineComponents(*registry));
	// ルームコンポーネントは、エンジン共通の登録だけでは追加されない。
	assert(registry->GetComponentStorageIndex("RoomComponent") == StaticComponentRegistry::InvalidStorageIndex);
	assert(game.RegisterGameComponents(*registry));
	assert(registry->GetComponentStorageIndex("RoomComponent") != StaticComponentRegistry::InvalidStorageIndex);
	registry->Freeze();
	systems.componentRegistry = registry;
	systems.sceneManager = std::make_unique<SCENE::SceneManager>(registry);
	auto input = std::make_unique<MovieTestInput>();
	auto* inputPtr = input.get();
	systems.inputInterface = std::move(input);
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
	const auto findTitleText = [&](const char* name) -> const SCENE::Text2DComponent& {
		const SCENE::Text2DComponent* result = nullptr;
		entities.Each<SCENE::ObjectInfoComponent, SCENE::Text2DComponent>(
			[&](uint32_t, const SCENE::ObjectInfoComponent& info, const SCENE::Text2DComponent& text) {
				if (info.name == name) result = &text;
			});
		assert(result);
		return *result;
	};
	// 本番のタイトルアセットで、選択色・設定表示・音量の文字列を確認する。
	assert(entities.GetComponent<SCENE::Text2DComponent>(menuId).fontName == "TitleTest");
	inputPtr->key = DIK_S;
	game.UpdateGame(0.016f);
	assert(entities.GetComponent<STG::TitleMenuComponent>(menuId).selected == 1);
	assert(findTitleText("TitleSettings").color.z < findTitleText("TitleStart").color.z);
	inputPtr->key = DIK_D;
	game.UpdateGame(0.016f);
	assert(entities.GetComponent<STG::TitleMenuComponent>(menuId).settingsOpen);
	assert(!findTitleText("TitleStart").visible && !findTitleText("TitleHelp").visible);
	assert(findTitleText("TitleVolumeHelp").visible && findTitleText("TitleVolume").visible);
	assert(findTitleText("TitleVolume").text.starts_with("VOLUME  ") && findTitleText("TitleVolume").text.ends_with("%"));
	inputPtr->key = DIK_A;
	game.UpdateGame(0.016f);
	assert(!entities.GetComponent<STG::TitleMenuComponent>(menuId).settingsOpen);
	assert(findTitleText("TitleStart").visible && !findTitleText("TitleVolume").visible);
	inputPtr->key = DIK_W;
	game.UpdateGame(0.016f);
	inputPtr->key = DIK_D;
	game.UpdateGame(0.016f);
	assert(entities.GetComponent<SCENE::SceneChangeComponent>(menuId).request);

	// タイトルの 3 番目を選ぶと終了要求を出す。
	inputPtr->key = DIK_W;
	game.UpdateGame(0.016f);
	assert(entities.GetComponent<STG::TitleMenuComponent>(menuId).selected == 2);
	inputPtr->key = DIK_D;
	game.UpdateGame(0.016f);
	assert(resources.quitRequested);
	resources.quitRequested = false;

	// コントローラーの左スティック押し込みで開き、B で戻れる。
	assert(systems.sceneManager->ReplaceScene(SCENE::MainSceneId, "game-projects/slime-shot/assets/scenes/MainGameScene.scene"));
	// 実際の開始ムービーは上空から着地し、終了まで操作を封じる。
	uint32_t openingPlayer = UINT32_MAX;
	entities.Each<SCENE::ObjectInfoComponent>([&](uint32_t id, SCENE::ObjectInfoComponent& info) {
		if (info.name == "Player") openingPlayer = id;
	});
	assert(openingPlayer != UINT32_MAX);
	resources.inputActions = { { "MovieSkip", { "D" } } };
	inputPtr->key = UINT32_MAX;
	uint32_t openingMovie = UINT32_MAX;
	entities.Each<SCENE::ObjectInfoComponent>([&](uint32_t id, SCENE::ObjectInfoComponent& info) {
		if (info.name == "OpeningMovie") openingMovie = id;
	});
	assert(openingMovie != UINT32_MAX);
	const float openingDuration = entities.GetComponent<SCENE::MovieComponent>(openingMovie).duration;
	const float landingY = entities.GetComponent<SCENE::TransformComponent>(openingPlayer).transform.translate.y;
	FRAMEWORK::UpdateMovieComponents(systems, resources, 0.0f);
	const float startingY = entities.GetComponent<SCENE::TransformComponent>(openingPlayer).transform.translate.y;
	assert(startingY > landingY);
	assert(!FRAMEWORK::IsGameActionEnabled(*systems.sceneManager, "Up"));
	FRAMEWORK::UpdateMovieComponents(systems, resources, openingDuration * 0.5f);
	assert(entities.GetComponent<SCENE::TransformComponent>(openingPlayer).transform.translate.y < startingY);
	assert(!FRAMEWORK::IsGameActionEnabled(*systems.sceneManager, "Up"));
	FRAMEWORK::UpdateMovieComponents(systems, resources, openingDuration);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(openingPlayer).transform.translate.y - landingY) < 0.0001f);
	assert(FRAMEWORK::IsGameActionEnabled(*systems.sceneManager, "Up"));
	// スキップしても途中の高さに残らず、着地点へ移動する。
	assert(systems.sceneManager->ReplaceScene(SCENE::MainSceneId, "game-projects/slime-shot/assets/scenes/MainGameScene.scene"));
	inputPtr->key = DIK_D;
	FRAMEWORK::UpdateMovieComponents(systems, resources, 0.01f);
	assert(std::abs(entities.GetComponent<SCENE::TransformComponent>(openingPlayer).transform.translate.y - landingY) < 0.0001f);
	assert(!FRAMEWORK::HasActiveMovie(*systems.sceneManager));
	resources.inputActions = { { "Menu", { "Escape" }, -1, 0x0040 }, { "MenuUp", { "W" }, -1, 0x0001 },
		{ "MenuDown", { "S" }, -1, 0x0002 }, { "MenuConfirm", { "D" }, -1, 0x1000 }, { "MenuCancel", { "A" }, -1, 0x2000 } };
	inputPtr->key = UINT32_MAX; inputPtr->gamepadButton = 0x0040;
	game.UpdateGame(0.016f);
	assert(resources.gamePaused);
	const auto eventId = entities.CreateEntity();
	entities.AddDefaultComponent<SCENE::EventComponent>(eventId).playOnStart = true;
	FRAMEWORK::UpdateWindowsSceneSystems(systems, resources, 0.5f);
	assert(!entities.GetComponent<SCENE::EventComponent>(eventId).initialized);
	uint32_t pauseId = UINT32_MAX;
	entities.Each<STG::PauseMenuComponent>([&](uint32_t id, STG::PauseMenuComponent&) { pauseId = id; });
	assert(pauseId != UINT32_MAX && entities.GetComponent<STG::PauseMenuComponent>(pauseId).open);
	inputPtr->gamepadButton = 0x0002;
	game.UpdateGame(0.016f);
	assert(entities.GetComponent<STG::PauseMenuComponent>(pauseId).selected == 1);
	inputPtr->gamepadButton = 0x1000;
	game.UpdateGame(0.016f);
	assert(entities.GetComponent<STG::PauseMenuComponent>(pauseId).settingsOpen);
	inputPtr->gamepadButton = 0x2000;
	game.UpdateGame(0.016f);
	assert(!entities.GetComponent<STG::PauseMenuComponent>(pauseId).settingsOpen);
	game.UpdateGame(0.016f);
	assert(!resources.gamePaused);

	// Escape からも開き、タイトル遷移中は更新を止め、サブシーンを残さない。
	const auto overlay = systems.sceneManager->LoadSubScene("TestOverlay", "game-projects/slime-shot/assets/scenes/DefaultScene.scene");
	assert(overlay != SCENE::InvalidSceneId);
	inputPtr->gamepadButton = 0; inputPtr->key = DIK_ESCAPE;
	// サブシーンにポーズメニューがあっても、全体の一時停止はメインシーンで切り替える。
	assert(systems.sceneManager->SetCurrentScene(overlay));
	auto& overlayEntities = FRAMEWORK::GetSceneEntities(*systems.sceneManager);
	const auto overlayMenuId = overlayEntities.CreateEntity();
	overlayEntities.AddDefaultComponent<STG::PauseMenuComponent>(overlayMenuId);
	game.UpdateGame(0.016f);
	assert(!resources.gamePaused && !overlayEntities.GetComponent<STG::PauseMenuComponent>(overlayMenuId).open);
	assert(systems.sceneManager->SetCurrentScene(SCENE::MainSceneId));
	game.UpdateGame(0.016f);
	assert(resources.gamePaused);
	inputPtr->key = DIK_S;
	game.UpdateGame(0.016f);
	game.UpdateGame(0.016f);
	inputPtr->key = DIK_D;
	game.UpdateGame(0.016f);
	assert(resources.pauseReturningTitle);
	FRAMEWORK::UpdateWindowsSceneSystems(systems, resources, 0.016f);
	FRAMEWORK::UpdateWindowsSceneSystems(systems, resources, 0.6f);
	assert(!resources.gamePaused && !resources.pauseReturningTitle);
	assert(systems.sceneManager->GetSceneEntityManager(overlay) == nullptr);
	assert(FRAMEWORK::GetScenePath(*systems.sceneManager).find("TitleScene.scene") != std::string::npos);

	// 本編のボスを実際に入室時の球で倒し、クリアムービーを経由してタイトルへ戻る。
	assert(systems.sceneManager->ReplaceScene(SCENE::MainSceneId, "game-projects/slime-shot/assets/scenes/MainGameScene.scene"));
	const auto findByName = [&](const char* name) {
		uint32_t result = UINT32_MAX;
		entities.Each<SCENE::ObjectInfoComponent>([&](uint32_t id, SCENE::ObjectInfoComponent& info) {
			if (info.name == name) result = id;
		});
		assert(result != UINT32_MAX);
		return result;
	};
	const auto playerId = findByName("Player");
	const auto bossId = findByName("PlaceholderBoss");
	const auto roomId = findByName("BossRoom");
	const auto doorId = findByName("BossRoomDoor");
	const auto clearMovieId = findByName("BossClearMovie");
	const auto fadeId = findByName("BossClearFade");
	inputPtr->key = UINT32_MAX;
	FRAMEWORK::UpdateWindowsSceneSystems(systems, resources, 3.0f);
	game.UpdateGame(0.016f);
	assert(!entities.GetComponent<STG::RoomComponent>(roomId).started);
	assert(!FRAMEWORK::HasActiveMovie(*systems.sceneManager));
	assert(entities.GetComponent<SCENE::TransformComponent>(doorId).transform.translate.y > 0.0f);
	assert(entities.GetComponent<SCENE::MaterialComponent>(fadeId).albedoColor.w == 0.0f);

	// 撃破に必要な回数だけ短縮して、入室と初弾の命中はゲーム本体の更新で進める。
	entities.GetComponent<STG::StatusComponent>(bossId).health = 1;
	entities.GetComponent<SCENE::TransformComponent>(playerId).transform.translate = { 47.3f, 0.0f, 0.0f };
	constexpr float frameTime = 1.0f / 60.0f;
	for (int frame = 0; frame < 120 && !FRAMEWORK::HasActiveMovie(*systems.sceneManager); ++frame) {
		game.UpdateGame(frameTime);
		FRAMEWORK::UpdateWindowsSceneSystems(systems, resources, frameTime);
		entities.EndFrame();
	}
	const auto& bossRoom = entities.GetComponent<STG::RoomComponent>(roomId);
	assert(bossRoom.combatStarted && bossRoom.combatBallLaunched && bossRoom.cleared);
	assert(!entities.IsActiveEntity(bossId) && entities.GetComponent<SCENE::MovieComponent>(clearMovieId).playing);
	assert(entities.GetComponent<SCENE::TransformComponent>(doorId).transform.translate.y == 0.0f);
	assert(!FRAMEWORK::IsGameActionEnabled(*systems.sceneManager, "Up"));
	FRAMEWORK::UpdateWindowsSceneSystems(systems, resources, 0.7f);
	assert(entities.GetComponent<SCENE::TransformComponent>(playerId).transform.translate.y > 0.0f);
	FRAMEWORK::UpdateWindowsSceneSystems(systems, resources, 1.6f);
	const float fadeAlpha = entities.GetComponent<SCENE::MaterialComponent>(fadeId).albedoColor.w;
	assert(entities.GetComponent<SCENE::MovieComponent>(clearMovieId).playing && fadeAlpha > 0.0f && fadeAlpha < 1.0f);
	FRAMEWORK::UpdateWindowsSceneSystems(systems, resources, 1.0f);
	assert(entities.GetComponent<SCENE::MovieComponent>(clearMovieId).completed);
	// ムービーが終わってからシーンが切り替わるまでの間もポーズを開けない。
	inputPtr->key = DIK_ESCAPE;
	game.UpdateGame(frameTime);
	assert(!resources.gamePaused);
	FRAMEWORK::UpdateWindowsSceneSystems(systems, resources, 1.0f);
	assert(FRAMEWORK::GetScenePath(*systems.sceneManager).find("TitleScene.scene") != std::string::npos);
}
