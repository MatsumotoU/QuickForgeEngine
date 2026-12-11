#include <stdexcept>

#include "StandardLibrary.h"
#include "WindowsQuickForgeEngine.h"

#include "window/GameWindowManager.h"
#include "graphics/D3D12GraphicEngine.h"

namespace {
	void CheckActiveEngine(bool isActive) {
		if (!isActive) {
			throw std::logic_error("not active engine");
		}
	}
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
	graphicEngine_ = std::make_unique<QFE::GRAPHIC::D3D12GraphicEngine>(mainWindow);
	graphicEngine_->Initialize(config.graphicConfig_);

	isActive_ = true;
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::Finalize() {
	// グラフィックを終了
	graphicEngine_->Shutdown();
	// ウィンドウを終了
	windowManager_->Shutdown();
}

bool QFE::FRAMEWORK::WindowsQuickForgeEngine::ProcessWindowMessages() {
	// エンジンが生きているか確認する
	CheckActiveEngine(isActive_);
	// ウィンドウのメッセージ処理
	return windowManager_->PeekWindowMessage() && windowManager_->IsWindowActive();
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::PreDraw() {
	graphicEngine_->PreDraw();
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::PostDraw() {
	graphicEngine_->PostDraw();
}

void QFE::FRAMEWORK::WindowsQuickForgeEngine::EndFrame() {
	// フレーム計測用の用意
}

QFE::GRAPHIC::IGraphicEngine* QFE::FRAMEWORK::WindowsQuickForgeEngine::GetGraphicInterface() {
	return graphicEngine_.get();
}
