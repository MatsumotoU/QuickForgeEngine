#pragma once

#include "EngineDefines.h"

namespace QFE::STG {
	/// @brief ダメージを受けたときの点滅とのけぞりを設定する。
	struct DamageMotionComponent {
		bool enabled = true;
		float duration = 0.35f; ///< 被弾演出の秒数。0 以下なら表示しない。
		float flashFrequency = 10.0f; ///< 赤い点滅の速さ（回／秒）。
		float recoilAngle = 0.25f; ///< のけぞる最大角度（ラジアン）。

		// 再被弾しても元の見た目を失わないよう、初回だけ退避する。
		bool active = false;
		float elapsed = 0.0f;
		float originalRotationX = 0.0f;
		QFE::MATH::Vector4 originalColor{ 1.0f, 1.0f, 1.0f, 1.0f };
		bool hasMaterial = false;
		bool hasTransform = false;

		QFE_REFLECT_BEGIN(DamageMotionComponent)
			QFE_REFLECT_MEMBER(enabled)
			QFE_REFLECT_MEMBER(duration)
			QFE_REFLECT_MEMBER(flashFrequency)
			QFE_REFLECT_MEMBER(recoilAngle)
		QFE_REFLECT_END()
	};
}
