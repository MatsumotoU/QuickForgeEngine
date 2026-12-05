/// @file GraphicEngineCoreFramework.cpp
/// @brief Windows用のDirectX12グラフィックエンジンを生成する関数の実装ファイル
#include "framework/graphic/GraphicEngineCoreFramework.h"

#include "EngineDefines.h"
#include "graphics/D3D12GraphicEngine.h"
#include "graphics/interface/DirectXRenderFramework.h"
#include "window/GameWindowManager.h"

#include <cmath>

void QFE::FRAMEWORK::ModelDrawQueue::DrawModel(const QFE::MATH::Vector3& position,
	const QFE::MATH::Vector4& color, const std::string& modelName, PSOHandle pipeline) {
	QFE::MATH::EulerTransform transform;
	transform.translate = position;
	// 位置だけを指定した場合は等倍・回転なしで、通常のシーンモデルと同様に影を扱う。
	DrawModel(transform, color, modelName, true, true, pipeline);
}

void QFE::FRAMEWORK::ModelDrawQueue::DrawModel(const QFE::MATH::EulerTransform& transform,
	const QFE::MATH::Vector4& color, const std::string& modelName, bool castShadow, bool receiveShadow,
	PSOHandle pipeline) {
	// 呼び出し元のローカル変数が描画前に破棄されても使えるよう、値で保持する。
	requests_.push_back({ transform, color, modelName, castShadow, receiveShadow, pipeline });
}

void QFE::FRAMEWORK::ScreenDrawQueue::DrawImage(const QFE::MATH::Vector2& position,
	const QFE::MATH::Vector2& size, const QFE::MATH::Vector4& color, const std::string& imageName) {
	// 空の画像や無効な座標を描画パスへ渡さず、テクスチャの読み込みも省く。
	if (imageName.empty() || !std::isfinite(position.x) || !std::isfinite(position.y) ||
		!std::isfinite(size.x) || !std::isfinite(size.y) || size.x <= 0.0f || size.y <= 0.0f) return;
	images_.push_back({ position, size, color, imageName });
}

void QFE::FRAMEWORK::ScreenDrawQueue::DrawText2D(const QFE::MATH::Vector2& position,
	float fontSize, const QFE::MATH::Vector4& color, const std::string& text, const std::string& fontName) {
	// 呼び出し元の文字列がフレーム途中で変わっても、登録時点の内容を使う。
	if (text.empty() || fontName.empty() || !std::isfinite(position.x) || !std::isfinite(position.y) ||
		!std::isfinite(fontSize) || fontSize <= 0.0f) return;
	texts_.push_back({ position, fontSize, color, text, fontName });
}

std::unique_ptr<QFE::GRAPHIC::IGraphicEngine> QFE::FRAMEWORK::CreateGraphicEngine(
	const QFE::WINDOW::IGameWindowManager& windowManager, const QFE::FRAMEWORK::GraphicEngineFeatureState& featureState,
	uint32_t meshCapacity) {

	const auto* gameWindowManager =
		dynamic_cast<const QFE::WINDOW::GameWindowManager*>(&windowManager);
	if (gameWindowManager == nullptr) {
		QFE_LOG("Error: DirectX 12 requires a Windows game window manager.");
		return nullptr;
	}
	const HWND mainWindow = gameWindowManager->GetMainWindow();
	if (mainWindow == nullptr) {
		QFE_LOG("Error: The window manager does not contain a main window.");
		return nullptr;
	}

	auto graphicEngine = std::make_unique<QFE::GRAPHIC::D3D12GraphicEngine>(mainWindow);
	if (!graphicEngine->SetUpCoreSystem(meshCapacity)) {
		QFE_LOG("Error: Failed to set up the DirectX 12 core system.");
		return nullptr;
	}
	if (featureState.isTextureLoaderEnabled && !graphicEngine->SetUpTextureLoader()) {
		QFE_LOG("Warning: The texture loader is unavailable.");
	}
	if (featureState.isComputeEnabled && !graphicEngine->SetUpComputePipeline()) {
		QFE_LOG("Warning: The compute pipeline is unavailable.");
	}
	if (featureState.isBuiltInComputePipelineStateObjectsEnabled &&
		!graphicEngine->SetUpBuiltInComputePipelineStateObjects()) {
		QFE_LOG("Warning: The built-in compute pipeline state objects are unavailable.");
	}
	if (featureState.isRaytracingEnabled && !graphicEngine->SetUpRayTracingPipeline()) {
		QFE_LOG("Warning: The ray tracing pipeline is unavailable.");
	}
	if (featureState.isBuiltInPipelineStateObjectsEnabled &&
		!graphicEngine->SetUpBuiltInPipelineStateObjects()) {
		QFE_LOG("Warning: The built-in pipeline state objects are unavailable.");
	}
	if (featureState.isLineRenderingEnabled && !graphicEngine->SetUpLineRenderingPipeline()) {
		QFE_LOG("Warning: The line rendering pipeline is unavailable.");
	}
	return graphicEngine;
}

