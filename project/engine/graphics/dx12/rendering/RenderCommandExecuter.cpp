#include "StandardLibrary.h"
#include "RenderCommandExecuter.h"

#include "graphics/dx12/command/DirectXCommandManager.h"
#include "graphics/dx12/MeshRegister.h"
#include "graphics/dx12/vram/resources/DirectXResourceContainer.h"
#include "graphics/dx12/vram/DirectXResourceAllocator.h"
#include "graphics/dx12/RenderPass.h"
#include "graphics/dx12/pipeline/GraphicPipelineManager.h"
#include "graphics/dx12/TextureLoader.h"
#include "resources/shaders/shaderStructs/hlslTypeToCpp.h"

void QFE::GRAPHIC::RenderCommandExecuter::Initialize(
	DirectXCommandManager* commandManager,
	RenderPass* renderPass,
	DirectXResourceContainer* resourceContainer,
	GraphicPipelineManager* graphicPipelineManager,
	DirectXResourceAllocator* resourceAllocator,
	TextureLoader* textureLoader,
	MeshRegister* meshRegister) {

	commandManager_ = commandManager;
	renderPass_ = renderPass;
	resourceContainer_ = resourceContainer;
	graphicPipelineManager_ = graphicPipelineManager;
	resourceAllocator_ = resourceAllocator;
	textureLoader_ = textureLoader;
	meshRegister_ = meshRegister;

	// シザーとビューポートを一時固定で初期化
	viewport_.TopLeftX = 0.0f;
	viewport_.TopLeftY = 0.0f;
	viewport_.Width = static_cast<float>(1280);
	viewport_.Height = static_cast<float>(720);
	viewport_.MinDepth = 0.0f;
	viewport_.MaxDepth = 1.0f;

	// シザーの right と bottom は右端・下端の座標。
	scissorRect_.left = 0;
	scissorRect_.top = 0;
	scissorRect_.right = static_cast<LONG>(1280);
	scissorRect_.bottom = static_cast<LONG>(720);

	// ライトを下向きに
	currentDirectionalLightDir_ = { 0.0f,-1.0f,0.0f };
}

void QFE::GRAPHIC::RenderCommandExecuter::Finalize() {

}

void QFE::GRAPHIC::RenderCommandExecuter::SetCurrentCamera(
	const QFE::MATH::EulerTransform& transform, 
	float fov, float width, float height, float nearClip, float farClip,bool isPerspective) {

	// 横や縦の大きさが0出ないことを確認する
	if (width <= 0 || height <= 0) {
		throw std::invalid_argument("width or height is 0");
	}

	// ビュー行列を作る
	QFE::MATH::Matrix4x4 view = QFE::MATH::Matrix4x4::MakeAffineMatrix(transform).Inverse();
	// 投射行列を単位行列として初期化
	QFE::MATH::Matrix4x4 projection = QFE::MATH::Matrix4x4::MakeIdentity4x4();
	// 投射方式によってviewProjectionを作る
	if (isPerspective) {
		projection = QFE::MATH::Matrix4x4::MakePerspectiveFovMatrix(
			fov, width / height, nearClip, farClip);
	} else {
		// 左上基準で作成
		projection = QFE::MATH::Matrix4x4::MakeOrthographicMatrix(
			0.0f, 0.0f, width, height, nearClip, farClip);
	}

	// 現在から使用する物を代入
	currentViewProjection_ = QFE::MATH::Matrix4x4::Multiply(view, projection);
	currentCameraPosition_ = transform.translate;
}

void QFE::GRAPHIC::RenderCommandExecuter::SetCurrentDirectionalLight(const QFE::MATH::Vector3& dir) {
	currentDirectionalLightDir_ = QFE::MATH::Vector3::Normalize(dir);
}

void QFE::GRAPHIC::RenderCommandExecuter::SetRenderTarget(RenderTargetHandle renderTarget, DepthStencilHandle depthStencile) {
	renderPass_->SetRenderTarget(
		commandManager_->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT), 
		depthStencile,
		renderTarget);
}

