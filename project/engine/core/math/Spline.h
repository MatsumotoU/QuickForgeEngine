#pragma once
#include "transform/Transform.h"

namespace QFE::MATH {
	/// @brief カメラとスプライン移動で共有する制御点
	struct SplineControlPoint {
		EulerTransform point{};
		/// @brief 次の制御点までの秒数は旧形式の初期値を引き継ぐ
		float nextMoveTime = 1.0f;
	};
}
