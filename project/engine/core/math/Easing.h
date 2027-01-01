#pragma once
#include "transform/Transform.h"
#include "vector/Vector2.h"
#include <concepts>

/// @file
/// @brief イージング関数チートシート https://easings.net/ja に対応する補間率
/// @details 入力 t は 0 から 1 に制限する
/// Back と Elastic の出力は範囲外への動きを保つため制限しない
namespace QFE::MATH {
	/// @brief 正弦波によるイーズイン
	[[nodiscard]] float EaseInSine(float t) noexcept;
	/// @brief 正弦波によるイーズアウト
	[[nodiscard]] float EaseOutSine(float t) noexcept;
	/// @brief 正弦波によるイーズインアウト
	[[nodiscard]] float EaseInOutSine(float t) noexcept;

	/// @brief 2次曲線によるイーズイン
	[[nodiscard]] float EaseInQuad(float t) noexcept;
	/// @brief 2次曲線によるイーズアウト
	[[nodiscard]] float EaseOutQuad(float t) noexcept;
	/// @brief 2次曲線によるイーズインアウト
	[[nodiscard]] float EaseInOutQuad(float t) noexcept;

	/// @brief 3次曲線によるイーズイン
	[[nodiscard]] float EaseInCubic(float t) noexcept;
	/// @brief 3次曲線によるイーズアウト
	[[nodiscard]] float EaseOutCubic(float t) noexcept;
	/// @brief 3次曲線によるイーズインアウト
	[[nodiscard]] float EaseInOutCubic(float t) noexcept;

	/// @brief 4次曲線によるイーズイン
	[[nodiscard]] float EaseInQuart(float t) noexcept;
	/// @brief 4次曲線によるイーズアウト
	[[nodiscard]] float EaseOutQuart(float t) noexcept;
	/// @brief 4次曲線によるイーズインアウト
	[[nodiscard]] float EaseInOutQuart(float t) noexcept;

	/// @brief 5次曲線によるイーズイン
	[[nodiscard]] float EaseInQuint(float t) noexcept;
	/// @brief 5次曲線によるイーズアウト
	[[nodiscard]] float EaseOutQuint(float t) noexcept;
	/// @brief 5次曲線によるイーズインアウト
	[[nodiscard]] float EaseInOutQuint(float t) noexcept;

	/// @brief 指数曲線によるイーズイン
	[[nodiscard]] float EaseInExpo(float t) noexcept;
	/// @brief 指数曲線によるイーズアウト
	[[nodiscard]] float EaseOutExpo(float t) noexcept;
	/// @brief 指数曲線によるイーズインアウト
	[[nodiscard]] float EaseInOutExpo(float t) noexcept;

	/// @brief 円弧によるイーズイン
	[[nodiscard]] float EaseInCirc(float t) noexcept;
	/// @brief 円弧によるイーズアウト
	[[nodiscard]] float EaseOutCirc(float t) noexcept;
	/// @brief 円弧によるイーズインアウト
	[[nodiscard]] float EaseInOutCirc(float t) noexcept;

	/// @brief 行き過ぎを伴う曲線によるイーズイン
	[[nodiscard]] float EaseInBack(float t) noexcept;
	/// @brief 行き過ぎを伴う曲線によるイーズアウト
	[[nodiscard]] float EaseOutBack(float t) noexcept;
	/// @brief 行き過ぎを伴う曲線によるイーズインアウト
	[[nodiscard]] float EaseInOutBack(float t) noexcept;

	/// @brief ばねの振動によるイーズイン
	[[nodiscard]] float EaseInElastic(float t) noexcept;
	/// @brief ばねの振動によるイーズアウト
	[[nodiscard]] float EaseOutElastic(float t) noexcept;
	/// @brief ばねの振動によるイーズインアウト
	[[nodiscard]] float EaseInOutElastic(float t) noexcept;

	/// @brief ボールの跳ね返りによるイーズイン
	[[nodiscard]] float EaseInBounce(float t) noexcept;
	/// @brief ボールの跳ね返りによるイーズアウト
	[[nodiscard]] float EaseOutBounce(float t) noexcept;
	/// @brief ボールの跳ね返りによるイーズインアウト
	[[nodiscard]] float EaseInOutBounce(float t) noexcept;

