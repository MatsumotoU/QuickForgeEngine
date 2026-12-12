#define NOMINMAX
#include <Windows.h>

#include "framework/application/windows/WindowsQuickForgeEngine.h"

#include "components/EngineComponentRegistration.h"
#include "core/graphic/primitive/Primitive3D.h"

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

		windowsQFE.SetUp(config);
		// シーン生成時にプールが確定するため、ロードより先に標準の型を登録する。
		QFE::SCENE::SceneHandle sceneHandle =
			windowsQFE.GetSceneInterface()->LoadScene("resource/MainGameScene.scene");
		QFE::SCENE::ISceneManager* sceneManager = windowsQFE.GetSceneInterface();

		QFE::GRAPHIC::IGraphicEngine* graphicEngine = windowsQFE.GetGraphicInterface();
		// 三角形を登録
		QFE::GRAPHIC::MeshHandle triangleMesh =
			graphicEngine->RegisterIndexedMesh(
			"Triangle", QFE::MATH::CreateBox(1.0f,1.0f,1.0f));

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

		// 照明
		graphicEngine->SetDirectionalLight({ 0.0f,-1.0f,0.0f },{1.0f,1.0f,1.0f,1.0f },1.0f);

		// 深度値を生成
		QFE::GRAPHIC::DepthStencilHandle depth = graphicEngine->CreateDepthStencilBuffer(config.wakeUpWindowWidth_, config.wakeUpWindowHeight_);

		// テクスチャをロード
		QFE::GRAPHIC::TextureHandle test = graphicEngine->LoadTextureFromFile("resource/uvChecker.png");

		while (windowsQFE.ProcessWindowMessages()) {
			windowsQFE.StartFrame();

			windowsQFE.PreDraw();

			graphicEngine->SetRenderTarget(QFE::GRAPHIC::RenderTargetHandle::SwapChain, depth);

#ifdef USE_IMGUI
			if (ImGui::Begin("Camera")) {
				ImGui::DragFloat3("Position", &camera.translate.x, 0.1f);
				ImGui::DragFloat3("Rotate", &camera.rotate.x, 0.01f);
			}
			ImGui::End();
#endif
			// 操作したフレームの描画から新しい位置を使い、ImGui 無効時も初期位置を反映する。
			graphicEngine->SetCamera(camera, static_cast<float>(config.wakeUpWindowWidth_),
				static_cast<float>(config.wakeUpWindowHeight_), 0.4f, 0.1f, 1000.0f);


			QFE::EntityManager* entityManager =
				sceneManager->GetEntityManager(sceneHandle);
			entityManager->Each<QFE::SCENE::TransformComponent>([&](uint32_t id, QFE::SCENE::TransformComponent& entityTransform) {
					id;
					graphicEngine->DrawMesh3D(triangleMesh, entityTransform.transform, { 1.0f,1.0f,1.0f,1.0f }, test, uv);
				});
			
			graphicEngine->DrawSprite2D(test, spriteTransform, { 1.0f,1.0f,1.0f,1.0f }, uv);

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

