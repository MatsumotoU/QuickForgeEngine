#pragma once
#include "ecs/entity/EntityManager.h"
#include <memory>
#include <string>

namespace QFE::SCENE {
	/// 1 シーン分の ECS データだけを保持し、保存先や実行状態は記録しない。
	class SceneObject final {
	public:
		explicit SceneObject(const QFE::StaticComponentRegistry& registry);
		void Reset();
		bool Deserialize(const nlohmann::json& sceneJson);
		nlohmann::json Serialize() const;
		EntityManager& GetEntityManager() { return entityManager_; }
		EntityManager* GetEntityManagerPtr() { return &entityManager_; }

	private:
		EntityManager entityManager_;
	};
}
