#include "game/shooting/SlimeShotGame.h"

#include "game/shooting/treasure/TreasureSystem.h"
#include "game/shooting/enemy/EnemySystem.h"
#include "game/shooting/combat/RicochetCombatSystem.h"
#include "game/shooting/room/RoomComponent.h"
#include "game/shooting/room/RoomSystem.h"
#include "game/shooting/movement/MovementSystem.h"
#include "game/shooting/shooting/BulletSystem.h"
#include "game/shooting/collision/CollisionSystem.h"
#include "game/shooting/menu/MenuSystem.h"
#include "game/shooting/combat/DamageMotionComponent.h"
#include "game/shooting/combat/HealthComponent.h"
#include "game/shooting/combat/RicochetCombatComponent.h"
#include "game/shooting/combat/StatusComponent.h"
#include "game/shooting/enemy/EnemyAIComponent.h"
#include "game/shooting/enemy/EnemyAttackComponent.h"
#include "game/shooting/enemy/EntitySpawnerComponent.h"
#include "game/shooting/enemy/SpawnTriggerComponent.h"
#include "game/shooting/menu/PauseMenuComponent.h"
#include "game/shooting/menu/TitleMenuComponent.h"
#include "game/shooting/movement/AutoScrollComponent.h"
#include "game/shooting/movement/MoveLimitComponent.h"
#include "game/shooting/movement/PlayerTrackingComponent.h"
#include "game/shooting/shooting/BulletComponent.h"
#include "game/shooting/shooting/BulletEmitterComponent.h"
#include "game/shooting/shooting/InputBulletEmitterTriggerComponent.h"
#include "game/shooting/shooting/PeriodicBulletEmitterTriggerComponent.h"
#include "game/shooting/shooting/ShootingPlayerComponent.h"
#include "game/shooting/treasure/ItemComponent.h"
#include "game/shooting/treasure/TreasureChestComponent.h"

#include "framework/application/WindowsEngineFramework.h"
#include "framework/scene/SceneCoreFramework.h"
#include "components/MovieComponent.h"
#include "components/ObjectInfoComponent.h"
#include "components/TransformComponent.h"
#include "ecs/component/StaticComponentRegistry.h"
#include "ecs/entity/EntityManager.h"

#include <algorithm>
#include <vector>

QFE::GAME::SlimeShotGame::SlimeShotGame(FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
	FRAMEWORK::WindowsEngineResources& resources)
	: systems(systems), resources(resources) {
}

bool QFE::GAME::SlimeShotGame::RegisterGameComponents(StaticComponentRegistry& registry) {
	// 保存済みのシーンを読み込めるように登録名を維持し、失敗時は以降の登録を止める。
	return
		registry.Regist<STG::TitleMenuComponent>() &&
		registry.Regist<STG::PauseMenuComponent>() &&
		registry.Regist<STG::TreasureChestComponent>() &&
		registry.Regist<STG::ItemComponent>() &&
		registry.Regist<STG::BulletEmitterComponent>() &&
		registry.Regist<STG::InputBulletEmitterTriggerComponent>() &&
		registry.Regist<STG::PeriodicBulletEmitterTriggerComponent>() &&
		registry.Regist<STG::ShootingPlayerComponent>() &&
		registry.Regist<STG::BulletComponent>() &&
		registry.Regist<STG::RicochetCombatComponent>() &&
		registry.Regist<STG::RicochetBallComponent>() &&
		registry.Regist<STG::RicochetLandingMarkerComponent>() &&
		registry.Regist<STG::DamageMotionComponent>() &&
		registry.Regist<STG::EnemyAttackComponent>() &&
		registry.Regist<STG::EnemyBulletComponent>() &&
		registry.Regist<STG::HealthComponent>() &&
		registry.Regist<STG::MoveLimitComponent>() &&
		registry.Regist<STG::PlayerTrackingComponent>() &&
		registry.Regist<STG::AutoScrollComponent>() &&
		registry.Regist<STG::EnemyAIComponent>() &&
		registry.Regist<STG::StatusComponent>() &&
		registry.Regist<STG::RoomComponent>() &&
		registry.Regist<STG::EntitySpawnerComponent>() &&
		registry.Regist<STG::SpawnTriggerComponent>();
}

void QFE::GAME::SlimeShotGame::UpdateGame(float deltaTime) {
	auto& scene = *systems.sceneManager;
	auto& entities = QFE::FRAMEWORK::GetSceneEntities(scene);
	if (QFE::FRAMEWORK::IsMainSceneCurrent(scene) && systems.sceneChangeTransition.IsFadingOut()) {
		// クリアムービー終了後も、シーンが切り替わるまでは敵弾とポーズで遷移を妨げない。
		bool finishedMovie = false;
		entities.Each<QFE::SCENE::MovieComponent>([&](uint32_t, const QFE::SCENE::MovieComponent& movie) {
			if (movie.enabled && movie.completed && !movie.nextScene.empty()) finishedMovie = true;
		});
		if (finishedMovie) return;
	}
	QFE::GAMESYSTEM::UpdateTitleMenu(systems, resources);
	QFE::GAMESYSTEM::UpdatePauseMenu(systems, resources);
	if (resources.gamePaused) return;
	// ムービーが動かす位置を通常の戦闘処理が上書きしないようにする。
	if (QFE::FRAMEWORK::HasActiveMovie(*systems.sceneManager)) return;
	// イベントなどで前フレームに HP が 0 になった場合も死亡画面へ移る。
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

void QFE::GAME::SlimeShotGame::PreDraw() {
	GAMESYSTEM::UpdateRicochetLandingMarkers(systems, resources);
}
