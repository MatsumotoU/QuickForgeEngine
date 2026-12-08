#pragma once
#include "DirectInputKeyboard.h"
#include "DirectInputMouse.h"

#define DIRECTINPUT_VERSION 0x0800
#define NOMINMAX
#include <Windows.h>

namespace QFE::INPUT {
	class DirectInputManager final {
	public:
		DirectInputManager() = default;
		~DirectInputManager() = default;

		/// Win32 のハンドルは値で受け取る。
		void Initialize(HWND hwnd, HINSTANCE hInstance);
		void Finalize();
		void Update();

	public:
		/// <summary>
		/// ゲームでありがちな移動操作の方向を返します
		/// </summary>
		/// <returns></returns>
		MATH::Vector2 GetKeyMoveDir();

	private:// DirectInputのコア
		HINSTANCE hInstance_;
		IDirectInput8* directInput_;

	public:
		DirectInputKeyboard keyboard_;
		DirectInputMouse mouse_;
	};
}