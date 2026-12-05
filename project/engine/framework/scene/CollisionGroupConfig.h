#pragma once
#include "components/CollisionGroupSettings.h"
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

namespace QFE::FRAMEWORK {
	// 設定が存在しない古いプロジェクトは All のみで開始する。
	inline bool LoadCollisionGroups(const std::filesystem::path& path, SCENE::CollisionGroupSettings& settings) {
		settings = {};
		SCENE::CollisionGroupSettings parsed;
		std::ifstream input(path, std::ios::binary);
		const auto project = nlohmann::json::parse(input, nullptr, false);
		if (!project.is_object()) return false;
		const auto config = project.value("game_config", nlohmann::json::object());
		if (!config.is_object()) return false;
		if (config.contains("collisionGroups")) {
			if (!config["collisionGroups"].is_array()) return false;
			for (const auto& item : config["collisionGroups"]) {
				if (!item.is_string()) return false;
				const auto name = item.get<std::string>();
				if (name.empty()) return false;
				if (std::find(parsed.groups.begin(), parsed.groups.end(), name) == parsed.groups.end()) parsed.groups.push_back(name);
			}
		}
		if (config.contains("collisionIgnoredPairs")) {
			if (!config["collisionIgnoredPairs"].is_array()) return false;
			for (const auto& pair : config["collisionIgnoredPairs"]) {
				if (!pair.is_array() || pair.size() != 2 || !pair[0].is_string() || !pair[1].is_string()) return false;
				const auto a = pair[0].get<std::string>(), b = pair[1].get<std::string>();
				if (a != "All" && b != "All") parsed.ignoredPairs.emplace_back(a, b);
			}
		}
		settings = std::move(parsed);
		return true;
	}
}
