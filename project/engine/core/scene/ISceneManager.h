#pragma once
#include "data/SceneHandler.h"
#include "core/ecs/entity/EntityManager.h"
#include <string>

namespace QFE::SCENE {
	class SceneObject;

	/// 更新や描画の方針は呼び出し側に委ね、シーンの入出力と取得だけを提供する。
	class ISceneManager {
	public:
		virtual ~ISceneManager() = default;

		/// @brief 成功時は新しいハンドル、失敗時は Invalid を返す。
		virtual SceneHandle LoadScene(const std::string& filePath) = 0;
		/// @brief 無効なハンドルの場合はファイルに触れない。
		virtual void SaveScene(SceneHandle handle, const std::string& filePath) = 0;
		/// @brief 所有権はマネージャーに残る。未登録の値には nullptr を返す。
		virtual SceneObject* GetScene(SceneHandle handle) = 0;
		/// @brief シーンのエンティティマネージャを取得する
		virtual EntityManager* GetEntityManager(SceneHandle handle) = 0;
	};
}
