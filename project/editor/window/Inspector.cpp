#include "SceneDataEditor.h"
#ifdef USE_IMGUI
#include "inspector/ImGuiArchive.h"

namespace QFE::EDITOR {
	void SceneDataEditor::Inspector() {
		if (selection_.empty()) { ImGui::TextUnformatted("No entity selected."); return; }
		auto& entities = Entities();
		auto& components = data_.at(selected_);
		ImGuiArchive archive(entities, selected_, options_, palette_, camera_.transform);
		ImGui::PushID(static_cast<int>(selected_));
		// 一覧をスクロールしても追加と削除のボタンは下端に残す
		const float footer = ImGui::GetFrameHeightWithSpacing() * 2.f;
		if (ImGui::BeginChild("Components", {0, -footer}, ImGuiChildFlags_Borders)) {
			ImGui::Text("Entity ID: %u", selected_);
			for (const auto& field : components.items()) {
				const auto& name = field.key();
				ImGui::PushID(name.c_str());
				if (ImGui::CollapsingHeader(name.c_str())) archive.DrawComponent(name);
				ImGui::PopID();
			}
		}
		ImGui::EndChild();
		std::string add, remove;
		if (ImGui::Button("Add Component")) ImGui::OpenPopup("AddComponentPopup");
		if (ImGui::Button("Remove Component")) ImGui::OpenPopup("RemoveComponentPopup");
		if (ImGui::BeginPopup("AddComponentPopup")) {
			auto names = entities.GetAllComponentTypeNames();
			std::sort(names.begin(), names.end());
			for (const auto& name : names) {
				// ScriptComponent は旧データの復元用に限る
				if (name != "ScriptComponent" && !components.contains(name) && ImGui::MenuItem(name.c_str())) add = name;
			}
			ImGui::EndPopup();
		}
		if (ImGui::BeginPopup("RemoveComponentPopup")) {
			for (const auto& field : components.items())
				if (ImGui::MenuItem(field.key().c_str())) remove = field.key();
			ImGui::EndPopup();
		}
		ImGui::PopID();
		if (!add.empty()) entities.AddDefaultComponent(selected_, add);
		if (!remove.empty()) entities.DeleteComponent(selected_, remove);
		// 専用 UI が他のコンポーネントの参照も更新するため エンティティ単位で同期する
		auto after = entities.SerializeEntityComponents(selected_);
		if (after != components) {
			BeforeEdit();
			components = std::move(after);
		}
	}
}
#endif
