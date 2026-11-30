#include "game/shooting/ShootingGame.h"
#include "framework/scene/SceneCoreFramework.h"

#include "game/shooting/components/ShootingComponentRegistration.h"
#include "game/shooting/systems/ShootingSystem.h"
#include "components/ObjectInfoComponent.h"
#include "components/TransformComponent.h"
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
				if (direction) {
					const float value = std::clamp(FRAMEWORK::GetMasterVolume(systems) + direction * 0.1f, 0.0f, 1.0f);
					FRAMEWORK::SetMasterVolume(systems, value);
					// ゲーム設定はプロジェクト設定と分け、変更時に保存する。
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
				if (pressed(menu.cancelActionName) || pressed(menu.confirmActionName)) menu.settingsOpen = false;
			} else {
				if (pressed(menu.upActionName) || pressed(menu.downActionName)) menu.selected = 1 - menu.selected;
				if (pressed(menu.confirmActionName)) {
					if (menu.selected == 0) {
						if (auto* change = entities.GetComponentPtr<SCENE::SceneChangeComponent>(id)) change->request = true;
					} else menu.settingsOpen = true;
				}
			}
			const int volume = std::clamp(static_cast<int>(std::lround(FRAMEWORK::GetMasterVolume(systems) * 10.0f)), 0, 10);
			entities.Each<SCENE::SpriteRenderComponent>([&](uint32_t spriteId, SCENE::SpriteRenderComponent& sprite) {
				const auto* info = entities.GetComponentPtr<SCENE::ObjectInfoComponent>(spriteId);
				if (!info) return;
				const bool start = info->name == "TitleStart", settings = info->name == "TitleSettings", sound = info->name == "TitleVolume";
				const bool mainHelp = info->name == "TitleHelp", volumeHelp = info->name == "TitleVolumeHelp";
				if (!start && !settings && !sound && !mainHelp && !volumeHelp) return;
				sprite.visible = (sound || volumeHelp) ? menu.settingsOpen : !menu.settingsOpen;
				if (sound) sprite.textureName = "images/title-volume-" + std::to_string(volume) + ".png";
				if (auto* material = entities.GetComponentPtr<SCENE::MaterialComponent>(spriteId)) {
					const bool selected = (start && menu.selected == 0) || (settings && menu.selected == 1) || sound;
					material->albedoColor = selected ? MATH::Vector4{ 1.0f, 0.85f, 0.2f, 1.0f } : MATH::Vector4{ 1.0f, 1.0f, 1.0f, 1.0f };
				}
			});
		});
	}
}

bool QFE::GAME::RegisterGameComponents(QFE::StaticComponentRegistry& registry) {
	return QFE::GAME::RegisterShootingGameComponents(registry);
}

void QFE::GAME::UpdateGame(
	QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	QFE::FRAMEWORK::WindowsEngineResources& resources,
	float deltaTime) {
	UpdateTitleMenu(systems, resources);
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
	// シーンをまたぐ操作禁止を、画面演出のコンポーネントへ伝える。
	QFE::GAMESYSTEM::UpdateCinematicInputLocks(*systems.sceneManager);
	// 球を見ている間は入力による向きの変更より優先する。
	QFE::GAMESYSTEM::PrepareRicochetPlayers(systems, deltaTime);
	QFE::GAMESYSTEM::InputMovementSystem(systems, resources, deltaTime);
	QFE::GAMESYSTEM::PhysicsComponentSystem(systems, resources, deltaTime);
	// 自動移動と通常移動の後で球を進め、接触処理より先に打ち返しを判定する。
	QFE::GAMESYSTEM::RicochetCombatSystem(systems, deltaTime);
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
	// 接触による HP 更新を反映した後で、倒された敵を削除予約する。
	QFE::GAMESYSTEM::RemoveDefeatedEnemies(QFE::FRAMEWORK::GetSceneEntities(*systems.sceneManager));
	QFE::GAMESYSTEM::MoveLimitSystem(systems, resources, deltaTime);
	QFE::GAMESYSTEM::PlayerTrackingSystem(systems, resources, deltaTime);
	QFE::GAMESYSTEM::EnemySpawnerSystem(systems, resources, deltaTime);
}
