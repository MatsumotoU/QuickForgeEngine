#pragma once

#include "EngineDefines.h"

namespace QFE::SCENE {
	/// @brief 操作禁止中の画面上下の黒帯を設定する。
	struct CinematicBarsComponent {
		bool enabled = true;
		float heightRatio = 0.12f; ///< 各黒帯の高さを画面高さに対する割合で指定する。
		float transitionDuration = 0.25f; ///< 表示・非表示にかける秒数。0 以下なら即時。

		// 実行時状態。シーンには保存しない。
		bool gameInputLocked = false;
		float progress = 0.0f;

		QFE_REFLECT_BEGIN(CinematicBarsComponent)
			QFE_REFLECT_MEMBER(enabled)
			QFE_REFLECT_MEMBER(heightRatio)
			QFE_REFLECT_MEMBER(transitionDuration)
		QFE_REFLECT_END()
	};
}
