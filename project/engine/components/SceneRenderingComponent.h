#pragma once
#include "core/EngineDefines.h"
#include <string>

namespace QFE::SCENE {
	/// @brief 描画結果を参照するシーンを指定する
	struct SceneRenderingComponent {
		/// @brief 実行時のハンドルに依存しないシーンアセットのファイル名
		std::string sceneName;

		QFE_REFLECT_BEGIN(SceneRenderingComponent)
			QFE_REFLECT_MEMBER(sceneName)
		QFE_REFLECT_END()
	};
}
