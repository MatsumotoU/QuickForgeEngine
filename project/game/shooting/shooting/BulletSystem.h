#pragma once

namespace QFE::FRAMEWORK {
	class WindowsQuickForgeEngineSystems;
	class WindowsEngineResources;
}

namespace QFE::GAMESYSTEM {
	/// @brief 入力に応じてプレイヤーを移動・旋回させる。発射要求は弾丸エミッター側で扱う。
	bool ShootingPlayerSystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	/// @brief 弾の移動、寿命、コライダー処理を行うシステム関数。
	bool BulletUpdateSystem(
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
