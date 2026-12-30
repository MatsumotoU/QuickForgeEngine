#define NOMINMAX
#include <Windows.h>
#include "framework/application/windows/WindowsQuickForgeEngine.h"
#include "MechaDungeonComponentRegister.h"
#include "SceneDataEditor.h"
#include "EditorWorkingDirectory.h"

/// @brief OS 固有の実装は起動時だけ選択し 編集処理にはインターフェースを渡す
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int) {
#ifdef USE_IMGUI
	try {
		// 描画初期化の最初のシェーダー読み込みより前に作業ディレクトリを確定する
		QFE::EDITOR::SetEditorWorkingDirectory();
		QFE::FRAMEWORK::WindowsQuickForgeEngine windowsQFE(hInstance);
		QFE::FRAMEWORK::IQuickForgeEngine& engine = windowsQFE;
		QFE::FRAMEWORK::QuickForgeEngineConfig config;
		config.wakeUpWindowHeight_ = 720;
		config.wakeUpWindowWidth_ = 1280;
		config.wakeUpWindowName_ = "SceneDataEditor";
		config.resourceRootDirectoryPath_ = L"resource";

		QFE::StaticComponentRegistry registry;
		// ゲームと同じ登録処理を使い 登録に失敗した場合は編集を開始しない
		const auto registerComponents = QFE::APPLICATION::CreateRegistFunction();
		if (!registerComponents(registry)) return 1;
		engine.RegistComponentRegistry(registry);
		engine.SetUp(config);
		QFE::EDITOR::SceneDataEditor editor(engine, config.resourceRootDirectoryPath_);
		while (engine.ProcessWindowMessages()) {
			engine.StartFrame();
			editor.Update();
			engine.PreDraw();
			editor.Draw();
			engine.PostDraw();
			engine.EndFrame();
		}
		engine.Finalize();
		return 0;
	} catch (const std::exception& error) {
		MessageBoxA(nullptr, error.what(), "SceneDataEditor", MB_ICONERROR);
		return 1;
	}
#else
	// エンジン側で GUI を生成しない構成では空の編集画面を開かない
	(void)hInstance;
	MessageBoxW(nullptr, L"Use Debug or RelWithDebInfo to enable ImGui.", L"SceneDataEditor", MB_ICONINFORMATION);
	return 1;
#endif
}
