#pragma once

namespace QFE { class EntityManager; }
namespace QFE::FRAMEWORK {
	class WindowsQuickForgeEngineSystems;
	class WindowsEngineResources;
}

namespace QFE::GAMESYSTEM {
	/// @brief 敵の発射と敵弾の移動・プレイヤーへの被弾を更新する。
	void EnemyAttackSystem(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	/// @brief HP が 0 の敵を削除する。
	void RemoveDefeatedEnemies(QFE::EntityManager& entityManager);

	/// @brief 敵のスポーン処理を行うシステム関数。
	bool EnemySpawnerSystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	/// @brief 敵の射撃処理を行うシステム関数。
	bool ShootingEnemySystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);
}
