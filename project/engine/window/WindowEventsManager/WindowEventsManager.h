#pragma once
#include <Windows.h>
#include <array>
#include <memory>
#include "window/interface/IEvent.h"
#include "core/module-interface/IGameWindowManager.h"

namespace QFE::WINDOW {
	/// @brief ウィンドウに対するアクションを管理するクラス
	class WindowEventsManager final {
	public:
		WindowEventsManager();
		~WindowEventsManager() = default;
		WindowEventsManager(const WindowEventsManager&) = delete;
		WindowEventsManager& operator=(const WindowEventsManager&) = delete;
		WindowEventsManager(WindowEventsManager&&) = delete;
		WindowEventsManager& operator=(WindowEventsManager&&) = delete;

		/// @brief ウィンドウプロシージャ(OS呼び出し)
		static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
		/// @brief メッセージを処理して適切なイベントシステムに渡す
		LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
		/// @brief ドロップイベントを取得し、ウィンドウ座標をスクリーン座標に変換する。
		std::vector<DroppedFile> ConsumeDroppedFiles(HWND hwnd);

	private:
		static inline constexpr int kEventSystemCount_ = 3;
		nlohmann::json eventData_;
		std::array<std::unique_ptr<IEvent>, kEventSystemCount_> eventSystems_;
	};
}
