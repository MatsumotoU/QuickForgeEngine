#include <stdexcept>

#include "StandardLibrary.h"
#include "WindowsQuickForgeEngine.h"

#include "window/GameWindowManager.h"
#include "graphics/D3D12GraphicEngine.h"
#ifdef USE_IMGUI
#include "gui/D3D12GuiManager.h"
#endif
#include "input/WindowsInput.h"
#include "scene/SceneManager.h"

#include "components/EngineComponentRegistration.h"

namespace {
	void CheckActiveEngine(bool isActive) {
		if (!isActive) {
			throw std::logic_error("not active engine");
		}
	}
}

QFE::FRAMEWORK::WindowsQuickForgeEngine::WindowsQuickForgeEngine(HINSTANCE& hinstance) : hInstance_(hinstance){
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::SetUp(const QuickForgeEngineConfig& config) {

	// windowの機能を立ち上げ
	windowManager_ = std::make_unique<QFE::WINDOW::GameWindowManager>();
	windowManager_->Initialize();
	// コンフィグからメインで使うウィンドウを立ち上げる
	windowManager_->AddWindow(config.wakeUpWindowWidth_, config.wakeUpWindowHeight_, config.wakeUpWindowName_);
	
	// 他の機能にメインウィンドウのハンドルを渡すために変換
	QFE::WINDOW::GameWindowManager* windowsWindowManager = dynamic_cast<QFE::WINDOW::GameWindowManager*>(windowManager_.get());
	// キャストできていなければ終了
	if (windowsWindowManager == nullptr) {
		throw std::bad_cast{};
	}
	// メインのウィンドウハンドルを取得する
	HWND mainWindow = windowsWindowManager->GetWindow(config.wakeUpWindowName_);
	if (mainWindow == nullptr) {
		throw std::runtime_error("Window handle not found for:" + config.wakeUpWindowName_);
	}

	// メインのウィンドウに対して描画するように描画エンジンを立ち上げ
	std::unique_ptr<QFE::GRAPHIC::D3D12GraphicEngine> graphicEngine =
		std::make_unique<QFE::GRAPHIC::D3D12GraphicEngine>(mainWindow);
	graphicEngine->Initialize(config.graphicConfig_);

#ifdef USE_IMGUI
	// HWND と描画基盤が揃ってから、エンジンと同じコマンドリスト・SRV ヒープで GUI を初期化する。
	const QFE::GRAPHIC::D3D12GuiRenderResources guiResources = graphicEngine->AllocateGuiRenderResources();
	QFE::GUI::D3D12GuiManagerInitDesc guiDesc{};
	guiDesc.device = guiResources.device;
	guiDesc.commandList = guiResources.commandList;
	guiDesc.bufferCount = guiResources.backBufferCount;
	guiDesc.rtvFormat = guiResources.rtvFormat;
	guiDesc.srvHeap = guiResources.srvHeap;
	guiDesc.cpuHandle = guiResources.fontSrv.cpuHandle_;
	guiDesc.gpuHandle = guiResources.fontSrv.gpuHandle_;
	guiDesc.hwnd = mainWindow;
	std::unique_ptr<QFE::GUI::D3D12GuiManager> guiManager = std::make_unique<QFE::GUI::D3D12GuiManager>();
	guiManager->Initialize(guiDesc);
	guiManager_ = std::move(guiManager);
#endif

	graphicEngine_ = std::move(graphicEngine);

	// Inputを生成
	input_ = std::make_unique<QFE::INPUT::WindowsInput>(mainWindow,hInstance_);

	// 基本のコンポーネントを追加します
	QFE::RegisterEngineComponents(registry_);
	sceneManager_ = std::make_unique<QFE::SCENE::SceneManager>(registry_);

	isActive_ = true;
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::RegistComponentRegistry(const StaticComponentRegistry& registry) {
	registry_ = registry;
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::Finalize() {
	// インプットを終了

	// ImGuiを終了
	if (guiManager_) {
		guiManager_->Shutdown();
		guiManager_.reset();
	}
	// グラフィックを終了
	if (graphicEngine_) {
		graphicEngine_->Shutdown();
	}
	// ウィンドウを終了
	if (windowManager_) {
		windowManager_->Shutdown();
	}
}

bool QFE::FRAMEWORK::WindowsQuickForgeEngine::ProcessWindowMessages() {
	// エンジンが生きているか確認する
	CheckActiveEngine(isActive_);
	// ウィンドウのメッセージ処理
	return windowManager_->PeekWindowMessage() && windowManager_->IsWindowActive();
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::StartFrame() {
	CheckActiveEngine(isActive_);
	// inputを更新
	if (input_) {
		input_->Update();
	}
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::PreDraw() {
	CheckActiveEngine(isActive_);

	graphicEngine_->PreDraw();
	if (guiManager_) {
		// アプリがウィジェットを登録する前に ImGui のフレームを開く。
		guiManager_->PreDraw();
	}
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::PostDraw() {
	CheckActiveEngine(isActive_);

	if (guiManager_) {
		// 3D の描画後、深度を使わずバックバッファに GUI を重ねてから表示する。
		graphicEngine_->SetRenderTarget(
			QFE::GRAPHIC::RenderTargetHandle::SwapChain, QFE::GRAPHIC::DepthStencilHandle::Invalid);
		guiManager_->PostDraw();
	}
	graphicEngine_->PostDraw();
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::EndFrame() {
	CheckActiveEngine(isActive_);

	if (input_) {
		input_->EndFrame();
	}
}

QFE::GRAPHIC::IGraphicEngine* QFE::FRAMEWORK::WindowsQuickForgeEngine::GetGraphicInterface() {
	return graphicEngine_.get();
}

QFE::INPUT::InputInterface* QFE::FRAMEWORK::WindowsQuickForgeEngine::GetInputInterface() {
	return input_.get();
}

QFE::SCENE::ISceneManager* QFE::FRAMEWORK::WindowsQuickForgeEngine::GetSceneInterface() {
	return sceneManager_.get();
}
