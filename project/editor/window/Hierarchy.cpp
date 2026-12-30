#include "SceneDataEditor.h"
#ifdef USE_IMGUI
#include <imgui.h>
#include <algorithm>
#include <imgui_stdlib.h>
#include <fstream>

namespace QFE::EDITOR {
	MATH::EulerTransform SceneDataEditor::Pose(const Json& components) {
		MATH::EulerTransform pose;
		if (!components.contains("TransformComponent")) return pose;
		const auto& data = components.at("TransformComponent");
		if (!data.contains("transform")) return pose;
		const auto& transform = data.at("transform");
		const auto read = [](const Json& value) -> MATH::Vector3 {
			return { value.at("x").get<float>(), value.at("y").get<float>(), value.at("z").get<float>() };
		};
		pose.translate = read(transform.at("translate"));
		pose.rotate = read(transform.at("rotate"));
		pose.scale = read(transform.at("scale"));
		return pose;
	}

	void SceneDataEditor::SetPose(Json& components, const MATH::EulerTransform& pose) {
		const auto vector = [](MATH::Vector3 v) -> Json { return { {"x", v.x}, {"y", v.y}, {"z", v.z} }; };
		components["TransformComponent"]["transform"] = {
			{ "scale", vector(pose.scale) }, { "rotate", vector(pose.rotate) }, { "translate", vector(pose.translate) }
		};
	}

	void SceneDataEditor::Remove(uint32_t id) {
		if (!data_.contains(id)) return;
		BeforeEdit();
		Entities().InstantRemoveEntity(id);
		std::erase_if(data_, [&](const auto& entry) { return !Entities().IsActiveEntity(entry.first); });
		// 子を含む削除済み ID に退避データを残さない
		std::erase_if(unregistered_, [&](const auto& entry) { return !data_.contains(entry.first); });
		PruneSelection();
	}

	void SceneDataEditor::Create(const std::string& name, Json components) {
		components["ObjectInfoComponent"]["name"] = name;
		if (!components.contains("TransformComponent")) SetPose(components, {});
		Append({ std::move(components) }, {});
	}


	void SceneDataEditor::Select(uint32_t id) {
		selection_.clear();
		if (id != UINT32_MAX) selection_.insert(id);
		selected_ = id;
	}

	void SceneDataEditor::PruneSelection() {
		std::erase_if(selection_, [&](uint32_t id) { return !data_.contains(id); });
		selected_ = selection_.empty() ? UINT32_MAX : *selection_.begin();
	}

	void SceneDataEditor::SaveSelection(const Path& path) {
		Json items = Json::array();
		for (auto id : selection_) items.push_back(data_.at(id));
		if (items.empty()) return;
		std::filesystem::create_directories(path.parent_path());
		Path temp = path;
		temp += ".tmp";
		if (std::filesystem::exists(temp)) throw std::runtime_error("Temporary file already exists");
		try {
			std::ofstream stream(temp);
			stream.exceptions(std::ios::failbit | std::ios::badbit);
			stream << Json{{"entities", items}}.dump(4);
			stream.close();
			std::filesystem::rename(temp, path);
		} catch (...) {
			std::error_code ignored;
			std::filesystem::remove(temp, ignored);
			throw;
		}
		Refresh();
		status_ = "Saved " + Utf8(path);
	}

