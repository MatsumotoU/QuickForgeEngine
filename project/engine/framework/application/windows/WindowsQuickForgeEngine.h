#pragma once
#define NOMINMAX
#include <Windows.h>
#include <memory>

#include "framework/application/IQuickForgeEngine.h"
#include "framework/application/QuickForgeEngineConfig.h"

#include "core/ecs/component/StaticComponentRegistry.h"

#include "core/graphic/IGraphicEngine.h"
#include "core/window/IGameWindowManager.h"
#include "core/gui/IGuiManager.h"
#include "core/input/InputInterface.h"
#include "core/scene/ISceneManager.h"

namespace QFE::FRAMEWORK{
	/// @brief ゲームエンジンの機能をすべて持ったクラス
	class WindowsQuickForgeEngine final :public IQuickForgeEngine {
	public:
		/// @brief ウィンドウズのアプリインスタンスを受け取って生成
		/// @param hinstance 
		explicit WindowsQuickForgeEngine(HINSTANCE& hinstance);

		/// @brief コンフィグファイルから設定を読み込みます。
		/// @param QuickForgeEngineConfig 設定済みのコンフィグ
		void SetUp(const QuickForgeEngineConfig& config);
		/// @brief コンポーネントレジストリを登録します
		/// @param registry 
		void RegistComponentRegistry(const StaticComponentRegistry& registry);

		/// @brief エンジンを終了します
		void Finalize();
		/// @brief ウィンドウに関するメッセージを処理します.
		/// @returns ウィンドウの終了を受け付けたらfalseを返します
		bool ProcessWindowMessages();
		/// @brief フレーム開始をエンジンに通知
		void StartFrame();
		/// @brief 描画前処理
		void PreDraw();
		/// @brief 描画後処理
		void PostDraw();
		/// @brief フレームの終わりをエンジンに通知
		void EndFrame();

		// * インターフェースを引き出す * //
		/// @brief 描画インターフェース
		QFE::GRAPHIC::IGraphicEngine* GetGraphicInterface();
		/// @brief 入力インターフェース
		QFE::INPUT::InputInterface* GetInputInterface();
		/// @brief シーンインターフェース
		QFE::SCENE::ISceneManager* GetSceneInterface();

	private:
		bool isActive_;// エンジンが動ける状態かどうか

		HINSTANCE& hInstance_;

		StaticComponentRegistry registry_;

		std::unique_ptr<QFE::WINDOW::IGameWindowManager> windowManager_;
		std::unique_ptr<QFE::GRAPHIC::IGraphicEngine> graphicEngine_;
		std::unique_ptr<QFE::GUI::IGuiManager> guiManager_;
		std::unique_ptr<QFE::INPUT::InputInterface> input_;
		std::unique_ptr<QFE::SCENE::ISceneManager> sceneManager_;
	};
}
