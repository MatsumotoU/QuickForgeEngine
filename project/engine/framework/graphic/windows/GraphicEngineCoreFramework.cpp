/// @file GraphicEngineCoreFramework.cpp
/// @brief Windows用のDirectX12グラフィックエンジンを生成する関数の実装ファイル
#include "framework/graphic/GraphicEngineCoreFramework.h"

#include "EngineDefines.h"
#include "components/CameraComponent.h"
#include "graphics/D3D12GraphicEngine.h"
#include "graphics/dx12/render/RenderCommandExecuter.h"
#include "graphics/dx12/MeshRegister.h"
#include "graphics/dx12/render/command/DrawModelCommand.h"
#include "graphics/dx12/render/command/TargetingCameraCommand.h"
#include "graphics/interface/DirectXRenderFramework.h"
#include "graphics/interface/DirectXResourceFramework.h"
#include "window/GameWindowManager.h"
#include <string>
#include <system_error>

std::unique_ptr<QFE::GRAPHIC::IGraphicEngine> QFE::FRAMEWORK::CreateGraphicEngine(
	const QFE::WINDOW::IGameWindowManager& windowManager, GraphicEngineUsage usage,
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
	// Framework はウィンドウと用途を渡し、D3D12 の初期化順序はエンジン側に任せる。
	if (!graphicEngine->Initialize(meshCapacity, usage == GraphicEngineUsage::SceneRendering)) {
		QFE_LOG("Error: Failed to initialize the DirectX 12 graphics engine.");
		return nullptr;
	}
	return graphicEngine;
}

QFE::FRAMEWORK::TextureHandle QFE::FRAMEWORK::LoadTextureFromFile(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine, const std::filesystem::path& filePath) {
	// ウィンドウズ用の形に直す
	auto* d3d12GraphicEngine = dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(graphicEngine);
	if (d3d12GraphicEngine == nullptr) {
		return TextureHandle::Invalid;
	}

	// 存在しないパスやディレクトリは、テクスチャローダーのファイルエラーになる前に弾く。
	std::error_code pathError;
	if (!std::filesystem::is_regular_file(filePath, pathError)) {
		return TextureHandle::Invalid;
	}

	// 日本語を含むパスも、テクスチャローダーが受け取る UTF-8 に変換する。
	const auto utf8Path = filePath.generic_u8string();
	const std::string path(reinterpret_cast<const char*>(utf8Path.data()), utf8Path.size());
	auto resourceHandle = QFE::GRAPHIC::DirectXResourceHandle::Invalid;
	if (!QFE::GRAPHIC::LoadTextureFromFile(d3d12GraphicEngine, path, resourceHandle)) {
		return TextureHandle::Invalid;
	}

	// Framework 側でも同じリソースを指すため、ハンドルの値をそのまま使う。
	return static_cast<TextureHandle>(resourceHandle);
}

bool QFE::FRAMEWORK::CreateEditorSceneTexture(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine,
	QFE::GRAPHIC::RenderTargetHandle& outRenderTargetHandle,
	uintptr_t& outGuiTextureId, uint32_t width, uint32_t height) {
	// リソースのハンドルは内部処理にのみ必要で、エディターに公開する必要はない。
	QFE::GRAPHIC::DirectXResourceHandle resourceHandle = QFE::GRAPHIC::DirectXResourceHandle::Invalid;
	// エディターから受け取ったエンジンを D3D12 の描画 API に渡す。
	auto* d3d12GraphicEngine = dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(graphicEngine);
	return QFE::GRAPHIC::CreateEditorSceneTexture(
		d3d12GraphicEngine, outRenderTargetHandle, resourceHandle, outGuiTextureId, width, height);
}

bool QFE::FRAMEWORK::PreDrawGraphicEngine(QFE::GRAPHIC::IGraphicEngine* graphicEngine) {
	// グラフィックエンジンがnullptrの場合は利用不可とする
	auto* d3d12GraphicEngine = dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(graphicEngine);
	if (d3d12GraphicEngine == nullptr) {
		return false;
	}
	// 描画前の処理を行う
	d3d12GraphicEngine->PreDraw();
	return true;
}

