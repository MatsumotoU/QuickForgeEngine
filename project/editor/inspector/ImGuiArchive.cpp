#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "ImGuiArchive.h"
#ifdef USE_IMGUI
#include "components/DirectionalLightComponent.h"
#include "components/ObjectInfoComponent.h"
#include "components/ModelRenderComponent.h"
#include "components/SplineControlPoint.h"
#include "components/TransformHierarchy.h"
#include "components/EventComponent.h"
#include "components/CollisionTriggerComponent.h"
#include "components/MovieComponent.h"
#include "components/SceneSpawnComponent.h"
#include "game/shooting/components/room/RoomComponent.h"
#include "game/shooting/components/shooting/BulletEmitterComponent.h"
#include "game/shooting/components/shooting/InputBulletEmitterTriggerComponent.h"
#include "game/shooting/components/shooting/PeriodicBulletEmitterTriggerComponent.h"
#include <string_view>
namespace {
	const float kDragSpeed = 0.1f;
	/// @brief フィールド名をラベルに変換する関数
	std::string MakeLabel(const std::string& name) {
		std::string label;
		label.reserve(name.size() + 4);

		for (size_t index = 0; index < name.size(); ++index) {
			const unsigned char current = static_cast<unsigned char>(name[index]);
			if (index > 0 && std::isupper(current) && name[index - 1] != '_') {
				label.push_back(' ');
			}
			label.push_back(name[index] == '_' ? ' ' : name[index]);
		}

		if (!label.empty()) {
			label[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(label[0])));
		}
		return label;
	}
	/// @brief 色の編集欄を自動選択する
	bool IsColorField(const std::string& name) {
		std::string lowerName = name;
		std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(),
			[](unsigned char character) { return static_cast<char>(std::tolower(character)); });
		return lowerName.find("color") != std::string::npos;
	}

	/// @brief 未解決の参照も値を維持して表示する
	void DrawResourceCombo(
		const std::string& label,
		std::string& value,
		const std::vector<std::string>& options,
		const char* emptyLabel = nullptr) {
		const char* preview = value.empty() && emptyLabel != nullptr ? emptyLabel : value.c_str();
		if (!ImGui::BeginCombo(label.c_str(), preview)) {
			return;
		}
		if (emptyLabel != nullptr && ImGui::Selectable(emptyLabel, value.empty())) {
			value.clear();
		}
		for (const std::string& option : options) {
			const bool selected = value == option;
			if (ImGui::Selectable(option.c_str(), selected)) {
				value = option;
			}
			if (selected) {
				ImGui::SetItemDefaultFocus();
			}
		}
		ImGui::EndCombo();
	}

	/// @brief シーン設定に相対名を保存する
	void DrawSceneAssetCombo(const std::string& label, std::string& value, const std::vector<std::string>& scenes) {
		DrawResourceCombo(label, value, scenes, "Unfilled");
	}
	/// @brief イベントの値を型に合わせて編集する
	void DrawJsonValue(const char* label, nlohmann::json& value) {
		if (value.is_boolean()) {
			bool edited = value.get<bool>();
			if (ImGui::Checkbox(label, &edited)) value = edited;
			return;
		}
		if (value.is_number()) {
			float edited = value.get<float>();
			if (ImGui::DragFloat(label, &edited, kDragSpeed)) value = edited;
			return;
		}
		if (value.is_string()) {
			std::string edited = value.get<std::string>();
			if (ImGui::InputText(label, &edited)) value = edited;
			return;
		}

		std::string edited = value.dump();
		ImGui::SetNextItemWidth(-1.0f);
		if (ImGui::InputText(label, &edited, ImGuiInputTextFlags_EnterReturnsTrue)) {
			nlohmann::json parsed = nlohmann::json::parse(edited, nullptr, false);
			if (!parsed.is_discarded()) value = std::move(parsed);
		}
		if (ImGui::IsItemHovered()) {
			ImGui::SetTooltip("JSON value. Press Enter to apply.");
		}
	}

	/// @brief 新規トラックの既定値を用意する
	nlohmann::json MakeDefaultEventTrack() {
		return {
			{ "targetUuid", "" },
			{ "component", "TransformComponent" },
			{ "property", "transform.translate.x" },
			{ "interpolation", "Linear" },
			{ "keyframes", nlohmann::json::array({
				{ { "time", 0.0f }, { "value", 0.0f } },
				{ { "time", 1.0f }, { "value", 1.0f } }
			}) }
		};
	}

	/// @brief 参照可能な対象を永続 ID で選択する
	void DrawEventTargetUuidCombo(
		std::string& targetUuid,
		QFE::EntityManager* entityManager,
		uint32_t movieEntityId = UINT32_MAX) {
		std::string preview = "This Entity (empty UUID)";
		if (!targetUuid.empty()) {
			preview = "Missing (" + targetUuid + ")";
			if (entityManager != nullptr) {
				if (const auto* movie = entityManager->GetComponentPtr<QFE::SCENE::MovieComponent>(movieEntityId)) {
					if (movie->movieCommands.is_array()) for (const auto& command : movie->movieCommands) {
						if (command.is_object() && command.value("type", std::string{}) == "Spawn" &&
							command.value("spawnUuid", std::string{}) == targetUuid)
							preview = "Spawn: " + command.value("entityPath", std::string("Unfilled"));
					}
				}
				uint32_t targetEntityId = 0;
				if (QFE::SCENE::TryGetEntityIdByUuid(*entityManager, targetUuid, targetEntityId) &&
					entityManager->HasComponent<QFE::SCENE::ObjectInfoComponent>(targetEntityId)) {
					const auto& objectInfo =
						entityManager->GetComponent<QFE::SCENE::ObjectInfoComponent>(targetEntityId);
					const std::string objectName = objectInfo.name.empty()
						? "Unnamed Object"
						: objectInfo.name;
					preview = objectName + " (" + targetUuid + ")";
				}
			}
		}

		if (entityManager == nullptr) {
			ImGui::InputText("Target UUID", &targetUuid);
			return;
		}
		const bool isComboOpen = ImGui::BeginCombo("Target UUID", preview.c_str());
		if (ImGui::IsItemHovered()) {
			ImGui::SetTooltip("Leave empty to target this entity.");
		}
		if (!isComboOpen) {
			return;
		}

		if (ImGui::Selectable("This Entity (empty UUID)", targetUuid.empty())) {
			targetUuid.clear();
		}
		if (targetUuid.empty()) {
			ImGui::SetItemDefaultFocus();
		}

		for (const uint32_t candidateId : entityManager->GetActiveEntityIds()) {
			if (!entityManager->HasComponent<QFE::SCENE::ObjectInfoComponent>(candidateId)) {
				continue;
			}
			const auto& objectInfo =
				entityManager->GetComponent<QFE::SCENE::ObjectInfoComponent>(candidateId);
			if (objectInfo.uuid.empty()) {
				continue;
			}

			const std::string objectName = objectInfo.name.empty()
				? "Unnamed Object"
				: objectInfo.name;
			const std::string itemLabel =
				objectName + " (" + objectInfo.uuid + ")##" + objectInfo.uuid;
			const bool selected = targetUuid == objectInfo.uuid;
			if (ImGui::Selectable(itemLabel.c_str(), selected)) {
				targetUuid = objectInfo.uuid;
			}
			if (selected) {
				ImGui::SetItemDefaultFocus();
			}
		}
		// まだシーンに存在しない生成予定オブジェクトもタイムラインから選べる
		if (const auto* movie = entityManager->GetComponentPtr<QFE::SCENE::MovieComponent>(movieEntityId)) {
			if (movie->movieCommands.is_array()) for (const auto& command : movie->movieCommands) {
				if (!command.is_object() || command.value("type", std::string{}) != "Spawn") continue;
				const std::string alias = command.value("spawnUuid", std::string{});
				if (alias.empty()) continue;
				const std::string label = "Spawn: " + command.value("entityPath", std::string("Unfilled")) + "##" + alias;
				if (ImGui::Selectable(label.c_str(), targetUuid == alias)) targetUuid = alias;
			}
		}
		ImGui::EndCombo();
	}

	/// @brief イベント対象が持つ型を列挙する
	void DrawEventComponentCombo(
		std::string& component,
		const std::string& targetUuid,
		QFE::EntityManager* entityManager,
		uint32_t currentEntityId) {
		if (entityManager == nullptr) {
			ImGui::InputText("Component", &component);
			return;
		}

		uint32_t targetEntityId = currentEntityId;
		bool targetResolved = targetUuid.empty() && entityManager->IsActiveEntity(currentEntityId);
		if (!targetUuid.empty()) {
			targetResolved = QFE::SCENE::TryGetEntityIdByUuid(
				*entityManager, targetUuid, targetEntityId);
		}

		std::vector<std::string> componentTypes;
		if (targetResolved) {
			componentTypes = entityManager->GetComponentTypeNames(targetEntityId);
			std::sort(componentTypes.begin(), componentTypes.end());
		}
		if (!targetResolved && !targetUuid.empty()) componentTypes.push_back("TransformComponent");

		std::string preview = component.empty() ? "Select Component" : component;
		if (!component.empty() &&
			std::find(componentTypes.begin(), componentTypes.end(), component) == componentTypes.end()) {
			preview = "Missing Component (" + component + ")";
		}
		if (!ImGui::BeginCombo("Component", preview.c_str())) {
			return;
		}
		for (const std::string& componentType : componentTypes) {
			const bool selected = component == componentType;
			if (ImGui::Selectable(componentType.c_str(), selected)) {
				component = componentType;
			}
			if (selected) {
				ImGui::SetItemDefaultFocus();
			}
		}
		if (componentTypes.empty()) {
			ImGui::TextDisabled(targetResolved ? "No components on target object" : "Target object not found");
		}
		ImGui::EndCombo();
	}

	/// @brief 自身を示す空の参照も解決する
	bool ResolveEventTargetEntityId(
		QFE::EntityManager* entityManager,
		const std::string& targetUuid,
		uint32_t currentEntityId,
		uint32_t& targetEntityId) {
		if (entityManager == nullptr) {
			return false;
		}
		if (targetUuid.empty()) {
			targetEntityId = currentEntityId;
			return entityManager->IsActiveEntity(currentEntityId);
		}
		return QFE::SCENE::TryGetEntityIdByUuid(*entityManager, targetUuid, targetEntityId);
	}

	/// @brief ネストした編集対象のパスを列挙する
	void CollectEventPropertyPaths(
		const nlohmann::json& value,
		const std::string& parentPath,
		std::vector<std::string>& propertyPaths) {
		if (!parentPath.empty()) {
			propertyPaths.push_back(parentPath);
		}
		if (!value.is_object()) {
			return;
		}
		for (auto iterator = value.begin(); iterator != value.end(); ++iterator) {
			const std::string memberPath = parentPath.empty()
				? iterator.key()
				: parentPath + "." + iterator.key();
			CollectEventPropertyPaths(iterator.value(), memberPath, propertyPaths);
		}
	}

	const nlohmann::json* FindEventPropertyValue(
		const nlohmann::json& componentData,
		const std::string& propertyPath) {
		const nlohmann::json* current = &componentData;
		size_t begin = 0;
		while (begin <= propertyPath.size()) {
			const size_t end = propertyPath.find('.', begin);
			const std::string memberName = propertyPath.substr(begin, end - begin);
			if (memberName.empty() || !current->is_object()) {
				return nullptr;
			}
			const auto member = current->find(memberName);
			if (member == current->end()) {
				return nullptr;
			}
			current = &*member;
			if (end == std::string::npos) {
				return current;
			}
			begin = end + 1;
		}
		return nullptr;
	}

	/// @brief 対象フィールドの現在値を取得する
	bool TryGetEventPropertyValue(
		const std::string& targetUuid,
		const std::string& component,
		const std::string& propertyPath,
		QFE::EntityManager* entityManager,
		uint32_t currentEntityId,
		nlohmann::json& value) {
		uint32_t targetEntityId = 0;
		if (propertyPath.empty() || component.empty() ||
			!ResolveEventTargetEntityId(
				entityManager, targetUuid, currentEntityId, targetEntityId) ||
			entityManager->GetComponentRaw(targetEntityId, component.c_str()) == nullptr) {
			return false;
		}

		const nlohmann::json componentData = entityManager->SerializeComponent(
			targetEntityId, component);
		const nlohmann::json* property = FindEventPropertyValue(componentData, propertyPath);
		if (property == nullptr) {
			return false;
		}
		value = *property;
		return true;
	}

	/// @brief イベント値の型を対象に合わせる
	nlohmann::json CoerceEventValueToMemberType(
		const nlohmann::json& keyframeValue,
		const nlohmann::json& memberValue) {
		if (memberValue.is_boolean()) {
			if (keyframeValue.is_boolean()) {
				return keyframeValue;
			}
			if (keyframeValue.is_number()) {
				return keyframeValue.get<double>() != 0.0;
			}
			return memberValue;
		}
		if (memberValue.is_number()) {
			if (keyframeValue.is_number()) {
				return keyframeValue;
			}
			if (keyframeValue.is_boolean()) {
				return keyframeValue.get<bool>() ? 1.0 : 0.0;
			}
			return memberValue;
		}
		if (memberValue.is_string()) {
			return keyframeValue.is_string() ? keyframeValue : memberValue;
		}
		if (memberValue.is_object()) {
			return keyframeValue.is_object() ? keyframeValue : memberValue;
		}
		if (memberValue.is_array()) {
			return keyframeValue.is_array() ? keyframeValue : memberValue;
		}
		return memberValue;
	}

	const char* GetEventMemberTypeName(const nlohmann::json& value) {
		if (value.is_boolean()) return "Boolean";
		if (value.is_number_unsigned()) return "Unsigned Integer";
		if (value.is_number_integer()) return "Integer";
		if (value.is_number_float()) return "Float";
		if (value.is_string()) return "String";
		if (value.is_object()) return "Object";
		if (value.is_array()) return "Array";
		return "Unknown";
	}

	/// @brief 対象のプロパティを選択する
	void DrawEventPropertyPathCombo(
		std::string& propertyPath,
		const std::string& targetUuid,
		const std::string& component,
		QFE::EntityManager* entityManager,
		uint32_t currentEntityId) {
		if (entityManager == nullptr) {
			ImGui::Text("Property Path");
			ImGui::SameLine();
			ImGui::TextDisabled("Entity manager unavailable");
			return;
		}

		const std::string preview = propertyPath.empty() ? "Select Member" : propertyPath;
		if (!ImGui::BeginCombo("Property Path", preview.c_str())) {
			return;
		}

		uint32_t targetEntityId = 0;
		std::vector<std::string> propertyPaths;
		if (ResolveEventTargetEntityId(
			entityManager, targetUuid, currentEntityId, targetEntityId) &&
			!component.empty() &&
			entityManager->GetComponentRaw(targetEntityId, component.c_str()) != nullptr) {
			const nlohmann::json componentData = entityManager->SerializeComponent(
				targetEntityId, component);
			CollectEventPropertyPaths(componentData, {}, propertyPaths);
		}
		if (propertyPaths.empty() && component == "TransformComponent" && !targetUuid.empty()) {
			propertyPaths = { "transform.translate.x", "transform.translate.y", "transform.translate.z",
				"transform.rotate.x", "transform.rotate.y", "transform.rotate.z",
				"transform.scale.x", "transform.scale.y", "transform.scale.z" };
		}

		for (const std::string& candidatePath : propertyPaths) {
			const bool selected = propertyPath == candidatePath;
			if (ImGui::Selectable(candidatePath.c_str(), selected)) {
				propertyPath = candidatePath;
			}
			if (selected) {
				ImGui::SetItemDefaultFocus();
			}
		}
		if (propertyPaths.empty()) {
			ImGui::TextDisabled("No members available for the selected component");
		}
		ImGui::EndCombo();
	}

	/// @brief キーフレームを含むイベントトラックを編集する
	void DrawEventTracks(
		nlohmann::json& tracks,
		QFE::EntityManager* entityManager,
		uint32_t entityId) {
		if (!tracks.is_array()) tracks = nlohmann::json::array();
		ImGui::TextUnformatted("Tracks");
		int trackToRemove = -1;
		for (size_t trackIndex = 0; trackIndex < tracks.size(); ++trackIndex) {
			auto& track = tracks[trackIndex];
			if (!track.is_object()) track = MakeDefaultEventTrack();
			ImGui::PushID(static_cast<int>(trackIndex));
			const std::string header = "Track " + std::to_string(trackIndex);
			if (ImGui::TreeNode(header.c_str())) {
				std::string targetUuid = track.value("targetUuid", std::string{});
				std::string component = track.value("component", std::string{});
				std::string property = track.value("property", std::string{});
				DrawEventTargetUuidCombo(targetUuid, entityManager, entityId);
				track["targetUuid"] = targetUuid;
				DrawEventComponentCombo(component, targetUuid, entityManager, entityId);
				track["component"] = component;
				DrawEventPropertyPathCombo(property, targetUuid, component, entityManager, entityId);
				track["property"] = property;
				// 生成対象の選択と生成要求は別なので イベント設定時に違いを示す
				if (component == "SceneSpawnComponent" && property == "spawnAll") {
					ImGui::TextWrapped("Spawn All selects every scene. To spawn, set Request to true in a track.");
				} else if (component == "SceneSpawnComponent" && property == "request") {
					ImGui::TextWrapped("Set Request to true to spawn. Set it to false before triggering again.");
				}

				nlohmann::json memberValue;
				const bool hasMemberType = TryGetEventPropertyValue(
					targetUuid, component, property, entityManager, entityId, memberValue);
				const bool isBooleanTrack = hasMemberType && memberValue.is_boolean();
				if (hasMemberType) {
					ImGui::Text("Member Type: %s", GetEventMemberTypeName(memberValue));
				}

				std::string interpolation = track.value("interpolation", std::string("Linear"));
				if (isBooleanTrack) {
					track["interpolation"] = "Step";
					ImGui::TextDisabled("Boolean / Flag Track (Step)");
				} else {
					if (ImGui::BeginCombo("Interpolation", interpolation.c_str())) {
						for (const char* option : { "Linear", "Step" }) {
							if (ImGui::Selectable(option, interpolation == option)) track["interpolation"] = option;
						}
						ImGui::EndCombo();
					}
				}

				auto& keyframes = track["keyframes"];
				if (!keyframes.is_array()) keyframes = nlohmann::json::array();
				int keyframeToRemove = -1;
				for (size_t keyIndex = 0; keyIndex < keyframes.size(); ++keyIndex) {
					auto& keyframe = keyframes[keyIndex];
					if (!keyframe.is_object()) keyframe = { { "time", 0.0f }, { "value", 0.0f } };
					if (hasMemberType) {
						const nlohmann::json currentValue = keyframe.value("value", memberValue);
						keyframe["value"] = CoerceEventValueToMemberType(currentValue, memberValue);
					}
					ImGui::PushID(static_cast<int>(keyIndex));
					float time = keyframe.value("time", 0.0f);
					ImGui::SetNextItemWidth(100.0f);
					if (ImGui::DragFloat("Time", &time, 0.01f, 0.0f)) keyframe["time"] = time;
					ImGui::SameLine();
					if (!keyframe.contains("value")) keyframe["value"] = 0.0f;
					ImGui::SetNextItemWidth(180.0f);
					DrawJsonValue("Value", keyframe["value"]);
					ImGui::SameLine();
					if (ImGui::SmallButton("Remove")) keyframeToRemove = static_cast<int>(keyIndex);
					ImGui::PopID();
				}
				if (keyframeToRemove >= 0) keyframes.erase(keyframes.begin() + keyframeToRemove);
				if (ImGui::Button("Add Keyframe")) {
					const float time = keyframes.empty() ? 0.0f : keyframes.back().value("time", 0.0f) + 1.0f;
					const nlohmann::json value = keyframes.empty()
						? (hasMemberType ? memberValue : nlohmann::json(0.0f))
						: keyframes.back()["value"];
					keyframes.push_back({ { "time", time }, { "value", value } });
				}
				ImGui::SameLine();
				if (ImGui::Button("Remove Track")) trackToRemove = static_cast<int>(trackIndex);
				ImGui::TreePop();
			}
			ImGui::PopID();
		}
		if (trackToRemove >= 0) tracks.erase(tracks.begin() + trackToRemove);
		if (ImGui::Button("Add Track")) tracks.push_back(MakeDefaultEventTrack());
	}

	/// @brief 新規衝突処理の既定値を用意する
	nlohmann::json MakeDefaultCollisionAction() {
		return {
			{ "timing", "Enter" },
			{ "target", "Self" },
			{ "targetUuid", "" },
			{ "type", "PlayTrack" },
			{ "trackIndex", 0 }
		};
	}

	/// @brief 選択肢を JSON の文字列に反映する
	void DrawStringCombo(const char* label, nlohmann::json& object, const char* key,
		const std::initializer_list<const char*>& options, const char* defaultValue) {
		std::string value = object.value(key, std::string(defaultValue));
		if (!ImGui::BeginCombo(label, value.c_str())) return;
		for (const char* option : options) {
			const bool selected = value == option;
			if (ImGui::Selectable(option, selected)) object[key] = option;
			if (selected) ImGui::SetItemDefaultFocus();
		}
		ImGui::EndCombo();
	}

	/// @brief 登録済みの型から対象を選択する
	void DrawComponentTypeCombo(const char* label, QFE::EntityManager* entityManager,
		std::string& component, bool optional = false) {
		const char* preview = component.empty() ? (optional ? "None" : "Select Component") : component.c_str();
		if (!ImGui::BeginCombo(label, preview)) return;

		// 取得効果のような任意設定では コンボから設定を解除できるようにする
		if (optional && ImGui::Selectable("None", component.empty())) component.clear();
		if (entityManager != nullptr) {
			std::vector<std::string> componentTypes = entityManager->GetAllComponentTypeNames();
			std::sort(componentTypes.begin(), componentTypes.end());
			for (const std::string& componentType : componentTypes) {
				const bool selected = component == componentType;
				if (ImGui::Selectable(componentType.c_str(), selected)) component = componentType;
				if (selected) ImGui::SetItemDefaultFocus();
			}
		}
		ImGui::EndCombo();
	}

	/// @brief 体力変更の計算元を選択する
	void DrawHealthAction(nlohmann::json& action) {
		std::string source = action.value("amountSource", std::string("Fixed"));
		const char* preview = source == "OtherAttackPower" ? "Other's attack power" : "Fixed";
		if (ImGui::BeginCombo("Amount Source", preview)) {
			if (ImGui::Selectable("Fixed", source == "Fixed")) action["amountSource"] = "Fixed";
			if (ImGui::Selectable("Other's attack power", source == "OtherAttackPower")) action["amountSource"] = "OtherAttackPower";
			ImGui::EndCombo();
		}
		if (action.value("amountSource", std::string("Fixed")) == "Fixed") {
			uint32_t amount = action.value("amount", uint32_t{ 1 });
			if (!action.contains("amount")) action["amount"] = amount;
			if (ImGui::InputScalar("Amount", ImGuiDataType_U32, &amount)) action["amount"] = amount;
		} else {
			ImGui::TextDisabled("Uses the status of the other object in the collision.");
		}
	}

	/// @brief 衝突時の動作を編集する
	void DrawCollisionActions(QFE::EntityManager* entityManager, uint32_t entityId, nlohmann::json& actions,
		const std::vector<std::string>& entityFiles) {
		if (!actions.is_array()) actions = nlohmann::json::array();
		ImGui::TextUnformatted("Collision Actions");
		int actionToRemove = -1;
		for (size_t actionIndex = 0; actionIndex < actions.size(); ++actionIndex) {
			auto& action = actions[actionIndex];
			if (!action.is_object()) action = MakeDefaultCollisionAction();
			ImGui::PushID(static_cast<int>(actionIndex));
			const std::string header = "Action " + std::to_string(actionIndex);
			if (ImGui::TreeNode(header.c_str())) {
				DrawStringCombo("Timing", action, "timing", { "Enter", "Stay", "Exit" }, "Enter");
				const std::string selectedType = action.value("type", std::string("Parameter"));
				if (ImGui::BeginCombo("Action Type", selectedType.c_str())) {
					for (const char* option : { "PlayTrack", "ToggleTrack", "Destroy", "Spawn", "SceneSpawn", "Parameter" })
						if (ImGui::Selectable(option, selectedType == option)) action["type"] = option;
					for (const char* option : { "IncreaseHealth", "DecreaseHealth" })
						if (ImGui::Selectable(option, selectedType == option)) action["type"] = option;
					ImGui::EndCombo();
				}
				const std::string type = action.value("type", std::string("Parameter"));
				DrawStringCombo("Target", action, "target",
					{ "Self", "Other", "EntityReference" }, "Self");
				if (action.value("target", std::string("Self")) == "EntityReference") {
					std::string targetUuid = action.value("targetUuid", std::string{});
					DrawEventTargetUuidCombo(targetUuid, entityManager);
					action["targetUuid"] = targetUuid;
				}

				if (type == "IncreaseHealth" || type == "DecreaseHealth") {
					DrawHealthAction(action);
				} else if (type == "Parameter") {
					std::string property = action.value("property", std::string{});
					const std::string previousComponent = action.value("component", std::string{});
					std::string component = previousComponent;
					DrawComponentTypeCombo("Component", entityManager, component);
					if (component != previousComponent) action["component"] = component;
					const std::string target = action.value("target", std::string("Self"));
					uint32_t exampleId = entityId;
					bool resolved = entityManager && target != "Other";
					if (resolved && target == "EntityReference")
						resolved = QFE::SCENE::TryGetEntityIdByUuid(*entityManager, action.value("targetUuid", std::string{}), exampleId);
					if (entityManager && target == "Other") {
						// 相手は接触まで未確定なので 同じ種類のコンポーネントを持つオブジェクトから項目を取得する
						for (const uint32_t id : entityManager->GetActiveEntityIds()) {
							if (entityManager->GetComponentRaw(id, component.c_str())) { exampleId = id; resolved = true; break; }
						}
					}
					if (resolved && entityManager->GetComponentRaw(exampleId, component.c_str())) {
						DrawEventPropertyPathCombo(property, {}, component, entityManager, exampleId);
						action["property"] = property;
					} else if (ImGui::InputText("Property Path", &property)) action["property"] = property;
					DrawStringCombo("Operation", action, "operation",
						{ "Set", "Add", "Multiply", "Toggle", "SetBits", "ClearBits" }, "Set");
					if (!action.contains("value")) action["value"] = 0.0f;
					DrawJsonValue("Value", action["value"]);
				} else if (type == "PlayTrack" || type == "ToggleTrack") {
					if (!action.contains("trackIndex") || !action["trackIndex"].is_number_integer()) action["trackIndex"] = 0;
					int index = action.value("trackIndex", 0);
					uint32_t targetId = entityId;
					const std::string target = action.value("target", std::string("Self"));
					bool resolved = entityManager && target != "Other";
					if (resolved && target == "EntityReference")
						resolved = QFE::SCENE::TryGetEntityIdByUuid(*entityManager, action.value("targetUuid", std::string{}), targetId);
					auto* event = resolved ? entityManager->GetComponentPtr<QFE::SCENE::EventComponent>(targetId) : nullptr;
					if (event && event->tracks.is_array()) {
						const std::string preview = "Track " + std::to_string(index);
						if (ImGui::BeginCombo("Event Track", preview.c_str())) {
							for (size_t i = 0; i < event->tracks.size(); ++i) {
								const auto& track = event->tracks[i];
								const std::string label = "Track " + std::to_string(i) + " - " +
									(track.is_object() ? track.value("property", std::string{}) : std::string{});
								if (ImGui::Selectable(label.c_str(), index == static_cast<int>(i))) action["trackIndex"] = i;
							}
							ImGui::EndCombo();
						}
					} else {
						if (ImGui::InputInt("Track Index", &index)) action["trackIndex"] = (std::max)(0, index);
						ImGui::TextDisabled(target == "Other" ? "Index on the other object's EventComponent" : "Target has no EventComponent");
					}
				} else if (type == "SceneSpawn") {
					bool all = action.value("spawnAll", false);
					if (ImGui::Checkbox("Spawn All Scenes", &all)) action["spawnAll"] = all;
					if (!all) {
						int index = action.value("sceneIndex", 0);
						uint32_t targetId = entityId;
						const auto target = action.value("target", std::string("Self"));
						bool resolved = entityManager && target != "Other";
						if (resolved && target == "EntityReference")
							resolved = QFE::SCENE::TryGetEntityIdByUuid(*entityManager, action.value("targetUuid", std::string{}), targetId);
						const auto* spawner = resolved ? entityManager->GetComponentPtr<QFE::SCENE::SceneSpawnComponent>(targetId) : nullptr;
						if (spawner) {
							const std::string preview = index >= 0 && static_cast<size_t>(index) < spawner->scenePaths.size()
								? std::to_string(index) + ": " + spawner->scenePaths[index] : "Unfilled";
							if (ImGui::BeginCombo("Scene", preview.c_str())) {
								for (size_t i = 0; i < spawner->scenePaths.size(); ++i) {
									const std::string label = std::to_string(i) + ": " + spawner->scenePaths[i];
									if (ImGui::Selectable(label.c_str(), index == static_cast<int>(i))) action["sceneIndex"] = i;
								}
								ImGui::EndCombo();
							}
						} else {
							if (ImGui::InputInt("Scene Index", &index)) action["sceneIndex"] = (std::max)(0, index);
							ImGui::TextDisabled(target == "Other" ? "Index on the other object's SceneSpawnComponent" : "Target has no SceneSpawnComponent");
						}
					}
				} else if (type == "Spawn") {
					std::string path = action.value("entityPath", std::string{});
					if (ImGui::BeginCombo("Entity Prefab", path.empty() ? "Select Entity" : path.c_str())) {
						for (const auto& candidate : entityFiles) {
							if (ImGui::Selectable(candidate.c_str(), path == candidate)) action["entityPath"] = candidate;
						}
						ImGui::EndCombo();
					}
					ImGui::TextDisabled("Spawn at target position");
				}

				if (ImGui::Button("Remove Action")) actionToRemove = static_cast<int>(actionIndex);
				ImGui::TreePop();
			}
			ImGui::PopID();
		}
		if (actionToRemove >= 0) actions.erase(actions.begin() + actionToRemove);
		if (ImGui::Button("Add Action")) actions.push_back(MakeDefaultCollisionAction());
	}

	/// @brief ムービーの命令と参照を編集する
	void DrawMovieCommands(nlohmann::json& commands, QFE::EntityManager* entities, uint32_t movieEntityId, const std::vector<std::string>& entityFiles) {
		if (!commands.is_array()) commands = nlohmann::json::array();
		int remove = -1;
		for (size_t i = 0; i < commands.size(); ++i) {
			auto& command = commands[i];
			if (!command.is_object()) command = nlohmann::json::object();
			if (command.value("type", std::string("Spawn")) == "Spawn" &&
				(!command.contains("spawnUuid") || !command["spawnUuid"].is_string() || command["spawnUuid"].get<std::string>().empty()))
				command["spawnUuid"] = QFE::GenerateEntityUuid();
			ImGui::PushID(static_cast<int>(i));
			const std::string label = "Command " + std::to_string(i);
			if (ImGui::TreeNode(label.c_str())) {
				float time = command.value("time", 0.0f);
				if (ImGui::DragFloat("Time (seconds)", &time, 0.05f, 0.0f)) command["time"] = (std::max)(0.0f, time);
				DrawStringCombo("Type", command, "type", { "Spawn", "Destroy" }, "Spawn");
				if (command.value("type", std::string("Spawn")) == "Destroy") {
					std::string target = command.value("targetUuid", std::string{});
					DrawEventTargetUuidCombo(target, entities, movieEntityId);
					command["targetUuid"] = target;
				} else {
					if (!command.contains("spawnUuid") || !command["spawnUuid"].is_string() || command["spawnUuid"].get<std::string>().empty())
						command["spawnUuid"] = QFE::GenerateEntityUuid();
					std::string path = command.value("entityPath", std::string{});
					if (ImGui::BeginCombo("Entity", path.empty() ? "Select Entity" : path.c_str())) {
						for (const auto& option : entityFiles)
							if (ImGui::Selectable(option.c_str(), path == option)) command["entityPath"] = option;
						ImGui::EndCombo();
					}
					auto& position = command["position"];
					if (!position.is_object()) position = { { "x", 0.0f }, { "y", 0.0f }, { "z", 0.0f } };
					float values[3]{ position.value("x", 0.0f), position.value("y", 0.0f), position.value("z", 0.0f) };
					if (ImGui::DragFloat3("Position", values, 0.1f)) position = { { "x", values[0] }, { "y", values[1] }, { "z", values[2] } };
				}
				if (ImGui::Button("Remove")) remove = static_cast<int>(i);
				ImGui::TreePop();
			}
			ImGui::PopID();
		}
		if (remove >= 0) commands.erase(commands.begin() + remove);
		if (ImGui::Button("Add Movie Command")) commands.push_back({ { "time", 0.0f }, { "type", "Spawn" }, { "spawnUuid", QFE::GenerateEntityUuid() } });
	}
	/// @brief 発射パターンを名前で選択する
	void DrawEmitterPatternCombo(
		const char* label,
		uint32_t& patternIndex,
		QFE::EntityManager& entityManager,
		uint32_t entityId) {
		const auto* emitter =
			entityManager.GetComponentPtr<QFE::STG::BulletEmitterComponent>(entityId);
		if (emitter == nullptr) {
			ImGui::DragScalar(label, ImGuiDataType_U32, &patternIndex, 1.0f);
			return;
		}

		std::string preview = "Missing Pattern " + std::to_string(patternIndex + 1);
		if (patternIndex < emitter->patterns.size()) {
			const std::string& patternName = emitter->patterns[patternIndex].name;
			preview = patternName.empty()
				? "Pattern " + std::to_string(patternIndex + 1)
				: patternName;
		}
		if (!ImGui::BeginCombo(label, preview.c_str())) {
			return;
		}
		for (std::size_t index = 0; index < emitter->patterns.size(); ++index) {
			const std::string& patternName = emitter->patterns[index].name;
			const std::string option =
				(patternName.empty() ? "Pattern " + std::to_string(index + 1) : patternName) +
				" (" + std::to_string(index + 1) + ")";
			const bool selected = patternIndex == index;
			if (ImGui::Selectable(option.c_str(), selected)) {
				patternIndex = static_cast<uint32_t>(index);
			}
			if (selected) {
				ImGui::SetItemDefaultFocus();
			}
		}
		if (emitter->patterns.empty()) {
			ImGui::TextDisabled("No patterns registered");
		}
		ImGui::EndCombo();
	}

	/// @brief パターン削除後もトリガーの参照を保つ
	void RemapEmitterPatternReferences(
		QFE::EntityManager& entityManager,
		uint32_t entityId,
		uint32_t removedIndex,
		uint32_t remainingPatternCount) {
		const auto remap = [removedIndex, remainingPatternCount](uint32_t& patternIndex) {
			if (remainingPatternCount == 0) {
				patternIndex = 0;
			} else if (patternIndex == removedIndex) {
				patternIndex = removedIndex < remainingPatternCount
					? removedIndex
					: remainingPatternCount - 1;
			} else if (patternIndex > removedIndex) {
				--patternIndex;
			}
		};

		if (auto* inputTriggers =
			entityManager.GetComponentPtr<QFE::STG::InputBulletEmitterTriggerComponent>(entityId)) {
			for (auto& trigger : inputTriggers->triggers) {
				remap(trigger.patternIndex);
			}
		}
		if (auto* periodicTriggers =
			entityManager.GetComponentPtr<QFE::STG::PeriodicBulletEmitterTriggerComponent>(entityId)) {
			for (auto& trigger : periodicTriggers->triggers) {
				remap(trigger.patternIndex);
			}
		}
	}

	/// @brief 発射パターンを編集する
	void DrawBulletEmitterInspector(QFE::EntityManager& entityManager, uint32_t entityId) {
		auto& component = entityManager.GetComponent<QFE::STG::BulletEmitterComponent>(entityId);
		int patternToRemove = -1;
		for (std::size_t index = 0; index < component.patterns.size(); ++index) {
			ImGui::PushID(static_cast<int>(index));
			auto& pattern = component.patterns[index];
			const std::string header = pattern.name.empty()
				? "Pattern " + std::to_string(index + 1)
				: pattern.name;
			const bool expanded = ImGui::TreeNode(header.c_str());
			ImGui::SameLine();
			if (ImGui::SmallButton("Remove")) {
				patternToRemove = static_cast<int>(index);
			}
			if (expanded) {
				ImGui::InputText("Name", &pattern.name);
				ImGui::InputText("Bullet Prefab", &pattern.emitBulletName);
				ImGui::DragFloat3("Position Offset", &pattern.emitPos.x, kDragSpeed);
				ImGui::DragFloat3("Base Direction", &pattern.emitDir.x, kDragSpeed);
				ImGui::DragFloat("Radius", &pattern.emitRadius, kDragSpeed, 0.0f);
				ImGui::DragScalar("Bullet Count", ImGuiDataType_U32, &pattern.emitCount, 1.0f);
				ImGui::DragFloat("Polar Angle Step", &pattern.bulletAngleX, kDragSpeed);
				ImGui::DragFloat("Azimuth Angle Step", &pattern.bulletAngleY, kDragSpeed);
				ImGui::TreePop();
			}
			ImGui::PopID();
		}
		if (patternToRemove >= 0) {
			component.patterns.erase(component.patterns.begin() + patternToRemove);
			RemapEmitterPatternReferences(
				entityManager,
				entityId,
				static_cast<uint32_t>(patternToRemove),
				static_cast<uint32_t>(component.patterns.size()));
		}
		if (ImGui::Button("Add Pattern")) {
			QFE::STG::BulletEmitterPattern pattern{};
			if (!component.patterns.empty()) {
				pattern = component.patterns.back();
			}
			pattern.name = "Pattern " + std::to_string(component.patterns.size() + 1);
			component.patterns.push_back(std::move(pattern));
		}
		ImGui::Checkbox("Emit Request", &component.emitRequest);
	}

	/// @brief 入力と発射パターンの対応を編集する
	void DrawInputTriggerInspector(QFE::EntityManager& entityManager, uint32_t entityId,
		const std::vector<std::string>& actions) {
		auto& component =
			entityManager.GetComponent<QFE::STG::InputBulletEmitterTriggerComponent>(entityId);
		int triggerToRemove = -1;
		for (std::size_t index = 0; index < component.triggers.size(); ++index) {
			ImGui::PushID(static_cast<int>(index));
			auto& trigger = component.triggers[index];
			const std::string header = "Input Trigger " + std::to_string(index + 1);
			const bool expanded = ImGui::TreeNode(header.c_str());
			ImGui::SameLine();
			if (ImGui::SmallButton("Remove")) {
				triggerToRemove = static_cast<int>(index);
			}
			if (expanded) {
				ImGui::Checkbox("Enabled", &trigger.enabled);
				if (actions.empty()) ImGui::InputText("Input Action", &trigger.inputActionName);
				else if (ImGui::BeginCombo("Input Action", trigger.inputActionName.empty() ? "None" : trigger.inputActionName.c_str())) {
					if (ImGui::Selectable("None", trigger.inputActionName.empty())) trigger.inputActionName.clear();
					for (const auto& action : actions)
						if (ImGui::Selectable(action.c_str(), trigger.inputActionName == action)) trigger.inputActionName = action;
					ImGui::EndCombo();
				}
				ImGui::DragScalar("Mouse Button", ImGuiDataType_S32, &trigger.mouseButton, 1.0f);
				ImGui::DragScalar(
					"Gamepad Button Mask", ImGuiDataType_U32, &trigger.gamePadButton, 1.0f);

				const char* triggerModeNames[] = { "Press (repeat)", "Trigger", "Release" };
				const char* triggerModePreview = trigger.triggerMode < 3
					? triggerModeNames[trigger.triggerMode]
					: "Unknown";
				if (ImGui::BeginCombo("Trigger Mode", triggerModePreview)) {
					for (uint32_t mode = 0; mode < 3; ++mode) {
						const bool selected = trigger.triggerMode == mode;
						if (ImGui::Selectable(triggerModeNames[mode], selected)) {
							trigger.triggerMode = mode;
						}
						if (selected) {
							ImGui::SetItemDefaultFocus();
						}
					}
					ImGui::EndCombo();
				}
				ImGui::DragFloat(
					"Repeat Interval", &trigger.repeatInterval, kDragSpeed, 0.0f);
				DrawEmitterPatternCombo(
					"Emitter Pattern", trigger.patternIndex, entityManager, entityId);
				ImGui::TreePop();
			}
			ImGui::PopID();
		}
		if (triggerToRemove >= 0) {
			component.triggers.erase(component.triggers.begin() + triggerToRemove);
		}
		if (ImGui::Button("Add Input Trigger")) {
			component.triggers.emplace_back();
		}
	}

	/// @brief 周期と発射パターンの対応を編集する
	void DrawPeriodicTriggerInspector(QFE::EntityManager& entityManager, uint32_t entityId) {
		auto& component =
			entityManager.GetComponent<QFE::STG::PeriodicBulletEmitterTriggerComponent>(entityId);
		int triggerToRemove = -1;
		for (std::size_t index = 0; index < component.triggers.size(); ++index) {
			ImGui::PushID(static_cast<int>(index));
			auto& trigger = component.triggers[index];
			const std::string header = "Periodic Trigger " + std::to_string(index + 1);
			const bool expanded = ImGui::TreeNode(header.c_str());
			ImGui::SameLine();
			if (ImGui::SmallButton("Remove")) {
				triggerToRemove = static_cast<int>(index);
			}
			if (expanded) {
				ImGui::Checkbox("Enabled", &trigger.enabled);
				ImGui::Checkbox("Emit On Start", &trigger.emitOnStart);
				ImGui::DragFloat("Interval", &trigger.interval, kDragSpeed, 0.0f);
				DrawEmitterPatternCombo(
					"Emitter Pattern", trigger.patternIndex, entityManager, entityId);
				ImGui::TreePop();
			}
			ImGui::PopID();
		}
		if (triggerToRemove >= 0) {
			component.triggers.erase(component.triggers.begin() + triggerToRemove);
		}
		if (ImGui::Button("Add Periodic Trigger")) {
			component.triggers.emplace_back();
		}
	}
}