	/// @brief 始点と終点を指定できる補間対象
	template<class T>
	concept EasingValue = std::same_as<T, float> || std::same_as<T, Vector2> ||
		std::same_as<T, Vector3> || std::same_as<T, Vector4> || std::same_as<T, Quaternion> ||
		std::same_as<T, EulerTransform> || std::same_as<T, QuaternionTransform>;

	namespace detail {
		/// @brief 曲線を一度だけ評価した後に全成分へ同じ補間率を適用する
		/// @details オイラー角は複数回転を保つため各軸を直接補間し 四元数は最短経路を使う
		template<EasingValue T>
		[[nodiscard]] T InterpolateEased(const T& from, const T& to, float rate) {
			if constexpr (std::same_as<T, Quaternion>) {
				return Quaternion::Slerp(from, to, rate);
			} else if constexpr (std::same_as<T, EulerTransform> || std::same_as<T, QuaternionTransform>) {
				T result;
				result.scale = Vector3::Lerp(from.scale, to.scale, rate);
				result.rotate = InterpolateEased(from.rotate, to.rotate, rate);
				result.translate = Vector3::Lerp(from.translate, to.translate, rate);
				return result;
			} else {
				return from * (1.f - rate) + to * rate;
			}
		}
	}

	/// @brief 正弦波によるイーズインで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInSine(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInSine(t));
	}

	/// @brief 正弦波によるイーズアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseOutSine(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseOutSine(t));
	}

	/// @brief 正弦波によるイーズインアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInOutSine(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInOutSine(t));
	}

	/// @brief 2次曲線によるイーズインで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInQuad(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInQuad(t));
	}

	/// @brief 2次曲線によるイーズアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseOutQuad(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseOutQuad(t));
	}

	/// @brief 2次曲線によるイーズインアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInOutQuad(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInOutQuad(t));
	}

	/// @brief 3次曲線によるイーズインで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInCubic(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInCubic(t));
	}

	/// @brief 3次曲線によるイーズアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseOutCubic(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseOutCubic(t));
	}

	/// @brief 3次曲線によるイーズインアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInOutCubic(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInOutCubic(t));
	}

	/// @brief 4次曲線によるイーズインで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInQuart(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInQuart(t));
	}

	/// @brief 4次曲線によるイーズアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseOutQuart(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseOutQuart(t));
	}

	/// @brief 4次曲線によるイーズインアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInOutQuart(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInOutQuart(t));
	}

	/// @brief 5次曲線によるイーズインで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInQuint(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInQuint(t));
	}

	/// @brief 5次曲線によるイーズアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseOutQuint(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseOutQuint(t));
	}

	/// @brief 5次曲線によるイーズインアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInOutQuint(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInOutQuint(t));
	}

	/// @brief 指数曲線によるイーズインで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInExpo(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInExpo(t));
	}

	/// @brief 指数曲線によるイーズアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseOutExpo(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseOutExpo(t));
	}

	/// @brief 指数曲線によるイーズインアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInOutExpo(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInOutExpo(t));
	}

	/// @brief 円弧によるイーズインで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInCirc(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInCirc(t));
	}

	/// @brief 円弧によるイーズアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseOutCirc(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseOutCirc(t));
	}

	/// @brief 円弧によるイーズインアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInOutCirc(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInOutCirc(t));
	}

	/// @brief 行き過ぎを伴う曲線によるイーズインで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInBack(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInBack(t));
	}

	/// @brief 行き過ぎを伴う曲線によるイーズアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseOutBack(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseOutBack(t));
	}

	/// @brief 行き過ぎを伴う曲線によるイーズインアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInOutBack(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInOutBack(t));
	}

	/// @brief ばねの振動によるイーズインで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInElastic(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInElastic(t));
	}

	/// @brief ばねの振動によるイーズアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseOutElastic(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseOutElastic(t));
	}

	/// @brief ばねの振動によるイーズインアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInOutElastic(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInOutElastic(t));
	}

	/// @brief ボールの跳ね返りによるイーズインで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInBounce(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInBounce(t));
	}

	/// @brief ボールの跳ね返りによるイーズアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseOutBounce(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseOutBounce(t));
	}

	/// @brief ボールの跳ね返りによるイーズインアウトで始点から終点まで補間する
	template<EasingValue T>
	[[nodiscard]] T EaseInOutBounce(const T& from, const T& to, float t) {
		return detail::InterpolateEased(from, to, EaseInOutBounce(t));
	}
}
