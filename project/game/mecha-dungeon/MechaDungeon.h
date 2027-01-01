#pragma once
#define NOMINMAX
#include <Windows.h>
#include "framework/application/windows/WindowsQuickForgeEngine.h"

#include "scene/GameSceneManager.h"

namespace QFE::APPLICATION{
	/// @brief Windowsのメカダンジョンを構成するシステム群,エンジンの生成,寿命も管理する
	class MechaDungeon final {
	public:
		/// @brief エンジンの生成
		explicit MechaDungeon(HINSTANCE instance);

		/// @brief Windowsでのメカダンジョンのエンジン側の諸設定
		void SetUpGameEngine();
		/// @brief Windowsでのメカダンジョンのゲームループ
		void GameLoop();
		/// @brief Windowsでのメカダンジョンの終了処理
		void Finalize();

	private:
#ifdef USE_IMGUI
		/// @brief ゲームデバッグ用の操作を受け付ける部分
		void DebugLoop();
		bool showDebugWindow = false;
#endif

		std::unique_ptr<QFE::FRAMEWORK::IQuickForgeEngine> engine_;

		GameSceneManager gameSceneManager_;
	};

	
}