void QFE::EDITOR::ImGuiArchive::DrawComponent(const std::string& name) {
	SetComponentType(name);
	if (name == "BulletEmitterComponent") DrawBulletEmitterInspector(*entityManager_, entityId_);
	else if (name == "InputBulletEmitterTriggerComponent") DrawInputTriggerInspector(*entityManager_, entityId_, options_.actions);
	else if (name == "PeriodicBulletEmitterTriggerComponent") DrawPeriodicTriggerInspector(*entityManager_, entityId_);
	else if (name == "DirectionalLightComponent") {
		auto& light = entityManager_->GetComponent<SCENE::DirectionalLightComponent>(entityId_);
		Process("direction", light.direction);
		if (ImGui::IsItemDeactivatedAfterEdit()) light.direction = SCENE::DirectionalLightComponent::NormalizeDirection(light.direction);
		Process("intensity", light.intensity);
	} else {
		entityManager_->ReflectionComponentByName(entityId_, name, *this);
	}
}

void QFE::EDITOR::ImGuiArchive::Process(const std::string& name, bool& value) {
	ImGui::Checkbox(MakeLabel(name).c_str(), &value);
	if (componentType_ == "InputControlComponent" && ImGui::IsItemHovered()) {
		if (name == "inputEnabled") ImGui::SetTooltip("Turn off to block the selected game actions.");
		else if (name == "affectAllActions") ImGui::SetTooltip("When enabled, inputEnabled controls every game action.");
	}
	if (componentType_ == "SceneSpawnComponent" && ImGui::IsItemHovered()) {
		if (name == "spawnAll") ImGui::SetTooltip("Selects all scenes; does not trigger spawning.");
		else if (name == "request") ImGui::SetTooltip("Set true to spawn. Set false before triggering again.");
	}
}

