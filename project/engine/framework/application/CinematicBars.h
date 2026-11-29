#pragma once

#include "components/CinematicBarsComponent.h"
#include <algorithm>
#include <cmath>

namespace QFE::FRAMEWORK {
	/// @brief フレーム時間に応じて黒帯の表示量を更新する。
	inline void UpdateCinematicBars(SCENE::CinematicBarsComponent& bars, bool inputBlocked, float deltaTime) {
		const bool show = bars.enabled && inputBlocked;
		if (!std::isfinite(bars.progress)) bars.progress = 0.0f;
		bars.progress = std::clamp(bars.progress, 0.0f, 1.0f);
		if (!std::isfinite(bars.transitionDuration) || bars.transitionDuration <= 0.0f) {
			bars.progress = show ? 1.0f : 0.0f;
			return;
		}
		if (!std::isfinite(deltaTime) || deltaTime <= 0.0f) return;
		const float step = deltaTime / bars.transitionDuration;
		bars.progress = std::clamp(bars.progress + (show ? step : -step), 0.0f, 1.0f);
	}

	/// @brief イージングを適用した黒帯一つ分の画面高さの割合を返す。
	inline float GetCinematicBarHeightRatio(const SCENE::CinematicBarsComponent& bars) {
		if (!std::isfinite(bars.progress) || !std::isfinite(bars.heightRatio)) return 0.0f;
		const float t = std::clamp(bars.progress, 0.0f, 1.0f);
		return std::clamp(bars.heightRatio, 0.0f, 0.5f) * t * t * (3.0f - 2.0f * t);
	}
}
