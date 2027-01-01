#include "Easing.h"
#include <cmath>
#include <numbers>

namespace QFE::MATH {
	namespace {
		constexpr double Pi = std::numbers::pi;
		constexpr double Overshoot = 1.70158;

		/// @brief 両端を正確に固定し 反転時の桁落ちを抑えるため途中計算は倍精度で行う
		template<class Curve>
		float Evaluate(float t, Curve curve) noexcept {
			if (t <= 0.f) return 0.f;
			if (t >= 1.f) return 1.f;
			return static_cast<float>(curve(static_cast<double>(t)));
		}

		/// @brief 前半の加速曲線を中央で点対称に折り返す
		template<class Curve>
		float Symmetric(float t, Curve curve) noexcept {
			return Evaluate(t, [curve](double x) {
				if (x == 0.5) return 0.5;
				return x < 0.5 ? 0.5 * curve(2 * x) : 1 - 0.5 * curve(2 * (1 - x));
			});
		}

		/// @brief 跳ね返るたびに滞空時間を半分にした放物線を接続する
		double Bounce(double x) noexcept {
			const double u = x * 2.75;
			if (u < 1) return u * u;
			if (u < 2) return 0.75 + (u - 1.5) * (u - 1.5);
			if (u < 2.5) return 0.9375 + (u - 2.25) * (u - 2.25);
			return 0.984375 + (u - 2.625) * (u - 2.625);
		}

		/// @brief 反動の強さを片道と往復で調整する
		double Back(double x, double amount) noexcept {
			return x * x * (x + amount * (x - 1));
		}

		/// @brief 終点からの距離に応じて振幅を指数減衰させる
		double Elastic(double x, double period) noexcept {
			return std::exp2(10 * (x - 1)) * std::cos(2 * Pi * (x - 1) / period);
		}
	}

	float EaseInSine(float t) noexcept {
		return Evaluate(t, [](double x) { return 1 - std::cos(Pi * x / 2); });
	}
	float EaseOutSine(float t) noexcept {
		return Evaluate(t, [](double x) { return std::sin(Pi * x / 2); });
	}
	float EaseInOutSine(float t) noexcept {
		return Symmetric(t, [](double x) { return 1 - std::cos(Pi * x / 2); });
	}

	float EaseInQuad(float t) noexcept {
		return Evaluate(t, [](double x) { return x * x; });
	}
	float EaseOutQuad(float t) noexcept {
		return Evaluate(t, [](double x) { const double u = 1 - x; return 1 - u * u; });
	}
	float EaseInOutQuad(float t) noexcept {
		return Symmetric(t, [](double x) { return x * x; });
	}

	float EaseInCubic(float t) noexcept {
		return Evaluate(t, [](double x) { return x * x * x; });
	}
	float EaseOutCubic(float t) noexcept {
		return Evaluate(t, [](double x) { const double u = 1 - x; return 1 - u * u * u; });
	}
	float EaseInOutCubic(float t) noexcept {
		return Symmetric(t, [](double x) { return x * x * x; });
	}

	float EaseInQuart(float t) noexcept {
		return Evaluate(t, [](double x) { return x * x * x * x; });
	}
	float EaseOutQuart(float t) noexcept {
		return Evaluate(t, [](double x) { const double u = 1 - x; return 1 - u * u * u * u; });
	}
	float EaseInOutQuart(float t) noexcept {
		return Symmetric(t, [](double x) { return x * x * x * x; });
	}

	float EaseInQuint(float t) noexcept {
		return Evaluate(t, [](double x) { return x * x * x * x * x; });
	}
	float EaseOutQuint(float t) noexcept {
		return Evaluate(t, [](double x) { const double u = 1 - x; return 1 - u * u * u * u * u; });
	}
	float EaseInOutQuint(float t) noexcept {
		return Symmetric(t, [](double x) { return x * x * x * x * x; });
	}

	float EaseInExpo(float t) noexcept {
		return Evaluate(t, [](double x) { return std::exp2(10 * (x - 1)); });
	}
	float EaseOutExpo(float t) noexcept {
		return Evaluate(t, [](double x) { return 1 - std::exp2(-10 * x); });
	}
	float EaseInOutExpo(float t) noexcept {
		return Symmetric(t, [](double x) { return std::exp2(10 * (x - 1)); });
	}

	float EaseInCirc(float t) noexcept {
		return Evaluate(t, [](double x) { return 1 - std::sqrt(1 - x * x); });
	}
	float EaseOutCirc(float t) noexcept {
		return Evaluate(t, [](double x) { return std::sqrt(x * (2 - x)); });
	}
	float EaseInOutCirc(float t) noexcept {
		return Symmetric(t, [](double x) { return 1 - std::sqrt(1 - x * x); });
	}

	float EaseInBack(float t) noexcept {
		return Evaluate(t, [](double x) { return Back(x, Overshoot); });
	}
	float EaseOutBack(float t) noexcept {
		return Evaluate(t, [](double x) { return 1 - Back(1 - x, Overshoot); });
	}
	float EaseInOutBack(float t) noexcept {
		return Symmetric(t, [](double x) { return Back(x, Overshoot * 1.525); });
	}

	float EaseInElastic(float t) noexcept {
		return Evaluate(t, [](double x) { return Elastic(x, 0.3); });
	}
	float EaseOutElastic(float t) noexcept {
		return Evaluate(t, [](double x) { return 1 - Elastic(1 - x, 0.3); });
	}
	float EaseInOutElastic(float t) noexcept {
		return Symmetric(t, [](double x) { return Elastic(x, 0.45); });
	}

	float EaseInBounce(float t) noexcept {
		return Evaluate(t, [](double x) { return 1 - Bounce(1 - x); });
	}
	float EaseOutBounce(float t) noexcept {
		return Evaluate(t, [](double x) { return Bounce(x); });
	}
	float EaseInOutBounce(float t) noexcept {
		return Symmetric(t, [](double x) { return 1 - Bounce(1 - x); });
	}
}