bool QFE::FRAMEWORK::IsGraphicEngineFeatureAvailable(
	const QFE::GRAPHIC::IGraphicEngine* graphicEngine,
	QFE::FRAMEWORK::GraphicEngineFeature feature) {
	// グラフィックエンジンがnullptrの場合は利用不可とする
	if (graphicEngine == nullptr) {
		return false;
	}
	// 各機能の利用可能性を確認
	switch (feature) {
	case GraphicEngineFeature::CoreSystem:
		return graphicEngine->IsCoreSystemAvailable();
	case GraphicEngineFeature::TextureLoader:
		return graphicEngine->IsTextureLoaderAvailable();
	case GraphicEngineFeature::ComputePipeline:
		return graphicEngine->IsComputePipelineAvailable();
	case GraphicEngineFeature::RayTracingPipeline:
		return graphicEngine->IsRayTracingPipelineAvailable();
	case GraphicEngineFeature::BuiltInPipelineStateObjects:
		return graphicEngine->AreBuiltInPipelineStateObjectsAvailable();
	case GraphicEngineFeature::BuiltInComputePipelineStateObjects:
		return graphicEngine->AreBuiltInComputePipelineStateObjectsAvailable();
	case GraphicEngineFeature::LineRendering:
		return graphicEngine->IsLineRenderingAvailable();
	default:
		return false;
	}
}

bool QFE::FRAMEWORK::CreateEditorSceneTexture(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine,
	RenderTargetHandle& outRenderTargetHandle,
	uintptr_t& outGuiTextureId, uint32_t width, uint32_t height) {
	// 描画先 ID の値は共通にし、Graphics の型は境界でだけ使う。
	static_assert(static_cast<QFE::GRAPHIC::RenderTargetHandle>(RenderTargetHandle::SwapChain) ==
		QFE::GRAPHIC::RenderTargetHandle::SwapChain);
	static_assert(static_cast<QFE::GRAPHIC::RenderTargetHandle>(RenderTargetHandle::Invalid) ==
		QFE::GRAPHIC::RenderTargetHandle::Invalid);
	QFE::GRAPHIC::RenderTargetHandle target = QFE::GRAPHIC::RenderTargetHandle::Invalid;
	QFE::GRAPHIC::DirectXResourceHandle resourceHandle = QFE::GRAPHIC::DirectXResourceHandle::Invalid;
	if (!QFE::GRAPHIC::CreateEditorSceneTexture(
		graphicEngine, target, resourceHandle, outGuiTextureId, width, height)) return false;
	outRenderTargetHandle = static_cast<RenderTargetHandle>(target);
	return true;
}

bool QFE::FRAMEWORK::PreDrawGraphicEngine(QFE::GRAPHIC::IGraphicEngine* graphicEngine) {
	// グラフィックエンジンがnullptrの場合は利用不可とする
	auto* d3d12GraphicEngine = dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(graphicEngine);
	if (d3d12GraphicEngine == nullptr || !d3d12GraphicEngine->IsCoreSystemAvailable()) {
		return false;
	}
	// 描画前の処理を行う
	d3d12GraphicEngine->PreDraw();
	return true;
}

bool QFE::FRAMEWORK::PostDrawGraphicEngine(QFE::GRAPHIC::IGraphicEngine* graphicEngine) {
	// グラフィックエンジンがnullptrの場合は利用不可とする
	auto* d3d12GraphicEngine = dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(graphicEngine);
	if (d3d12GraphicEngine == nullptr || !d3d12GraphicEngine->IsCoreSystemAvailable()) {
		return false;
	}
	// 描画後の処理を行う
	d3d12GraphicEngine->PostDraw();
	return true;
}

bool QFE::FRAMEWORK::SetSwapChainRenderTarget(
	QFE::GRAPHIC::IGraphicEngine& graphicEngine) {
	return QFE::GRAPHIC::SetRenderTarget(
		&graphicEngine,
		{ QFE::GRAPHIC::RenderTargetHandle::SwapChain });
}

bool QFE::FRAMEWORK::ShutdownGraphicEngine(QFE::GRAPHIC::IGraphicEngine* graphicEngine) {
	// グラフィックエンジンがnullptrの場合は利用不可とする
	auto* d3d12GraphicEngine = dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(graphicEngine);
	if (d3d12GraphicEngine == nullptr) {
		return false;
	}
	// グラフィックエンジンの終了処理を行う
	d3d12GraphicEngine->Shutdown();
	return true;
}
