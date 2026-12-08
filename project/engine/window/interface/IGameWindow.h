#pragma once
#include <cstdint>
#include <string>

namespace QFE::WINDOW {

	class IGameWindow {
	public:
		IGameWindow() = default;
		virtual ~IGameWindow() = default;
		/// @brief 指定の幅、高さ、名前でウィンドウを初期化する。
		virtual void Initialize(uint32_t width, uint32_t height, const std::string& windowName) = 0;
		/// <summary>
		/// ウィンドウの更新処琁E
		/// </summary>
		virtual void Update() = 0;
		/// <summary>
		/// ウィンドウの描画処琁E
		/// </summary>
		virtual void Draw() = 0;
		/// <summary>
		/// ウィンドウの終亁EE琁E
		/// </summary>
		virtual void Shutdown() = 0;
		/// <summary>
		/// ウィンドウがアクチEブかどぁEを確認すめE
		/// </summary>
		/// <returns></returns>
		virtual bool IsWindowActive() const = 0;
		/// <summary>
		/// ウィンドウの名前を取得すめE
		/// </summary>
		/// <returns></returns>
		virtual std::string GetWindowName() const = 0;

	protected:
		uint32_t clientWidth_;
		uint32_t clientHeight_;
	};

}
