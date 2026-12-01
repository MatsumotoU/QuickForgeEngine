#include "game/shooting/ShootingGameModule.h"
#include "framework/scene/SceneCoreFramework.h"

#include "game/shooting/ShootingComponentRegistration.h"
#include "game/shooting/systems/ShootingSystem.h"
#include "components/ObjectInfoComponent.h"
#include "components/TransformComponent.h"
#include "components/TransformHierarchy.h"
#include "components/SpriteRenderComponent.h"
#include "components/MaterialComponent.h"
#include "components/SceneChangeComponent.h"
#include "framework/audio/AudioFrameWork.h"
#include "framework/assets/AssetsCoreFramework.h"
#include "ecs/entity/EntityManager.h"
#include "core/logger/MyDebugLog.h"
#include <algorithm>
#include <vector>
#include <fstream>
#include <cmath>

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

	void UpdateTitleMenu(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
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
			entities.Each<SCENE::SpriteRenderComponent>([&](uint32_t spriteId, SCENE::SpriteRenderComponent& sprite) {
				const auto* info = entities.GetComponentPtr<SCENE::ObjectInfoComponent>(spriteId);
				if (!info) return;
				const bool start = info->name == "TitleStart", settings = info->name == "TitleSettings", sound = info->name == "TitleVolume";
				const bool quit = info->name == "TitleQuit";
				const bool mainHelp = info->name == "TitleHelp", volumeHelp = info->name == "TitleVolumeHelp";
				if (!start && !settings && !quit && !sound && !mainHelp && !volumeHelp) return;
				sprite.visible = (sound || volumeHelp) ? menu.settingsOpen : !menu.settingsOpen;
				if (sound) sprite.textureName = "images/title-volume-" + std::to_string(volume) + ".png";
				if (auto* material = entities.GetComponentPtr<SCENE::MaterialComponent>(spriteId)) {
					const bool selected = (start && menu.selected == 0) || (settings && menu.selected == 1) || (quit && menu.selected == 2) || sound;
					material->albedoColor = selected ? MATH::Vector4{ 1.0f, 0.85f, 0.2f, 1.0f } : MATH::Vector4{ 1.0f, 1.0f, 1.0f, 1.0f };
				}
			});
		});
	}

	void UpdatePauseMenu(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources) {
		using namespace QFE;
		auto& scene = *systems.sceneManager;
		// 一時停止状態は全シーン共通なので、メインシーンのメニューだけが切り替える。
		if (scene.GetCurrentSceneId() != SCENE::MainSceneId) return;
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
}

bool QFE::GAME::RegisterGameComponents(QFE::StaticComponentRegistry& registry) {
	return QFE::GAME::RegisterShootingGameComponents(registry);
}

std::vector<QFE::FRAMEWORK::RoomRegion> QFE::GAME::CollectRoomRegions(const EntityManager& entities) {
	std::vector<FRAMEWORK::RoomRegion> regions;
	entities.Each<STG::RoomComponent, SCENE::TransformComponent>(
		[&](uint32_t id, const STG::RoomComponent& room, const SCENE::TransformComponent&) {
			// 部屋の範囲はワールド軸に沿い、中心の位置だけに親の変換を適用する。
			const auto world = SCENE::GetWorldMatrix(entities, id);
			regions.push_back({ id, { world.m[3][0], world.m[3][1], world.m[3][2] },
				room.halfExtents, room.cameraOffset, room.cameraEnabled });
		});
	return regions;
}

