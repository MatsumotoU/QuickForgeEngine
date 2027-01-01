#pragma once
#include <vector>
#include <unordered_map>

#include "core/scene/ISceneManager.h"
#include "SceneObject.h"

namespace QFE::SCENE {
	class SceneManager final : public ISceneManager {
	public:
		explicit SceneManager(const QFE::StaticComponentRegistry& registry);

		// 一時オブジェクトを参照したまま保持しないようにする。
		SceneManager(const StaticComponentRegistry&&) = delete;

		// * シーンのデータ構成 * //
		SceneDataHandle CreateEmptySceneData() override;
		SceneDataHandle ForceLoadScene(const std::filesystem::path& path) override;
		SceneDataHandle LoadScene(const std::filesystem::path& path) override;

		// * データの取得 * //
		SceneDataHandle GetSceneData(const std::string& sceneName) override;

		// * シーンインスタンスを生成する * //
		SceneInstanceHandle CreateScene(SceneDataHandle dataHandle) override;

		// * シーンインスタンスに対する操作 * //
		void ClearSceneInstance(SceneInstanceHandle instanceHandle) override;
		void ResetSceneInstance(SceneInstanceHandle instanceHandle) override;
		void ReloadSceneInstance(SceneInstanceHandle instanceHandle, SceneDataHandle dataHandle) override;
		void SaveScene(SceneInstanceHandle handle, const std::filesystem::path& path) override;

		// * 取得関数 * //
		SceneObject* GetScene(SceneInstanceHandle handle) override;
		EntityManager* GetEntityManager(SceneInstanceHandle handle) override;

	private:
		const QFE::StaticComponentRegistry& registry_;
		std::vector<std::unique_ptr<SceneObject>> scenes_;

		std::unordered_map<std::string, SceneDataHandle> sceneDataHandleMap_;
		std::vector<nlohmann::json> sceneData_;

		
	};
}
