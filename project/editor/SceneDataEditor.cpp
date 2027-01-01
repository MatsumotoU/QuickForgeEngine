#include "SceneDataEditor.h"
#ifdef USE_IMGUI
#include "SceneFileData.h"
#include "file/FileUtility.h"
#include <imgui.h>
#include <imgui_stdlib.h>
#include <algorithm>
#include <fstream>
#include <set>
#include <stdexcept>

namespace QFE::EDITOR {
	/// @brief ウィンドウメニューと初期配置で同じ識別子を使う
	static constexpr const char* WindowNames[] = { "Hierarchy", "Inspector", "Scene", "Game", "Asset Browser" };

	/// @brief ImGui の入力欄から受け取った UTF-8 を OS のパスに戻す
	static std::filesystem::path InputPath(const std::string& text) {
		std::u8string value(text.begin(), text.end());
		return std::filesystem::path(value);
	}

	SceneDataEditor::SceneDataEditor(FRAMEWORK::IQuickForgeEngine& engine, const Path& root)
		: engine_(engine), root_(root) {
		// 編集用インスタンスは起動時にだけ確保し シーン切り替え後も同じハンドルを使う
		auto& scenes = *engine_.GetSceneInterface();
		scene_ = scenes.CreateScene(scenes.CreateEmptySceneData());
		if (!scenes.GetEntityManager(scene_)) throw std::runtime_error("Cannot create editor scene");
		auto& graphics = *engine_.GetGraphicInterface();
		for (auto* view : { &sceneView_, &gameView_ }) {
			view->color = graphics.CreateOffscreen(1280, 720);
			view->depth = graphics.CreateDepthStencilBuffer(1280, 720);
			if (view->color == GRAPHIC::RenderTargetHandle::Invalid || view->depth == GRAPHIC::DepthStencilHandle::Invalid)
				throw std::runtime_error("Cannot create editor view");
		}
		camera_.transform.translate = { 0, 6, -16 };
		camera_.transform.rotate.x = 0.35f;
		palette_.Restore();
		Refresh();
	}

	EntityManager& SceneDataEditor::Entities() const {
		return *engine_.GetSceneInterface()->GetEntityManager(scene_);
	}

	void SceneDataEditor::BeforeEdit() {
		refreshSceneReferences_ = true;
		dirty_ = true;
		if (editing_) return;
		if (undo_.size() >= 32) undo_.pop_front();
		undo_.push_back({ data_, unregistered_ });
		redo_.clear();
		editing_ = true;
	}

	void SceneDataEditor::Restore(const Snapshot& data) {
		// 履歴の ID を再利用するため 読み込み時のエンティティを復元せずに空にする
		engine_.GetSceneInterface()->ClearSceneInstance(scene_);
		auto& entities = Entities();
		for (const auto& [id, components] : data) {
			if (!entities.ForceCreateEntity(id)) throw std::runtime_error("Invalid entity ID");
			entities.DeserializeEntityComponents(id, components);
		}
	}

	void SceneDataEditor::History(bool redo) {
		auto& from = redo ? redo_ : undo_;
		auto& to = redo ? undo_ : redo_;
		if (from.empty()) return;
		Restore(from.back().data);
		refreshSceneReferences_ = true;
		to.push_back({ std::move(data_), std::move(unregistered_) });
		data_ = std::move(from.back().data);
		unregistered_ = std::move(from.back().unregistered);
		from.pop_back();
		PruneSelection();
		editing_ = false;
		dirty_ = true;
	}

	void SceneDataEditor::Validate(const Json& components) const {
		if (!components.is_object()) throw std::runtime_error("Invalid component data");
		const auto types = Entities().GetAllComponentTypeNames();
		for (const auto& field : components.items()) {
			if (std::find(types.begin(), types.end(), field.key()) == types.end())
				throw std::runtime_error("Unregistered component: " + field.key());
		}
	}

