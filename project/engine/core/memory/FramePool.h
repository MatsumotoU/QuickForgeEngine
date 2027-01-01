#pragma once
#include <cstddef>
#include <utility>
#include <vector>
#include <optional>

namespace QFE {
    /// @brief フレーム単位で登録済みの要素を再利用するプール
    template<typename T>
    class FramePool final {
    public:
        /// @brief 再利用する要素を登録する
        void Register(T value) {
            pool_.push_back(std::move(value));
        }

        /// @brief 未使用の要素を取得する 枯渇時は nullopt を返す
        [[nodiscard]] std::optional<T> Acquire() {
            if (IsExhausted()) {
                return std::nullopt;
            }

            return pool_[currentOffset_++];
        }

        /// @brief 登録済みの要素を維持したまま使用状態を初期化する
        void ResetFrame() noexcept {
            currentOffset_ = 0;
        }

        /// @brief 登録済みの全要素を破棄する
        void Clear() noexcept {
            pool_.clear();
            currentOffset_ = 0;
        }

        /// @brief 登録済みの要素が存在しないか判定する
        [[nodiscard]] bool Empty() const noexcept {
            return pool_.empty();
        }

        /// @brief 未使用の要素が残っていないか判定する
        [[nodiscard]] bool IsExhausted() const noexcept {
            return currentOffset_ >= pool_.size();
        }

        /// @brief 登録済みの要素数を取得する
        [[nodiscard]] std::size_t Size() const noexcept {
            return pool_.size();
        }

        /// @brief 現在のフレームで使用した要素数を取得する
        [[nodiscard]] std::size_t UsedSize() const noexcept {
            return currentOffset_;
        }

        /// @brief 取得可能な残りの要素数を取得する
        [[nodiscard]] std::size_t AvailableSize() const noexcept {
            return pool_.size() - currentOffset_;
        }

    private:
        std::vector<T> pool_;
        std::size_t currentOffset_ = 0;
    };
}
