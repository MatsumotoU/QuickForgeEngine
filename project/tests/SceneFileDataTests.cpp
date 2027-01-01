#include "../editor/SceneFileData.h"
#include "scene/SceneManager.h"
#include "components/ParentComponent.h"

/// @brief 未登録の型の保持と編集用シーンを再利用する際の復元動作を確認する
int SceneFileDataTests() {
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
	// 履歴の復元では読み込み時と同じ ID を再作成できる必要がある
	QFE::SCENE::SceneManager scenes(registry);
	const auto empty = scenes.CreateEmptySceneData();
	const auto instance = scenes.CreateScene(empty);
	auto* editorScene = scenes.GetScene(instance);
	if (!editorScene || !editorScene->Deserialize(input)) return 7;
	auto& edited = editorScene->GetEntityManager();
	scenes.ClearSceneInstance(instance);
	if (!edited.GetActiveEntityIds().empty() || !edited.ForceCreateEntity(7)) return 8;

	// 読み込み失敗時に前のシーンが復活すると ID の照合だけでは区別できない
	scenes.ResetSceneInstance(instance);
	if (edited.GetActiveEntityIds().size() != file.expected.size()) return 9;
	scenes.ReloadSceneInstance(instance, QFE::SCENE::SceneDataHandle::Invalid);
	if (!edited.GetActiveEntityIds().empty()) return 10;

	// 別のデータへの切り替えが成功したらリセットの復元元も切り替わる
	scenes.ReloadSceneInstance(instance, empty);
	if (!edited.ForceCreateEntity(7)) return 11;
	scenes.ResetSceneInstance(instance);
	if (!edited.GetActiveEntityIds().empty()) return 12;
	return 0;
}
