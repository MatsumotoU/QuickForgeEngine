#include "StandardLibrary.h"
#include "RenderCommandExecuter.h"

#include "core/graphic/primitive/Primitive3D.h"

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

	// カメラ指定前に空を単独描画しても、箱の前後が単位行列で重ならないようにする。
	QFE::MATH::CameraData defaultCamera;
	defaultCamera.width = viewport_.Width;
	defaultCamera.height = viewport_.Height;
	SetCurrentCamera(defaultCamera);

	// ライトを下向きに
	currentDirectionalLightDir_ = { 0.0f,-1.0f,0.0f };
	currentDirectionalLightColor_ = { 1.0f,1.0f, 1.0f, 1.0f };
	currentIntensity_ = 0.1f;

	// スプライト用の板ポリを用意.サイズはスケールで何とかする
	QFE::MATH::IndexedMeshData boardMesh = QFE::MATH::CreateBoard(
		{ -0.5f,-0.5f,0.0f }, { -0.5f,0.5f,0.0f }, { 0.5f,0.5f,0.0f }, { 0.5f,-0.5f,0.0f });
	// スプライトと背景の描画にだけ使う形状は編集用のモデル候補に含めない
	spriteBasicMesh_ = meshRegister_->RegisterIndexedMesh("BoardMesh", boardMesh, true);

	// シーンのアセット登録に依存せず、全カメラで原点中心の箱を共有する。
	skyBoxMesh_ = meshRegister_->RegisterIndexedMesh("SkyBoxMesh", QFE::MATH::CreateBox(2.0f, 2.0f, 2.0f), true);
	hasDepth_ = false;
	// 再初期化時に以前のキューブマップを参照しないようにする。
	SetCurrentCubeMap(TextureHandle::Invalid);
}

void QFE::GRAPHIC::RenderCommandExecuter::Finalize() {

}

void QFE::GRAPHIC::RenderCommandExecuter::SetCurrentCamera(const QFE::MATH::CameraData& camera) {

	// 投影行列の計算には正の幅と高さが必要。
	if (camera.width <= 0 || camera.height <= 0) {
		throw std::invalid_argument("Invalid camera dimensions");
	}

	// ビュー行列を作る
	QFE::MATH::Matrix4x4 view = QFE::MATH::Matrix4x4::MakeAffineMatrix(camera.transform).Inverse();

	// ワールド空間のモデルは投影方式にかかわらずカメラの視点とクリップ範囲を使う。
	const QFE::MATH::Matrix4x4 perspective = QFE::MATH::Matrix4x4::MakePerspectiveFovMatrix(
		camera.fov, camera.aspect(), camera.nearClip, camera.farClip);
	const QFE::MATH::Matrix4x4 orthographic = QFE::MATH::Matrix4x4::MakeOrthographicMatrix(
		0.0f, 0.0f, camera.width, camera.height, camera.nearClip, camera.farClip);
	currentPerspectiveViewProjection_ = QFE::MATH::Matrix4x4::Multiply(view, perspective);
	currentOrthographicViewProjection_ = QFE::MATH::Matrix4x4::Multiply(view, orthographic);

	// 画面固定のスプライトはビュー変換を通さないため、Z=0 がクリップされない範囲を使う。
	currentOrthographicProjection_ = QFE::MATH::Matrix4x4::MakeOrthographicMatrix(
		0.0f, 0.0f, camera.width, camera.height, 0.0f, 1.0f);
	currentCameraPosition_ = camera.transform.translate;
}

void QFE::GRAPHIC::RenderCommandExecuter::SetCurrentDirectionalLight(
	const QFE::MATH::Vector3& dir, const QFE::MATH::Vector4& color, float intensity) {
	currentDirectionalLightDir_ = QFE::MATH::Vector3::Normalize(dir);
	currentDirectionalLightColor_ = color;
	currentIntensity_ = intensity;
}

void QFE::GRAPHIC::RenderCommandExecuter::SetCurrentCubeMap(TextureHandle cubeMap) {
	currentCubeTexture_ = cubeMap;
}