void QFE::EDITOR::ImGuiArchive::Process(const std::string& name, float& value) {
	ImGui::DragFloat(MakeLabel(name).c_str(), &value, kDragSpeed);
}

void QFE::EDITOR::ImGuiArchive::Process(const std::string& name, int32_t& value) {
	ImGui::DragScalar(MakeLabel(name).c_str(), ImGuiDataType_S32, &value, 1.0f);
}

void QFE::EDITOR::ImGuiArchive::Process(const std::string& name, uint32_t& value) {
	if ((componentType_ == "SphereColliderComponent" || componentType_ == "AABBColliderComponent" || componentType_ == "OBBColliderComponent") && name == "mask") return;
	if (componentType_ == "CollisionTriggerComponent" && name == "acceptedMask") {
		if (value != 0) {
			ImGui::TextDisabled("Legacy collision filter is active.");
			if (ImGui::Button("Clear legacy filter")) value = 0;
		}
		return;
	}
	if (componentType_ == "SceneSpawnComponent" && name == "selectedSceneIndex" && entityManager_) {
		const auto* spawner = entityManager_->GetComponentPtr<QFE::SCENE::SceneSpawnComponent>(entityId_);
		if (spawner) {
			const std::string preview = value < spawner->scenePaths.size()
				? std::to_string(value) + ": " + spawner->scenePaths[value] : "Unfilled";
			if (ImGui::BeginCombo("Selected Scene", preview.c_str())) {
				for (size_t index = 0; index < spawner->scenePaths.size(); ++index) {
					const std::string label = std::to_string(index) + ": " + spawner->scenePaths[index];
					if (ImGui::Selectable(label.c_str(), value == index)) value = static_cast<uint32_t>(index);
				}
				ImGui::EndCombo();
			}
			return;
		}
	}
	ImGui::DragScalar(MakeLabel(name).c_str(), ImGuiDataType_U32, &value, 1.0f);
}

