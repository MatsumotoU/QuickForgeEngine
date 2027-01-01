#include "SceneDataEditor.h"
#ifdef USE_IMGUI
#include <imgui.h>
#include <algorithm>
#include <cctype>
#include <fstream>

namespace QFE::EDITOR {
	/// @brief GLB の JSON チャンクだけを読み モデルローダーを生成せずクリップ名を提示する
	static std::vector<std::string> ReadClipNames(const std::filesystem::path& path) {
		std::ifstream input(path, std::ios::binary);
		uint32_t header[5]{};
		if (!input.read(reinterpret_cast<char*>(header), sizeof(header)) ||
			header[0] != 0x46546C67 || header[1] != 2 || header[4] != 0x4E4F534A ||
			header[2] < sizeof(header) || header[3] > header[2] - sizeof(header)) return {};
		std::error_code error;
		if (header[2] > std::filesystem::file_size(path, error) || error) return {};
		std::string text(header[3], '\0');
		if (!input.read(text.data(), header[3])) return {};
		const auto metadata = nlohmann::json::parse(text, nullptr, false);
		if (!metadata.contains("animations") || !metadata.at("animations").is_array()) return {};
		std::vector<std::string> names;
		for (const auto& clip : metadata.at("animations")) {
			auto name = clip.contains("name") && clip.at("name").is_string() ? clip.at("name").get<std::string>() : std::string{};
			if (name.empty()) name = "Animation " + std::to_string(names.size());
			names.push_back(std::move(name));
		}
		return names;
	}

