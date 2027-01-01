#pragma once
#include "data/SceneHandler.h"
#include "core/ecs/entity/EntityManager.h"
#include <string>
#include <filesystem>

namespace QFE::SCENE {
	class SceneObject;

	/// 更新や描画の方針は呼び出し側に委ね、シーンの入出力と取得だけを提供する。
	class ISceneManager {
	public:
		virtual ~ISceneManager() = default;

		// * シーンのデータ構成 * //
		/// @brief 空のシーンデータを生成します
		virtual SceneDataHandle CreateEmptySceneData() = 0;
		/// @brief ファイルを再読込し、登録済みなら同じデータハンドルを返す。失敗時は Invalid。
		virtual SceneDataHandle ForceLoadScene(const std::filesystem::path& path) = 0;
		/// @brief ファイル名で登録済みデータを検索し、未登録なら Invalid を返す。
		virtual SceneDataHandle LoadScene(const std::filesystem::path& path) = 0;

		// * データの取得 * //
		/// @brief シーンのデータをキャッシュから読み込みます.無ければInvalid
		virtual SceneDataHandle GetSceneData(const std::string& sceneName) = 0;

		// * シーンインスタンスを生成する * //
		/// @brief 指定データから独立したインスタンスを生成し、復元失敗時は Invalid を返す。
		virtual SceneInstanceHandle CreateScene(SceneDataHandle dataHandle) = 0;

		// * シーンインスタンスに対する操作 * //
		/// @brief あるシーンインスタンスを空のシーンにします
		virtual void ClearSceneInstance(SceneInstanceHandle instanceHandle) = 0;
		/// @brief あるシーンインスタンスをリセットします
		virtual void ResetSceneInstance(SceneInstanceHandle instanceHandle) = 0;
		/// @brief あるシーンインスタンスをあるデータで初期化します.データが不正の場合、空のシーンになる
		virtual void ReloadSceneInstance(SceneInstanceHandle instanceHandle, SceneDataHandle dataHandle) = 0;
		/// @brief 無効なハンドルの場合はファイルに触れない.
		virtual void SaveScene(SceneInstanceHandle instanceHandle, const std::filesystem::path& path) = 0;
		/// @brief 所有権はマネージャーに残る.未登録の値には nullptr を返す.
		virtual SceneObject* GetScene(SceneInstanceHandle instanceHandle) = 0;
		/// @brief シーンのエンティティマネージャを取得する.
		virtual EntityManager* GetEntityManager(SceneInstanceHandle instanceHandle) = 0;
	};
}