void QFE::EDITOR::ImGuiArchive::Process(const std::string& name, std::string& value) {
	// 保存する部屋の種類を 戦闘側が扱う三つの値に限定する
	if (componentType_ == "RoomComponent" && name == "roomType") {
		if (ImGui::BeginCombo("Room Type", value.c_str())) {
			for (const char* option : { "Empty", "Enemy", "Boss" })
				if (ImGui::Selectable(option, value == option)) value = option;
			ImGui::EndCombo();
		}
		return;
	}
	if ((componentType_ == "TreasureChestComponent" && name == "itemAsset") ||
		(componentType_ == "SceneEntitySpawnerComponent" && name == "entityAsset")) {
		DrawResourceCombo(MakeLabel(name), value, options_.entities, "None");
		return;
	}
	if (componentType_ == "ItemComponent" && name == "pickupComponent") {
		DrawComponentTypeCombo(MakeLabel(name).c_str(), entityManager_, value, true);
		return;
	}
	if (componentType_ == "ItemComponent" && (name == "healthOperation" || name == "attackOperation")) {
		if (ImGui::BeginCombo(MakeLabel(name).c_str(), value.c_str())) {
			for (const char* option : { "None", "Add", "Subtract", "Set" })
				if (ImGui::Selectable(option, value == option)) value = option;
			ImGui::EndCombo();
		}
		return;
	}
	if (!options_.groups.empty() && (name == "collisionGroup" || (componentType_ == "RicochetCombatComponent" && name == "ballCollisionGroup"))) {
		const char* preview = value.empty() ? "Legacy (choose a group)" : value.c_str();
		if (ImGui::BeginCombo(MakeLabel(name).c_str(), preview)) {
			for (const auto& group : options_.groups) if (ImGui::Selectable(group.c_str(), value == group)) value = group;
			ImGui::EndCombo();
		}
		return;
	}
	if (!options_.actions.empty() && (componentType_ == "MovieComponent" || componentType_ == "TitleMenuComponent" || componentType_ == "PauseMenuComponent") && name.ends_with("ActionName")) {
		if (ImGui::BeginCombo(MakeLabel(name).c_str(), value.empty() ? "None" : value.c_str())) {
			if (ImGui::Selectable("None", value.empty())) value.clear();
			for (const auto& action : options_.actions) if (ImGui::Selectable(action.c_str(), value == action)) value = action;
			ImGui::EndCombo();
		}
		return;
	}
	if (componentType_ == "MovieComponent" && name == "nextScene") {
		DrawSceneAssetCombo(MakeLabel(name), value, options_.scenes);
		return;
	}
	if (!options_.actions.empty() && componentType_ == "InputMovementComponent" &&
		(name == "rightActionName" || name == "leftActionName" || name == "forwardActionName" || name == "backwardActionName")) {
		if (ImGui::BeginCombo(MakeLabel(name).c_str(), value.empty() ? "None" : value.c_str())) {
			if (ImGui::Selectable("None", value.empty())) value.clear();
			for (const auto& action : options_.actions) if (ImGui::Selectable(action.c_str(), value == action)) value = action;
			ImGui::EndCombo();
		}
		return;
	}
	if (componentType_ == "SceneControlComponent" && name == "scenePath") {
		DrawSceneAssetCombo(MakeLabel(name), value, options_.scenes);
		return;
	}
	if (name == "modelName") {
		DrawResourceCombo(MakeLabel(name), value, options_.models);
		return;
	}
	if (name == "textureName") {
		const bool sky = componentType_ == "SkyBoxComponent";
		DrawResourceCombo(MakeLabel(name), value, sky ? options_.skies : options_.images, sky ? nullptr : "Auto (Embedded / White1x1)");
		return;
	}
	if (name == "glbAnimationName") {
		if (const auto* model = entityManager_->GetComponentPtr<SCENE::ModelRenderComponent>(entityId_)) {
			const auto& key = model->modelName;
			const auto clips = options_.modelClips.find(key.substr(key.find_last_of("/\\") + 1));
			if (clips != options_.modelClips.end()) {
				DrawResourceCombo(MakeLabel(name), value, clips->second, "Auto (First Clip)");
				return;
			}
		}
	}
	if (name == "clipName") {
		DrawResourceCombo(MakeLabel(name), value, options_.clips, "None");
		return;
	}

	const ImGuiInputTextFlags flags =
		name == "uuid" ? ImGuiInputTextFlags_ReadOnly : ImGuiInputTextFlags_None;
	ImGui::InputText(MakeLabel(name).c_str(), &value, flags);
}

