#pragma once
#include "framework/application/windows/WindowsQuickForgeEngine.h"
#include "SceneList.h"

namespace QFE::APPLICATION {
	/// @brief ゲームに使うシーンを管理する
	class GameSceneManager final {
	public:
		/// @brief 使うシーンインスタンスを保持しておく
		void SetUp(QFE::FRAMEWORK::IQuickForgeEngine& engine);

		/// @brief シーンを更新します
		void UpdateScenes(QFE::FRAMEWORK::IQuickForgeEngine& engine);
		/// @brief シーンを描画します
		void DrawGameField(QFE::FRAMEWORK::IQuickForgeEngine& engine);

	private:
		std::unordered_map<SceneList, SCENE::SceneInstanceHandle> mainSceneMap_;
		std::unordered_map<SceneList, GRAPHIC::DepthStencilHandle> depthMap_;
	};
}