	void SceneDataEditor::Open(const Path& path) {
		auto& scenes = *engine_.GetSceneInterface();
		auto handle = SCENE::SceneDataHandle::Invalid;
		// ReloadSceneInstance は成否を返さないため 正常な空シーンと復元失敗を区別する
		SceneFileData file;
		if (!path.empty()) {
			std::ifstream stream(path);
			file = SceneFileData::Inspect(Json::parse(stream), Entities().GetAllComponentTypeNames());
			handle = scenes.ForceLoadScene(path);
			if (handle == SCENE::SceneDataHandle::Invalid) throw std::runtime_error("Cannot load scene");
		}
		Snapshot next;
		try {
			if (path.empty()) scenes.ClearSceneInstance(scene_);
			else scenes.ReloadSceneInstance(scene_, handle);

			// 既定値を含む復元結果を履歴の起点にする
			auto& entities = Entities();
			const auto ids = entities.GetActiveEntityIds();
			if (!std::equal(ids.begin(), ids.end(), file.expected.begin(), file.expected.end()))
				throw std::runtime_error("Cannot restore scene data");
			for (const auto id : ids) next.emplace(id, entities.SerializeEntityComponents(id));
		} catch (...) {
			Restore(data_);
			throw;
		}
		data_ = std::move(next);
		unregistered_ = std::move(file.unregistered);
		// 復元に成功したシーンだけを対象に スキップした型と所在を記録する
		for (const auto& [id, components] : unregistered_) {
			for (const auto& field : components.items()) {
				QFE_LOG("Skipped unregistered component " + field.key() + " in " + Utf8(path)
					+ " (entity " + std::to_string(id) + ")", LogLevel::Warning);
			}
		}
		undo_.clear();
		redo_.clear();
		lastPaint_.reset();
		Select(UINT32_MAX);
		editing_ = dirty_ = false;
		path_ = path;
		status_.clear();
		Refresh();
	}

	void SceneDataEditor::Save(const Path& path) {
		if (Extension(path) != ".scene") throw std::runtime_error("Use a .scene filename");
		// SaveScene は結果を返さないため 既存ファイルに直接書かず内容を照合する
		Path temp = path;
		temp += ".tmp";
		if (std::filesystem::exists(temp)) throw std::runtime_error("Temporary file already exists");
		try {
			engine_.GetSceneInterface()->SaveScene(scene_, temp);
			std::ifstream input(temp);
			auto saved = Json::parse(input);
			input.close();
			auto& items = saved.at("entities");
			if (!items.is_array() || items.size() != data_.size()) throw std::runtime_error("Incomplete scene");
			for (const auto& item : items) {
				if (data_.at(item.at("id").get<uint32_t>()) != item.at("components"))
					throw std::runtime_error("Scene verification failed");
			}
			if (!unregistered_.empty()) {
				SceneFileData::MergeUnregistered(items, unregistered_);
				if (!FILE::SaveJSONToFile(temp, saved)) throw std::runtime_error("Cannot save unregistered components");
			}
			std::filesystem::rename(temp, path);
		} catch (...) {
			std::error_code ignored;
			std::filesystem::remove(temp, ignored);
			throw;
		}
		path_ = path;
		editing_ = dirty_ = false;
		status_ = "Saved";
		Refresh();
	}

