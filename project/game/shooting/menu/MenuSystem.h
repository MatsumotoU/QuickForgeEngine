#pragma once

namespace QFE::FRAMEWORK {
	class WindowsQuickForgeEngineSystems;
	class WindowsEngineResources;
}

namespace QFE::GAMESYSTEM {
	// タイトルと中断のどちらでも、ゲームプレイの更新に先立って操作を受け付ける。
	void UpdateTitleMenu(FRAMEWORK::WindowsQuickForgeEngineSystems& systems, FRAMEWORK::WindowsEngineResources& resources);
	void UpdatePauseMenu(FRAMEWORK::WindowsQuickForgeEngineSystems& systems, FRAMEWORK::WindowsEngineResources& resources);
}