	std::string SceneDataEditor::Extension(const Path& path) {
		auto result = path.extension().string();
		std::transform(result.begin(), result.end(), result.begin(),
			[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		return result;
	}

	void SceneDataEditor::Refresh() {
		previewPath_.clear();
		preview_.clear();
		std::vector<Path> files;
		for (const auto& entry : std::filesystem::recursive_directory_iterator(root_)) {
			if (!entry.is_regular_file()) continue;
			const auto ext = Extension(entry.path());
			if (ext == ".entity" || ext == ".obj" || ext == ".png" || ext == ".dds" || ext == ".scene" || ext == ".anim" || ext == ".glb")
				files.push_back(entry.path());
		}
		std::sort(files.begin(), files.end());
		assets_ = std::move(files);
		// 開いたシーンの所属先を優先し 別プロジェクトの設定を混ぜない
		options_ = {};
		options_.directory = root_;
		std::error_code error;
		auto folder = path_.empty() ? root_ : path_.parent_path();
		if (folder.empty()) folder = ".";
		for (; !folder.empty(); folder = folder.parent_path()) {
			if (std::filesystem::exists(folder / "project.json", error)) {
				options_.directory = folder / "assets";
				std::ifstream stream(folder / "project.json");
				const auto project = Json::parse(stream, nullptr, false);
				if (project.contains("game_config")) {
					const auto& config = project.at("game_config");
					const auto strings = [&](const char* key, std::vector<std::string>& target) {
						if (config.contains(key)) for (const auto& item : config.at(key))
							if (item.is_string()) target.push_back(item.get<std::string>());
					};
					strings("tags", options_.tags);
					strings("collisionGroups", options_.groups);
					if (config.contains("inputActions")) for (const auto& action : config.at("inputActions"))
						if (action.contains("name") && action.at("name").is_string())
							options_.actions.push_back(action.at("name").get<std::string>());
				}
				break;
			}
			if (folder == root_ || folder == folder.parent_path()) break;
		}
		// 検索キーはエンジン側で確定するため ファイル一覧から推測しない
		options_.models = engine_.GetMeshAssetsFileNames();
		options_.images = engine_.GetImageAssetsFileNames();
		options_.skies = engine_.GetSkyBoxImageAssetsFileNames();
		brushes_.clear();
		assetGroups_.clear();
		for (const auto& path : assets_) {
			const auto ext = Extension(path);
			const auto key = Utf8(path.filename());
			// プロジェクトの階層に依存せず 画像の用途だけはローダーの登録結果で区別する
			if (ext == ".scene") {
				assetGroups_["Scenes"].push_back(path);
				// 未ロードのファイルはブラウザにだけ表示し 描画対象から除く
				if (engine_.GetSceneData(path.filename().string()) != SCENE::SceneDataHandle::Invalid)
					options_.loadedSceneNames.push_back(key);
			}
			else if (ext == ".entity") assetGroups_["Entities"].push_back(path);
			else if (ext == ".obj" || ext == ".glb") assetGroups_["Models"].push_back(path);
			else if (ext == ".anim") assetGroups_["Animations"].push_back(path);
			else {
				const bool sky = std::find(options_.skies.begin(), options_.skies.end(), key) != options_.skies.end();
				assetGroups_[sky ? "Skyboxes" : "Images"].push_back(path);
			}
			if (ext == ".entity" || ext == ".obj") brushes_.push_back(path);
			if (ext == ".glb") {
				// GLB は自動登録対象外でも既存のアニメーション設定を編集できるようにする
				options_.modelClips.emplace(key, ReadClipNames(path));
				if (std::find(options_.models.begin(), options_.models.end(), key) == options_.models.end())
					options_.models.push_back(key);
			}
			const auto relative = std::filesystem::relative(path, options_.directory, error);
			if (error || relative.empty() || *relative.begin() == "..") continue;
			if (ext == ".entity") options_.entities.push_back(Utf8(relative));
			if (ext == ".scene") options_.scenes.push_back(Utf8(*relative.begin() == "scenes" ? relative.lexically_relative("scenes") : relative));
			if (ext == ".anim") options_.clips.push_back(Utf8(path.stem()));
		}
		// キャッシュは同名ファイルを同じシーンとして扱う
		auto& names = options_.loadedSceneNames;
		std::sort(names.begin(), names.end());
		names.erase(std::unique(names.begin(), names.end()), names.end());
		// 編集中のシーンは保存前の内容を使い 他の参照先は最新のキャッシュから復元する
		auto& references = previewContext_.sceneInstanceMap;
		for (const auto& [name, instance] : references) {
			if (instance != scene_) previewInstances_[name] = instance;
		}
		references.clear();
		if (!path_.empty()) references.emplace(Utf8(path_.filename()), scene_);
		auto& scenes = *engine_.GetSceneInterface();
		for (const auto& [name, instance] : previewInstances_) {
			if (references.contains(name)) continue;
			const auto data = scenes.GetSceneData(name);
			if (data == SCENE::SceneDataHandle::Invalid) continue;
			scenes.ReloadSceneInstance(instance, data);
			references.emplace(name, instance);
		}
		refreshSceneReferences_ = true;
		if (std::find(brushes_.begin(), brushes_.end(), brush_) == brushes_.end())
			brush_ = brushes_.empty() ? Path{} : brushes_.front();
		if (!std::binary_search(assets_.begin(), assets_.end(), selectedAsset_)) selectedAsset_ = brush_;
	}

	void SceneDataEditor::AssetBrowser() {
		// 一覧だけの更新ではエンジンに再ロードを要求しない
		if (ImGui::Button("Refresh")) Refresh();
		ImGui::SameLine();
		if (ImGui::Button("Force Reload")) reload_ = true;
		if (assetGroups_.empty()) ImGui::TextDisabled("No assets found.");
		for (const auto& [name, files] : assetGroups_) {
			// 件数が変わっても開閉状態を維持する
			const auto header = name + " (" + std::to_string(files.size()) + ")###" + name;
			ImGui::SetNextItemOpen(true, ImGuiCond_Once);
			if (!ImGui::CollapsingHeader(header.c_str())) continue;
			ImGui::Indent();
			for (const auto& path : files) {
				const auto key = Utf8(path);
				const auto ext = Extension(path);
				std::error_code error;
				const bool exists = std::filesystem::is_regular_file(path, error);
				const auto label = Utf8(path.filename()) + (exists ? "" : " (missing)");
				// 同名ファイルを区別し 狭いウィンドウでもファイル名を先に見せる
				ImGui::PushID(key.c_str());
				if (ImGui::Selectable(label.c_str(), selectedAsset_ == path) || ImGui::IsItemActivated()) {
					selectedAsset_ = path;
					if (exists && (ext == ".entity" || ext == ".obj")) brush_ = path;
				}
				if (ImGui::IsItemHovered()) {
					ImGui::SetTooltip("%s", Utf8(path.lexically_relative(root_)).c_str());
					if (exists && ext == ".scene" && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
						pendingPath_ = path;
						openFromBrowser_ = true;
					}
				}
				// 配置に未対応の形式は一覧での選択だけを許可する
				if (exists && ext != ".anim" && ext != ".glb" && name != "Skyboxes" && ImGui::BeginDragDropSource()) {
					ImGui::SetDragDropPayload("QFE_ASSET", key.c_str(), key.size() + 1);
					ImGui::TextUnformatted(label.c_str());
					ImGui::EndDragDropSource();
				}
				ImGui::PopID();
			}
			ImGui::Unindent();
		}
	}

	std::vector<SceneDataEditor::Json> SceneDataEditor::ReadAsset(const Path& asset) const {
		const auto ext = Extension(asset);
		if (ext == ".entity" || ext == ".scene") {
			std::ifstream input(asset);
			auto document = Json::parse(input);
			const auto items = document.contains("entities") ? document.at("entities") : Json::array({ document });
			if (!items.is_array() || items.empty()) throw std::runtime_error("Empty asset");
			std::vector<Json> batch;
			for (const auto& item : items) batch.push_back(item.contains("components") ? item.at("components") : item);
			return batch;
		}
		const auto key = Utf8(asset.filename());
		Json components;
		components["MaterialComponent"] = Json::object();
		if (ext == ".obj") {
			// 一部のメッシュが未登録でも 後続の登録済みメッシュを配置する
			std::vector<Json> batch;
			const auto prefix = key + "_";
			std::vector<std::string> parts;
			for (const auto& mesh : options_.models) {
				if (mesh == key) { parts = {key}; break; }
				if (mesh.starts_with(prefix) && mesh.size() > prefix.size() &&
					mesh.find_first_not_of("0123456789", prefix.size()) == std::string::npos) parts.push_back(mesh);
			}
			// 同じ桁数では名前順を残し _10 が _2 より先に配置されるのを防ぐ
			std::stable_sort(parts.begin(), parts.end(), [](const auto& a, const auto& b) { return a.size() < b.size(); });
			for (const auto& mesh : parts) {
				components["ObjectInfoComponent"]["name"] = mesh;
				components["ModelRenderComponent"]["modelName"] = mesh;
				SetPose(components, {});
				batch.push_back(components);
			}
			if (batch.empty()) throw std::runtime_error("Mesh unavailable: " + key);
			return batch;
		} else {
			if (engine_.GetImage(key) == GRAPHIC::TextureHandle::Invalid) throw std::runtime_error("Image unavailable: " + key);
			components["SpriteRenderComponent"]["textureName"] = key;
			MATH::EulerTransform pose;
			pose.scale = {128, 128, 1};
			SetPose(components, pose);
			components["ObjectInfoComponent"]["name"] = key;
			return { std::move(components) };
		}
	}

	void SceneDataEditor::Place(const Path& asset, MATH::Vector3 position) {
		if (asset == previewPath_ && !preview_.empty()) Append(preview_, position);
		else Append(ReadAsset(asset), position);
	}

	void SceneDataEditor::Preview(MATH::Vector3 position) {
		if (brush_.empty()) return;
		if (brush_ != previewPath_) {
			preview_.clear();
			previewPath_ = brush_;
			preview_ = ReadAsset(brush_);
		}
		// DrawScene が設定した編集カメラと描画先を維持したまま半透明で重ねる
		for (const auto& item : preview_) {
			if (!item.contains("ModelRenderComponent")) continue;
			const auto name = item.at("ModelRenderComponent").value("modelName", std::string("Primitive/Box"));
			const auto mesh = engine_.GetMesh(name);
			if (mesh == GRAPHIC::MeshHandle::Invalid) continue;
			auto pose = Pose(item);
			pose.translate += position;
			engine_.GetGraphicInterface()->DrawMesh3D(mesh, pose, {0.35f, 0.85f, 1.f, 0.45f},
				GRAPHIC::TextureHandle::Invalid, {});
		}
	}

	void SceneDataEditor::Append(std::vector<Json> items, MATH::Vector3 offset, uint32_t replaceId) {
		if (items.empty()) return;
		for (const auto& item : items) Validate(item);
		auto& entities = Entities();
		std::map<std::string, std::string> uuids;
		std::vector<uint32_t> ids;
		Snapshot added;
		try {
			// 参照先が後ろにある場合も解決できるよう 全員の UUID を先に発行する
			for (auto& item : items) {
				const bool reuse = replaceId != UINT32_MAX && ids.empty();
				const auto id = reuse ? replaceId : entities.CreateEntity();
				ids.push_back(id);
				if (!reuse) entities.AddDefaultComponent(id, "ObjectInfoComponent");
				const auto uuid = entities.SerializeComponent(id, "ObjectInfoComponent").at("uuid").get<std::string>();
				auto& info = item["ObjectInfoComponent"];
				if (info.is_null()) info = Json::object();
				const auto old = info.value("uuid", std::string{});
				if (!old.empty() && !uuids.emplace(old, uuid).second) throw std::runtime_error("Duplicate UUID in asset");
				info["uuid"] = uuid;
			}
			const auto remap = [&](auto& self, Json& value) -> void {
				if (value.is_string()) {
					const auto it = uuids.find(value.get_ref<const std::string&>());
					if (it != uuids.end()) value = it->second;
				} else if (value.is_structured()) {
					for (auto& child : value) self(self, child);
				}
			};
			for (size_t i = 0; i < items.size(); ++i) {
				auto& item = items[i];
				const bool child = item.contains("ParentComponent") &&
					uuids.contains(item.at("ParentComponent").value("parent", std::string{}));
				remap(remap, item);
				if (!child && item.contains("TransformComponent")) {
					auto transform = Pose(item);
					transform.translate += offset;
					SetPose(item, transform);
				}
				if (ids[i] == replaceId) {
					for (const auto& type : entities.GetComponentTypeNames(replaceId)) entities.DeleteComponent(replaceId, type);
				}
				entities.DeserializeEntityComponents(ids[i], item);
				if (replaceId == UINT32_MAX) added.emplace(ids[i], entities.SerializeEntityComponents(ids[i]));
			}
		} catch (...) {
			if (replaceId == UINT32_MAX) Restore(data_);
			throw;
		}
		// 複数置換は呼び出し側で一括して履歴を確定する
		if (replaceId != UINT32_MAX) return;
		BeforeEdit();
		data_.merge(added);
		Select(ids.front());
	}
}
#endif