void QFE::GRAPHIC::RenderCommandExecuter::DrawMesh3D(
	MeshHandle mesh, const QFE::MATH::EulerTransform& transform,
	const QFE::MATH::Vector4& color, TextureHandle texture) {

	// メッシュのバッファが取れなかったら終了
	const MeshGpuBuffers* buffers = meshRegister_ ? meshRegister_->Get(mesh) : nullptr;
	if (buffers == nullptr || buffers->indexCount == 0) {
		return;
	}

	// SV_TARGET0 のみを出力する Object3D を使い、バインド先はシェーダーの変数名で取得する。
	const PSOHandle pso = graphicPipelineManager_->GetBuiltInPSOHandle(
		BuiltInShaderPair::Object3D, BlendMode::kBlendModeNormal,
		RasterizerType::Default, DepthStencilDescType::Default);
	const UINT transformSlot = graphicPipelineManager_->GetRootParameterIndex(pso, "gTransformationMatrix");
	const UINT materialSlot = graphicPipelineManager_->GetRootParameterIndex(pso, "gMaterial");
	const UINT lightSlot = graphicPipelineManager_->GetRootParameterIndex(pso, "gDirectionalLight");
	const UINT cameraSlot = graphicPipelineManager_->GetRootParameterIndex(pso, "gCamera");
	const UINT textureSlot = graphicPipelineManager_->GetRootParameterIndex(pso, "gTexture");
	const UINT cubeSlot = graphicPipelineManager_->GetRootParameterIndex(pso, "gCubeTexture");
	if (transformSlot == UINT32_MAX || materialSlot == UINT32_MAX || lightSlot == UINT32_MAX ||
		cameraSlot == UINT32_MAX || textureSlot == UINT32_MAX || cubeSlot == UINT32_MAX) {
		return;
	}

	// 場所
	ObjectTransformGpuData transformData{};
	transformData.World = QFE::MATH::Matrix4x4::MakeAffineMatrix(transform);
	transformData.WVP = QFE::MATH::Matrix4x4::Multiply(transformData.World, currentViewProjection_);
	// マテリアル指定
	MaterialGpuData materialData{};
	materialData.color = color;
	materialData.metallic = 0.0f;
	materialData.smoothness = 0.0f;
	materialData.uvTransform = QFE::MATH::Matrix4x4::MakeIdentity4x4();
	// ライト指定
	DirectionalLight lightData{};
	lightData.color = { 1.0f,1.0f,1.0f,1.0f };
	lightData.direction = currentDirectionalLightDir_;
	lightData.intensity = 1.0f;
	// カメラ指定
	CameraForGPU cameraData{};
	cameraData.cameraPosition = currentCameraPosition_;
	cameraData.inverseViewProjection = currentViewProjection_;

	// 場所、マテリアル、ライト、カメラすべてインスタンスごとに割り当てる.カメラとライトは使いまわして他のシーン描画などで干渉させないためにこうしてる
	const DirectXResourceHandle transformBuffer = resourceAllocator_->AllocateConstantBuffer(sizeof(transformData), "Object3DTransform");
	*resourceContainer_->GetMappedData<ObjectTransformGpuData>(transformBuffer) = transformData;
	const DirectXResourceHandle materialBuffer = resourceAllocator_->AllocateConstantBuffer(sizeof(materialData), "Object3DMaterial");
	*resourceContainer_->GetMappedData<MaterialGpuData>(materialBuffer) = materialData;
	const DirectXResourceHandle lightBuffer = resourceAllocator_->AllocateConstantBuffer(sizeof(lightData), "Object3DDirectionalLight");
	*resourceContainer_->GetMappedData<DirectionalLight>(lightBuffer) = lightData;
	const DirectXResourceHandle cameraBuffer = resourceAllocator_->AllocateConstantBuffer(sizeof(cameraData), "Object3DCamera");
	*resourceContainer_->GetMappedData<CameraForGPU>(cameraBuffer) = cameraData;

	// テクスチャを入れる
	DirectXResourceHandle textureResource = textureLoader_->GetDummyWhite1x1TextureHandle();
	if (texture != TextureHandle::Invalid) {
		textureResource = static_cast<DirectXResourceHandle>(texture);
	}
	// 環境マップを入れる
	DirectXResourceHandle cubeResource = textureLoader_->GetDummyBlackCubeMapHandle();
	if (texture != TextureHandle::Invalid) {
		cubeResource = static_cast<DirectXResourceHandle>(currentCubeTexture_);
	}

	// コンテナからテクスチャのViewをもらう
	const D3D12_GPU_DESCRIPTOR_HANDLE textureSrv = resourceContainer_->GetDescriptorHandleGPU(textureResource, ViewTypeFlags::ShaderResourceView);
	const D3D12_GPU_DESCRIPTOR_HANDLE cubeSrv = resourceContainer_->GetDescriptorHandleGPU(cubeResource, ViewTypeFlags::ShaderResourceView);
	// メッシュのViewも貰う
	const D3D12_VERTEX_BUFFER_VIEW vertexView = resourceContainer_->GetVertexBufferView(buffers->vertices);
	const D3D12_INDEX_BUFFER_VIEW indexView = resourceContainer_->GetIndexBufferView(buffers->indices);

	// 描画先は SetRenderTarget で設定済みなので、モデルに必要な描画状態を積む。
	ID3D12GraphicsCommandList* commandList = commandManager_->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT);
	commandList->RSSetViewports(1, &viewport_);
	commandList->RSSetScissorRects(1, &scissorRect_);
	commandList->SetPipelineState(graphicPipelineManager_->GetPipelineState(pso));
	commandList->SetGraphicsRootSignature(graphicPipelineManager_->GetRootSignature(pso));
	commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	commandList->IASetVertexBuffers(0, 1, &vertexView);
	commandList->IASetIndexBuffer(&indexView);
	commandList->SetGraphicsRootConstantBufferView(transformSlot, resourceContainer_->GetGpuVirtualAddress(transformBuffer));
	commandList->SetGraphicsRootConstantBufferView(materialSlot, resourceContainer_->GetGpuVirtualAddress(materialBuffer));
	commandList->SetGraphicsRootConstantBufferView(lightSlot, resourceContainer_->GetGpuVirtualAddress(lightBuffer));
	commandList->SetGraphicsRootConstantBufferView(cameraSlot, resourceContainer_->GetGpuVirtualAddress(cameraBuffer));
	commandList->SetGraphicsRootDescriptorTable(textureSlot, textureSrv);
	commandList->SetGraphicsRootDescriptorTable(cubeSlot, cubeSrv);
	commandList->DrawIndexedInstanced(buffers->indexCount, 1, 0, 0, 0);
}
