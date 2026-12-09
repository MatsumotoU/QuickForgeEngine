/**
 * @file GameWindowManager.h
 * @brief 複数のウィンドウを統合管理するクラス
 */

#pragma once
#include <memory>
#include <string>
#include <vector>
#include <Windows.h>
#include "core/module-interface/IGameWindowManager.h"
#include "window/interface/IGameWindow.h"

namespace QFE::WINDOW {

	/**
	 * @class GameWindowManager
	 * @brief アプリケーション内のすべてのウィンドウを保持・管理するクラス
	 */
	class GameWindowManager final : public IGameWindowManager {
	public:
		GameWindowManager();
		~GameWindowManager() override = default;

		/** @brief マネージャの初期化 */
		void Initialize() override;
		/** @brief 全ウィンドウの更新 */
		void Update() override;
		/** @brief 全ウィンドウの描画 */
		void Draw() override;
		/** @brief マネージャの終了処理 */
		void Shutdown() override;

		/// @brief ウィンドウメッセージを確認します。
		/// @return ウィンドウメッセージで終了通知が来るまでTrueを返します
		bool PeekWindowMessage() override;

		/**
		 * @brief 新しいウィンドウを追加
		 * @param width 横幅
		 * @param height 縦幅
		 * @param windowName 初期化するウィンドウに渡す名前。
		 */
		void AddWindow(uint32_t width, uint32_t height, const std::string& windowName) override;

		/** @brief いずれかのウィンドウがアクティブかどうかを判定 */
		bool IsWindowActive() const override;
		/// @brief 各ウィンドウのファイルドロップを取得する。
		std::vector<DroppedFile> ConsumeDroppedFiles() override;

		/**
		 * @brief ウィンドウ名からウィンドウハンドルを取得
		 * @param windowName 対象のウィンドウ名
		 * @return HWND ウィンドウハンドル
		 */
		HWND GetWindow(const std::string& windowName) const;

		/** @brief 最初に追加されたメインウィンドウのハンドルを取得 */
		HWND GetMainWindow() const;

	private:
		// 個々のウィンドウの所有は実装側で管理する。
		std::vector<std::unique_ptr<IGameWindow>> windows;
	};

}
