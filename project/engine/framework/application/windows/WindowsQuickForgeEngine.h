#pragma once
#include <memory>
#include "framework/application/IQuickForgeEngine.h"
#include "framework/application/QuickForgeEngineConfig.h"

#include "core/graphic/IGraphicEngine.h"
#include "core/module-interface/IGameWindowManager.h"
#include "core/module-interface/IGuiManager.h"

namespace QFE::FRAMEWORK{
	/// @brief ゲームエンジンの機能をすべて持ったクラス
	class WindowsQuickForgeEngine final :public IQuickForgeEngine {
	public:
		/// @brief コンフィグファイルから設定を読み込みます。
		/// @param QuickForgeEngineConfig 設定済みのコンフィグ
		void SetUp(const QuickForgeEngineConfig& config);
		/// @brief エンジンを終了します
		void Finalize();
		/// @brief ウィンドウに関するメッセージを処理します.
		/// @returns ウィンドウの終了を受け付けたらfalseを返します
		bool ProcessWindowMessages();
		/// @brief 描画前処理
		void PreDraw();
		/// @brief 描画後処理
		void PostDraw();
		/// @brief フレームの終わりをエンジンに通知
		void EndFrame();

		// * 削除予定の引き出し関数 * //
		QFE::GRAPHIC::IGraphicEngine* GetGraphicInterface();

	private:
		bool isActive_;// エンジンが動ける状態かどうか

		std::unique_ptr<QFE::WINDOW::IGameWindowManager> windowManager_;
		std::unique_ptr<QFE::GRAPHIC::IGraphicEngine> graphicEngine_;
		// GUI はメインウィンドウとグラフィックエンジンのリソースを借りて描画する。
		std::unique_ptr<QFE::GUI::IGuiManager> guiManager_;
	};
}
