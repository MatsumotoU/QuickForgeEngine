#pragma once
#include "framework/application/windows/WindowsQuickForgeEngine.h"
#include "framework/application/built-in/RenderingFramework.h"
#include "SceneList.h"

namespace QFE::APPLICATION {
	/// @brief シーンのコンポーネント更新,初期化,ロード,インスタンスの保持をする
	class GameSceneManager final {
	public:
		/// @brief 使うシーンインスタンスを保持しておく
		void SetUp(QFE::FRAMEWORK::IQuickForgeEngine& engine);
		/// @brief シーンを更新します
		void UpdateScenes(QFE::FRAMEWORK::IQuickForgeEngine& engine);
		/// @brief シーンを描画します
		void DrawGameField(QFE::FRAMEWORK::IQuickForgeEngine& engine);

		/// @brief 特定のシーンをリセットします
		void ResetScene(QFE::FRAMEWORK::IQuickForgeEngine& engine,SceneList sceneKind);
		/// @brief 特定のシーンを処理するようにします
		void ActivateScene(SceneList sceneKind);
		/// @brief 特定のシーンの処理を止めます
		void DeactivaScene(SceneList sceneKind);
		/// @brief 最終的にスワップチェインに描画するシーンを選択します
		void SetFinalRendingScene(SceneList sceneKind);

		/// @brief 現在アクティブなシーン一覧を取得します
		const std::set<QFE::APPLICATION::SceneList>& GetActiveScenes() const;
		/// @brief 現在の最終描画
		const QFE::APPLICATION::SceneList& GetFinalRendingScene() const;
		/// @brief 特定のシーンのインスタンスIDを取得します
		uint32_t GetInstanceId(SceneList sceneKind) const;

	private:

		std::unordered_map<SceneList, SCENE::SceneInstanceHandle> mainSceneMap_;

		/// @brief シーンごとの参照名とフレーム間で再利用する描画バッファ
		FRAMEWORK::SceneDrawContext drawContext_;
		std::set<SceneList> activeScene_;
		SceneList finalRendingSceneKind_;
	};
}
