#include "SceneManager.h"
#include <utility>

namespace QFE::SCENE {
	SceneManager::SceneManager(const QFE::StaticComponentRegistry& registry)
		: registry_(registry) {
	}

	SceneHandle SceneManager::LoadScene(const std::string& filePath) {
		// 削除や並べ替えを行わないため、配列の添字をそのままハンドルに使える。
		if (scenes_.size() >= static_cast<uint32_t>(SceneHandle::Invalid)) {
			return SceneHandle::Invalid;
		}
		auto scene = std::make_unique<SceneObject>(registry_);
		if (!scene->Load(filePath)) {
			return SceneHandle::Invalid;
		}
		const auto handle = static_cast<SceneHandle>(scenes_.size());
		scenes_.push_back(std::move(scene));
		return handle;
	}

	void SceneManager::SaveScene(SceneHandle handle, const std::string& filePath) {
		if (auto* scene = GetScene(handle)) {
			scene->Save(filePath);
		}
	}

	SceneObject* SceneManager::GetScene(SceneHandle handle) {
		const auto index = static_cast<uint32_t>(handle);
		return index < scenes_.size() ? scenes_[index].get() : nullptr;
	}

	EntityManager* SceneManager::GetEntityManager(SceneHandle handle) {
		const uint32_t index = static_cast<uint32_t>(handle);
		return index < scenes_.size() ? scenes_[index]->GetEntityManagerPtr() : nullptr;
	}
}
