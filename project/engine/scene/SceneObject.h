#pragma once
#include "ecs/entity/EntityManager.h"
#include <memory>
#include <string>

namespace QFE::SCENE {
	/// 1 シーン分の ECS データだけを保持し、保存先や実行状態は記録しない。
	class SceneObject final {
	public:
		explicit SceneObject(const QFE::StaticComponentRegistry& registry);
		/// @brief シーンをクリアします
		void Clear();
		/// @brief シーンをロードしたデータにリセット
		void Reset();
		/// @brief データを読み込みます
		bool Deserialize(const nlohmann::json& sceneJson);
		/// @brief シーンをデータ化
		nlohmann::json Serialize() const;

		/// @brief エンティティマネージャを取得します
		EntityManager& GetEntityManager() { return entityManager_; }
		/// @brief エンティティマネージャを取得します
		EntityManager* GetEntityManagerPtr() { return &entityManager_; }

	private:
		EntityManager entityManager_;
		nlohmann::json loadedData_;
	};
}
