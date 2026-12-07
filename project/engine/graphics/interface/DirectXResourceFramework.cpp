#include "DirectXResourceFramework.h"

#include "graphics/D3D12GraphicEngine.h"
#include "graphics/dx12/pipeline/GraphicPipelineManager.h"
#include "graphics/dx12/pipeline/ComputePipelineManager.h"
#include "graphics/dx12/vram/DirectXResourceAllocator.h"
#include "graphics/dx12/vram/resources/DirectXResourceContainer.h"
#include "graphics/dx12/TextureLoader.h"
#include "graphics/dx12/DirectXDevice.h"
#include "graphics/dx12/command/DirectXCommandManager.h"
#include "graphics/dx12/RenderPass.h"
#include "graphics/dx12/Fence.h"

#include "core/math/transform/Transform.h"
#include "core/string/MyString.h"
#include "resources/shaders/shaderStructs/hlslTypeToCpp.h"
#include <cstring>

namespace {
	// D3D12 型を受け取っても初期化の前後ではリソース管理機能を使えない。
	[[nodiscard]] bool IsResourceEngineReady(const QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine) {
		if (graphicEngine == nullptr) {
			QFE_LOG("A DirectX 12 graphic engine with an initialized core system is required.");
			return false;
		}
		return true;
	}
}

bool QFE::GRAPHIC::GetWhite1x1TextureHandle(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, QFE::GRAPHIC::DirectXResourceHandle& outTextureHandle) {
	if (!IsResourceEngineReady(graphicEngine)) {
		return false;
	}

	QFE::GRAPHIC::TextureLoader* textureLoader = graphicEngine->GetTextureLoader();
	outTextureHandle = textureLoader->GetDummyWhite1x1TextureHandle();
	// 成否の確認
	if (outTextureHandle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
		QFE_LOG("Failed to get white 1x1 texture handle.");
		return false;
	}
	return true;
}

bool QFE::GRAPHIC::GetBlackCubeMapTextureHandle(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, QFE::GRAPHIC::DirectXResourceHandle& outTextureHandle) {
	if (!IsResourceEngineReady(graphicEngine)) {
		return false;
	}

	QFE::GRAPHIC::TextureLoader* textureLoader = graphicEngine->GetTextureLoader();
	outTextureHandle = textureLoader->GetDummyBlackCubeMapHandle();
	// 成否の確認
	if (outTextureHandle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
		QFE_LOG("Failed to get black cube map texture handle.");
		return false;
	}
	return true;
}

bool QFE::GRAPHIC::UAVBarrierTransition(QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, const QFE::GRAPHIC::DirectXResourceHandle& resourceHandle) {
	if (!IsResourceEngineReady(graphicEngine)) {
		return false;
	}

	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer = graphicEngine->GetDirectXResourceContainer();
	QFE::GRAPHIC::DirectXCommandManager* commandManager = graphicEngine->GetDirectXCommandManager();

	D3D12_RESOURCE_BARRIER barrier{};
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
	barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	barrier.UAV.pResource = resourceContainer->GetResource(resourceHandle);
	commandManager->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT)->ResourceBarrier(1, &barrier);
	return true;
}

bool QFE::GRAPHIC::GetResourceArraySize(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, QFE::GRAPHIC::DirectXResourceHandle resourceHandle, size_t& outResourceArraySize) {
	if (!IsResourceEngineReady(graphicEngine)) {
		return false;
	}

	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer = graphicEngine->GetDirectXResourceContainer();

	// リソースの配列サイズを取得
	size_t strideSize = resourceContainer->GetResourceStrideInBytes(resourceHandle);
	size_t resourceSize = resourceContainer->GetResourceSizeInBytes(resourceHandle);

	if (strideSize == 0) {
		QFE_LOG("Failed to get resource stride size.");
		return false;
	}

	outResourceArraySize = resourceSize / strideSize;
	return true;
}

bool QFE::GRAPHIC::GetRenderResourceHandle(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, QFE::GRAPHIC::RenderTargetHandle renderTargetHandle, QFE::GRAPHIC::DirectXResourceHandle& outResourceHandle) {
	if (!IsResourceEngineReady(graphicEngine)) {
		return false;
	}

	QFE::GRAPHIC::RenderPass* renderPass = graphicEngine->GetRenderPass();
	outResourceHandle = renderPass->GetRenderTargetResourceHandle(renderTargetHandle);
	// 成否の確認
	if (outResourceHandle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
		QFE_LOG("Failed to get render resource handle.");
		return false;
	}
	return true;
}

