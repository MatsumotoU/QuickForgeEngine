#pragma once
#include "framework/application/WindowsEngineFramework.h"
#include "framework/application/WindowsEngineResources.h"

#include "resources/shaders/shaderStructs/hlslTypeToCpp.h"

namespace QFE { class EntityManager; }

namespace QFE::GAMESYSTEM {
	/// @brief 宝箱を開けてアイテムを排出し、着地後の取得を処理する。
	void TreasureSystem(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);
	/// @brief 敵の発射と敵弾の移動・プレイヤーへの被弾を更新する。
	void EnemyAttackSystem(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);
	/// @brief ダメージを適用し、死亡した場合は原因と攻撃元を記録する。
	bool ApplyPlayerDamage(QFE::EntityManager& entities, uint32_t playerId, uint32_t damage,
		uint32_t causeId, uint32_t attackerId);
	/// @brief HP が 0 になったプレイヤーの死亡画面と最後の原因を記録する。
	void RecordPlayerDeath(QFE::EntityManager& entities, uint32_t playerId, uint32_t causeId, uint32_t attackerId);
	/// @brief 被弾演出を開始し、既に演出中なら元の見た目を保持して延長する。
	void TriggerDamageMotion(QFE::EntityManager& entities, uint32_t entityId);
	/// @brief 被弾演出を進め、終了後に元の見た目へ戻す。
	void UpdateDamageMotions(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems, float deltaTime);
	/// @brief 打ち返せそうな落下中の球へ向き、入力による向きの更新前に構える。
	void PrepareRicochetPlayers(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems, float deltaTime);
	/// @brief 遭遇時の球の発射・反射・打ち返しと、戦闘終了後の回収を更新する。
	void RicochetCombatSystem(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems, float deltaTime,
		const QFE::SCENE::CollisionGroupSettings& groups = {});
	/// @brief プレイヤーと敵の接触時にダメージと吹き飛ばしを適用する。
	void ApplyRicochetPlayerContact(QFE::EntityManager& entities, uint32_t playerId, uint32_t otherId);
	/// @brief HP が 0 の敵を削除する。
	void RemoveDefeatedEnemies(QFE::EntityManager& entityManager);

	/// @brief 入室時や既存プレイヤー設定による操作禁止を調べる。
	bool HasGameSpecificInputLock(QFE::EntityManager& entityManager);
	/// @brief ゲーム固有の操作禁止を各シーンの黒帯コンポーネントへ反映する。
	void UpdateCinematicInputLocks(QFE::SCENE::SceneManager& sceneManager);
	/// @brief 部屋への入室と敵の消滅に応じて扉を開閉する。
	bool EncounterRoomSystem(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);
	/// @brief 入力に応じて位置を移動するか、PhysicsComponentへ力を加える。
	bool InputMovementSystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	/// @brief PhysicsComponentの速度と加速度をTransformへ反映する。
	bool PhysicsComponentSystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	/// @brief プレイヤーの自動スクロール処理を行うシステム関数。
	bool AutoScrollSystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	/// @brief プレイヤーの移動、回転、射撃処理を行うシステム関数。
	bool ShootingPlayerSystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	/// @brief 敵のスポーン処理を行うシステム関数。
	bool EnemySpawnerSystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	/// @brief 敵の射撃処理を行うシステム関数。
	bool ShootingEnemySystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	/// @brief 弾の移動、寿命、コライダー処理を行うシステム関数。
	bool BulletUpdateSystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	/// @brief コライダーの処理を行うシステム関数。
	bool CollisionSystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	/// @brief プレイヤーの自動トラッキング処理を行うシステム関数。
	bool PlayerTrackingSystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	/// @brief 移動制限コンポーネントの処理を行うシステム関数。
	bool MoveLimitSystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	/// @brief 弾丸エミッターの処理を行うシステム関数。
	bool BulletEmitterSystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	/// @brief 入力または一定間隔で弾丸エミッターへ発射要求を送る。
	bool BulletEmitterTriggerSystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);
}
