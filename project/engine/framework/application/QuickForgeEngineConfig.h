#pragma once
#include <filesystem>
#include "core/graphic/GraphicEngineConfig.h"
#include "core/ecs/component/StaticComponentRegistry.h"

namespace QFE::FRAMEWORK{

	/// @brief エンジンを立ち上げる時のコンフィグ.一斉にセーブしたり、ロードしたりを担当している
	class QuickForgeEngineConfig final {
	public:
		// ウィンドウに関するコンフィグ
		std::string wakeUpWindowName_;
		uint32_t wakeUpWindowWidth_;
		uint32_t wakeUpWindowHeight_;

		// リソース
		std::filesystem::path resourceRootDirectoryPath_;
		// グラフィック機能のコンフィグ
		QFE::GRAPHIC::GraphicEngineConfig graphicConfig_;
		// ゲーム依存のコンポーネント登録関数
		std::function<bool(QFE::StaticComponentRegistry&)> registerGameComponentsFunc_;
	};
}