bool QFE::GRAPHIC::GetDepthStencilResourceHandle(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, QFE::GRAPHIC::DirectXResourceHandle& outDepthStencilHandle) {
	if (!IsResourceEngineReady(graphicEngine)) {
		return false;
	}

	QFE::GRAPHIC::DirectXResourceHandle depthStencilHandle = graphicEngine->GetDepthStencilBufferHandle();
	outDepthStencilHandle = depthStencilHandle;
	// 成否の確認
	if (outDepthStencilHandle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
		QFE_LOG("Failed to get depth stencil resource handle.");
		return false;
	}
	return true;
}

bool QFE::GRAPHIC::CreateUAVBuffer(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, QFE::GRAPHIC::DirectXResourceHandle& outUAVBufferHandle,
	uint32_t width, uint32_t height, const std::wstring& name, bool createShaderResourceView) {
	if (!IsResourceEngineReady(graphicEngine)) {
		return false;
	}

	QFE::GRAPHIC::DirectXDevice* directXDevice = graphicEngine->GetDirectXDevice();
	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer = graphicEngine->GetDirectXResourceContainer();

	D3D12_RESOURCE_DESC texDesc{};
	texDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	texDesc.Width = static_cast<UINT>(width);                     // 画面の横幅
	texDesc.Height = static_cast<UINT>(height);                    // 画面の縦幅
	texDesc.DepthOrArraySize = 1;
	texDesc.MipLevels = 1;                     // CSで直接塗るためミップマップは1でOK
	texDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; // バックバッファと合わせておく
	texDesc.SampleDesc.Count = 1;
	texDesc.SampleDesc.Quality = 0;
	texDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
	texDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;

	// リソースを生成
	QFE::GRAPHIC::DirectXResourceHandle handle =
		resourceContainer->CreateResource(
			directXDevice->GetDevice(), texDesc, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_HEAP_TYPE_DEFAULT);
	outUAVBufferHandle = handle;
	if (handle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
		QFE_LOG("Failed to create UAV buffer.");
		return false;
	}

	// UAVの生成
	QFE::GRAPHIC::CreateViewInfo createViewInfo{};
	createViewInfo.viewType = QFE::GRAPHIC::ViewTypeFlags::UnorderedAccessView;
	createViewInfo.uavDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	createViewInfo.uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
	// ポストプロセスでは同じテクスチャを出力UAVから入力SRVへ切り替える。
	if (createShaderResourceView) {
		createViewInfo.viewType = createViewInfo.viewType | QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView;
		createViewInfo.srvDesc.Format = texDesc.Format;
		createViewInfo.srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
		createViewInfo.srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		createViewInfo.srvDesc.Texture2D.MipLevels = 1;
	}
	resourceContainer->CreateResourceView(handle, createViewInfo);
	resourceContainer->SetResourceName(handle, name);
	return true;
}

bool QFE::GRAPHIC::CreateObject3dGBufferRootResources(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, QFE::GRAPHIC::DirectXResourceHandle* rootResources, size_t rootResourcesSize) {
	if (!IsResourceEngineReady(graphicEngine)) {
		return false;
	}

	// ルートリソースの数を確認
	if (rootResourcesSize < 3) {
		QFE_LOG("rootResourcesSize is too small. It should be at least 3.");
		return false;
	}

	// リソースアロケータを取得
	QFE::GRAPHIC::DirectXResourceAllocator* resourceAllocator = graphicEngine->GetDirectXResourceAllocator();
	// テクスチャマネージャを取得
	QFE::GRAPHIC::TextureLoader* textureLoader = graphicEngine->GetTextureLoader();

	// EulerTransform
	ObjectTransformGpuData transformMatrix;
	transformMatrix.World = QFE::MATH::Matrix4x4::MakeIdentity4x4();
	transformMatrix.WVP = QFE::MATH::Matrix4x4::MakeIdentity4x4();
	QFE::GRAPHIC::DirectXResourceHandle transformMatrixBufferHandle =
		resourceAllocator->AllocateConstantBuffer<ObjectTransformGpuData>("TransformMatrixBuffer");
	// Material
	MaterialGpuData material;
	material.color = { 1.0f, 1.0f, 1.0f, 1.0f };
	QFE::GRAPHIC::DirectXResourceHandle materialBufferHandle =
		resourceAllocator->AllocateConstantBuffer<MaterialGpuData>("MaterialBuffer");

	//Texture
	QFE::GRAPHIC::DirectXResourceHandle textureHandle = textureLoader->GetDummyWhite1x1TextureHandle();

	// ルートリソースに設定
	rootResources[0] = transformMatrixBufferHandle;
	rootResources[1] = materialBufferHandle;
	rootResources[2] = textureHandle;

	return true;
}

