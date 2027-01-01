#pragma once
#include <algorithm>
#include <cstddef>
#include <list>

namespace QFE {
	/// @brief 同じ物を積もうとすると最上位に持ってくるスタック
	template<typename T>
	class MoveToTopStack final{
	public:
		/// @brief 初期化
		void Clear() {
			stack_.clear();
		}
		/// @brief スタックに積みます
		void Push(T data) {
			// 重複を探す
			const auto it = std::find(stack_.begin(), stack_.end(), data);
			// 重複があれば移動
			if (it != stack_.end()) {
				stack_.splice(stack_.begin(), stack_, it);
				return;
			}
			// 追加
			stack_.push_front(data);
		}
		/// @brief 上段から取得して上段を消します
		T Pop() {
			T result = stack_.front();
			stack_.pop_front();
			return result;
		}
		/// @brief 要素数を取得
		[[nodiscard]] std::size_t Size() const noexcept {
			return stack_.size();
		}
		/// @brief スタックが空か判定する
		[[nodiscard]] bool Empty() const noexcept {
			return stack_.empty();
		}

	private:
		std::list<T> stack_;
	};

}
