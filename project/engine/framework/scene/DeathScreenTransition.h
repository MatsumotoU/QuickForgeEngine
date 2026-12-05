#pragma once

#include "components/DeathScreenComponent.h"
#include <algorithm>
#include <cmath>

namespace QFE::FRAMEWORK {
	// 演出時間は実時間、ゲームやアニメーションの更新は倍率を掛けた時間を使う。
	inline float DeathScreenProgress(const SCENE::DeathScreenComponent& death) {
		if (!std::isfinite(death.duration) || death.duration <= 0.0f) return 1.0f;
		return std::clamp(death.elapsed / death.duration, 0.0f, 1.0f);
	}
	inline float DeathScreenFade(const SCENE::DeathScreenComponent& death) {
		const float t = DeathScreenProgress(death);
		return t * t * (3.0f - 2.0f * t);
	}
	inline float DeathScreenTimeScale(const SCENE::DeathScreenComponent& death) {
		const float initial = std::isfinite(death.initialTimeScale)
			? std::clamp(death.initialTimeScale, 0.0f, 1.0f) : 0.25f;
		const float minimum = std::isfinite(death.minimumTimeScale)
			? std::clamp(death.minimumTimeScale, 0.0f, initial) : (std::min)(0.1f, initial);
		// 終了時の倍率は開始時を超えないようにし、途中で加速しない。
		return initial - (initial - minimum) * DeathScreenFade(death);
	}
	inline float DeathScreenFov(const SCENE::DeathScreenComponent& death, float normalFovRadians) {
		// 元のカメラ設定は変更せず、描画用の視野角だけを実時間で戻す。
		constexpr float radiansPerDegree = 0.01745329251994329577f;
		const float degrees = std::isfinite(death.hitFovDegrees)
			? std::clamp(death.hitFovDegrees, 1.0f, 179.0f) : 30.0f;
		const float t = std::isfinite(death.fovRecoveryDuration) && death.fovRecoveryDuration > 0.0f
			? std::clamp(death.elapsed / death.fovRecoveryDuration, 0.0f, 1.0f) : 1.0f;
		const float eased = t * t * (3.0f - 2.0f * t);
		const float hitFov = degrees * radiansPerDegree;
		return hitFov + (normalFovRadians - hitFov) * eased;
	}
}
