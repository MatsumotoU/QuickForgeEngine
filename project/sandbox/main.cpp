#define NOMINMAX
#include <Windows.h>
#include <filesystem>

#include "framework/application/windows/WindowsQuickForgeEngine.h"
#include "framework/application/built-in/InputFramework.h"
#include "framework/application/built-in/RenderingFramework.h"
#include "framework/application/built-in/SceneFramework.h"

#ifdef USE_IMGUI
#include "framework/application/built-in/ImGuiUtilityFramework.h"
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

		// 起動時に登録したデータから、独立したシーンを生成する。
		const QFE::SCENE::SceneInstanceHandle sceneHandle = QFE::FRAMEWORK::CreateScene(windowsQFE,"MainGameScene.scene");
		const QFE::SCENE::SceneInstanceHandle titleSceneHandle = QFE::FRAMEWORK::CreateScene(windowsQFE, "TitleScene.scene");

		QFE::GRAPHIC::IGraphicEngine* graphicEngine = windowsQFE.GetGraphicInterface();

		QFE::GRAPHIC::RenderTargetHandle offscreen = graphicEngine->CreateOffscreen(1280, 720);
		QFE::GRAPHIC::RenderTargetHandle titleOffscreen = graphicEngine->CreateOffscreen(1280, 720);

		QFE::GRAPHIC::MeshHandle mesh = windowsQFE.GetMesh("Primitive/Box");

		QFE::MATH::EulerTransform offTransform;
		offTransform.Reset();

		QFE::MATH::EulerTransform titleOffTransform;
		titleOffTransform.Reset();

		// 回転中も二つの箱が重ならないように左右へ分ける。
		offTransform.translate.x = -1.35f;
		titleOffTransform.translate.x = 1.35f;
		offTransform.scale = titleOffTransform.scale = { 1.6f, 1.6f, 1.6f };

		// 深度値を生成
		QFE::GRAPHIC::DepthStencilHandle depth = graphicEngine->CreateDepthStencilBuffer(config.wakeUpWindowWidth_, config.wakeUpWindowHeight_);

		QFE::GRAPHIC::DepthStencilHandle titleDepth = graphicEngine->CreateDepthStencilBuffer(config.wakeUpWindowWidth_, config.wakeUpWindowHeight_);

		QFE::GRAPHIC::DepthStencilHandle main = graphicEngine->CreateDepthStencilBuffer(config.wakeUpWindowWidth_, config.wakeUpWindowHeight_);

		QFE::GRAPHIC::DepthStencilHandle testDepth = graphicEngine->CreateDepthStencilBuffer(config.wakeUpWindowWidth_, config.wakeUpWindowHeight_);

		while (windowsQFE.ProcessWindowMessages()) {
			windowsQFE.StartFrame();

			// タイトルと同時に描画していても、操作を受け付けるのはゲーム側だけ。
			QFE::FRAMEWORK::UpdateInputMovement(&windowsQFE, sceneHandle);

			windowsQFE.PreDraw();

			QFE::FRAMEWORK::DrawScene(
				&windowsQFE, sceneHandle,
				offscreen,
				depth);
			QFE::FRAMEWORK::DrawScene(
				&windowsQFE, titleSceneHandle,
				titleOffscreen,
				titleDepth);

#ifdef USE_IMGUI
			ImGui::Begin("Info");
			ImGui::Text("fps: %f", windowsQFE.GetAverageFps());
			QFE::FRAMEWORK::DrawImGuiImage(windowsQFE, offscreen, 128, 72);
			ImGui::End();


			ImGui::Begin("game");
			// 片方だけ読み込みに失敗した場合も、もう片方の描画は続ける。
			if (sceneHandle == QFE::SCENE::SceneInstanceHandle::Invalid) {
				ImGui::Text("Failed to load MainGameScene.scene");
			}
			ImGui::DragFloat3("translate", &offTransform.translate.x, 0.1f);
			ImGui::DragFloat3("rotate", &offTransform.rotate.x, 0.1f);
			ImGui::DragFloat3("scale", &offTransform.scale.x, 0.1f);
			ImGui::End();

			ImGui::Begin("title");
			if (titleSceneHandle == QFE::SCENE::SceneInstanceHandle::Invalid) {
				ImGui::Text("Failed to load TitleScene.scene");
			}
			ImGui::DragFloat3("translate", &titleOffTransform.translate.x, 0.1f);
			ImGui::DragFloat3("rotate", &titleOffTransform.rotate.x, 0.1f);
			ImGui::DragFloat3("scale", &titleOffTransform.scale.x, 0.1f);
			ImGui::End();
#endif
			offTransform.rotate.y += 0.02f;
			titleOffTransform.rotate.y -= 0.02f;

			QFE::MATH::CameraData cameraData;
			cameraData.transform.translate.z = -10.0f;
			graphicEngine->SetCamera(cameraData);
			// タイトルの真上からの照明を引き継ぐと、箱の側面に貼った映像が暗くなる。
			graphicEngine->SetDirectionalLight({ 0.0f, 0.0f, 1.0f }, { 1.0f, 1.0f, 1.0f, 1.0f }, 1.0f);

			graphicEngine->SetRenderTarget(
				QFE::GRAPHIC::RenderTargetHandle::SwapChain,
				main);

			graphicEngine->DrawMesh3D(
				mesh, offTransform, { 1.0f,1.0f,1.0f,1.0f },
				graphicEngine->GetRenderTargetTexture(offscreen),
				QFE::MATH::EulerTransform::MakeIdentity());

			graphicEngine->DrawMesh3D(
				mesh, titleOffTransform, { 1.0f,1.0f,1.0f,1.0f },
				graphicEngine->GetRenderTargetTexture(titleOffscreen),
				QFE::MATH::EulerTransform::MakeIdentity());

			graphicEngine->DrawDepth3D(testDepth, mesh, offTransform, cameraData);

			windowsQFE.PostDraw();
			// 入力の終了処理まで含めた経過時間を次の移動量に使う。
			windowsQFE.EndFrame();
		}

		windowsQFE.Finalize();
		return 0;
	}
	catch (const std::runtime_error&) {
		// 正常なウィンドウ終了と、セットアップや描画中のエラーを終了コードで区別する。
		return 1;
	}
}

