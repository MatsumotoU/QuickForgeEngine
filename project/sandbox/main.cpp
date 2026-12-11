#define NOMINMAX
#include <Windows.h>

#include "framework/application/windows/WindowsQuickForgeEngine.h"

#include "core/graphic/primitive/Primitive3D.h"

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

		QFE::GRAPHIC::IGraphicEngine* graphicEngine = windowsQFE.GetGraphicInterface();
		// 三角形を登録
		QFE::GRAPHIC::MeshHandle triangleMesh =
			graphicEngine->RegisterIndexedMesh(
			"Triangle", QFE::MATH::CreateTriangle({ 1.0f,0.0f,0.0f }, { -1.0f,0.0f,0.0f }, { 0.0f,1.0f,0.0f }));
		QFE::MATH::EulerTransform transform;
		transform.translate = { 0.0f,0.0f,0.0f };
		transform.rotate = { 0.0f,0.0f,0.0f };
		transform.scale = { 1.0f,1.0f,1.0f };

		// カメラを生成
		QFE::MATH::EulerTransform camera;
		camera.translate = { 0.0f,0.0f,-10.0f };
		camera.rotate = { 0.0f,0.0f,0.0f };
		camera.scale = { 1.0f,1.0f,1.0f };
		graphicEngine->SetCamera(camera, 1280, 720, 0.4f, 0.1f, 1000.0f, true);

		// 照明
		graphicEngine->SetDirectionalLight({ 0.0f,-1.0f,0.0f });

		// 深度値を生成
		QFE::GRAPHIC::DepthStencilHandle depth = graphicEngine->CreateDepthStencilBuffer(config.wakeUpWindowWidth_, config.wakeUpWindowHeight_);

		while (windowsQFE.ProcessWindowMessages()) {
			windowsQFE.PreDraw();

			transform.rotate.y += 0.1f;

			graphicEngine->SetRenderTarget(QFE::GRAPHIC::RenderTargetHandle::SwapChain, depth);
			graphicEngine->DrawMesh3D(triangleMesh, transform, { 1.0f,1.0f,1.0f,1.0f }, QFE::GRAPHIC::TextureHandle::Invalid);

			windowsQFE.PostDraw();
		}

		windowsQFE.Finalize();
	}
	catch (std::runtime_error e) {
		e;
	}
}

