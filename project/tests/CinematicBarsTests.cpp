#include "framework/application/CinematicBars.h"

#include <cassert>
#include <cmath>
#include <limits>

int main() {
	QFE::SCENE::CinematicBarsComponent bars;
	using QFE::FRAMEWORK::GetCinematicBarHeightRatio;
	using QFE::FRAMEWORK::UpdateCinematicBars;
	assert(GetCinematicBarHeightRatio(bars) == 0.0f);
	UpdateCinematicBars(bars, true, 0.125f);
	assert(std::abs(bars.progress - 0.5f) < 1.0e-6f);
	assert(std::abs(GetCinematicBarHeightRatio(bars) - 0.06f) < 1.0e-6f);
	UpdateCinematicBars(bars, true, 1.0f);
	assert(bars.progress == 1.0f);
	UpdateCinematicBars(bars, false, 0.125f);
	assert(std::abs(bars.progress - 0.5f) < 1.0e-6f);
	// 途中で再び禁止された場合は、現在の表示量から自然に戻る。
	UpdateCinematicBars(bars, true, 0.125f);
	assert(bars.progress == 1.0f);
	bars.enabled = false;
	UpdateCinematicBars(bars, true, 1.0f);
	assert(bars.progress == 0.0f);
	bars.enabled = true;
	bars.transitionDuration = 0.0f;
	bars.heightRatio = 2.0f;
	UpdateCinematicBars(bars, true, 0.0f);
	assert(bars.progress == 1.0f && GetCinematicBarHeightRatio(bars) == 0.5f);
	bars.heightRatio = (std::numeric_limits<float>::quiet_NaN)();
	assert(GetCinematicBarHeightRatio(bars) == 0.0f);
}
