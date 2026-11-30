#pragma once

namespace QFE { class StaticComponentRegistry; }
namespace QFE::FRAMEWORK { class WindowsQuickForgeEngineSystems; class WindowsEngineResources; }

namespace QFE::GAME {
	// エディターと実行画面が同じゲームコンポーネントを登録する。
	bool RegisterGameComponents(QFE::StaticComponentRegistry& registry);
	// シーンごとのゲーム固有処理を更新する。
	void UpdateGame(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);
}