bool QFE::FRAMEWORK::PostDrawGraphicEngine(QFE::GRAPHIC::IGraphicEngine* graphicEngine) {
	// グラフィックエンジンがnullptrの場合は利用不可とする
	auto* d3d12GraphicEngine = dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(graphicEngine);
	if (d3d12GraphicEngine == nullptr) {
		return false;
	}
	// 描画後の処理を行う
	d3d12GraphicEngine->PostDraw();
	return true;
}

bool QFE::FRAMEWORK::SetSwapChainRenderTarget(
	QFE::GRAPHIC::IGraphicEngine& graphicEngine) {
	// スワップチェーンを設定する描画 API には D3D12 の実装を渡す。
	auto* d3d12GraphicEngine = dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(&graphicEngine);
	return QFE::GRAPHIC::SetRenderTarget(
		d3d12GraphicEngine,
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

QFE::FRAMEWORK::MeshHandle QFE::FRAMEWORK::RegisterModel(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine, const std::string& name,
	std::span<const MeshVertexData> vertices, std::span<const uint32_t> indices) {
	// エンジン変換
	auto* graphics = dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(graphicEngine);
	if (graphics == nullptr || !graphics->IsCoreSystemAvailable() ||
		!graphics->IsComputePipelineAvailable() || name.empty()) {
		return MeshHandle::Invalid;
	}

	// 登録する
	const auto handle = graphics->GetMeshRegister().Register(name, vertices, indices);
	return static_cast<MeshHandle>(handle);
}

bool QFE::FRAMEWORK::TargetCamera(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine, const QFE::MATH::EulerTransform& transform) {
	auto* graphics = dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(graphicEngine);
	if (graphics == nullptr || !graphics->IsCoreSystemAvailable() || !graphics->IsComputePipelineAvailable()) {
		return false;
	}

	// シーンカメラの既定値を使い、縦横比の取得はコマンドの実行時に任せる。
	const QFE::SCENE::CameraComponent defaults{};
	graphics->GetRenderCommand().Push(std::make_unique<QFE::GRAPHIC::TargetingCameraCommand>(
		transform, 0.0f, 0.0f, defaults.fovY_, defaults.nearZ_, defaults.farZ_, true));
	return true;
}

bool QFE::FRAMEWORK::DrawModel(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine, MeshHandle meshHandle,
	QFE::MATH::EulerTransform transform, QFE::MATH::Vector4 color,
	TextureHandle textureHandle, QFE::MATH::Vector4 material) {
	// 変換
	auto* graphics = dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(graphicEngine);
	if (graphics == nullptr || !graphics->IsCoreSystemAvailable() ||
		!graphics->IsComputePipelineAvailable() || meshHandle == MeshHandle::Invalid) {
		return false;
	}
	// メッシュを取得
	const auto mesh = static_cast<QFE::GRAPHIC::MeshHandle>(meshHandle);
	if (graphics->GetMeshRegister().Get(mesh) == nullptr) {
		return false;
	}
	// テクスチャを取得,できなければ白いテクスチャを使う
	auto texture = static_cast<QFE::GRAPHIC::DirectXResourceHandle>(textureHandle);
	if (textureHandle == TextureHandle::Invalid) {
		if (!QFE::GRAPHIC::GetWhite1x1TextureHandle(graphics, texture)) return false;
	} else {
		// 標準モデルシェーダーの Texture2D に渡せる、登録済みのテクスチャだけを受け付ける。
		auto& resources = *graphics->GetDirectXResourceContainer();
		if (resources.GetTextureDescriptorIndex(texture) == UINT32_MAX) return false;
		const auto desc = resources.GetResource(texture)->GetDesc();
		if (desc.Dimension != D3D12_RESOURCE_DIMENSION_TEXTURE2D || desc.DepthOrArraySize != 1) return false;
	}

	// カメラ行列は描画時に適用し、呼び出し時点のワールド変換と材質だけを保持する。
	QFE::GRAPHIC::MeshDrawItem item{};
	item.mesh = mesh;
	item.texture = texture;
	item.instance.transform.World = QFE::MATH::Matrix4x4::MakeAffineMatrix(transform);
	item.instance.material.color = color;
	item.instance.material.metallic = material.x;
	item.instance.material.smoothness = material.y;
	item.instance.material.receiveShadow = material.z > 0.0f ? 1.0f : 0.0f;
	item.castShadow = material.w > 0.0f;
	graphics->GetRenderCommand().Push(std::make_unique<QFE::GRAPHIC::DrawModelCommand>(item));
	return true;
}