	void SceneDataEditor::ReplaceSelection(const Path& path) {
		auto batch = ReadAsset(path);
		std::set<std::string> internal;
		for (const auto& item : batch) {
			Validate(item);
			if (item.contains("ObjectInfoComponent")) internal.insert(item.at("ObjectInfoComponent").value("uuid", ""));
		}
		internal.erase("");
		const auto root = [&](const Json& item) {
			return !item.contains("ParentComponent") || !internal.contains(item.at("ParentComponent").value("parent", ""));
		};
		const auto first = std::find_if(batch.begin(), batch.end(), root);
		if (first == batch.end()) throw std::runtime_error("Asset has no root");
		std::rotate(batch.begin(), first, first + 1);
		const auto base = Pose(batch.front());
		if (std::abs(base.scale.x * base.scale.y * base.scale.z) < 1.e-8f) throw std::runtime_error("Invalid root scale");
		const auto inverse = MATH::Matrix4x4::MakeAffineMatrix(base).Inverse();
		// 独立したルートが複数ある場合は先頭からの相対姿勢を維持する
		Snapshot next;
		try {
			for (auto id : selection_) {
				const auto& target = data_.at(id);
				const auto& info = target.at("ObjectInfoComponent");
				auto items = batch;
				for (size_t i = 0; i < items.size(); ++i) {
					auto& item = items[i];
					item["ObjectInfoComponent"]["hierarchyGroup"] = info.value("hierarchyGroup", "");
					if (i == 0) {
						if (target.contains("TransformComponent")) item["TransformComponent"] = target.at("TransformComponent");
						if (target.contains("ParentComponent")) item["ParentComponent"] = target.at("ParentComponent");
						else item.erase("ParentComponent");
					} else if (root(item)) {
						MATH::EulerTransform local;
						local.FromMatrix(MATH::Matrix4x4::Multiply(MATH::Matrix4x4::MakeAffineMatrix(Pose(item)), inverse));
						SetPose(item, local);
						item["ParentComponent"]["parent"] = info.at("uuid");
					}
				}
				Append(std::move(items), {}, id);
			}
			for (auto id : Entities().GetActiveEntityIds()) next.emplace(id, Entities().SerializeEntityComponents(id));
		} catch (...) {
			// 一部だけ置換された状態を残さず 履歴も確定しない
			Restore(data_);
			throw;
		}
		BeforeEdit();
		// 置換したエンティティには元の未登録コンポーネントを引き継がない
		for (auto id : selection_) unregistered_.erase(id);
		data_ = std::move(next);
	}

