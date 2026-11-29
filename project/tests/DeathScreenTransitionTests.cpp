#include "framework/scene/DeathScreenTransition.h"
#include <cassert>
#include <cmath>

int main() {
	QFE::SCENE::DeathScreenComponent death;
	death.duration = 2.0f;
	death.minimumTimeScale = 0.1f;
	// 倍率は 1 から緩やかに下がり、画面は反対に黒へ近づく。
	assert(QFE::FRAMEWORK::DeathScreenFade(death) == 0.0f);
	assert(QFE::FRAMEWORK::DeathScreenTimeScale(death) == 1.0f);
	// 指定角から元の視野角へ復帰し、設定値そのものは変更しない。
	const float normalFov = 0.45f;
	assert(std::abs(QFE::FRAMEWORK::DeathScreenFov(death, normalFov) - 0.52359878f) < 0.0001f);
	death.elapsed = 0.5f;
	assert(std::abs(QFE::FRAMEWORK::DeathScreenFov(death, normalFov) - (0.52359878f + normalFov) * 0.5f) < 0.0001f);
	death.elapsed = 1.0f;
	assert(std::abs(QFE::FRAMEWORK::DeathScreenFov(death, normalFov) - normalFov) < 0.0001f);
	death.elapsed = 1.0f;
	assert(std::abs(QFE::FRAMEWORK::DeathScreenFade(death) - 0.5f) < 0.0001f);
	assert(std::abs(QFE::FRAMEWORK::DeathScreenTimeScale(death) - 0.55f) < 0.0001f);
	death.elapsed = 3.0f;
	assert(QFE::FRAMEWORK::DeathScreenFade(death) == 1.0f);
	assert(std::abs(QFE::FRAMEWORK::DeathScreenTimeScale(death) - 0.1f) < 0.0001f);
	// 時間が不正でも遷移を無期限に待たない。
	death.duration = 0.0f;
	assert(QFE::FRAMEWORK::DeathScreenProgress(death) == 1.0f);
}
