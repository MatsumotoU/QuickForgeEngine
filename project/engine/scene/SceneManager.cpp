#include "SceneManager.h"
#include "core/file/FileUtility.h"
#include <utility>

namespace QFE::SCENE {
	SceneManager::SceneManager(const QFE::StaticComponentRegistry& registry)
		: registry_(registry) {
	}

	SceneDataHandle SceneManager::CreateEmptySceneData() {
		// ファイルから読み込んだシーンと同じ形式で CreateScene に渡せるようにする
		const auto result = static_cast<SceneDataHandle>(sceneData_.size());
		sceneData_.push_back(nlohmann::json{ {"entities", nlohmann::json::array()} });
		return result;
	}

	SceneDataHandle SceneManager::ForceLoadScene(const std::filesystem::path& path) {
		SceneDataHandle result = SceneDataHandle::Invalid;

		// データを読み込む
		nlohmann::json loadData;
		if (!QFE::FILE::LoadFileToJson(path, loadData) ||
			!loadData.contains("entities") || !loadData.at("entities").is_array()) {
			return result;
		}

		// キャッシュを確認.強制的に更新
		std::string key = path.filename().string();

		if (sceneDataHandleMap_.contains(key)) {
			sceneData_[static_cast<size_t>(sceneDataHandleMap_.at(key))] = loadData;
			result = sceneDataHandleMap_.at(key);
		} else {
			result = static_cast<SceneDataHandle>(sceneData_.size());

			// マップに登録
			sceneDataHandleMap_[key] = result;
			sceneData_.push_back(loadData);
		}

		return result;
	}

	SceneDataHandle SceneManager::LoadScene(const std::filesystem::path& path) {
		// キャッシュに存在していればキャッシュを返す
		std::string key = path.filename().string();
		if (sceneDataHandleMap_.contains(key)) {
			return sceneDataHandleMap_.at(key);
		}
		// ロード
		return ForceLoadScene(path);
	}

	SceneDataHandle SceneManager::GetSceneData(const std::string& sceneName) {
		// キャッシュに存在していればキャッシュを返す
		if (sceneDataHandleMap_.contains(sceneName)) {
			return sceneDataHandleMap_.at(sceneName);
		} else {
			return SceneDataHandle::Invalid;
		}
	}

	SceneInstanceHandle SceneManager::CreateScene(SceneDataHandle dataHandle) {
		const uint32_t index = static_cast<uint32_t>(dataHandle);
		// 範囲チェック
		if (sceneData_.size() <= index) {
			return SceneInstanceHandle::Invalid;
		}

		// シーンをデシリアライズ,できないなら割り当てない
		std::unique_ptr<SceneObject> scene = std::make_unique<SceneObject>(registry_);
		if (!scene->Deserialize(sceneData_.at(index))) {
			return SceneInstanceHandle::Invalid;
		}

		// シーンハンドルを返す
		const SceneInstanceHandle handle = static_cast<SceneInstanceHandle>(scenes_.size());
		scenes_.push_back(std::move(scene));
		return handle;
	}

	void SceneManager::ClearSceneInstance(SceneInstanceHandle instanceHandle) {
		SceneObject* scene = GetScene(instanceHandle);
		// 存在確認
		if (scene == nullptr) {
			return;
		}
		// シーンをクリア
		scene->Clear();
	}

	void SceneManager::ResetSceneInstance(SceneInstanceHandle instanceHandle) {
		SceneObject* scene = GetScene(instanceHandle);
		// 存在確認
		if (scene == nullptr) {
			return;
		}
		// シーンをリセット
		scene->Reset();
	}

	void SceneManager::ReloadSceneInstance(SceneInstanceHandle instanceHandle, SceneDataHandle dataHandle) {
		SceneObject* scene = GetScene(instanceHandle);
		// 存在確認
		if (scene == nullptr) {
			return;
		}
		// 前のシーンと ID が同じ場合も復元失敗を検出できるように空にする
		const auto index = static_cast<size_t>(dataHandle);
		if (index >= sceneData_.size() || !scene->Deserialize(sceneData_.at(index))) {
			scene->Clear();
		}
	}

	void SceneManager::SaveScene(SceneInstanceHandle handle, const std::filesystem::path& path) {
		const SceneObject* scene = GetScene(handle);
		// 存在確認
		if (scene == nullptr) {
			return;
		}
		// セーブ
		nlohmann::json data = scene->Serialize();
		QFE::FILE::SaveJSONToFile(path, data);
	}

	SceneObject* SceneManager::GetScene(SceneInstanceHandle handle) {
		const uint32_t index = static_cast<uint32_t>(handle);
		// 存在確認
		if (scenes_.size() <= index) {
			return nullptr;
		}
		return scenes_.at(index).get();
	}

	EntityManager* SceneManager::GetEntityManager(SceneInstanceHandle handle) {
		SceneObject* scene = GetScene(handle);
		// 存在確認
		if (scene == nullptr) {
			return nullptr;
		}
		return scene->GetEntityManagerPtr();
	}
}