void QFE::EDITOR::ImGuiArchive::Process(const std::string& name, std::vector<std::string>& value) {
	if (componentType_ == "CollisionTriggerComponent" && name == "acceptedGroups" && !options_.groups.empty()) {
		ImGui::TextUnformatted("Accepted Groups (empty = all)");
		ImGui::PushID("acceptedGroups");
		for (const auto& group : options_.groups) {
			bool enabled = std::find(value.begin(), value.end(), group) != value.end();
			if (ImGui::Checkbox(group.c_str(), &enabled)) {
				// 名前による絞り込みへ切り替える際は 見えない旧マスク条件を残さない
				if (entityManager_) if (auto* trigger = entityManager_->GetComponentPtr<QFE::SCENE::CollisionTriggerComponent>(entityId_)) trigger->acceptedMask = 0;
				if (enabled) value.push_back(group);
				else std::erase(value, group);
			}
		}
		ImGui::PopID();
		return;
	}
	if (!options_.actions.empty() && componentType_ == "InputControlComponent" && name == "actions") {
		std::string preview;
		for (const auto& action : value) { if (!preview.empty()) preview += ", "; preview += action; }
		if (preview.empty()) preview = "None";
		if (ImGui::BeginCombo("Actions", preview.c_str())) {
			for (const auto& action : options_.actions) {
				const bool selected = std::find(value.begin(), value.end(), action) != value.end();
				if (ImGui::Selectable(action.c_str(), selected, ImGuiSelectableFlags_DontClosePopups)) {
					if (selected) value.erase(std::remove(value.begin(), value.end(), action), value.end());
					else value.push_back(action);
				}
			}
			// 設定から削除済みの名前も勝手に消さず 明示的に解除できるようにする
			for (size_t i = 0; i < value.size();) {
				const bool exists = std::any_of(options_.actions.begin(), options_.actions.end(), [&](const auto& item) { return item == value[i]; });
				if (exists) { ++i; continue; }
				const std::string label = value[i] + " (Missing)";
				if (ImGui::Selectable(label.c_str(), true, ImGuiSelectableFlags_DontClosePopups)) value.erase(value.begin() + static_cast<std::ptrdiff_t>(i));
				else ++i;
			}
			ImGui::EndCombo();
		}
		return;
	}
	if (!options_.tags.empty() && ((componentType_ == "ObjectInfoComponent" && name == "tags") ||
		(componentType_ == "CollisionTriggerComponent" && name == "acceptedTags"))) {
		std::string preview;
		for (const auto& tag : value) {
			if (!preview.empty()) preview += ", ";
			preview += tag;
		}
		if (preview.empty()) preview = componentType_ == "CollisionTriggerComponent" ? "Any tag" : "None";
		if (ImGui::BeginCombo(MakeLabel(name).c_str(), preview.c_str())) {
			for (const auto& tag : options_.tags) {
				const bool selected = std::find(value.begin(), value.end(), tag) != value.end();
				if (ImGui::Selectable(tag.c_str(), selected, ImGuiSelectableFlags_DontClosePopups)) {
					if (selected) value.erase(std::remove(value.begin(), value.end(), tag), value.end());
					else value.push_back(tag);
				}
			}
			// 一覧から削除されたタグは勝手に消さず ここから解除できるようにする
			for (size_t i = 0; i < value.size();) {
				if (std::find(options_.tags.begin(), options_.tags.end(), value[i]) != options_.tags.end()) { ++i; continue; }
				const std::string label = value[i] + " (Missing)";
				if (ImGui::Selectable(label.c_str(), true, ImGuiSelectableFlags_DontClosePopups))
					value.erase(value.begin() + static_cast<std::ptrdiff_t>(i));
				else ++i;
			}
			ImGui::EndCombo();
		}
		return;
	}
	if (componentType_ == "SceneSpawnComponent" && name == "scenePaths") {
		ImGui::PushID(name.c_str());
		ImGui::TextUnformatted("Scenes");
		size_t removeIndex = value.size();
		for (size_t index = 0; index < value.size(); ++index) {
			ImGui::PushID(static_cast<int>(index));
			DrawSceneAssetCombo("Scene " + std::to_string(index), value[index], options_.scenes);
			ImGui::SameLine();
			if (ImGui::SmallButton("Remove")) removeIndex = index;
			ImGui::PopID();
		}
		if (removeIndex < value.size()) value.erase(value.begin() + static_cast<std::ptrdiff_t>(removeIndex));
		if (ImGui::Button("Add Scene")) value.emplace_back();
		ImGui::PopID();
		return;
	}
	ImGui::PushID(name.c_str());
	ImGui::TextUnformatted(MakeLabel(name).c_str());
	int sceneToRemove = -1;
	for (size_t index = 0; index < value.size(); ++index) {
		ImGui::PushID(static_cast<int>(index));
		const std::string label = "Scene " + std::to_string(index);
		ImGui::SetNextItemWidth(-1.0f);
		ImGui::InputText(label.c_str(), &value[index]);
		if (ImGui::SmallButton("Remove")) {
			sceneToRemove = static_cast<int>(index);
		}
		ImGui::PopID();
	}
	if (sceneToRemove >= 0) {
		value.erase(value.begin() + sceneToRemove);
	}
	if (ImGui::Button("Add Scene")) {
		value.emplace_back();
	}
	ImGui::PopID();
}

