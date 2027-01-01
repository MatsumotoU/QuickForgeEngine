#include "math/Easing.h"
#include <cmath>
#include <numbers>

/// @brief チートシートの代表値と折り返しの対称性を全系統で確認する
int EasingTests() {
	using namespace QFE::MATH;
	using Curve = float (*)(float) noexcept;
	struct Family {
		Curve in, out, inOut;
		float halfIn, quarterInOut;
	};
	const Family families[] = {
		{ EaseInSine, EaseOutSine, EaseInOutSine, 0.29289322f, 0.14644661f },
		{ EaseInQuad, EaseOutQuad, EaseInOutQuad, 0.25f, 0.125f },
		{ EaseInCubic, EaseOutCubic, EaseInOutCubic, 0.125f, 0.0625f },
		{ EaseInQuart, EaseOutQuart, EaseInOutQuart, 0.0625f, 0.03125f },
		{ EaseInQuint, EaseOutQuint, EaseInOutQuint, 0.03125f, 0.015625f },
		{ EaseInExpo, EaseOutExpo, EaseInOutExpo, 0.03125f, 0.015625f },
		{ EaseInCirc, EaseOutCirc, EaseInOutCirc, 0.13397460f, 0.06698730f },
		{ EaseInBack, EaseOutBack, EaseInOutBack, -0.0876975f, -0.09968184f },
		{ EaseInElastic, EaseOutElastic, EaseInOutElastic, -0.015625f, 0.01196944f },
		{ EaseInBounce, EaseOutBounce, EaseInOutBounce, 0.234375f, 0.1171875f },
	};
	const auto near = [](float a, float b) { return std::abs(a - b) < 1.e-6f; };
	for (const auto& family : families) {
		for (auto curve : { family.in, family.out, family.inOut }) {
			if (curve(-1.f) != 0.f || curve(0.f) != 0.f || curve(1.f) != 1.f || curve(2.f) != 1.f) return 1;
		}
		if (!near(family.in(0.5f), family.halfIn)) return 2;
		if (!near(family.inOut(0.25f), family.quarterInOut) || family.inOut(0.5f) != 0.5f) return 3;
		for (int i = 1; i < 128; ++i) {
			const float t = i / 128.f;
			if (!near(family.in(t), 1.f - family.out(1.f - t))) return 4;
			if (!near(family.inOut(t), 1.f - family.inOut(1.f - t))) return 5;
		}
	}
	// 反動を消さず 跳ね返りの接地点を維持する
	if (EaseOutBack(0.7f) <= 1.f || EaseOutElastic(0.15f) <= 1.f) return 6;
	for (float t : { 4.f / 11, 8.f / 11, 10.f / 11 }) {
		if (!near(EaseOutBounce(t), 1.f)) return 7;
	}

	// 成分ごとに異なる始点と終点を与えて補間率の共有を確認する
	if (!near(EaseInQuad(2.f, 10.f, 0.5f), 4.f)) return 8;
	const auto uv = EaseOutQuad(Vector2{ 2, 4 }, Vector2{ 6, 0 }, 0.5f);
	if (!near(uv.x, 5.f) || !near(uv.y, 1.f)) return 9;
	const auto color = EaseInOutSine(Vector4{ 0, 1, 2, 1 }, Vector4{ 2, 3, 4, 0 }, 0.5f);
	if (!near(color.x, 1.f) || !near(color.w, 0.5f)) return 10;
	const auto position = EaseOutBack(Vector3{ 0, 1, 2 }, Vector3{ 1, 1, 0 }, 0.7f);
	if (position.x <= 1.f || !near(position.y, 1.f) || position.z >= 0.f) return 11;

	// オイラー角の一回転が同じ姿勢への補間として消えないことを確認する
	constexpr float pi = std::numbers::pi_v<float>;
	EulerTransform start, end;
	end.scale = { 3, 2, 1 };
	end.rotate.y = 2.f * pi;
	end.translate.z = 8.f;
	const auto pose = EaseInCubic(start, end, 0.5f);
	if (!near(pose.scale.x, 1.25f) || !near(pose.rotate.y, pi / 4) || !near(pose.translate.z, 1.f)) return 12;
	if (EaseInBounce(start, end, -1.f) != start || EaseOutElastic(start, end, 2.f) != end) return 13;

	// 初期値のゼロ四元数から符号を反転した90度の回転まで最短経路で補間する
	QuaternionTransform a{}, b{};
	b.rotate.q = { 0.f, -std::sqrt(0.5f), 0.f, -std::sqrt(0.5f) };
	b.translate.x = 6.f;
	b.scale.y = 4.f;
	const auto halfway = EaseInOutCubic(a, b, 0.5f);
	if (!near(halfway.rotate.q.y, std::sin(pi / 8)) || !near(halfway.rotate.q.w, std::cos(pi / 8)) ||
		!near(halfway.translate.x, 3.f) || !near(halfway.scale.y, 2.f)) return 14;
	Quaternion opposite;
	opposite.q = -b.rotate.q;
	if (!near(EaseOutSine(b.rotate, opposite, 0.5f).Norm(), 1.f)) return 15;
	if (!near(EaseInSine(b.rotate, b.rotate, 0.5f).Norm(), 1.f)) return 16;
	return 0;
}
