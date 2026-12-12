#define NOMINMAX
#include <Windows.h>

#include "framework/application/windows/WindowsQuickForgeEngine.h"

#include "core/graphic/primitive/Primitive3D.h"

#ifdef USE_IMGUI
#include <imgui.h>
#endif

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
		graphicEngine->SetCamera(camera, 1280, 720, 0.4f, 0.1f, 1000.0f);

		// 照明
		graphicEngine->SetDirectionalLight({ 0.0f,-1.0f,0.0f },{1.0f,1.0f,1.0f,1.0f },1.0f);

		// 深度値を生成
		QFE::GRAPHIC::DepthStencilHandle depth = graphicEngine->CreateDepthStencilBuffer(config.wakeUpWindowWidth_, config.wakeUpWindowHeight_);
		bool rotateTriangle = true;

		// テクスチャをロード
		QFE::GRAPHIC::TextureHandle test = graphicEngine->LoadTextureFromFile("resource/uvChecker.png");

		while (windowsQFE.ProcessWindowMessages()) {
			windowsQFE.PreDraw();

#ifdef USE_IMGUI
			// エンジンが PreDraw と PostDraw の間で開く ImGui フレームに UI を登録する。
			if (ImGui::Begin("Triangle")) {
				ImGui::Checkbox("Auto rotate", &rotateTriangle);
			}
			ImGui::End();
#endif
			if (rotateTriangle) {
				transform.rotate.y += 0.1f;
			}

			graphicEngine->SetRenderTarget(QFE::GRAPHIC::RenderTargetHandle::SwapChain, depth);
			graphicEngine->DrawMesh3D(triangleMesh, transform, { 1.0f,1.0f,1.0f,1.0f }, test);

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