void QFE::EDITOR::ImGuiArchive::Process(const std::string& name, MATH::Vector2& value) {
	ImGui::DragFloat2(MakeLabel(name).c_str(), &value.x, kDragSpeed);
}

void QFE::EDITOR::ImGuiArchive::Process(const std::string& name, MATH::Vector3& value) {
	// 部屋の範囲は 中心から各辺までの距離を入力する
	if (componentType_ == "RoomComponent" && name == "halfExtents") {
		ImGui::DragFloat3("Room Half Extents", &value.x, kDragSpeed);
		return;
	}
	ImGui::DragFloat3(MakeLabel(name).c_str(), &value.x, kDragSpeed);
}

void QFE::EDITOR::ImGuiArchive::Process(const std::string& name, MATH::Vector4& value) {
	if (IsColorField(name)) {
		ImGui::ColorEdit4(MakeLabel(name).c_str(), &value.x);
	} else {
		ImGui::DragFloat4(MakeLabel(name).c_str(), &value.x, kDragSpeed);
	}
}

void QFE::EDITOR::ImGuiArchive::Process(const std::string& name, MATH::EulerTransform& value) {
	ImGui::PushID(name.c_str());
	ImGui::TextUnformatted(MakeLabel(name).c_str());
	ImGui::Indent();
	ImGui::DragFloat3("Position", &value.translate.x, kDragSpeed);
	ImGui::DragFloat3("Rotation", &value.rotate.x, kDragSpeed);
	ImGui::DragFloat3("Scale", &value.scale.x, kDragSpeed);
	ImGui::Unindent();
	ImGui::PopID();
}

