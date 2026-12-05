#include "FPSCounter.h"
#include <algorithm>
#include <time.h>

void QFE::FPSCounter::Reset() {
	elapsedTime_ = 0.0f;
	currentFPS_ = 0.0f;
	currentFrameIndex_ = 0;
	averageFPS_.fill(0.0f);
}

void QFE::FPSCounter::FrameStart() {
	// フレームの開始時間を取得
	frameStartTime_ = std::chrono::duration_cast<std::chrono::microseconds>(
		std::chrono::high_resolution_clock::now().time_since_epoch());
}

void QFE::FPSCounter::FrameEnd() {
	// フレームの終了時間を取得
	auto frameEndTime = std::chrono::duration_cast<std::chrono::microseconds>(
		std::chrono::high_resolution_clock::now().time_since_epoch());
	// 経過時間を計算
	elapsedTime_ = static_cast<float>((frameEndTime - frameStartTime_).count()) / 1000000.0f;
	if(elapsedTime_ <= 0.0f) {
		elapsedTime_ = 0.0001f; // 過去のフレームが非常に短い場合の保険
	}
	// FPSを計算
	currentFPS_ = 1.0f / elapsedTime_;

	// 過去100フレームのFPSを保持する配列に追加
	averageFPS_[currentFrameIndex_ % averageFPS_.size()] = currentFPS_;
	currentFrameIndex_++;
}

float QFE::FPSCounter::GetCurrentFPS() const {
	return currentFPS_;
}

float QFE::FPSCounter::GetAverageFPS() const {
	// 起動直後は、まだ計測していないフレームを平均の分母に含めない。
	const auto sampleCount = std::min<std::size_t>(currentFrameIndex_, averageFPS_.size());
	if (sampleCount == 0) {
		return 0.0f;
	}

	float sum = 0.0f;
	for (std::size_t index = 0; index < sampleCount; ++index) {
		sum += averageFPS_[index];
	}
	return sum / static_cast<float>(sampleCount);
}

float QFE::FPSCounter::GetDeltaTime() const {
	return elapsedTime_;
}
