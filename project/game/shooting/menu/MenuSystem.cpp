#include "game/shooting/menu/MenuSystem.h"

#include "framework/application/WindowsEngineFramework.h"
#include "framework/scene/SceneCoreFramework.h"
#include "framework/audio/AudioFrameWork.h"
#include "framework/assets/AssetsCoreFramework.h"
#include "components/ObjectInfoComponent.h"
#include "components/MaterialComponent.h"
#include "components/SceneChangeComponent.h"
#include "components/SpriteRenderComponent.h"
#include "components/TextRenderComponent.h"
#include "ecs/entity/EntityManager.h"
#include "core/logger/MyDebugLog.h"
#include "game/shooting/menu/PauseMenuComponent.h"
#include "game/shooting/menu/TitleMenuComponent.h"

#include <algorithm>
#include <cmath>
#include <fstream>

namespace {
	// タイトルとゲーム中の設定画面で同じ音量と保存先を使う。
	void AdjustMasterVolume(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems, int direction) {
		if (!direction) return;
		const auto settingsPath = QFE::FRAMEWORK::ASSETS::GetProjectRoot() / "user-settings.json";
		const float value = std::clamp(QFE::FRAMEWORK::GetMasterVolume(systems) + direction * 0.1f, 0.0f, 1.0f);
		QFE::FRAMEWORK::SetMasterVolume(systems, value);
		nlohmann::json data = nlohmann::json::object();
		std::ifstream existing(settingsPath);
		if (existing) data = nlohmann::json::parse(existing, nullptr, false);
		existing.close();
		if (!data.is_object()) QFE_LOG("Invalid audio settings; existing file was preserved", QFE::LogLevel::Warning);
		else {
			data["masterVolume"] = value;
			std::ofstream file(settingsPath);
			if (file) file << data.dump(4);
			else QFE_LOG("Failed to save audio settings", QFE::LogLevel::Warning);
		}
	}
}

// 選択と音量設定を更新し、タイトル画面の表示に反映する。
void QFE::GAMESYSTEM::UpdateTitleMenu(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	QFE::FRAMEWORK::WindowsEngineResources& resources) {
	using namespace QFE;
	auto& entities = FRAMEWORK::GetSceneEntities(*systems.sceneManager);
	entities.Each<STG::TitleMenuComponent>([&](uint32_t id, STG::TitleMenuComponent& menu) {
		const auto settingsPath = FRAMEWORK::ASSETS::GetProjectRoot() / "user-settings.json";
		if (!menu.initialized) {
			menu.initialized = true;
			std::ifstream file(settingsPath);
			const auto data = nlohmann::json::parse(file, nullptr, false);
			if (data.is_object() && data.contains("masterVolume") && data["masterVolume"].is_number())
				FRAMEWORK::SetMasterVolume(systems, data["masterVolume"].get<float>());
		}
		const auto pressed = [&](const std::string& action) { return FRAMEWORK::GetActionTrigger(systems.inputInterface.get(), resources.inputActions, action); };
		if (menu.settingsOpen) {
			const int direction = (pressed(menu.upActionName) ? 1 : 0) - (pressed(menu.downActionName) ? 1 : 0);
			AdjustMasterVolume(systems, direction);
			if (pressed(menu.cancelActionName) || pressed(menu.confirmActionName)) menu.settingsOpen = false;
		} else {
			if (pressed(menu.upActionName)) menu.selected = (menu.selected + 2) % 3;
			if (pressed(menu.downActionName)) menu.selected = (menu.selected + 1) % 3;
			if (pressed(menu.confirmActionName)) {
				if (menu.selected == 0) {
					if (auto* change = entities.GetComponentPtr<SCENE::SceneChangeComponent>(id)) change->request = true;
				} else if (menu.selected == 1) menu.settingsOpen = true;
				else resources.quitRequested = true;
			}
		}
		const int volume = std::clamp(static_cast<int>(std::lround(FRAMEWORK::GetMasterVolume(systems) * 10.0f)), 0, 10);
		entities.Each<SCENE::ObjectInfoComponent>([&](uint32_t itemId, const SCENE::ObjectInfoComponent& info) {
			const bool start = info.name == "TitleStart", settings = info.name == "TitleSettings", sound = info.name == "TitleVolume";
			const bool quit = info.name == "TitleQuit";
			const bool mainHelp = info.name == "TitleHelp", volumeHelp = info.name == "TitleVolumeHelp";
			if (!start && !settings && !quit && !sound && !mainHelp && !volumeHelp) return;
			const bool visible = (sound || volumeHelp) ? menu.settingsOpen : !menu.settingsOpen;
			const bool selected = (start && menu.selected == 0) || (settings && menu.selected == 1) || (quit && menu.selected == 2) || sound;
			const MATH::Vector4 color = selected ? MATH::Vector4{ 1.0f, 0.85f, 0.2f, 1.0f } : MATH::Vector4{ 1.0f, 1.0f, 1.0f, 1.0f };
			if (auto* text = entities.GetComponentPtr<SCENE::Text2DComponent>(itemId)) {
				text->visible = visible;
				text->color = color;
				// 設定値は画像を差し替えず、MSDF で表示する文字列に反映する。
				if (sound) text->text = "VOLUME  " + std::to_string(volume * 10) + "%";
			} else if (auto* sprite = entities.GetComponentPtr<SCENE::SpriteRenderComponent>(itemId)) {
				// 画像で作った既存のタイトルシーンも、以前と同じ選択操作で使える。
				sprite->visible = visible;
				if (sound) sprite->textureName = "images/title-volume-" + std::to_string(volume) + ".png";
				if (auto* material = entities.GetComponentPtr<SCENE::MaterialComponent>(itemId)) material->albedoColor = color;
			}
		});
	});
}

