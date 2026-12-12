#include "SceneObject.h"
#include "EngineDefines.h"
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <utility>
#include <vector>

namespace {
	// 日本語を含むパスも保存時と読み込み時で同じ UTF-8 として扱う。
	std::filesystem::path ToScenePath(const std::string& path) {
		return std::filesystem::path(std::u8string(path.begin(), path.end()));
	}

	const std::string kEntityKey = "entities";
	const std::string kEntityIdKey = "id";
	const std::string kComponentsKey = "components";
}

QFE::SCENE::SceneObject::SceneObject(
	const QFE::StaticComponentRegistry& registry) :
	entityManager_(registry) {
}

void QFE::SCENE::SceneObject::Save(const std::string& filePath) const {
	nlohmann::json sceneJson;
	sceneJson.emplace(kEntityKey, nlohmann::json::array());

	const std::vector<uint32_t> activeEntityIds = entityManager_.GetActiveEntityIds();
	for (const uint32_t entityId : activeEntityIds) {
		nlohmann::json entityJson;
		entityJson.emplace(kEntityIdKey, entityId);
		entityJson.emplace(kComponentsKey, entityManager_.SerializeEntityComponents(entityId));
		sceneJson.at(kEntityKey).push_back(std::move(entityJson));
	}
	// JSON の変換に失敗したときに既存ファイルを空にしないよう、先に文字列化する。
	const auto contents = sceneJson.dump(4);
	std::ofstream file(ToScenePath(filePath));
	file << contents;
	file.close();
	if (!file) {
		QFE_LOG("Failed to save scene: " + filePath);
	}
}

bool QFE::SCENE::SceneObject::Load(const std::string& filePath) {
	std::ifstream file(ToScenePath(filePath));
	if (!file) return false;

	// 構文エラーや形式の違いはロード失敗として呼び出し側に返す。
	try {
		const auto sceneJson = nlohmann::json::parse(file, nullptr, false);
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
		return true;
	} catch (const nlohmann::json::exception&) {
		return false;
	}
}
