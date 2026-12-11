#define NOMINMAX
#include <Windows.h>

#include "framework/application/windows/WindowsQuickForgeEngine.h"

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int)
{
	hInstance;
	try {
		QFE::FRAMEWORK::WindowsQuickForgeEngine windowsQFE;
		QFE::FRAMEWORK::QuickForgeEngineConfig config;
		config.wakeUpWindowHeight_ = 720;
		config.wakeUpWindowWidth_ = 1280;
		config.wakeUpWindowName_ = "Test";

		windowsQFE.SetUp(config);

		while (windowsQFE.ProcessWindowMessages()) {
			windowsQFE.PreDraw();

			windowsQFE.PostDraw();
		}

		windowsQFE.Finalize();
	}
	catch (std::runtime_error e) {
		e;
	}
}

