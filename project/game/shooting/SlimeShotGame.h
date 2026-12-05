#pragma once

#include "core/interface/IGameSystem.h"

namespace QFE::FRAMEWORK {
	class WindowsQuickForgeEngineSystems;
	class WindowsEngineResources;
}

namespace QFE::GAME {
	class SlimeShotGame final : public IGameSystem {
	public:
		// Windows の実行環境は呼び出し元が所有し、ゲームはその寿命内で参照する。
		SlimeShotGame(FRAMEWORK::WindowsQuickForgeEngineSystems& systems, FRAMEWORK::WindowsEngineResources& resources);

		bool RegisterGameComponents(StaticComponentRegistry& registry) override;
		void UpdateGame(float deltaTime) override;
		void PreDraw() override;

	private:
		FRAMEWORK::WindowsQuickForgeEngineSystems& systems;
		FRAMEWORK::WindowsEngineResources& resources;
	};
}
