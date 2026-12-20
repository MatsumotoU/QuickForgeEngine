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
		/// @brief 空のシーンデータを生成します
		SceneDataHandle CreateEmptySceneData() override;
		/// @brief 成功時はキャッシュを更新してシーンを生成します,失敗時は Invalid を返す.
		SceneDataHandle ForceLoadScene(const std::filesystem::path& path) override;
		/// @brief 成功時は新しいハンドル,失敗時は Invalid を返す.
		SceneDataHandle LoadScene(const std::filesystem::path& path) override;

		// * データの取得 * //
		/// @brief シーンのデータをキャッシュから読み込みます.無ければInvalid
		SceneDataHandle GetSceneData(const std::string& sceneName) override;

		// * シーンインスタンスを生成する * //
		/// @brief シーンをデータから構築する
		SceneInstanceHandle CreateScene(SceneDataHandle dataHandle) override;

		// * シーンインスタンスに対する操作 * //
		/// @brief あるシーンインスタンスを空のシーンにします
		void ResetSceneInstance(SceneInstanceHandle instanceHandle) override;
		/// @brief あるシーンインスタンスをあるデータで初期化します.データが不正の場合、空のシーンになる
		void ResetSceneInstance(SceneInstanceHandle instanceHandle, SceneDataHandle dataHandle) override;
		/// @brief 無効なハンドルの場合はファイルに触れない.
		void SaveScene(SceneInstanceHandle handle, const std::filesystem::path& path) override;
		/// @brief シーンを取得
		SceneObject* GetScene(SceneInstanceHandle handle) override;
		/// @brief シーンのエンティティマネージャを取得
		EntityManager* GetEntityManager(SceneInstanceHandle handle) override;

	private:
		const QFE::StaticComponentRegistry& registry_;
		std::vector<std::unique_ptr<SceneObject>> scenes_;

		std::unordered_map<std::string, SceneDataHandle> sceneDataHandleMap_;
		std::vector<nlohmann::json> sceneData_;
	};
}
