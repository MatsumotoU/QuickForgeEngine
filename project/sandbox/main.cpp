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
		// シーン生成時にプールが確定するため、ロードより先に標準の型を登録する。
		QFE::SCENE::SceneHandle sceneHandle =
			windowsQFE.GetSceneInterface()->LoadScene("resource/MainGameScene.scene");
		QFE::SCENE::ISceneManager* sceneManager = windowsQFE.GetSceneInterface();
		sceneManager; sceneHandle;

		QFE::GRAPHIC::IGraphicEngine* graphicEngine = windowsQFE.GetGraphicInterface();

		// スプライト
		QFE::MATH::EulerTransform spriteTransform;
		spriteTransform.translate = { 0.0f,0.0f,0.0f };
		spriteTransform.rotate = { 0.0f,0.0f,0.0f };
		spriteTransform.scale = { 100.0f,100.0f,1.0f };

		// UV
		QFE::MATH::EulerTransform uv;
		uv.Reset();

		// カメラを生成
		QFE::MATH::EulerTransform camera;
		camera.Reset();
		camera.translate.z = -10.0f;

		// tea
		QFE::MATH::EulerTransform teaTransform;
		teaTransform.Reset();

		// 照明
		graphicEngine->SetDirectionalLight({ 0.0f,-1.0f,0.0f },{1.0f,1.0f,1.0f,1.0f },1.0f);

		// 深度値を生成
		QFE::GRAPHIC::DepthStencilHandle depth = graphicEngine->CreateDepthStencilBuffer(config.wakeUpWindowWidth_, config.wakeUpWindowHeight_);

		while (windowsQFE.ProcessWindowMessages()) {
			windowsQFE.StartFrame();

			windowsQFE.PreDraw();

			QFE::FRAMEWORK::DrawScene(
				&windowsQFE, sceneHandle,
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