	void SceneDataEditor::Hierarchy() {
		PruneSelection();
		ImGui::Text("Active Entities: %zu", data_.size());
		std::map<std::string, std::vector<uint32_t>> groups;
		groups[""];
		for (const auto& [id, item] : data_) {
			if (!item.contains("ObjectInfoComponent")) continue;
			groups[item.at("ObjectInfoComponent").value("hierarchyGroup", "")].push_back(id);
		}
		// リスト描画中の削除や選択変更でイテレーターを無効にしない
		std::vector<uint32_t> move;
		std::string destination, create;
		bool group = false, save = false, replace = false, copy = false, remove = false;
		bool applyReplacement = false, write = false, confirm = false;
		const auto drop = [&](const std::string& name) {
			if (!ImGui::BeginDragDropTarget()) return;
			if (const auto* payload = ImGui::AcceptDragDropPayload("QFE_HIERARCHY_ENTITY")) {
				const auto* ids = static_cast<const uint32_t*>(payload->Data);
				move.assign(ids, ids + payload->DataSize / sizeof(uint32_t));
				destination = name;
			}
			ImGui::EndDragDropTarget();
		};
		if (ImGui::BeginChild("EntityList", {0, 0}, ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeY)) {
			for (const auto& [name, ids] : groups) {
				ImGui::PushID(name.c_str());
				ImGui::SetNextItemOpen(true, ImGuiCond_Once);
				const auto label = (name.empty() ? "Ungrouped" : name) + " (" + std::to_string(ids.size()) + ")###Group";
				const bool expanded = ImGui::CollapsingHeader(label.c_str());
				if (ImGui::IsItemHovered()) ImGui::SetTooltip(name.empty() ? "Drop here to ungroup" : "Drop to move / Right-click to delete group");
				drop(name);
				if (!name.empty() && ImGui::BeginPopupContextItem("GroupContextMenu")) {
					if (ImGui::MenuItem("Delete Group")) move = ids;
					ImGui::EndPopup();
				}
				if (expanded) {
					ImGui::Indent();
					for (auto id : ids) {
						const auto& item = data_.at(id);
						const auto title = item.at("ObjectInfoComponent").value("name", std::string{});
						const auto text = (title.empty() ? "Unnamed Entity" : title) + "##Entity" + std::to_string(id);
						const bool selected = selection_.contains(id);
						if (ImGui::Selectable(text.c_str(), selected)) {
							if (!ImGui::GetIO().KeyCtrl) Select(id);
							else if (selected) selection_.erase(id);
							else selection_.insert(id);
						}
						if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) {
							const auto rotation = MATH::Matrix4x4::MakeRotateXYZMatrix(camera_.transform.rotate);
							camera_.transform.translate = Pose(item).translate - MATH::Vector3::EulerTransform({0, 0, 6}, rotation);
						}
						if (ImGui::IsItemClicked(ImGuiMouseButton_Right) && !selected) Select(id);
						if (ImGui::BeginDragDropSource()) {
							std::vector<uint32_t> dragged{ id };
							if (selection_.contains(id)) dragged.assign(selection_.begin(), selection_.end());
							ImGui::SetDragDropPayload("QFE_HIERARCHY_ENTITY", dragged.data(), dragged.size() * sizeof(uint32_t));
							ImGui::Text("Moving %zu entities", dragged.size());
							ImGui::EndDragDropSource();
						}
						drop(name);
						const auto context = "EntityContextMenu##" + std::to_string(id);
						if (ImGui::BeginPopupContextItem(context.c_str())) {
							save = ImGui::MenuItem("Save Selected Entities...");
							replace = ImGui::MenuItem("Replace with Entity Asset...");
							if (selection_.size() >= 2) group = ImGui::MenuItem("Group Selected...");
							copy = ImGui::MenuItem("Copy Entity");
							remove = ImGui::MenuItem("Delete Entity");
							if (ImGui::MenuItem("Ungroup Selected")) move.assign(selection_.begin(), selection_.end());
							ImGui::EndPopup();
						}
					}
					ImGui::Unindent();
				}
				ImGui::PopID();
			}
			if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(0) && !ImGui::IsAnyItemHovered()) Select(UINT32_MAX);
			if (ImGui::BeginPopupContextWindow("HierarchyContextMenu", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {
				if (ImGui::BeginMenu("Create")) {
					for (const auto* type : {"Camera", "Directional Light", "Sky Box", "Empty Object", "Sprite"})
						if (ImGui::MenuItem(type)) create = type;
					if (ImGui::BeginMenu("3D Object")) {
						// 実際に登録できた組み込み形状だけを短い表示名で提示する
						for (const auto& model : options_.models) {
							if (!model.starts_with("Primitive/")) continue;
							const auto type = model.substr(10);
							if (ImGui::MenuItem(type == "PlaneHorizontal" ? "Horizontal Plane" : type.c_str())) create = model;
						}
						ImGui::EndMenu();
					}
					if (ImGui::BeginMenu("Model")) {
						for (const auto& model : options_.models)
							if (!model.starts_with("Primitive/") && ImGui::MenuItem(model.c_str())) create = model;
						ImGui::EndMenu();
					}
					ImGui::EndMenu();
				}
				ImGui::EndPopup();
			}
		}
		ImGui::EndChild();
		PruneSelection();

		if (group) {
			for (size_t i = 1; ; ++i) {
				groupName_ = "Group " + std::to_string(i);
				if (!groups.contains(groupName_)) break;
			}
			ImGui::OpenPopup("CreateHierarchyGroupPopup");
		}
		if (ImGui::BeginPopupModal("CreateHierarchyGroupPopup", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
			ImGui::TextUnformatted("Group selected entities under:");
			const bool submit = ImGui::InputText("##Name", &groupName_, ImGuiInputTextFlags_EnterReturnsTrue);
			const auto first = groupName_.find_first_not_of(" \t\r\n");
			if ((ImGui::Button("Create") || submit) && first != std::string::npos) {
				destination = groupName_.substr(first, groupName_.find_last_not_of(" \t\r\n") - first + 1);
				move.assign(selection_.begin(), selection_.end());
				ImGui::CloseCurrentPopup();
			}
			ImGui::SameLine();
			if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}
		if (replace) { replacement_.clear(); ImGui::OpenPopup("ReplaceEntityAssetPopup"); }
		if (ImGui::BeginPopupModal("ReplaceEntityAssetPopup", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
			ImGui::Text("Replace %zu selected entities. Position, rotation, scale and group are retained.", selection_.size());
			if (ImGui::BeginCombo("Entity asset", replacement_.empty() ? "Select asset" : Utf8(replacement_).c_str())) {
				for (const auto& asset : assets_) {
					if (Extension(asset) == ".entity" && ImGui::Selectable(Utf8(asset).c_str(), replacement_ == asset)) replacement_ = asset;
				}
				ImGui::EndCombo();
			}
			ImGui::BeginDisabled(replacement_.empty());
			if (ImGui::Button("Replace")) { applyReplacement = true; ImGui::CloseCurrentPopup(); }
			ImGui::EndDisabled();
			ImGui::SameLine();
			if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}
		if (save) { entityFile_ = "Selection.entity"; ImGui::OpenPopup("Save Selected Entities"); }
		const auto directory = options_.directory / "entities";
		if (ImGui::BeginPopupModal("Save Selected Entities", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
			ImGui::TextUnformatted(Utf8(directory).c_str());
			ImGui::InputText("File", &entityFile_);
			if (ImGui::Button("Save") && !entityFile_.empty()) { confirm = true; ImGui::CloseCurrentPopup(); }
			ImGui::SameLine();
			if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}
		if (confirm) {
			Path file(std::u8string(entityFile_.begin(), entityFile_.end()));
			if (file.extension().empty()) file += ".entity";
			if (file != file.filename() || Extension(file) != ".entity") throw std::runtime_error("Use an .entity filename");
			pendingPath_ = directory / file;
			if (std::filesystem::exists(pendingPath_)) ImGui::OpenPopup("Overwrite entity?");
			else write = true;
		}
		if (ImGui::BeginPopupModal("Overwrite entity?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
			if (ImGui::Button("Overwrite")) { write = true; ImGui::CloseCurrentPopup(); }
			ImGui::SameLine();
			if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}
		if (write) SaveSelection(pendingPath_);
		if (applyReplacement) ReplaceSelection(replacement_);
		for (auto id : move) {
			if (!data_.contains(id) || !data_.at(id).contains("ObjectInfoComponent")) continue;
			BeforeEdit();
			auto& info = data_.at(id).at("ObjectInfoComponent");
			info["hierarchyGroup"] = destination;
			Entities().DeserializeEntityComponents(id, { {"ObjectInfoComponent", info} });
		}
		if (copy && !selection_.empty()) {
			std::vector<Json> items;
			for (auto id : selection_) items.push_back(data_.at(id));
			Append(std::move(items), {});
		}
		if (remove) {
			const auto targets = selection_;
			for (auto id : targets) Remove(id);
		}
		if (!create.empty()) {
			Json item = Json::object();
			if (create == "Camera") item["CameraComponent"]["isMainCamera"] = true;
			else if (create == "Directional Light") item["DirectionalLightComponent"] = Json::object();
			else if (create == "Sky Box") item["SkyBoxComponent"] = Json::object();
			else if (create == "Empty Object") create = "New Object";
			else if (create == "Sprite") {
				create = "New Sprite";
				item["SpriteRenderComponent"] = Json::object();
				item["MaterialComponent"] = Json::object();
				MATH::EulerTransform pose;
				pose.translate = {640, 360, 0};
				pose.scale = {100, 100, 1};
				SetPose(item, pose);
			} else {
				item["ModelRenderComponent"]["modelName"] = create;
				item["ShaderComponent"] = Json::object();
				item["MaterialComponent"]["smoothness"] = 0.5f;
				if (options_.modelClips.contains(create)) item["SkeletonAnimationComponent"] = Json::object();
				if (create.starts_with("Primitive/")) create.erase(0, 10);
				if (create == "PlaneHorizontal") create = "Horizontal Plane";
			}
			Create(create, std::move(item));
		}
	}
}
#endif