void QFE::GAME::UpdateGame(
	QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	QFE::FRAMEWORK::WindowsEngineResources& resources,
	float deltaTime) {
	UpdateTitleMenu(systems, resources);
	UpdatePauseMenu(systems, resources);
	if (resources.gamePaused) return;
	// ムービーが動かす位置を通常の戦闘処理が上書きしないようにする。
	if (QFE::FRAMEWORK::HasActiveMovie(*systems.sceneManager)) return;
	// イベントなどで前フレームに HP が 0 になった場合も死亡画面へ移る。
	auto& entities = QFE::FRAMEWORK::GetSceneEntities(*systems.sceneManager);
	std::vector<uint32_t> defeatedPlayers;
	entities.Each<QFE::STG::StatusComponent>([&](uint32_t id, QFE::STG::StatusComponent& status) {
		const auto* info = entities.GetComponentPtr<QFE::SCENE::ObjectInfoComponent>(id);
		if (!status.health && info && std::find(info->tags.begin(), info->tags.end(), "Player") != info->tags.end())
			defeatedPlayers.push_back(id);
	});
	for (const uint32_t id : defeatedPlayers) QFE::GAMESYSTEM::RecordPlayerDeath(entities, id, UINT32_MAX, UINT32_MAX);
	if (QFE::FRAMEWORK::HasActiveDeathScreen(*systems.sceneManager)) {
		// 新たな入力・衝突・発射を受け付けず、残った物体はスローで動かす。
		QFE::GAMESYSTEM::PhysicsComponentSystem(systems, resources, deltaTime);
		QFE::GAMESYSTEM::UpdateDamageMotions(systems, deltaTime);
		entities.Each<QFE::STG::EnemyBulletComponent, QFE::SCENE::TransformComponent>(
			[&](uint32_t, QFE::STG::EnemyBulletComponent& bullet, QFE::SCENE::TransformComponent& transform) {
				transform.transform.translate += bullet.direction * ((std::max)(bullet.speed, 0.0f) * (std::max)(deltaTime, 0.0f));
			});
		return;
	}
	// ゲーム固有の処理だけを更新し、シーン共通処理はフレームワーク側に任せる。
	QFE::GAMESYSTEM::AutoScrollSystem(systems, resources, deltaTime);
	QFE::GAMESYSTEM::EncounterRoomSystem(systems, resources, deltaTime);
	// 全滅でムービーが要求されたフレームから、戦闘と入力の更新を止める。
	if (QFE::FRAMEWORK::HasActiveMovie(*systems.sceneManager)) return;
	// シーンをまたぐ操作禁止を、画面演出のコンポーネントへ伝える。
	QFE::GAMESYSTEM::UpdateCinematicInputLocks(*systems.sceneManager);
	// 球を見ている間は入力による向きの変更より優先する。
	QFE::GAMESYSTEM::PrepareRicochetPlayers(systems, deltaTime);
	QFE::GAMESYSTEM::InputMovementSystem(systems, resources, deltaTime);
	QFE::GAMESYSTEM::PhysicsComponentSystem(systems, resources, deltaTime);
	// 自動移動と通常移動の後で球を進め、接触処理より先に打ち返しを判定する。
	QFE::GAMESYSTEM::RicochetCombatSystem(systems, deltaTime, resources.collisionGroups);
	// 移動や打ち返しの回転後に、被弾時ののけぞりを重ねる。
	QFE::GAMESYSTEM::UpdateDamageMotions(systems, deltaTime);
	QFE::GAMESYSTEM::ShootingPlayerSystem(systems, resources, deltaTime);
	QFE::GAMESYSTEM::ShootingEnemySystem(systems, resources, deltaTime);
	QFE::GAMESYSTEM::EnemyAttackSystem(systems, resources, deltaTime);
	// 死亡したフレームも以後の戦闘更新を行わず、最後の攻撃を画面に残す。
	if (QFE::FRAMEWORK::HasActiveDeathScreen(*systems.sceneManager)) return;
	QFE::GAMESYSTEM::BulletEmitterTriggerSystem(systems, resources, deltaTime);
	QFE::GAMESYSTEM::BulletEmitterSystem(systems, resources, deltaTime);
	QFE::GAMESYSTEM::BulletUpdateSystem(systems, resources, deltaTime);
	QFE::GAMESYSTEM::CollisionSystem(systems, resources, deltaTime);
	if (QFE::FRAMEWORK::HasActiveDeathScreen(*systems.sceneManager)) return;
	QFE::GAMESYSTEM::TreasureSystem(systems, resources, deltaTime);
	if (QFE::FRAMEWORK::HasActiveDeathScreen(*systems.sceneManager)) return;
	// 接触による HP 更新を反映した後で、倒された敵を削除予約する。
	QFE::GAMESYSTEM::RemoveDefeatedEnemies(QFE::FRAMEWORK::GetSceneEntities(*systems.sceneManager));
	QFE::GAMESYSTEM::MoveLimitSystem(systems, resources, deltaTime);
	QFE::GAMESYSTEM::PlayerTrackingSystem(systems, resources, deltaTime);
	QFE::GAMESYSTEM::EnemySpawnerSystem(systems, resources, deltaTime);
}
