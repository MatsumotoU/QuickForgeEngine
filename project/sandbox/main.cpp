#define NOMINMAX
#include <Windows.h>

#include "framework/application/windows/WindowsQuickForgeEngine.h"
#include "framework/application/built-in/RenderingFramework.h"

#ifdef USE_IMGUI
#include <imgui.h>
#endif

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int)
{
	hInstance;
	try {
		QFE::FRAMEWORK::WindowsQuickForgeEngine windowsQFE(hInstance);
		QFE::FRAMEWORK::QuickForgeEngineConfig config;
		config.wakeUpWindowHeight_ = 720;
		config.wakeUpWindowWidth_ = 1280;
		config.wakeUpWindowName_ = "Test";
		config.resourceRootDirectoryPath_ = L"resource";

		windowsQFE.SetUp(config);

		QFE::SCENE::SceneHandle sceneHandle =
			windowsQFE.GetSceneInterface()->LoadScene("resource/MainGameScene.scene");

		QFE::GRAPHIC::IGraphicEngine* graphicEngine = windowsQFE.GetGraphicInterface();

		QFE::MATH::CameraData debugCamera;
		debugCamera.transform.Reset();

		// 深度値を生成
		QFE::GRAPHIC::DepthStencilHandle depth = graphicEngine->CreateDepthStencilBuffer(config.wakeUpWindowWidth_, config.wakeUpWindowHeight_);

		while (windowsQFE.ProcessWindowMessages()) {
			windowsQFE.StartFrame();

			windowsQFE.PreDraw();

#ifdef USE_IMGUI
			ImGui::Begin("DebugCamera");

			ImGui::DragFloat3("pos", &debugCamera.transform.translate.x,0.1f);
			ImGui::DragFloat3("rotate", &debugCamera.transform.rotate.x, 0.1f);

			ImGui::End();
#endif


			QFE::FRAMEWORK::DrawScene(
				&windowsQFE, sceneHandle, debugCamera,
				QFE::GRAPHIC::RenderTargetHandle::SwapChain, 
				depth);

			windowsQFE.PostDraw();
		}

		windowsQFE.Finalize();
		return 0;
	}
	catch (const std::runtime_error&) {
		// 正常なウィンドウ終了と、セットアップや描画中のエラーを終了コードで区別する。
		return 1;
	}
}