// 中断中の操作と表示を更新して、通常のゲーム更新に中断状態を伝える。
void QFE::GAMESYSTEM::UpdatePauseMenu(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	QFE::FRAMEWORK::WindowsEngineResources& resources) {
	using namespace QFE;
	auto& scene = *systems.sceneManager;
	// 一時停止状態は全シーン共通なので、メインシーンのメニューだけが切り替える。
	if (!FRAMEWORK::IsMainSceneCurrent(scene)) return;
	auto& entities = FRAMEWORK::GetSceneEntities(scene);
	entities.Each<STG::PauseMenuComponent>([&](uint32_t id, STG::PauseMenuComponent& menu) {
		const auto pressed = [&](const std::string& action) { return FRAMEWORK::GetActionTrigger(systems.inputInterface.get(), resources.inputActions, action); };
		if (!menu.open && !FRAMEWORK::HasActiveMovie(scene) && !FRAMEWORK::HasActiveDeathScreen(scene) &&
			FRAMEWORK::IsGameActionEnabled(scene, menu.openActionName) && pressed(menu.openActionName)) {
			menu.open = true; menu.selected = 0; menu.settingsOpen = false;
		} else if (menu.open && !menu.returningTitle) {
			if (menu.settingsOpen) {
				const int direction = (pressed(menu.upActionName) ? 1 : 0) - (pressed(menu.downActionName) ? 1 : 0);
				AdjustMasterVolume(systems, direction);
				if (pressed(menu.cancelActionName) || pressed(menu.confirmActionName)) menu.settingsOpen = false;
			} else if (pressed(menu.cancelActionName) || pressed(menu.openActionName)) {
				menu.open = false;
			} else {
				if (pressed(menu.upActionName)) menu.selected = (menu.selected + 2) % 3;
				if (pressed(menu.downActionName)) menu.selected = (menu.selected + 1) % 3;
				if (pressed(menu.confirmActionName)) {
					if (menu.selected == 0) menu.open = false;
					else if (menu.selected == 1) menu.settingsOpen = true;
					else if (auto* change = entities.GetComponentPtr<SCENE::SceneChangeComponent>(id)) {
						if (change->nextSceneNumber < change->sceneNames.size() &&
							!FRAMEWORK::ResolveSceneSpawnAsset(change->sceneNames[change->nextSceneNumber]).empty()) {
							change->request = true; menu.returningTitle = true; resources.pauseReturningTitle = true;
						} else QFE_LOG("Pause menu title scene is missing", QFE::LogLevel::Error);
					}
				}
			}
		}
		resources.gamePaused = menu.open;
		const int volume = std::clamp(static_cast<int>(std::lround(FRAMEWORK::GetMasterVolume(systems) * 10.0f)), 0, 10);
		entities.Each<SCENE::SpriteRenderComponent>([&](uint32_t spriteId, SCENE::SpriteRenderComponent& sprite) {
			const auto* info = entities.GetComponentPtr<SCENE::ObjectInfoComponent>(spriteId);
			if (!info) return;
			const auto& name = info->name;
			const bool background = name == "PauseBackground", resume = name == "PauseResume", settings = name == "PauseSettings";
			const bool title = name == "PauseTitle", sound = name == "PauseVolume", help = name == "PauseHelp", volumeHelp = name == "PauseVolumeHelp";
			if (!background && !resume && !settings && !title && !sound && !help && !volumeHelp) return;
			sprite.visible = menu.open && (background || ((sound || volumeHelp) ? menu.settingsOpen : !menu.settingsOpen));
			if (sound) sprite.textureName = "images/title-volume-" + std::to_string(volume) + ".png";
			if (!background) {
				if (auto* material = entities.GetComponentPtr<SCENE::MaterialComponent>(spriteId)) {
					const bool selected = (resume && menu.selected == 0) || (settings && menu.selected == 1) || (title && menu.selected == 2) || sound;
					material->albedoColor = selected ? MATH::Vector4{ 1.0f, 0.85f, 0.2f, 1.0f } : MATH::Vector4{ 1.0f, 1.0f, 1.0f, 1.0f };
				}
			}
		});
	});
}
