#include "../editor/SceneFileData.h"
#include "scene/SceneObject.h"
#include "components/ParentComponent.h"

/// @brief 未登録の型があっても編集可能な型と元の JSON が両方残ることを確認する
int main() {
	using QFE::EDITOR::SceneFileData;
	using Json = nlohmann::json;
	QFE::StaticComponentRegistry registry;
	if (!registry.Regist<QFE::SCENE::ParentComponent>()) return 1;
	QFE::SCENE::SceneObject scene(registry);
	const auto types = scene.GetEntityManager().GetAllComponentTypeNames();
	// 明示 ID の直後に旧形式のエンティティを置き 暗黙 ID の対応も確認する
	const auto input = Json::parse(R"({"entities":[
		{"id":7,"components":{"ParentComponent":{"parent":"before"},"Missing":{"values":[1,null,3]}}},
		{"Missing":false},
		{"ParentComponent":{"parent":"last"}}
	]})");
	const auto file = SceneFileData::Inspect(input, types);
	if (!scene.Deserialize(input) || file.expected != std::set<uint32_t>{7, 8, 9}) return 2;
	if (file.unregistered.size() != 2 || file.unregistered.at(8).at("Missing") != false) return 3;
	auto& entities = scene.GetEntityManager();
	if (!entities.SerializeEntityComponents(8).empty() ||
		entities.SerializeEntityComponents(9).at("ParentComponent").at("parent") != "last") return 4;
	entities.DeserializeEntityComponents(7, Json::parse(R"({"ParentComponent":{"parent":"after"}})"));
	auto saved = scene.Serialize();
	SceneFileData::MergeUnregistered(saved.at("entities"), file.unregistered);
	const auto& first = saved.at("entities").at(0).at("components");
	if (first.at("ParentComponent").at("parent") != "after" ||
		first.at("Missing") != input.at("entities").at(0).at("components").at("Missing") ||
		saved.at("entities").at(1).at("components").at("Missing") != false) return 5;

	// 未登録の型を許容しても不正な構造や重複 ID は拒否する
	for (const auto* invalid : { R"({"entities":[{"id":1,"components":[]}]})",
		R"({"entities":[{},{"id":0,"components":{}}]})" }) {
		try {
			SceneFileData::Inspect(Json::parse(invalid), types);
			return 6;
		} catch (const std::runtime_error&) {
			// 検証エラーは想定どおり
		}
	}
	return 0;
}