	void SceneDataEditor::Menu() {
		const auto& io = ImGui::GetIO();
		const bool shortcut = io.KeyCtrl && !io.WantTextInput && !ImGui::IsMouseDown(ImGuiMouseButton_Middle)
			&& !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
		bool save = shortcut && ImGui::IsKeyPressed(ImGuiKey_S, false);
		// ブラウザから開く場合も未保存の編集を破棄する前に確認する
		bool saveAs = false, open = false, request = openFromBrowser_;
		openFromBrowser_ = false;
		if (ImGui::BeginMainMenuBar()) {
			if (ImGui::BeginMenu("File")) {
				if (ImGui::MenuItem("New Scene")) { pendingPath_.clear(); request = true; }
				open = ImGui::MenuItem("Open Scene...");
				if (ImGui::MenuItem("Save", "Ctrl+S")) save = true;
				saveAs = ImGui::MenuItem("Save As...");
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("Edit")) {
				if (ImGui::MenuItem("Undo", "Ctrl+Z", false, !undo_.empty())) History(false);
				if (ImGui::MenuItem("Redo", "Ctrl+Y", false, !redo_.empty())) History(true);
				ImGui::EndMenu();
			}
			// 編集操作やウィンドウの開閉とは独立して補助線を切り替える
			if (ImGui::BeginMenu("View")) {
				ImGui::MenuItem("Show Grid", nullptr, &showGrid_);
				ImGui::MenuItem("Show Camera Frustums", nullptr, &showCameraFrustums_);
				if (ImGui::MenuItem("Preview Scene Textures", nullptr, &previewSceneTextures_))
					refreshSceneReferences_ = true;
				ImGui::Separator();
				ImGui::MenuItem("Show Colliders", nullptr, &showColliders_);
				ImGui::MenuItem("Selected Colliders Only", nullptr, &selectedCollidersOnly_, showColliders_);
				ImGui::EndMenu();
			}
			if (ImGui::BeginMenu("Window")) {
				for (int i = 0; i < 5; ++i) ImGui::MenuItem(WindowNames[i], nullptr, &visible_[i]);
				ImGui::EndMenu();
			}
			ImGui::Text("%s%s   %s", path_.empty() ? "Untitled" : Utf8(path_).c_str(), dirty_ ? " *" : "", status_.c_str());
			ImGui::EndMainMenuBar();
		}
		if (shortcut && ImGui::IsKeyPressed(ImGuiKey_Z, false)) History(false);
		if (shortcut && ImGui::IsKeyPressed(ImGuiKey_Y, false)) History(true);
		if (open) {
			fileName_.clear();
			ImGui::OpenPopup("Open Scene");
		}
		bool typed = false;
		if (ImGui::BeginPopup("Open Scene")) {
			ImGui::InputText("Path", &fileName_);
			ImGui::SameLine();
			if (ImGui::Button("Open") && !fileName_.empty()) {
				typed = true;
				ImGui::CloseCurrentPopup();
			}
			for (const auto& asset : assets_) {
				if (Extension(asset) == ".scene" && ImGui::Selectable(Utf8(asset).c_str())) {
					pendingPath_ = asset;
					request = true;
				}
			}
			ImGui::EndPopup();
		}
		if (typed) {
			pendingPath_ = InputPath(fileName_);
			if (Extension(pendingPath_) != ".scene") throw std::runtime_error("Use a .scene filename");
			request = true;
		}
		if (request && dirty_) {
			ImGui::OpenPopup("Discard unsaved changes?");
			request = false;
		}
		if (ImGui::BeginPopupModal("Discard unsaved changes?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
			if (ImGui::Button("Discard")) { request = true; ImGui::CloseCurrentPopup(); }
			ImGui::SameLine();
			if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}
		if (request) Open(pendingPath_);
		if (saveAs || (save && path_.empty())) {
			fileName_ = Utf8(path_.empty() ? root_ / "New.scene" : path_);
			ImGui::OpenPopup("Save As");
		} else if (save) Save(path_);
		bool confirm = false;
		if (ImGui::BeginPopupModal("Save As", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
			ImGui::InputText("Path", &fileName_);
			if (ImGui::Button("Save")) { confirm = true; ImGui::CloseCurrentPopup(); }
			ImGui::SameLine();
			if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}
		if (confirm) {
			pendingPath_ = InputPath(fileName_);
			if (pendingPath_.extension().empty()) pendingPath_ += ".scene";
			if (std::filesystem::exists(pendingPath_)) ImGui::OpenPopup("Overwrite scene?");
			else Save(pendingPath_);
		}
		bool overwrite = false;
		if (ImGui::BeginPopupModal("Overwrite scene?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
			if (ImGui::Button("Overwrite")) { overwrite = true; ImGui::CloseCurrentPopup(); }
			ImGui::SameLine();
			if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}
		if (overwrite) Save(pendingPath_);
	}

	void SceneDataEditor::Update() {
		previewContext_.ResetFrame();
		previewOrder_.Clear();
		try {
			if (reload_) {
				reload_ = false;
				engine_.ForceLoadAssets(root_);
				Refresh();
				status_ = "Rescanned assets (cached images and models may be reused)";
			}
			if (refreshSceneReferences_) {
				previewContext_.RegisterSubScenes(*engine_.GetSceneInterface(), scene_, previewSceneTextures_);
				refreshSceneReferences_ = false;
			}
			if (!previewSceneTextures_ || (!visible_[2] && !visible_[3])) return;

			// 最終シーンには各ビューの描画先を使い 参照先の分だけ PreDraw のクリア前に確保する
			auto order = FRAMEWORK::BuildSceneDrawOrder(engine_, scene_, previewContext_.sceneInstanceMap);
			if (order.Size() <= 1) return;
			const auto count = order.Size() - 1;
			auto& graphics = *engine_.GetGraphicInterface();
			while (previewContext_.offscreenPool.Size() < count) {
				const auto target = graphics.CreateOffscreen(1280, 720);
				if (target == GRAPHIC::RenderTargetHandle::Invalid) throw std::runtime_error("Cannot create scene preview target");
				previewContext_.offscreenPool.Register(target);
			}
			while (previewContext_.depthPool.Size() < count) {
				const auto depth = graphics.CreateDepthStencilBuffer(1280, 720);
				if (depth == GRAPHIC::DepthStencilHandle::Invalid) throw std::runtime_error("Cannot create scene preview depth");
				previewContext_.depthPool.Register(depth);
			}
			previewOrder_ = std::move(order);
		} catch (const std::exception& error) { status_ = error.what(); }
	}

	void SceneDataEditor::Draw() {
		try { Menu(); } catch (const std::exception& error) { status_ = error.what(); }
		// メニューでシーンや表示設定が変わった場合は次の Update で新しい参照先を準備する
		if (previewSceneTextures_ && !refreshSceneReferences_ && !previewOrder_.Empty()) {
			try {
				FRAMEWORK::DrawSceneTextures(engine_, previewContext_, std::move(previewOrder_));
			} catch (const std::exception& error) {
				previewContext_.renderedTextures.clear();
				status_ = error.what();
			}
		}
		ImGui::DockSpaceOverViewport();
		// 初回のみ左右に一覧と詳細を配置し ユーザーのドッキング設定を優先する
		const auto* viewport = ImGui::GetMainViewport();
		const auto area = viewport->WorkSize;
		const ImVec2 layout[] = { {0,0}, {0.76f,0}, {0.2f,0}, {0.2f,0.62f}, {0,0.62f} };
		const ImVec2 sizes[] = { {0.2f,0.62f}, {0.24f,1}, {0.56f,0.62f}, {0.56f,0.38f}, {0.2f,0.38f} };
		using DrawWindow = void (SceneDataEditor::*)();
		const DrawWindow draw[] = { &SceneDataEditor::Hierarchy, &SceneDataEditor::Inspector,
			&SceneDataEditor::SceneViewer, &SceneDataEditor::GameViewer, &SceneDataEditor::AssetBrowser };
		for (int i = 0; i < 5; ++i) {
			if (!visible_[i]) continue;
			ImGui::SetNextWindowPos({viewport->WorkPos.x + area.x * layout[i].x,
				viewport->WorkPos.y + area.y * layout[i].y}, ImGuiCond_FirstUseEver);
			ImGui::SetNextWindowSize({area.x * sizes[i].x, area.y * sizes[i].y}, ImGuiCond_FirstUseEver);
			if (ImGui::Begin(WindowNames[i], &visible_[i], i == 2 ? ImGuiWindowFlags_NoScrollWithMouse : 0)) {
				try { (this->*draw[i])(); } catch (const std::exception& error) { status_ = error.what(); }
			}
			ImGui::End();
		}
		if (!ImGui::IsAnyItemActive() && !ImGui::IsMouseDown(0) && !ImGui::IsMouseDown(1)) editing_ = false;
	}
}
#endif
