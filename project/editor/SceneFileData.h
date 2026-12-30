#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace QFE::EDITOR {
	/// @brief ECS に復元できない型もシーン保存時に元の ID へ戻せるようにする
	struct SceneFileData {
		std::set<uint32_t> expected;
		std::map<uint32_t, nlohmann::json> unregistered;

		/// @brief 旧形式の暗黙 ID を含めて検証し 未登録の型だけを退避する
		static SceneFileData Inspect(const nlohmann::json& document, const std::vector<std::string>& types) {
			SceneFileData result;
			const auto& items = document.at("entities");
			if (!items.is_array()) throw std::runtime_error("Invalid scene");
			uint32_t nextId = 0;
			for (const auto& item : items) {
				const bool wrapped = item.contains("components") && item.contains("id");
				if (wrapped && (!item.at("id").is_number_unsigned() || item.at("id").get<uint64_t>() >= UINT32_MAX))
					throw std::runtime_error("Invalid entity ID");
				const auto id = wrapped ? item.at("id").get<uint32_t>() : nextId;
				const auto& components = wrapped ? item.at("components") : item;
				if (!components.is_object()) throw std::runtime_error("Invalid component data");
				if (id == UINT32_MAX || !result.expected.insert(id).second)
					throw std::runtime_error("Invalid or duplicate entity ID");
				nextId = std::max(nextId, id + 1);
				for (const auto& [name, value] : components.items()) {
					if (std::find(types.begin(), types.end(), name) == types.end())
						result.unregistered[id][name] = value;
				}
			}
			return result;
		}

		/// @brief 編集済みの登録型を維持し 保存対象に残る ID にのみ退避データを戻す
		static void MergeUnregistered(nlohmann::json& items, const std::map<uint32_t, nlohmann::json>& unregistered) {
			for (auto& item : items) {
				const auto it = unregistered.find(item.at("id").get<uint32_t>());
				if (it != unregistered.end()) item.at("components").update(it->second);
			}
		}
	};
}