void QFE::EDITOR::ImGuiArchive::Process(const std::string& name, std::vector<MATH::EulerTransform>& value) {
	ImGui::PushID(name.c_str());
	ImGui::TextUnformatted(MakeLabel(name).c_str());
	int pointToRemove = -1;
	for (size_t index = 0; index < value.size(); ++index) {
		ImGui::PushID(static_cast<int>(index));
		const std::string header = "Point " + std::to_string(index + 1);
		const bool expanded = ImGui::TreeNode(header.c_str());
		ImGui::SameLine();
		if (ImGui::SmallButton("Remove")) {
			pointToRemove = static_cast<int>(index);
		}
		if (expanded) {
			MATH::EulerTransform& point = value[index];
			ImGui::DragFloat3("Position", &point.translate.x, kDragSpeed);
			ImGui::DragFloat3("Rotation", &point.rotate.x, kDragSpeed);
			ImGui::DragFloat3("Scale", &point.scale.x, kDragSpeed);
			ImGui::TreePop();
		}
		ImGui::PopID();
	}
	if (pointToRemove >= 0) {
		value.erase(value.begin() + pointToRemove);
	}
	if (ImGui::Button("Add Point")) {
		MATH::EulerTransform point{};
		if (!value.empty()) {
			point = value.back();
		}
		value.push_back(point);
	}
	ImGui::PopID();
}