void QFE::GRAPHIC::RenderCommandExecuter::SetRenderTarget(RenderTargetHandle renderTarget, DepthStencilHandle depthStencil) {
	renderPass_->SetRenderTarget(
		commandManager_->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT),
		depthStencil,
		renderTarget);
	hasDepth_ = depthStencil != DepthStencilHandle::Invalid;

	currentDepthStencilHandle_ = depthStencil;
	currentRenderTargetHandle_ = renderTarget;
}

void QFE::GRAPHIC::RenderCommandExecuter::DrawSkyBox() {
	// 反射用のダミー画像で背景のクリア色を上書きしない。
	if (currentCubeTexture_ == TextureHandle::Invalid || skyBoxMesh_ == MeshHandle::Invalid) {
		return;
	}
	const MeshGpuBuffers* buffers = meshRegister_->Get(skyBoxMesh_);
	if (!buffers || !buffers->indexCount) {
		return;
	}

	// 箱を内側から見るためカリングを無効にし、背景の深度は書き込まない。
	const PSOHandle pso = graphicPipelineManager_->GetBuiltInPSOHandle(
		BuiltInShaderPair::Skybox, BlendMode::kBlendModeNone, RasterizerType::CullNone,
		hasDepth_ ? DepthStencilDescType::Translucent : DepthStencilDescType::None);
	const UINT transformSlot = graphicPipelineManager_->GetRootParameterIndex(pso, "gTransformationMatrix");
	const UINT materialSlot = graphicPipelineManager_->GetRootParameterIndex(pso, "gMaterial");
	const UINT textureSlot = graphicPipelineManager_->GetRootParameterIndex(pso, "gTexture");
	if (transformSlot == UINT32_MAX || materialSlot == UINT32_MAX || textureSlot == UINT32_MAX) {
		return;
	}

	// カメラの移動を相殺し、視線の回転だけを空に反映する。
	QFE::MATH::EulerTransform skyTransform{};
	skyTransform.translate = currentCameraPosition_;
	ObjectTransformGpuData transformData{};
	transformData.World = QFE::MATH::Matrix4x4::MakeAffineMatrix(skyTransform);
	transformData.WVP = QFE::MATH::Matrix4x4::Multiply(transformData.World, currentPerspectiveViewProjection_);
	MaterialGpuData materialData{};
	materialData.color = { 1.0f, 1.0f, 1.0f, 1.0f };
	const DirectXResourceHandle transformBuffer = resourceAllocator_->AllocateConstantBuffer(sizeof(transformData), "SkyBoxTransform");
	const DirectXResourceHandle materialBuffer = resourceAllocator_->AllocateConstantBuffer(sizeof(materialData), "SkyBoxMaterial");
	*resourceContainer_->GetMappedData<ObjectTransformGpuData>(transformBuffer) = transformData;
	*resourceContainer_->GetMappedData<MaterialGpuData>(materialBuffer) = materialData;

	const D3D12_GPU_DESCRIPTOR_HANDLE cubeSrv = resourceContainer_->GetDescriptorHandleGPU(
		static_cast<DirectXResourceHandle>(currentCubeTexture_), ViewTypeFlags::ShaderResourceView);
	const D3D12_VERTEX_BUFFER_VIEW vertices = resourceContainer_->GetVertexBufferView(buffers->vertices);
	const D3D12_INDEX_BUFFER_VIEW indices = resourceContainer_->GetIndexBufferView(buffers->indices);
	ID3D12GraphicsCommandList* commands = commandManager_->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT);
	commands->RSSetViewports(1, &viewport_);
	commands->RSSetScissorRects(1, &scissorRect_);
	commands->SetPipelineState(graphicPipelineManager_->GetPipelineState(pso));
	commands->SetGraphicsRootSignature(graphicPipelineManager_->GetRootSignature(pso));
	commands->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	commands->IASetVertexBuffers(0, 1, &vertices);
	commands->IASetIndexBuffer(&indices);
	commands->SetGraphicsRootConstantBufferView(transformSlot, resourceContainer_->GetGpuVirtualAddress(transformBuffer));
	commands->SetGraphicsRootConstantBufferView(materialSlot, resourceContainer_->GetGpuVirtualAddress(materialBuffer));
	commands->SetGraphicsRootDescriptorTable(textureSlot, cubeSrv);
	commands->DrawIndexedInstanced(buffers->indexCount, 1, 0, 0, 0);
}

