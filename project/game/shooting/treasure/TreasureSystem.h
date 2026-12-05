#pragma once

namespace QFE::FRAMEWORK {
	class WindowsQuickForgeEngineSystems;
	class WindowsEngineResources;
}

namespace QFE::GAMESYSTEM {
	/// @brief 宝箱を開けてアイテムを排出し、着地後の取得を処理する。
	void TreasureSystem(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);
}
