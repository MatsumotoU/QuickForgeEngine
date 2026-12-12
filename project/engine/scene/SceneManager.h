#pragma once
#include "core/scene/ISceneManager.h"
#include "SceneObject.h"
#include <vector>

namespace QFE::SCENE {
	class SceneManager final : public ISceneManager {
	public:
		explicit SceneManager(const QFE::StaticComponentRegistry& registry);

		// 一時オブジェクトを参照したまま保持しないようにする。
		SceneManager(const StaticComponentRegistry&&) = delete;

		SceneHandle LoadScene(const std::string& filePath) override;
		void SaveScene(SceneHandle handle, const std::string& filePath) override;
		SceneObject* GetScene(SceneHandle handle) override;
		EntityManager* GetEntityManager(SceneHandle handle) override;

	private:
		// 新しいシーンを作るときだけ、エンジンが所有する登録情報を参照する。
		const QFE::StaticComponentRegistry& registry_;
		// 追加時に配列が再確保されても、取得済みの SceneObject のアドレスを保つ。
		std::vector<std::unique_ptr<SceneObject>> scenes_;
	};
}