void QFE::GRAPHIC::RenderCommandExecuter::DrawMesh3D(
	MeshHandle mesh, const QFE::MATH::EulerTransform& transform, const QFE::MATH::Vector4& color,
	TextureHandle texture, const QFE::MATH::EulerTransform& uvTransform, bool isPerspective, float metallic, float smoothness) {

	// メッシュのバッファが取れなかったら終了
	const MeshGpuBuffers* buffers = meshRegister_ ? meshRegister_->Get(mesh) : nullptr;
	if (buffers == nullptr || buffers->indexCount == 0) {
		return;
	}

	// SV_TARGET0 のみを出力する Object3D を使い、バインド先はシェーダーの変数名で取得する。
	const PSOHandle pso = graphicPipelineManager_->GetBuiltInPSOHandle(
		BuiltInShaderPair::Object3D, BlendMode::kBlendModeNormal,
		RasterizerType::Default, hasDepth_ ? DepthStencilDescType::Default : DepthStencilDescType::None);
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

	// 投影方式選択
	QFE::MATH::Matrix4x4 viewProjection = QFE::MATH::Matrix4x4::MakeIdentity4x4();
	if (isPerspective) {
		viewProjection = currentPerspectiveViewProjection_;
	} else {
		viewProjection = currentOrthographicViewProjection_;
	}

	// 場所
	ObjectTransformGpuData transformData{};
	transformData.World = QFE::MATH::Matrix4x4::MakeAffineMatrix(transform);
	transformData.WVP = QFE::MATH::Matrix4x4::Multiply(transformData.World, viewProjection);
	// マテリアル指定
	MaterialGpuData materialData{};
	materialData.color = color;
	// Object3d シェーダーは金属度と光沢度から環境反射の色と強さを決める。
	materialData.metallic = metallic;
	materialData.smoothness = smoothness;
	materialData.uvTransform = QFE::MATH::Matrix4x4::MakeAffineMatrix(uvTransform);
	// ライト指定
	DirectionalLight lightData{};
	lightData.color = currentDirectionalLightColor_;
	lightData.direction = currentDirectionalLightDir_;
	lightData.intensity = currentIntensity_;
	// カメラ指定
	CameraForGPU cameraData{};
	cameraData.cameraPosition = currentCameraPosition_;
	cameraData.inverseViewProjection = viewProjection;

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
	// 通常テクスチャとは独立に判定し、環境マップ未設定時は黒のキューブマップを維持する。
	DirectXResourceHandle cubeResource = textureLoader_->GetDummyBlackCubeMapHandle();
	if (currentCubeTexture_ != TextureHandle::Invalid) {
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

void QFE::GRAPHIC::RenderCommandExecuter::DrawMesh2D(
	TextureHandle texture, const QFE::MATH::EulerTransform& transform,
	const QFE::MATH::Vector4& color, const QFE::MATH::EulerTransform& uvTransform,
	bool isPerspective) {

	// 初期化時に登録した単位サイズの板を共有し、表示サイズは transform で指定する。
	const MeshGpuBuffers* buffers = meshRegister_ ? meshRegister_->Get(spriteBasicMesh_) : nullptr;
	if (buffers == nullptr || buffers->indexCount == 0) {
		return;
	}

	// 投影方式による表裏の反転を許容し、スプライトは描画順に重ねる。
	const PSOHandle pso = graphicPipelineManager_->GetBuiltInPSOHandle(
		BuiltInShaderPair::Object2D, BlendMode::kBlendModeNormal,
		RasterizerType::CullNone, DepthStencilDescType::None);
	const UINT transformSlot = graphicPipelineManager_->GetRootParameterIndex(pso, "gTransformationMatrix");
	const UINT materialSlot = graphicPipelineManager_->GetRootParameterIndex(pso, "gMaterial");
	const UINT textureSlot = graphicPipelineManager_->GetRootParameterIndex(pso, "gTexture");
	if (transformSlot == UINT32_MAX || materialSlot == UINT32_MAX || textureSlot == UINT32_MAX) {
		return;
	}

	// 投影方式
	QFE::MATH::Matrix4x4 viewProjection = QFE::MATH::Matrix4x4::MakeIdentity4x4();
	if (isPerspective) {
		viewProjection = currentPerspectiveViewProjection_;
	} else {
		viewProjection = currentOrthographicProjection_;
	}

	// 場所と色
	ObjectTransformGpuData transformData{};
	transformData.World = QFE::MATH::Matrix4x4::MakeAffineMatrix(transform);
	transformData.WVP = QFE::MATH::Matrix4x4::Multiply(transformData.World, viewProjection);
	MaterialGpuData materialData{};
	materialData.color = color;
	materialData.uvTransform = QFE::MATH::Matrix4x4::MakeAffineMatrix(uvTransform);
	if (!isPerspective) {
		// 左上原点の正射影では板の下端 (V=1) が画面上側に来るため、V を 1-V にする。
		materialData.uvTransform.m[1][1] = -1.0f;
		materialData.uvTransform.m[3][1] = 1.0f;
	}

	// 後続の描画で位置や色を上書きしないよう、定数バッファは描画ごとに確保する。
	const DirectXResourceHandle transformBuffer = resourceAllocator_->AllocateConstantBuffer(sizeof(transformData), "Object2DTransform");
	*resourceContainer_->GetMappedData<ObjectTransformGpuData>(transformBuffer) = transformData;
	const DirectXResourceHandle materialBuffer = resourceAllocator_->AllocateConstantBuffer(sizeof(materialData), "Object2DMaterial");
	*resourceContainer_->GetMappedData<MaterialGpuData>(materialBuffer) = materialData;

	// テクスチャ未指定時は白を乗算して指定色をそのまま出力する。
	const DirectXResourceHandle textureResource = texture == TextureHandle::Invalid ?
		textureLoader_->GetDummyWhite1x1TextureHandle() : static_cast<DirectXResourceHandle>(texture);
	const D3D12_GPU_DESCRIPTOR_HANDLE textureSrv = resourceContainer_->GetDescriptorHandleGPU(textureResource, ViewTypeFlags::ShaderResourceView);
	const D3D12_VERTEX_BUFFER_VIEW vertexView = resourceContainer_->GetVertexBufferView(buffers->vertices);
	const D3D12_INDEX_BUFFER_VIEW indexView = resourceContainer_->GetIndexBufferView(buffers->indices);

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
	commandList->SetGraphicsRootDescriptorTable(textureSlot, textureSrv);
	commandList->DrawIndexedInstanced(buffers->indexCount, 1, 0, 0, 0);
}

void QFE::GRAPHIC::RenderCommandExecuter::DrawDepth3D(
	const DepthStencilHandle depth, const MeshHandle mesh,
	const QFE::MATH::EulerTransform& objTransform,
	const QFE::MATH::CameraData& viewPointData) {

	// メッシュのバッファが取れなかったら終了
	const MeshGpuBuffers* buffers = meshRegister_ ? meshRegister_->Get(mesh) : nullptr;
	if (buffers == nullptr || buffers->indexCount == 0) {
		return;
	}

	// SV_TARGET0 のみを出力する Object3D を使い、バインド先はシェーダーの変数名で取得する。
	const PSOHandle pso = graphicPipelineManager_->GetBuiltInPSOHandle(
		BuiltInShaderPair::ShadowMap, BlendMode::kBlendModeNormal,
		RasterizerType::Default, hasDepth_ ? DepthStencilDescType::Default : DepthStencilDescType::None);
	const UINT objectTransformIndex = graphicPipelineManager_->GetRootParameterIndex(pso, "objectTransform");
	const UINT viewPointMatrixIndex = graphicPipelineManager_->GetRootParameterIndex(pso, "lightViewProjection");
	if (objectTransformIndex == UINT32_MAX || viewPointMatrixIndex == UINT32_MAX) {
		return;
	}

	// 投影
	QFE::MATH::Matrix4x4 viewProjection = QFE::MATH::Matrix4x4::MakeIdentity4x4();
	// ビュー行列を作る
	QFE::MATH::Matrix4x4 view = QFE::MATH::Matrix4x4::MakeAffineMatrix(viewPointData.transform).Inverse();
	// ワールド空間のモデルは投影方式にかかわらずカメラの視点とクリップ範囲を使う。
	const QFE::MATH::Matrix4x4 perspective = QFE::MATH::Matrix4x4::MakePerspectiveFovMatrix(
		viewPointData.fov, viewPointData.aspect(), viewPointData.nearClip, viewPointData.farClip);
	viewProjection = QFE::MATH::Matrix4x4::Multiply(view, perspective);

	// 場所
	ObjectTransformGpuData transformData{};
	transformData.World = QFE::MATH::Matrix4x4::MakeAffineMatrix(objTransform);
	transformData.WVP = QFE::MATH::Matrix4x4::Multiply(transformData.World, viewProjection);

	// 視点データ
	LightViewProjectionMatrices lightData{};
	lightData.lightViewProjection = viewProjection;

	// 場所、マテリアル、ライト、カメラすべてインスタンスごとに割り当てる.カメラとライトは使いまわして他のシーン描画などで干渉させないためにこうしてる
	const DirectXResourceHandle transformBuffer = resourceAllocator_->AllocateConstantBuffer(sizeof(transformData), "Object3DTransform");
	*resourceContainer_->GetMappedData<ObjectTransformGpuData>(transformBuffer) = transformData;
	const DirectXResourceHandle viewPointBuffer = resourceAllocator_->AllocateConstantBuffer(sizeof(lightData), "ViewPointData");
	*resourceContainer_->GetMappedData<LightViewProjectionMatrices>(viewPointBuffer) = lightData;

	// メッシュのViewも貰う
	const D3D12_VERTEX_BUFFER_VIEW vertexView = resourceContainer_->GetVertexBufferView(buffers->vertices);
	const D3D12_INDEX_BUFFER_VIEW indexView = resourceContainer_->GetIndexBufferView(buffers->indices);

	renderPass_->SetDepthStencilOnly(
		commandManager_->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT), depth);

	// 描画先は SetRenderTarget で設定済みなので、モデルに必要な描画状態を積む。
	ID3D12GraphicsCommandList* commandList = commandManager_->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT);
	commandList->RSSetViewports(1, &viewport_);
	commandList->RSSetScissorRects(1, &scissorRect_);
	commandList->SetPipelineState(graphicPipelineManager_->GetPipelineState(pso));
	commandList->SetGraphicsRootSignature(graphicPipelineManager_->GetRootSignature(pso));
	commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	commandList->IASetVertexBuffers(0, 1, &vertexView);
	commandList->IASetIndexBuffer(&indexView);
	commandList->SetGraphicsRootConstantBufferView(objectTransformIndex, resourceContainer_->GetGpuVirtualAddress(transformBuffer));
	commandList->SetGraphicsRootConstantBufferView(viewPointMatrixIndex, resourceContainer_->GetGpuVirtualAddress(viewPointBuffer));
	commandList->DrawIndexedInstanced(buffers->indexCount, 1, 0, 0, 0);

	// 以前のターゲットに戻す
	SetRenderTarget(currentRenderTargetHandle_, currentDepthStencilHandle_);
}