bool QFE::GRAPHIC::TransitionResourceToState(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
	const QFE::GRAPHIC::DirectXResourceHandle& resourceHandle,
	D3D12_RESOURCE_STATES newState) {
	if (!IsResourceEngineReady(graphicEngine)) {
		return false;
	}

	QFE::GRAPHIC::DirectXCommandManager* commandManager = graphicEngine->GetDirectXCommandManager();
	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer = graphicEngine->GetDirectXResourceContainer();

	// コマンドリストを取得
	ID3D12GraphicsCommandList* commandList = commandManager->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT);
	return resourceContainer->TransitionResource(resourceHandle, commandList, newState);
}

bool QFE::GRAPHIC::CreateCameraPosBuffer(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, const std::wstring& name, QFE::GRAPHIC::DirectXResourceHandle& outCameraPosBufferHandle) {
	if (!IsResourceEngineReady(graphicEngine)) {
		return false;
	}

	// リソースアロケータを取得
	QFE::GRAPHIC::DirectXResourceAllocator* resourceAllocator = graphicEngine->GetDirectXResourceAllocator();
	// カメラ位置バッファを作成
	outCameraPosBufferHandle = resourceAllocator->AllocateConstantBuffer<QFE::MATH::Vector3>(ConvertString(name));
	// 成否の確認
	if (outCameraPosBufferHandle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
		QFE_LOG("Failed to create camera position buffer.");
		return false;
	}
	return true;
}

bool QFE::GRAPHIC::AllocateConstantBuffer(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
	const std::wstring& name, size_t bufferSize,
	QFE::GRAPHIC::DirectXResourceHandle& outConstantBufferHandle) {
	if (!IsResourceEngineReady(graphicEngine)) {
		return false;
	}

	// リソースアロケータを取得
	QFE::GRAPHIC::DirectXResourceAllocator* resourceAllocator = graphicEngine->GetDirectXResourceAllocator();
	// 定数バッファを作成
	outConstantBufferHandle = resourceAllocator->AllocateRawConstantBuffer(bufferSize, ConvertString(name));
	// 成否の確認
	if (outConstantBufferHandle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
		QFE_LOG("Failed to allocate constant buffer: " + QFE::ConvertString(name));
		return false;
	}
	return true;
}

bool QFE::GRAPHIC::AllocateStructuredBuffer(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
	const std::wstring& name, size_t elementCount, size_t elementStride,
	QFE::GRAPHIC::DirectXResourceHandle& outStructuredBufferHandle) {
	if (!IsResourceEngineReady(graphicEngine)) {
		return false;
	}

	// リソースアロケータを取得
	QFE::GRAPHIC::DirectXResourceAllocator* resourceAllocator = graphicEngine->GetDirectXResourceAllocator();
	// 構造化バッファを作成
	outStructuredBufferHandle = resourceAllocator->AllocateRawStructuredBuffer(elementCount * elementStride, elementStride, ConvertString(name));
	// 成否の確認
	if (outStructuredBufferHandle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
		QFE_LOG("Failed to allocate structured buffer: " + QFE::ConvertString(name));
		return false;
	}
	return true;
}

