#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace QFE::SCENE {
	// グループ名はプロジェクト内で共有し、未設定の組み合わせは当たる。
	struct CollisionGroupSettings {
		std::vector<std::string> groups{ "All" };
		std::vector<std::pair<std::string, std::string>> ignoredPairs;
		bool Allows(const std::string& a, uint32_t oldMaskA, const std::string& b, uint32_t oldMaskB) const {
			// 過去のシーンは明示的にグループを選ぶまで、元のビット設定を維持する。
			if (a.empty() && b.empty()) return (oldMaskA & oldMaskB) == 0;
			if (a.empty() || b.empty() || a == "All" || b == "All") return true;
			return std::none_of(ignoredPairs.begin(), ignoredPairs.end(), [&](const auto& pair) {
				return (pair.first == a && pair.second == b) || (pair.first == b && pair.second == a);
			});
		}
	};
}