void QFE::EDITOR::ImGuiArchive::Process(const std::string& name, std::vector<SCENE::SplineControlPoint>& value) {
	ImGui::PushID(name.c_str());
	ImGui::TextUnformatted(MakeLabel(name).c_str());
	int pointToRemove = -1;
	for (size_t index = 0; index < value.size(); ++index) {
		ImGui::PushID(static_cast<int>(index));
		const std::string header = "Point " + std::to_string(index + 1);
		const bool expanded = ImGui::TreeNode(header.c_str());
		ImGui::SameLine();
		if (ImGui::SmallButton("Remove")) {
			pointToRemove = static_cast<int>(index);
		}
		if (expanded) {
			SCENE::SplineControlPoint& point = value[index];
			ImGui::DragFloat3("Position", &point.transform.translate.x, kDragSpeed);
			ImGui::DragFloat3("Rotation", &point.transform.rotate.x, kDragSpeed);
			ImGui::DragFloat3("Scale", &point.transform.scale.x, kDragSpeed);
			const char* durationLabel = index + 1 < value.size()
				? "Seconds to next point"
				: "Seconds for next segment";
			ImGui::DragFloat(durationLabel, &point.secondsToNextPoint,
				kDragSpeed, 0.01f, 100000.0f, "%.2f s");
			ImGui::TreePop();
		}
		ImGui::PopID();
	}
	if (pointToRemove >= 0) {
		value.erase(value.begin() + pointToRemove);
	}
	if (ImGui::Button("Add Point")) {
		SCENE::SplineControlPoint point{};
		if (!value.empty()) {
			point = value.back();
		}
		value.push_back(point);
	}
	ImGui::PopID();
}

void QFE::EDITOR::ImGuiArchive::ProcessReflectedArray(
	const std::string& name,
	const std::string& itemTypeName,
	std::size_t size,
	const ResizeReflectedArray& resize,
	const EraseReflectedArrayItem& erase,
	const ReflectArrayItem& reflect) {
	ImGui::PushID(name.c_str());
	ImGui::TextUnformatted(MakeLabel(name).c_str());
	std::size_t itemToRemove = size;
	for (std::size_t index = 0; index < size; ++index) {
		ImGui::PushID(static_cast<int>(index));
		const std::string header = MakeLabel(itemTypeName) + " " + std::to_string(index + 1);
		const bool expanded = ImGui::TreeNode(header.c_str());
		ImGui::SameLine();
		if (ImGui::SmallButton("Remove")) {
			itemToRemove = index;
		}
		if (expanded) {
			reflect(index, *this);
			ImGui::TreePop();
		}
		ImGui::PopID();
	}
	if (itemToRemove < size) {
		erase(itemToRemove);
	}
	const std::string addButtonLabel = "Add " + MakeLabel(itemTypeName);
	if (ImGui::Button(addButtonLabel.c_str())) {
		resize(size + 1);
	}
	ImGui::PopID();
}

void QFE::EDITOR::ImGuiArchive::Process(const std::string& name, MATH::Matrix4x4& value) {
	ImGui::PushID(name.c_str());
	ImGui::TextUnformatted(MakeLabel(name).c_str());
	ImGui::Indent();
	for (int row = 0; row < 4; ++row) {
		std::string rowLabel = "Row " + std::to_string(row);
		ImGui::DragFloat4(rowLabel.c_str(), &value.m[row][0], kDragSpeed);
	}
	ImGui::Unindent();
	ImGui::PopID();
}

void QFE::EDITOR::ImGuiArchive::Process(const std::string& name, MATH::Bit32& value) {
	ImGui::PushID(name.c_str());
	ImGui::TextUnformatted(MakeLabel(name).c_str());
	ImGui::Indent();
	ImGui::Text("Num %u", value.value);
	const float checkboxWidth = ImGui::GetFrameHeight();
	// 操作したいビット位置（0 〜 31）
	for(int bitPos = 0; bitPos < 32; ++bitPos) {
		bool isBitSet = (value.value & (1u << bitPos)) != 0;
		std::string checkboxLabel = "##" + std::to_string(bitPos);
		if (ImGui::Checkbox(checkboxLabel.c_str(), &isBitSet)) {
			if (isBitSet) {
				value.SetBit(bitPos);
			} else {
				value.ClearBit(bitPos);
			}
		}
		if (ImGui::IsItemHovered()) {
			ImGui::SetTooltip("Bit %d", bitPos);
		}

		if (bitPos < 31) {
			ImGui::SameLine();
			if (ImGui::GetContentRegionAvail().x < checkboxWidth) {
				ImGui::NewLine();
			}
		}
	}

	// すべてのビットを操作するボタン
	if (ImGui::Button("All Active")) {
		value.Fill();
	}
	if (ImGui::Button("All Inactive")) {
		value.Clear();
	}
	ImGui::NewLine();
	ImGui::Unindent();
	ImGui::PopID();
}

void QFE::EDITOR::ImGuiArchive::Process(const std::string& name, EntityReference& value) {
	// ボス部屋の再生先は 同じシーンにあるムービーのみに絞る
	const bool isRoomMovie = componentType_ == "RoomComponent" && name == "clearMovie";
	if (isRoomMovie && entityManager_) {
		const auto* room = entityManager_->GetComponentPtr<QFE::STG::RoomComponent>(entityId_);
		if (room && room->roomType != "Boss") return;
	}
	const bool isPickupTarget = componentType_ == "ItemComponent" && name == "pickupComponentTarget";
	const char* emptyLabel = isPickupTarget ? "Collector" : "None";
	std::string preview = emptyLabel;
	bool referenceResolved = value.IsEmpty();

	if (entityManager_ != nullptr && !value.IsEmpty()) {
		uint32_t referencedEntityId = 0;
		if (QFE::SCENE::TryGetEntityIdByUuid(*entityManager_, value.uuid, referencedEntityId) &&
			entityManager_->HasComponent<QFE::SCENE::ObjectInfoComponent>(referencedEntityId)) {
			const auto& info =
				entityManager_->GetComponent<QFE::SCENE::ObjectInfoComponent>(referencedEntityId);
			preview = info.name.empty() ? "Unnamed Entity" : info.name;
			referenceResolved = true;
		}
	}
	if (!referenceResolved) {
		preview = "Missing (" + value.uuid.substr(0, 8) + ")";
	}

	if (!ImGui::BeginCombo(MakeLabel(name).c_str(), preview.c_str())) {
		return;
	}

	if (ImGui::Selectable(emptyLabel, value.IsEmpty())) {
		value.Clear();
	}
	// 宝箱用の .entity を単独で編集中でも 配置先のシーンにある UUID を指定できる
	if (isPickupTarget) ImGui::InputText("Target UUID", &value.uuid);

	if (entityManager_ != nullptr) {
		for (const uint32_t candidateId : entityManager_->GetActiveEntityIds()) {
			if ((candidateId == entityId_ && !isRoomMovie) ||
				!entityManager_->HasComponent<QFE::SCENE::ObjectInfoComponent>(candidateId) ||
				(isRoomMovie && !entityManager_->HasComponent<QFE::SCENE::MovieComponent>(candidateId)) ||
				(componentType_ == "ParentComponent" && QFE::SCENE::WouldCreateParentCycle(*entityManager_, entityId_, candidateId))) {
				continue;
			}

			const auto& candidate =
				entityManager_->GetComponent<QFE::SCENE::ObjectInfoComponent>(candidateId);
			if (candidate.uuid.empty()) {
				continue;
			}

			const std::string visibleName =
				candidate.name.empty() ? "Unnamed Entity" : candidate.name;
			const std::string itemLabel =
				visibleName + " (" + candidate.uuid.substr(0, 8) + ")##" + candidate.uuid;
			const bool isSelected = value.uuid == candidate.uuid;
			if (ImGui::Selectable(itemLabel.c_str(), isSelected)) {
				value.uuid = candidate.uuid;
			}
			if (isSelected) {
				ImGui::SetItemDefaultFocus();
			}
		}
	}
	ImGui::EndCombo();
}

void QFE::EDITOR::ImGuiArchive::Process(const std::string& name, nlohmann::json& value) {
	if (componentType_ == "MovieComponent" && name == "movieCommands") {
		DrawMovieCommands(value, entityManager_, entityId_, options_.entities);
		return;
	}
	if (name == "tracks") {
		DrawEventTracks(value, entityManager_, entityId_);
		return;
	}
	if (name == "actions") {
		DrawCollisionActions(entityManager_, entityId_, value, options_.entities);
		return;
	}
	DrawJsonValue(MakeLabel(name).c_str(), value);
}
#endif