bool QFE::GRAPHIC::CreateReadWriteStructuredBuffer(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
	const std::wstring& name,
	size_t elementCount,
	size_t elementStride,
	QFE::GRAPHIC::DirectXResourceHandle& outStructuredBufferHandle) {
	outStructuredBufferHandle = QFE::GRAPHIC::DirectXResourceHandle::Invalid;
	if (!IsResourceEngineReady(graphicEngine) || elementCount == 0 || elementStride == 0) {
		return false;
	}

	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer =
		graphicEngine->GetDirectXResourceContainer();
	QFE::GRAPHIC::DirectXDevice* directXDevice = graphicEngine->GetDirectXDevice();
	if (resourceContainer == nullptr || directXDevice == nullptr) {
		return false;
	}

	D3D12_RESOURCE_DESC bufferDesc{};
	bufferDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
	bufferDesc.Width = static_cast<UINT64>(elementCount * elementStride);
	bufferDesc.Height = 1;
	bufferDesc.DepthOrArraySize = 1;
	bufferDesc.MipLevels = 1;
	bufferDesc.SampleDesc.Count = 1;
	bufferDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
	bufferDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;

	const QFE::GRAPHIC::DirectXResourceHandle handle = resourceContainer->CreateResource(
		directXDevice->GetDevice(), bufferDesc,
		D3D12_RESOURCE_STATE_COMMON, D3D12_HEAP_TYPE_DEFAULT);
	if (handle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
		QFE_LOG("Failed to create read-write structured buffer: " + QFE::ConvertString(name));
		return false;
	}

	QFE::GRAPHIC::CreateViewInfo viewInfo{};
	viewInfo.viewType = QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView |
		QFE::GRAPHIC::ViewTypeFlags::UnorderedAccessView;
	viewInfo.srvDesc.Format = DXGI_FORMAT_UNKNOWN;
	viewInfo.srvDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
	viewInfo.srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	viewInfo.srvDesc.Buffer.NumElements = static_cast<UINT>(elementCount);
	viewInfo.srvDesc.Buffer.StructureByteStride = static_cast<UINT>(elementStride);
	viewInfo.uavDesc.Format = DXGI_FORMAT_UNKNOWN;
	viewInfo.uavDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
	viewInfo.uavDesc.Buffer.NumElements = static_cast<UINT>(elementCount);
	viewInfo.uavDesc.Buffer.StructureByteStride = static_cast<UINT>(elementStride);
	resourceContainer->CreateResourceView(handle, viewInfo);
	resourceContainer->SetResourceStrideInBytes(handle, elementStride);
	resourceContainer->SetResourceName(handle, name);
	outStructuredBufferHandle = handle;
	return true;
}

void QFE::GRAPHIC::UpdateObject3dWVPMatrix(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, const QFE::GRAPHIC::DirectXResourceHandle& transformMatrixBufferHandle,
	const QFE::MATH::EulerTransform& transform, const QFE::MATH::Matrix4x4& viewProjectionMatrix) {
	UpdateObject3dWVPMatrix(
		graphicEngine,
		transformMatrixBufferHandle,
		QFE::MATH::Matrix4x4::MakeAffineMatrix(transform),
		viewProjectionMatrix);
}

void QFE::GRAPHIC::UpdateObject3dWVPMatrix(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, const QFE::GRAPHIC::DirectXResourceHandle& transformMatrixBufferHandle,
	const QFE::MATH::Matrix4x4& worldMatrix, const QFE::MATH::Matrix4x4& viewProjectionMatrix) {
	if (!IsResourceEngineReady(graphicEngine)) {
		return;
	}
	ObjectTransformGpuData* transformMatrixData =
		graphicEngine->GetConstantBufferData<ObjectTransformGpuData>(transformMatrixBufferHandle);
	transformMatrixData->World = worldMatrix;
	transformMatrixData->WVP = QFE::MATH::Matrix4x4::Multiply(worldMatrix, viewProjectionMatrix);
}

