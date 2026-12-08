/**
 * @file GameWindow.h
 * @brief 個別のウィンドウを管理するクラス
 */

#pragma once
#include <Windows.h>
#include <memory>
#include "window/interface/IGameWindow.h"
#include "WindowGenerator/WindowGenerator.h"
#include "WindowEventsManager/WindowEventsManager.h"

namespace QFE::WINDOW {

	/**
	 * @class GameWindow
	 * @brief Windows APIを使用して単一のウィンドウを生成・管理するクラス
	 */
	class GameWindow final : public IGameWindow {
	public:
		GameWindow() = default;
		~GameWindow() override = default;
		GameWindow(const GameWindow&) = delete;
		GameWindow& operator=(const GameWindow&) = delete;
		GameWindow(GameWindow&&) = delete;
		GameWindow& operator=(GameWindow&&) = delete;

		/**
		 * @brief ウィンドウの初期化と生成
		 * @param width ウィンドウの横幅
		 * @param height ウィンドウの縦幅
		 * @param windowName UTF-8 のタイトル。初期化時に UTF-16 に変換して保持する。
		 */
		void Initialize(uint32_t width, uint32_t height, const std::string& windowName) override;
    
		/** @brief ウィンドウの更新（メッセージ処理など） */
		void Update()override;
		/** @brief 描画処理 */
		void Draw()override;
		/** @brief 終了処理 */
		void Shutdown()override;
		/** @brief ウィンドウがアクティブかどうかを判定 */
		bool IsWindowActive() const override;
		/** @brief ウィンドウ名を取得 */
		std::string GetWindowName() const override;

		/** @brief ウィンドウハンドル(HWND)を取得 */
		HWND GetHwnd() const;
		/// @brief このウィンドウで受け取ったファイルドロップを取得する。
		std::vector<DroppedFile> ConsumeDroppedFiles();

	private:
		HWND hwnd_ = nullptr;
		WNDCLASS wc_ = {};
		WindowConfigData configData_;
		WNDPROC proc_ = WindowEventsManager::WindowProc;
		std::unique_ptr<WindowEventsManager> eventManagerPtr_;
	};

}
