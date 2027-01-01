#include "SceneObject.h"
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <utility>
#include <vector>

namespace {
	const std::string kEntityKey = "entities";
	const std::string kEntityIdKey = "id";
	const std::string kComponentsKey = "components";
}

void QFE::SCENE::SceneObject::Clear() {
	entityManager_.ResetEntity();
}

void QFE::SCENE::SceneObject::Reset() {
	Clear();
	Deserialize(loadedData_);
}

QFE::SCENE::SceneObject::SceneObject(
	const QFE::StaticComponentRegistry& registry) :
	entityManager_(registry) {
}

bool QFE::SCENE::SceneObject::Deserialize(const nlohmann::json& sceneJson) {
	// 構文エラーや形式の違いはロード失敗として呼び出し側に返す。
	try {
		if (!sceneJson.contains(kEntityKey) || !sceneJson.at(kEntityKey).is_array()) {
			return false;
		}

		entityManager_.ResetEntity();
		for (const auto& entity : sceneJson.at(kEntityKey)) {
			if (!entity.is_object()) return false;
			// 親子参照を維持するため保存済み ID を優先し、ID のない旧形式も読み込む。
			if (entity.contains(kEntityIdKey) && entity.contains(kComponentsKey)) {
				const auto id = entity.at(kEntityIdKey).get<uint32_t>();
				if (!entityManager_.ForceCreateEntity(id)) return false;
				entityManager_.DeserializeEntityComponents(id, entity.at(kComponentsKey));
			} else {
				const auto id = entityManager_.CreateEntity();
				entityManager_.DeserializeEntityComponents(id, entity);
			}
		}
		loadedData_ = sceneJson;
		return true;
	}
	catch (const nlohmann::json::exception&) {
		return false;
	}
}

nlohmann::json QFE::SCENE::SceneObject::Serialize() const {
	nlohmann::json sceneJson;
	sceneJson.emplace(kEntityKey, nlohmann::json::array());

	// エンティティ数と各エンティティのデータ化
	const std::vector<uint32_t> activeEntityIds = entityManager_.GetActiveEntityIds();
	for (const uint32_t entityId : activeEntityIds) {
		nlohmann::json entityJson;
		entityJson.emplace(kEntityIdKey, entityId);
		entityJson.emplace(kComponentsKey, entityManager_.SerializeEntityComponents(entityId));
		sceneJson.at(kEntityKey).push_back(std::move(entityJson));
	}

	return sceneJson;
}