bool QFE::GRAPHIC::CreateVertexBuffer(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, const std::vector<MeshVertexData>& vertexPositions,
	const std::string& meshName, QFE::GRAPHIC::DirectXResourceHandle& outVertexBufferHandle) {
	if (!IsResourceEngineReady(graphicEngine)) {
		return false;
	}

	// 使用機能の取得
	QFE::GRAPHIC::DirectXDevice* directXDevice = graphicEngine->GetDirectXDevice();
	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer = graphicEngine->GetDirectXResourceContainer();

	// バッファを作成
	QFE::GRAPHIC::DirectXResourceHandle handle =
		resourceContainer->CreateBuffer(directXDevice->GetDevice(), vertexPositions.size() * sizeof(MeshVertexData));
	QFE_LOG("VertexBuffer created for mesh: " + meshName + ", size: " + std::to_string(vertexPositions.size() * sizeof(MeshVertexData)) + " bytes");
	// バッファのストライドを設定
	resourceContainer->SetResourceStrideInBytes(handle, sizeof(MeshVertexData));
	// バッファにデータをコピー
	resourceContainer->MapResource(handle);
	MeshVertexData* mappedData = resourceContainer->GetMappedData<MeshVertexData>(handle);
	if (mappedData) {
		memcpy(mappedData, vertexPositions.data(), vertexPositions.size() * sizeof(MeshVertexData));
	}
	resourceContainer->SetResourceName(handle, ConvertString(meshName));
	resourceContainer->SetResourceStrideInBytes(handle, sizeof(MeshVertexData));

	// 成否の確認
	outVertexBufferHandle = handle;
	if (outVertexBufferHandle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
		QFE_LOG("Failed to create vertex buffer for mesh: " + meshName);
		return false;
	}
	return true;
}

bool QFE::GRAPHIC::UpdateVertexBuffer(DirectXResourceContainer& resources, DirectXResourceHandle handle,
	std::span<const MeshVertexData> vertices) {
	if (handle == DirectXResourceHandle::Invalid || vertices.empty()) return false;
	auto* mapped = resources.GetMappedData<MeshVertexData>(handle);
	if (!mapped || resources.GetResourceStrideInBytes(handle) != sizeof(MeshVertexData) ||
		resources.GetResourceSizeInBytes(handle) != vertices.size_bytes()) {
		return false;
	}

	// 頂点数とレイアウトを維持し、登録済みのインデックスとバッファを再利用する。
	std::memcpy(mapped, vertices.data(), vertices.size_bytes());
	return true;
}

bool QFE::GRAPHIC::CreateIndexBuffer(QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, const std::vector<uint32_t>& indices, const std::string& meshName, QFE::GRAPHIC::DirectXResourceHandle& outIndexBufferHandle) {
	if (!IsResourceEngineReady(graphicEngine)) {
		return false;
	}

	// 使用機能の取得
	QFE::GRAPHIC::DirectXDevice* directXDevice = graphicEngine->GetDirectXDevice();
	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer = graphicEngine->GetDirectXResourceContainer();

	// バッファを作成（サイズはインデックス数 * 4 バイト）
	QFE::GRAPHIC::DirectXResourceHandle handle =
		resourceContainer->CreateBuffer(directXDevice->GetDevice(), indices.size() * sizeof(uint32_t));
	QFE_LOG("IndexBuffer created for mesh: " + meshName + ", size: " + std::to_string(indices.size() * sizeof(uint32_t)) + " bytes");

	// インデックスバッファのストライドを設定（uint32_t）
	resourceContainer->SetResourceStrideInBytes(handle, sizeof(uint32_t));

	// バッファにデータをコピー
	resourceContainer->MapResource(handle);
	uint32_t* mappedData = resourceContainer->GetMappedData<uint32_t>(handle);
	if (mappedData) {
		memcpy(mappedData, indices.data(), indices.size() * sizeof(uint32_t));
	}
	resourceContainer->SetResourceName(handle, ConvertString(meshName + "_idx"));
	// 再設定（安全のため）
	resourceContainer->SetResourceStrideInBytes(handle, sizeof(uint32_t));

	// 出力ハンドル設定と成否判定
	outIndexBufferHandle = handle;
	if (outIndexBufferHandle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
		QFE_LOG("Failed to create index buffer for mesh: " + meshName);
		return false;
	}
	return true;
}

bool QFE::GRAPHIC::LoadTextureFromFile(QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, const std::string& filePath, QFE::GRAPHIC::DirectXResourceHandle& outTextureHandle) {
	// エンジンが動いているか確認
	if (!IsResourceEngineReady(graphicEngine)) {
		return false;
	}
	// テクスチャローダーを取得します
	QFE::GRAPHIC::TextureLoader* textureLoader = graphicEngine->GetTextureLoader();

	outTextureHandle = textureLoader->LoadTexture(filePath);
	if (outTextureHandle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
		return false;
	}
	return true;
}
