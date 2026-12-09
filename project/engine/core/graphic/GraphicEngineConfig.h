#pragma once
#include <string>

namespace QFE::GRAPHIC {
	/// @brief グラフィックエンジンの初期設定に使う設定用データ群
	class GraphicEngineConfig final {
	public:
		std::string builtInShaderFilePath_;
	};
}
