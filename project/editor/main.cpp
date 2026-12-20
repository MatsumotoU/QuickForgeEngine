#define NOMINMAX
#include <Windows.h>
#include "framework/application/windows/WindowsQuickForgeEngine.h"
#include "game/shooting/components/ShootingComponentRegistration.h"
#include "SceneDataEditor.h"

/// @brief OS 固有の実装は起動時だけ選択し 編集処理にはインターフェースを渡す
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int) {
#ifdef USE_IMGUI
	try {
		QFE::FRAMEWORK::WindowsQuickForgeEngine windowsQFE(hInstance);
		QFE::FRAMEWORK::IQuickForgeEngine& engine = windowsQFE;
		QFE::FRAMEWORK::QuickForgeEngineConfig config;
		config.wakeUpWindowHeight_ = 720;
		config.wakeUpWindowWidth_ = 1280;
		config.wakeUpWindowName_ = "SceneDataEditor";
		config.resourceRootDirectoryPath_ = L"resource";

		QFE::StaticComponentRegistry registry;
		if (!QFE::STG::RegisterShootingComponents(registry)) return 1;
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
