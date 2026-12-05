#include "DirectXRenderFramework.h"
#include "ComputePostProcess.h"
#include "graphics/dx12/MeshManager.h"
#include <bit>

#include "graphics/D3D12GraphicEngine.h"
#include "graphics/dx12/pipeline/GraphicPipelineManager.h"
#include "graphics/dx12/pipeline/RaytracingPipelineManager.h"
#include "graphics/dx12/pipeline/ComputePipelineManager.h"
#include "graphics/dx12/vram/DirectXResourceAllocator.h"
#include "graphics/dx12/vram/resources/DirectXResourceContainer.h"
#include "graphics/dx12/TextureLoader.h"
#include "graphics/dx12/DirectXDevice.h"
#include "graphics/dx12/command/DirectXCommandManager.h"
#include "graphics/dx12/RenderPass.h"
#include "graphics/dx12/pipeline/rtpso/RaytracingAccelerationStructure.h"
#include "graphics/dx12/Fence.h"

#include "graphics/dx12/pipeline/rtpso/TLAS.h"

#include "core/math/transform/Transform.h"
#include "resources/shaders/shaderStructs/hlslTypeToCpp.h"

#include "DirectXResourceFramework.h"

namespace {
	[[nodiscard]] QFE::GRAPHIC::D3D12GraphicEngine* ResolveD3D12GraphicEngine(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine) {
		auto* d3d12GraphicEngine =
			dynamic_cast<QFE::GRAPHIC::D3D12GraphicEngine*>(graphicEngine);
		if (d3d12GraphicEngine == nullptr || !d3d12GraphicEngine->IsCoreSystemAvailable()) {
			QFE_LOG("A DirectX 12 graphic engine with an initialized core system is required.");
			return nullptr;
		}
		return d3d12GraphicEngine;
	}

	[[nodiscard]] bool ResourceMatchesViewType(
		QFE::GRAPHIC::DirectXResourceContainer* resourceContainer,
		QFE::GRAPHIC::DirectXResourceHandle resource,
		QFE::GRAPHIC::ViewTypeFlags viewType) {
		if (viewType == QFE::GRAPHIC::ViewTypeFlags::ConstantBufferView) {
			// ルートCBVはディスクリプタを持たずGPU仮想アドレスでバインドされる。
			return !resourceContainer->HasResourceType(
				resource, QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView) &&
				!resourceContainer->HasResourceType(
					resource, QFE::GRAPHIC::ViewTypeFlags::UnorderedAccessView);
		}
		return resourceContainer->HasResourceType(resource, viewType);
	}

	[[nodiscard]] bool OrderResourcesForRootSignature(
		QFE::GRAPHIC::DirectXResourceContainer* resourceContainer,
		const std::vector<QFE::GRAPHIC::DirectXResourceHandle>& resources,
		const std::vector<QFE::GRAPHIC::ViewTypeFlags>& expectedViewTypes,
		std::vector<QFE::GRAPHIC::DirectXResourceHandle>& orderedResources) {
		if (resourceContainer == nullptr || resources.size() != expectedViewTypes.size()) {
			return false;
		}
		orderedResources.assign(resources.size(), QFE::GRAPHIC::DirectXResourceHandle::Invalid);
		std::vector<bool> used(resources.size(), false);
		for (std::size_t rootIndex = 0; rootIndex < expectedViewTypes.size(); ++rootIndex) {
			for (std::size_t resourceIndex = 0; resourceIndex < resources.size(); ++resourceIndex) {
				if (!used[resourceIndex] && ResourceMatchesViewType(
					resourceContainer, resources[resourceIndex], expectedViewTypes[rootIndex])) {
					orderedResources[rootIndex] = resources[resourceIndex];
					used[resourceIndex] = true;
					break;
				}
			}
			if (orderedResources[rootIndex] == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
				return false;
			}
		}
		return true;
	}

	[[nodiscard]] bool DispatchBuiltInLinearToSrgb(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		QFE::GRAPHIC::DirectXResourceHandle uavHandle) {
		auto* d3d12GraphicEngine = ResolveD3D12GraphicEngine(graphicEngine);
		if (d3d12GraphicEngine == nullptr ||
			!d3d12GraphicEngine->AreBuiltInComputePipelineStateObjectsAvailable()) {
			QFE_LOG("The built-in compute pipeline state objects are not available.");
			return false;
		}

		const QFE::GRAPHIC::ComputePSOHandle linearToSrgbPsoHandle =
			d3d12GraphicEngine->GetComputePipelineManager()->GetBuiltInComputePSOHandle(
				QFE::GRAPHIC::BuiltInComputePSOType::LinearToSRGB);
		// 色変換は1画素内で完結するため、レイトレーシングの出力をその場で更新する。
		return QFE::GRAPHIC::ComputePostProcess(*graphicEngine).ExecuteInPlace(
			linearToSrgbPsoHandle, uavHandle);
	}
}

bool QFE::GRAPHIC::CreateShaderPair(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine, const std::string& vsDirName, const std::string& psDirName, const std::string& vsFileName, const std::string& psFileName, QFE::GRAPHIC::ShaderPairHandle& outShaderPairHandle) {
	// シェーダーペア生成の設定
	QFE::GRAPHIC::ShaderPairElement shaderPairElement;
	shaderPairElement.vsDirName = vsDirName;
	shaderPairElement.psDirName = psDirName;
	shaderPairElement.vsFileName = vsFileName;
	shaderPairElement.psFileName = psFileName;

	// シェーダーペアを生成
	QFE::GRAPHIC::GraphicPipelineManager* pipelineManager = ResolveD3D12GraphicEngine(graphicEngine)->GetGraphicPipelineManager();
	QFE::GRAPHIC::ShaderPairHandle shaderPairHandle = pipelineManager->GenerateShaderPair(shaderPairElement);
	outShaderPairHandle = shaderPairHandle;

	// シェーダーペアの生成に成功したかを返す
	return outShaderPairHandle != QFE::GRAPHIC::ShaderPairHandle::Invalid;
}

bool QFE::GRAPHIC::CreateGraphicPSO(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine, const QFE::GRAPHIC::ShaderPairHandle& shaderPairHandle,
	const QFE::GRAPHIC::RasterizerType& rasterizerType, const QFE::GRAPHIC::BlendMode& blendMode,
	const QFE::GRAPHIC::DepthStencilDescType& depthStencilDescType, QFE::GRAPHIC::PSOHandle& outPSOHandle) {
	return CreateGraphicPSO(
		graphicEngine, shaderPairHandle, rasterizerType, blendMode, depthStencilDescType,
		DXGI_FORMAT_R16G16B16A16_FLOAT, outPSOHandle);
}

bool QFE::GRAPHIC::CreateGraphicPSO(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine, const QFE::GRAPHIC::ShaderPairHandle& shaderPairHandle,
	const QFE::GRAPHIC::RasterizerType& rasterizerType, const QFE::GRAPHIC::BlendMode& blendMode,
	const QFE::GRAPHIC::DepthStencilDescType& depthStencilDescType, DXGI_FORMAT renderTargetFormat,
	QFE::GRAPHIC::PSOHandle& outPSOHandle) {

	// 使用するパイプラインマネージャを取得
	QFE::GRAPHIC::GraphicPipelineManager* pipelineManager = ResolveD3D12GraphicEngine(graphicEngine)->GetGraphicPipelineManager();
	// パイプラインステートオブジェクトを生成
	QFE::GRAPHIC::PSOHandle psoHandle = pipelineManager->GeneratePipelineStateObject(
		ResolveD3D12GraphicEngine(graphicEngine)->GetDirectXDevice()->GetDevice(),
		shaderPairHandle,
		blendMode,
		rasterizerType,
		depthStencilDescType,
		renderTargetFormat
	);
	// 生成したPSOハンドルを出力引数に設定
	outPSOHandle = psoHandle;
	if (psoHandle == QFE::GRAPHIC::PSOHandle::Invalid) {
		QFE_LOG("Failed to create PSO.");
		return false;
	}
	return true;
}

bool QFE::GRAPHIC::GetGraphicPSORootParameterTypeList(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine, const QFE::GRAPHIC::PSOHandle& psoHandle,
	std::vector<D3D12_ROOT_PARAMETER_TYPE>& outRootParameterTypeList) {


	// 使用するパイプラインマネージャを取得
	QFE::GRAPHIC::GraphicPipelineManager* pipelineManager = ResolveD3D12GraphicEngine(graphicEngine)->GetGraphicPipelineManager();

	// PSOハンドルからルートパラメータのタイプを取得
	outRootParameterTypeList = pipelineManager->GetRootParameterTypes(psoHandle);
	// 成否の確認
	if (outRootParameterTypeList.empty()) {
		QFE_LOG("Failed to get root parameter type list.");
		return false;
	}
	return true;
}

bool QFE::GRAPHIC::CreateComputePSO(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine,
	const std::string& csDirPath,
	const std::string& csFileName,
	QFE::GRAPHIC::ComputePSOHandle& outPSOHandle) {

	outPSOHandle = QFE::GRAPHIC::ComputePSOHandle::Invalid;
	auto* d3d12GraphicEngine = ResolveD3D12GraphicEngine(graphicEngine);
	if (d3d12GraphicEngine == nullptr || !d3d12GraphicEngine->IsComputePipelineAvailable()) {
		QFE_LOG("The compute pipeline is not available.");
		return false;
	}

	QFE::GRAPHIC::ComputePipelineManager* computePipelineManager =
		d3d12GraphicEngine->GetComputePipelineManager();
	if (computePipelineManager == nullptr) {
		QFE_LOG("Failed to get the compute pipeline manager.");
		return false;
	}

	outPSOHandle = computePipelineManager->GenerateComputePipelineStateObject(
		csDirPath, csFileName);
	if (outPSOHandle == QFE::GRAPHIC::ComputePSOHandle::Invalid) {
		QFE_LOG("Failed to create compute PSO.");
		return false;
	}
	return true;
}

bool QFE::GRAPHIC::DispatchComputePSO(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine,
	const QFE::GRAPHIC::ComputePSOHandle& psoHandle,
	const QFE::GRAPHIC::DirectXResourceHandle& uavHandle) {

	auto* d3d12GraphicEngine = ResolveD3D12GraphicEngine(graphicEngine);
	if (d3d12GraphicEngine == nullptr || !d3d12GraphicEngine->IsComputePipelineAvailable()) {
		QFE_LOG("The compute pipeline is not available.");
		return false;
	}
	if (psoHandle == QFE::GRAPHIC::ComputePSOHandle::Invalid ||
		uavHandle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
		QFE_LOG("A valid compute PSO and UAV resource are required.");
		return false;
	}

	QFE::GRAPHIC::ComputePipelineManager* computePipelineManager =
		d3d12GraphicEngine->GetComputePipelineManager();
	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer =
		d3d12GraphicEngine->GetDirectXResourceContainer();
	QFE::GRAPHIC::DirectXCommandManager* commandManager =
		d3d12GraphicEngine->GetDirectXCommandManager();
	if (computePipelineManager == nullptr || resourceContainer == nullptr || commandManager == nullptr) {
		QFE_LOG("Required compute pipeline systems are not available.");
		return false;
	}
	if (!resourceContainer->HasResourceType(
		uavHandle, QFE::GRAPHIC::ViewTypeFlags::UnorderedAccessView)) {
		QFE_LOG("The compute target does not have an unordered access view.");
		return false;
	}

	const std::vector<D3D12_ROOT_PARAMETER_TYPE> rootParameterTypes =
		computePipelineManager->GetRootParameterTypes(psoHandle);
	if (rootParameterTypes.size() != 1 ||
		rootParameterTypes[0] != D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE) {
		QFE_LOG("DispatchComputePSO requires a compute shader with exactly one UAV descriptor table.");
		return false;
	}

	UINT threadGroupSizeX = 0;
	UINT threadGroupSizeY = 0;
	UINT threadGroupSizeZ = 0;
	if (!computePipelineManager->GetThreadGroupSize(
		psoHandle, threadGroupSizeX, threadGroupSizeY, threadGroupSizeZ) ||
		threadGroupSizeX == 0 || threadGroupSizeY == 0 || threadGroupSizeZ == 0) {
		QFE_LOG("Failed to get a valid compute shader thread group size.");
		return false;
	}

	const UINT resourceWidth = resourceContainer->GetResourceWidth(uavHandle);
	const UINT resourceHeight = resourceContainer->GetResourceHeight(uavHandle);
	if (resourceWidth == 0 || resourceHeight == 0) {
		QFE_LOG("The compute target has an invalid size.");
		return false;
	}

	ID3D12PipelineState* pipelineState = computePipelineManager->GetPipelineState(psoHandle);
	ID3D12RootSignature* rootSignature = computePipelineManager->GetRootSignature(psoHandle);
	if (pipelineState == nullptr || rootSignature == nullptr) {
		QFE_LOG("Failed to resolve the compute pipeline state.");
		return false;
	}

	ID3D12GraphicsCommandList* commandList =
		commandManager->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT);
	if (commandList == nullptr) {
		QFE_LOG("Failed to get the direct command list for compute dispatch.");
		return false;
	}

	resourceContainer->TransitionResource(
		uavHandle, commandList, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);

	// 直前のレイトレーシングやコンピュートによるUAV書き込みを、このdispatchより前に完了させる。
	D3D12_RESOURCE_BARRIER uavBarrier{};
	uavBarrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
	uavBarrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	uavBarrier.UAV.pResource = resourceContainer->GetResource(uavHandle);
	commandList->ResourceBarrier(1, &uavBarrier);

	commandList->SetPipelineState(pipelineState);
	commandList->SetComputeRootSignature(rootSignature);
	commandList->SetComputeRootDescriptorTable(
		0,
		resourceContainer->GetDescriptorHandleGPU(
			uavHandle, QFE::GRAPHIC::ViewTypeFlags::UnorderedAccessView));

	const UINT dispatchX =
		resourceWidth / threadGroupSizeX + static_cast<UINT>(resourceWidth % threadGroupSizeX != 0);
	const UINT dispatchY =
		resourceHeight / threadGroupSizeY + static_cast<UINT>(resourceHeight % threadGroupSizeY != 0);
	commandList->Dispatch(dispatchX, dispatchY, 1);

	// このdispatchによるUAV書き込みを、後続のCopyResourceや別パイプラインから確実に参照できるようにする。
	commandList->ResourceBarrier(1, &uavBarrier);
	return true;
}

bool QFE::GRAPHIC::DispatchComputePSO(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine,
	const QFE::GRAPHIC::ComputePSOHandle& psoHandle,
	const std::vector<QFE::GRAPHIC::DirectXResourceHandle>& rootResources,
	const std::vector<QFE::GRAPHIC::ViewTypeFlags>& resourceViewTypes,
	uint32_t workItemCountX,
	uint32_t workItemCountY,
	uint32_t workItemCountZ) {
	auto* d3d12GraphicEngine = ResolveD3D12GraphicEngine(graphicEngine);
	if (d3d12GraphicEngine == nullptr || !d3d12GraphicEngine->IsComputePipelineAvailable() ||
		psoHandle == QFE::GRAPHIC::ComputePSOHandle::Invalid ||
		rootResources.size() != resourceViewTypes.size() ||
		workItemCountX == 0 || workItemCountY == 0 || workItemCountZ == 0) {
		return false;
	}

	QFE::GRAPHIC::ComputePipelineManager* computePipelineManager =
		d3d12GraphicEngine->GetComputePipelineManager();
	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer =
		d3d12GraphicEngine->GetDirectXResourceContainer();
	QFE::GRAPHIC::DirectXCommandManager* commandManager =
		d3d12GraphicEngine->GetDirectXCommandManager();
	if (computePipelineManager == nullptr || resourceContainer == nullptr || commandManager == nullptr) {
		return false;
	}

	const std::vector<D3D12_ROOT_PARAMETER_TYPE> rootParameterTypes =
		computePipelineManager->GetRootParameterTypes(psoHandle);
	const std::vector<QFE::GRAPHIC::ViewTypeFlags> expectedViewTypes =
		computePipelineManager->GetRootParameterViewTypes(psoHandle);
	if (rootParameterTypes.size() != rootResources.size() ||
		expectedViewTypes.size() != rootResources.size()) {
		QFE_LOG("Compute root parameter and resource counts do not match.");
		return false;
	}

	std::vector<QFE::GRAPHIC::DirectXResourceHandle> orderedResources(
		rootResources.size(), QFE::GRAPHIC::DirectXResourceHandle::Invalid);
	std::vector<QFE::GRAPHIC::ViewTypeFlags> orderedViewTypes(rootResources.size());
	std::vector<bool> usedResources(rootResources.size(), false);
	for (std::size_t rootIndex = 0; rootIndex < expectedViewTypes.size(); ++rootIndex) {
		for (std::size_t resourceIndex = 0; resourceIndex < resourceViewTypes.size(); ++resourceIndex) {
			if (!usedResources[resourceIndex] &&
				resourceViewTypes[resourceIndex] == expectedViewTypes[rootIndex]) {
				orderedResources[rootIndex] = rootResources[resourceIndex];
				orderedViewTypes[rootIndex] = resourceViewTypes[resourceIndex];
				usedResources[resourceIndex] = true;
				break;
			}
		}
		if (orderedResources[rootIndex] == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
			QFE_LOG("A compute resource does not match the reflected root parameter view type.");
			return false;
		}
	}

	UINT threadGroupSizeX = 0;
	UINT threadGroupSizeY = 0;
	UINT threadGroupSizeZ = 0;
	if (!computePipelineManager->GetThreadGroupSize(
		psoHandle, threadGroupSizeX, threadGroupSizeY, threadGroupSizeZ) ||
		threadGroupSizeX == 0 || threadGroupSizeY == 0 || threadGroupSizeZ == 0) {
		return false;
	}

	ID3D12GraphicsCommandList* commandList =
		commandManager->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT);
	ID3D12PipelineState* pipelineState = computePipelineManager->GetPipelineState(psoHandle);
	ID3D12RootSignature* rootSignature = computePipelineManager->GetRootSignature(psoHandle);
	if (commandList == nullptr || pipelineState == nullptr || rootSignature == nullptr) {
		return false;
	}

	std::vector<D3D12_RESOURCE_BARRIER> uavBarriers;
	for (std::size_t index = 0; index < orderedResources.size(); ++index) {
		const QFE::GRAPHIC::DirectXResourceHandle resource = orderedResources[index];
		const QFE::GRAPHIC::ViewTypeFlags viewType = orderedViewTypes[index];
		if (resource == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
			return false;
		}
		if (viewType == QFE::GRAPHIC::ViewTypeFlags::UnorderedAccessView) {
			if (!resourceContainer->HasResourceType(resource, viewType)) {
				return false;
			}
			resourceContainer->TransitionResource(
				resource, commandList, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
			D3D12_RESOURCE_BARRIER barrier{};
			barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
			barrier.UAV.pResource = resourceContainer->GetResource(resource);
			uavBarriers.push_back(barrier);
		} else if (viewType == QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView) {
			if (!resourceContainer->HasResourceType(resource, viewType)) {
				return false;
			}
			resourceContainer->TransitionResource(
				resource, commandList, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
		}
	}

	if (!uavBarriers.empty()) {
		commandList->ResourceBarrier(static_cast<UINT>(uavBarriers.size()), uavBarriers.data());
	}
	commandList->SetPipelineState(pipelineState);
	commandList->SetComputeRootSignature(rootSignature);

	for (std::size_t index = 0; index < orderedResources.size(); ++index) {
		const UINT rootIndex = static_cast<UINT>(index);
		const auto rootType = rootParameterTypes[index];
		if (rootType == D3D12_ROOT_PARAMETER_TYPE_CBV) {
			commandList->SetComputeRootConstantBufferView(
				rootIndex, resourceContainer->GetGpuVirtualAddress(orderedResources[index]));
		} else if (rootType == D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE) {
			commandList->SetComputeRootDescriptorTable(
				rootIndex,
				resourceContainer->GetDescriptorHandleGPU(
					orderedResources[index], orderedViewTypes[index]));
		} else if (rootType == D3D12_ROOT_PARAMETER_TYPE_SRV) {
			commandList->SetComputeRootShaderResourceView(
				rootIndex, resourceContainer->GetGpuVirtualAddress(orderedResources[index]));
		} else if (rootType == D3D12_ROOT_PARAMETER_TYPE_UAV) {
			commandList->SetComputeRootUnorderedAccessView(
				rootIndex, resourceContainer->GetGpuVirtualAddress(orderedResources[index]));
		} else {
			return false;
		}
	}

	const UINT dispatchX = (workItemCountX + threadGroupSizeX - 1) / threadGroupSizeX;
	const UINT dispatchY = (workItemCountY + threadGroupSizeY - 1) / threadGroupSizeY;
	const UINT dispatchZ = (workItemCountZ + threadGroupSizeZ - 1) / threadGroupSizeZ;
	commandList->Dispatch(dispatchX, dispatchY, dispatchZ);
	if (!uavBarriers.empty()) {
		commandList->ResourceBarrier(static_cast<UINT>(uavBarriers.size()), uavBarriers.data());
	}
	return true;
}

bool QFE::GRAPHIC::CreateRayTracingPSO(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine, QFE::GRAPHIC::RTPSOHandle& outPSOHandle,
	const std::string& dirPath, const std::string& rgsFileName) {

	// 使用するレイトレーシングパイプラインマネージャを取得
	QFE::GRAPHIC::RaytracingPipelineManager* rayTracingPipelineManager_ = ResolveD3D12GraphicEngine(graphicEngine)->GetRayTracingPipelineManager();
	// レイトレーシングパイプラインステートオブジェクトを生成
	outPSOHandle = rayTracingPipelineManager_->CreateRaytracingPipelineStateObject(ConvertString(dirPath + rgsFileName), L"lib_6_3");
	// 成否の確認
	if (outPSOHandle == QFE::GRAPHIC::RTPSOHandle::Invalid) {
		QFE_LOG("Failed to create ray tracing PSO.");
		return false;
	}
	return true;
}

bool QFE::GRAPHIC::CreateOffScreenRenderTarget(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine,
	QFE::GRAPHIC::RenderTargetHandle& outRenderTargetHandle,
	uint32_t width, uint32_t height, DXGI_FORMAT format) {

	// 使用するレンダーパスを取得
	QFE::GRAPHIC::RenderPass* renderPass = ResolveD3D12GraphicEngine(graphicEngine)->GetRenderPass();
	outRenderTargetHandle = renderPass->CreateOffscreenRenderTarget(width, height, format);
	// 成否の確認
	if (outRenderTargetHandle == QFE::GRAPHIC::RenderTargetHandle::Invalid) {
		QFE_LOG("Failed to create offscreen render target.");
		return false;
	}
	return true;
}

bool QFE::GRAPHIC::CreateEditorSceneTexture(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine,
	QFE::GRAPHIC::RenderTargetHandle& outRenderTargetHandle,
	QFE::GRAPHIC::DirectXResourceHandle& outResourceHandle,
	uintptr_t& outGuiTextureId,
	uint32_t width,
	uint32_t height) {
	auto* d3d12GraphicEngine = ResolveD3D12GraphicEngine(graphicEngine);
	if (d3d12GraphicEngine == nullptr) {
		return false;
	}
	if (!QFE::GRAPHIC::CreateOffScreenRenderTarget(
		graphicEngine, outRenderTargetHandle, width, height,
		DXGI_FORMAT_R8G8B8A8_UNORM)) {
		return false;
	}
	if (!QFE::GRAPHIC::GetRenderResourceHandle(
		graphicEngine, outRenderTargetHandle, outResourceHandle)) {
		return false;
	}
	if (!QFE::GRAPHIC::TransitionResourceToState(
		graphicEngine, outResourceHandle,
		D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE)) {
		return false;
	}

	const D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle =
		d3d12GraphicEngine->GetDirectXResourceContainer()->GetDescriptorHandleGPU(
			outResourceHandle, D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE);
	outGuiTextureId = static_cast<uintptr_t>(gpuHandle.ptr);
	return true;
}

bool QFE::GRAPHIC::CreateViewport(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine, QFE::GRAPHIC::ViewPortHandle& outViewportHandle, uint32_t width, uint32_t height) {

	// ビューポートコンテナを取得
	QFE::UniqueContainer<D3D12_VIEWPORT>& viewports_ = ResolveD3D12GraphicEngine(graphicEngine)->GetViewports();
	// ビューポートを作成
	D3D12_VIEWPORT viewport{};
	viewport.TopLeftX = 0.0f;
	viewport.TopLeftY = 0.0f;
	viewport.Width = static_cast<float>(width);
	viewport.Height = static_cast<float>(height);
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;
	// ビューポートをコンテナに追加し、ハンドルを取得
	uint32_t handle = viewports_.Add(std::to_string(width) + "x" + std::to_string(height), viewport);
	outViewportHandle = static_cast<QFE::GRAPHIC::ViewPortHandle>(handle);
	// 成否の確認
	if (outViewportHandle == QFE::GRAPHIC::ViewPortHandle::Invalid) {
		QFE_LOG("Failed to create viewport.");
		return false;
	}
	return true;
}

bool QFE::GRAPHIC::CreateScissorRect(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine, QFE::GRAPHIC::ScissorRectHandle& outScissorRectHandle,
	int32_t left, int32_t top, int32_t right, int32_t bottom) {

	// シザリング矩形コンテナを取得
	QFE::UniqueContainer<D3D12_RECT>& scissorRects_ = ResolveD3D12GraphicEngine(graphicEngine)->GetScissorRects();
	// シザリング矩形を作成
	D3D12_RECT scissorRect{};
	scissorRect.left = left;
	scissorRect.top = top;
	scissorRect.right = right;
	scissorRect.bottom = bottom;
	// シザリング矩形をコンテナに追加し、ハンドルを取得
	uint32_t handle = scissorRects_.Add(std::to_string(left) + "_" + std::to_string(top) + "_" + std::to_string(right) + "_" + std::to_string(bottom), scissorRect);
	outScissorRectHandle = static_cast<QFE::GRAPHIC::ScissorRectHandle>(handle);
	// 成否の確認
	if (outScissorRectHandle == QFE::GRAPHIC::ScissorRectHandle::Invalid) {
		QFE_LOG("Failed to create scissor rect.");
		return false;
	}
	return true;
}


bool QFE::GRAPHIC::SetRenderTarget(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine, const QFE::GRAPHIC::DirectXResourceHandle& depthStencilBufferHandle,
	const std::vector<QFE::GRAPHIC::RenderTargetHandle>& renderTargets) {

	// 使用機能の取得
	QFE::GRAPHIC::RenderPass* renderPass = ResolveD3D12GraphicEngine(graphicEngine)->GetRenderPass();
	QFE::GRAPHIC::DirectXCommandManager* commandManager = ResolveD3D12GraphicEngine(graphicEngine)->GetDirectXCommandManager();

	// レンダーターゲットを設定
	// TODO: ここでレンダーターゲットを設定する際に、レンダーターゲットの数が0の場合は深度ステンシルバッファのみを設定するようにする必要がある
	// TODO: 成否の確認を行う必要がある
	renderPass->SetRenderTarget(
		commandManager->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT), depthStencilBufferHandle, renderTargets);

	return true;
}

bool QFE::GRAPHIC::SetRenderTarget(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine,
	const std::vector<QFE::GRAPHIC::RenderTargetHandle>& renderTargets) {
	QFE::GRAPHIC::D3D12GraphicEngine* d3d12GraphicEngine =
		ResolveD3D12GraphicEngine(graphicEngine);
	if (d3d12GraphicEngine == nullptr || renderTargets.empty()) {
		return false;
	}

	QFE::GRAPHIC::RenderPass* renderPass =
		d3d12GraphicEngine->GetRenderPass();
	QFE::GRAPHIC::DirectXCommandManager* commandManager =
		d3d12GraphicEngine->GetDirectXCommandManager();
	if (renderPass == nullptr || commandManager == nullptr) {
		return false;
	}

	renderPass->SetRenderTarget(
		commandManager->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT),
		renderTargets);
	return true;
}

bool QFE::GRAPHIC::DrawGraphicPSO(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine, const QFE::GRAPHIC::PSOHandle& psoHandle,
	const QFE::GRAPHIC::ViewPortHandle& viewportHandle, const QFE::GRAPHIC::ScissorRectHandle& scissorRectHandle,
	const QFE::GRAPHIC::DirectXResourceHandle& vertexBufferHandle, const std::vector<QFE::GRAPHIC::DirectXResourceHandle>& rootResources,
	const std::vector<QFE::GRAPHIC::RenderTargetHandle>& renderTargets,
	uint32_t instanceCount, uint32_t startInstanceLocation) {

	// 使用機能の取得
	QFE::GRAPHIC::DirectXCommandManager* commandManager = ResolveD3D12GraphicEngine(graphicEngine)->GetDirectXCommandManager();
	QFE::GRAPHIC::RenderPass* renderPass = ResolveD3D12GraphicEngine(graphicEngine)->GetRenderPass();
	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer = ResolveD3D12GraphicEngine(graphicEngine)->GetDirectXResourceContainer();
	QFE::GRAPHIC::GraphicPipelineManager* graphicPipelineManager = ResolveD3D12GraphicEngine(graphicEngine)->GetGraphicPipelineManager();
	QFE::UniqueContainer<D3D12_VIEWPORT>& viewports = ResolveD3D12GraphicEngine(graphicEngine)->GetViewports();
	QFE::UniqueContainer<D3D12_RECT>& scissorRects = ResolveD3D12GraphicEngine(graphicEngine)->GetScissorRects();

	QFE::GRAPHIC::DirectXResourceHandle depthStencilBufferHandle = ResolveD3D12GraphicEngine(graphicEngine)->GetDepthStencilBufferHandle();

	ID3D12GraphicsCommandList* commandList = commandManager->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT);

	// 描画先の状態遷移は RenderPass に任せる。SwapChain は通常のリソースハンドルを持たない。
	renderPass->SetRenderTarget(
		commandList, depthStencilBufferHandle, renderTargets);

	commandList->RSSetViewports(1, viewports.GetData(static_cast<uint32_t>(viewportHandle)));
	commandList->RSSetScissorRects(1, scissorRects.GetData(static_cast<uint32_t>(scissorRectHandle)));

	commandList->SetPipelineState(graphicPipelineManager->GetPipelineState(psoHandle));
	commandList->SetGraphicsRootSignature(graphicPipelineManager->GetRootSignature(psoHandle));

	commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	D3D12_VERTEX_BUFFER_VIEW vertexBufferView = resourceContainer->GetVertexBufferView(vertexBufferHandle);
	commandList->IASetVertexBuffers(0, 1, &vertexBufferView);

	std::vector<D3D12_ROOT_PARAMETER_TYPE> rootParameterTypes = graphicPipelineManager->GetRootParameterTypes(psoHandle);
	const std::vector<QFE::GRAPHIC::ViewTypeFlags> rootParameterViewTypes =
		graphicPipelineManager->GetRootParameterViewTypes(psoHandle);
	if (rootParameterTypes.size() != rootResources.size() ||
		rootParameterViewTypes.size() != rootResources.size()) {
		// PSOのルートパラメータの数と渡されたリソースの数が異なる場合はエラー
		assert(false);
		return false;
	}
	std::vector<QFE::GRAPHIC::DirectXResourceHandle> orderedResources;
	if (!OrderResourcesForRootSignature(
		resourceContainer, rootResources, rootParameterViewTypes, orderedResources)) {
		QFE_LOG("A graphic resource does not match the reflected root parameter view type.");
		return false;
	}

	for (std::size_t i = 0; i < rootParameterTypes.size(); ++i) {
		D3D12_ROOT_PARAMETER_TYPE rootParameterType = rootParameterTypes[i];

		switch (rootParameterType) {
		case D3D12_ROOT_PARAMETER_TYPE_CBV: {
			D3D12_GPU_VIRTUAL_ADDRESS gpuHandle = resourceContainer->GetGpuVirtualAddress(orderedResources[i]);
			commandList->SetGraphicsRootConstantBufferView(static_cast<UINT>(i), gpuHandle);
			break;
		}
		case D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE: {
			D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle = resourceContainer->GetDescriptorHandleGPU(
				orderedResources[i], rootParameterViewTypes[i]);
			commandList->SetGraphicsRootDescriptorTable(static_cast<UINT>(i), gpuHandle);
			break;
		}
		case D3D12_ROOT_PARAMETER_TYPE_SRV: {
			commandList->SetGraphicsRootShaderResourceView(
				static_cast<UINT>(i), resourceContainer->GetGpuVirtualAddress(orderedResources[i]));
			break;
		}
		case D3D12_ROOT_PARAMETER_TYPE_UAV: {
			commandList->SetGraphicsRootUnorderedAccessView(
				static_cast<UINT>(i), resourceContainer->GetGpuVirtualAddress(orderedResources[i]));
			break;
		}
		case D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS:
			assert(false);
			break;
		default:
			assert(false);
			break;
		}
	}

	size_t vertexCount = 0;
	if (!GetResourceArraySize(graphicEngine, vertexBufferHandle, vertexCount)) {
		assert(false);
		return false;
	}
	UINT vertexCountUINT = static_cast<UINT>(vertexCount);
	commandList->DrawInstanced(vertexCountUINT, instanceCount, 0, startInstanceLocation);
	return true;
}

bool QFE::GRAPHIC::DrawGraphicPSO(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine, const QFE::GRAPHIC::PSOHandle& psoHandle,
	const QFE::GRAPHIC::ViewPortHandle& viewportHandle, const QFE::GRAPHIC::ScissorRectHandle& scissorRectHandle,
	const QFE::GRAPHIC::DirectXResourceHandle& vertexBufferHandle, const std::vector<QFE::GRAPHIC::DirectXResourceHandle>& rootResources,
	const std::vector<QFE::GRAPHIC::RenderTargetHandle>& renderTargets, const std::vector<D3D12_ROOT_PARAMETER_TYPE>& rootParameterTypes) {


	// 使用機能の取得
	QFE::GRAPHIC::DirectXCommandManager* commandManager = ResolveD3D12GraphicEngine(graphicEngine)->GetDirectXCommandManager();
	QFE::GRAPHIC::RenderPass* renderPass = ResolveD3D12GraphicEngine(graphicEngine)->GetRenderPass();
	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer = ResolveD3D12GraphicEngine(graphicEngine)->GetDirectXResourceContainer();
	QFE::GRAPHIC::GraphicPipelineManager* graphicPipelineManager = ResolveD3D12GraphicEngine(graphicEngine)->GetGraphicPipelineManager();
	QFE::UniqueContainer<D3D12_VIEWPORT>& viewports = ResolveD3D12GraphicEngine(graphicEngine)->GetViewports();
	QFE::UniqueContainer<D3D12_RECT>& scissorRects = ResolveD3D12GraphicEngine(graphicEngine)->GetScissorRects();

	QFE::GRAPHIC::DirectXResourceHandle depthStencilBufferHandle = ResolveD3D12GraphicEngine(graphicEngine)->GetDepthStencilBufferHandle();

	ID3D12GraphicsCommandList* commandList = commandManager->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT);

	// SwapChain とオフスクリーンの違いは RenderPass が処理する。
	renderPass->SetRenderTarget(
		commandList, depthStencilBufferHandle, renderTargets);

	commandList->RSSetViewports(1, viewports.GetData(static_cast<uint32_t>(viewportHandle)));
	commandList->RSSetScissorRects(1, scissorRects.GetData(static_cast<uint32_t>(scissorRectHandle)));

	commandList->SetPipelineState(graphicPipelineManager->GetPipelineState(psoHandle));
	commandList->SetGraphicsRootSignature(graphicPipelineManager->GetRootSignature(psoHandle));

	commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	D3D12_VERTEX_BUFFER_VIEW vertexBufferView = resourceContainer->GetVertexBufferView(vertexBufferHandle);
	commandList->IASetVertexBuffers(0, 1, &vertexBufferView);

	for (std::size_t i = 0; i < rootParameterTypes.size(); ++i) {
		D3D12_ROOT_PARAMETER_TYPE rootParameterType = rootParameterTypes[i];

		switch (rootParameterType) {
		case D3D12_ROOT_PARAMETER_TYPE_CBV: {
			D3D12_GPU_VIRTUAL_ADDRESS gpuHandle = resourceContainer->GetGpuVirtualAddress(rootResources[i]);
			commandList->SetGraphicsRootConstantBufferView(static_cast<UINT>(i), gpuHandle);
			break;
		}
		case D3D12_ROOT_PARAMETER_TYPE_SRV:
		case D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE: {
			D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle = resourceContainer->GetDescriptorHandleGPU(rootResources[i], rootParameterType);
			commandList->SetGraphicsRootDescriptorTable(static_cast<UINT>(i), gpuHandle);
			break;
		}
		case D3D12_ROOT_PARAMETER_TYPE_UAV: {
			D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle = resourceContainer->GetDescriptorHandleGPU(rootResources[i], rootParameterType);
			commandList->SetGraphicsRootUnorderedAccessView(static_cast<UINT>(i), gpuHandle.ptr);
			break;
		}
		case D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS:
			assert(false);
			break;
		default:
			assert(false);
			break;
		}
	}

	size_t vertexCount = 0;
	if (!GetResourceArraySize(graphicEngine, vertexBufferHandle, vertexCount)) {
		assert(false);
		return false;
	}
	UINT vertexCountUINT = static_cast<UINT>(vertexCount);
	commandList->DrawInstanced(vertexCountUINT, 1, 0, 0);
	return true;
}

bool QFE::GRAPHIC::DrawGraphicPSO(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine, const QFE::GRAPHIC::PSOHandle& psoHandle,
	const QFE::GRAPHIC::ViewPortHandle& viewportHandle, const QFE::GRAPHIC::ScissorRectHandle& scissorRectHandle,
	const QFE::GRAPHIC::DirectXResourceHandle& vertexBufferHandle, const QFE::GRAPHIC::DirectXResourceHandle& indexBufferHandle,
	const std::vector<QFE::GRAPHIC::DirectXResourceHandle>& rootResources, const std::vector<QFE::GRAPHIC::RenderTargetHandle>& renderTargets,
	const std::vector<D3D12_ROOT_PARAMETER_TYPE>& rootParameterTypes, DirectXResourceHandle depthTarget) {

	// 使用機能の取得
	QFE::GRAPHIC::DirectXCommandManager* commandManager = ResolveD3D12GraphicEngine(graphicEngine)->GetDirectXCommandManager();
	QFE::GRAPHIC::RenderPass* renderPass = ResolveD3D12GraphicEngine(graphicEngine)->GetRenderPass();
	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer = ResolveD3D12GraphicEngine(graphicEngine)->GetDirectXResourceContainer();
	QFE::GRAPHIC::GraphicPipelineManager* graphicPipelineManager = ResolveD3D12GraphicEngine(graphicEngine)->GetGraphicPipelineManager();
	QFE::UniqueContainer<D3D12_VIEWPORT>& viewports = ResolveD3D12GraphicEngine(graphicEngine)->GetViewports();
	QFE::UniqueContainer<D3D12_RECT>& scissorRects = ResolveD3D12GraphicEngine(graphicEngine)->GetScissorRects();

	// シャドウマップは画面用の深度とは別のテクスチャに描く。
	const auto depthStencilBufferHandle = depthTarget != DirectXResourceHandle::Invalid
		? depthTarget : ResolveD3D12GraphicEngine(graphicEngine)->GetDepthStencilBufferHandle();

	ID3D12GraphicsCommandList* commandList = commandManager->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT);

	// SwapChain とオフスクリーンの違いは RenderPass が処理する。
	renderPass->SetRenderTarget(
		commandList, depthStencilBufferHandle, renderTargets);

	commandList->RSSetViewports(1, viewports.GetData(static_cast<uint32_t>(viewportHandle)));
	commandList->RSSetScissorRects(1, scissorRects.GetData(static_cast<uint32_t>(scissorRectHandle)));

	commandList->SetPipelineState(graphicPipelineManager->GetPipelineState(psoHandle));
	commandList->SetGraphicsRootSignature(graphicPipelineManager->GetRootSignature(psoHandle));

	commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	D3D12_VERTEX_BUFFER_VIEW vertexBufferView = resourceContainer->GetVertexBufferView(vertexBufferHandle);
	commandList->IASetVertexBuffers(0, 1, &vertexBufferView);

	// IndexBufferView を取得してセット
	D3D12_INDEX_BUFFER_VIEW indexBufferView = resourceContainer->GetIndexBufferView(indexBufferHandle);
	commandList->IASetIndexBuffer(&indexBufferView);

	for (std::size_t i = 0; i < rootParameterTypes.size(); ++i) {
		D3D12_ROOT_PARAMETER_TYPE rootParameterType = rootParameterTypes[i];

		switch (rootParameterType) {
		case D3D12_ROOT_PARAMETER_TYPE_CBV: {
			D3D12_GPU_VIRTUAL_ADDRESS gpuHandle = resourceContainer->GetGpuVirtualAddress(rootResources[i]);
			commandList->SetGraphicsRootConstantBufferView(static_cast<UINT>(i), gpuHandle);
			break;
		}
		case D3D12_ROOT_PARAMETER_TYPE_SRV:
		case D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE: {
			D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle = resourceContainer->GetDescriptorHandleGPU(rootResources[i], rootParameterType);
			commandList->SetGraphicsRootDescriptorTable(static_cast<UINT>(i), gpuHandle);
			break;
		}
		case D3D12_ROOT_PARAMETER_TYPE_UAV: {
			D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle = resourceContainer->GetDescriptorHandleGPU(rootResources[i], rootParameterType);
			commandList->SetGraphicsRootUnorderedAccessView(static_cast<UINT>(i), gpuHandle.ptr);
			break;
		}
		case D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS:
			assert(false);
			break;
		default:
			assert(false);
			break;
		}
	}

	// インデックス数を取得して DrawIndexedInstanced を呼ぶ
	size_t indexCount = 0;
	if (!GetResourceArraySize(graphicEngine, indexBufferHandle, indexCount)) {
		assert(false);
		return false;
	}
	UINT indexCountUINT = static_cast<UINT>(indexCount);
	commandList->DrawIndexedInstanced(indexCountUINT, 1, 0, 0, 0);

	return true;
}

bool QFE::GRAPHIC::DrawMeshInstances(IGraphicEngine& engine, PSOHandle pipeline, ViewPortHandle viewport,
	ScissorRectHandle scissor, const std::vector<RenderTargetHandle>& renderTargets, std::span<const MeshDrawItem> items,
	DirectXResourceHandle depthTarget, DirectXResourceHandle lightView) {
	if (items.empty()) return true;
	auto* graphics = ResolveD3D12GraphicEngine(&engine);
	if (!graphics || items.size() > UINT32_MAX / 2u) return false;
	auto& meshes = graphics->GetMeshManager();
	auto& resources = *graphics->GetDirectXResourceContainer();
	auto& pipelines = *graphics->GetGraphicPipelineManager();
	if (pipeline == PSOHandle::Invalid || meshes.GetVertexTable().ptr == 0) return false;

	// 実体ごとのデータを一つの SRV に詰め、バッチにはその先頭位置だけを渡す。
	const auto instances = graphics->GetDirectXResourceAllocator()->AllocateStructuredBuffer<MeshInstanceGpuData>(
		std::bit_ceil(items.size()), "MeshInstances");
	auto* mapped = resources.GetMappedData<MeshInstanceGpuData>(instances);
	if (!mapped) return false;
	for (size_t i = 0; i < items.size(); ++i) {
		const auto* transform = resources.GetMappedData<ObjectTransformGpuData>(items[i].transform);
		const auto* material = resources.GetMappedData<MaterialGpuData>(items[i].material);
		if (!transform || !material || !meshes.Get(items[i].mesh)) return false;
		mapped[i] = { *transform, *material };
	}

	auto* commands = graphics->GetDirectXCommandManager()->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT);
	if (depthTarget == DirectXResourceHandle::Invalid) depthTarget = graphics->GetDepthStencilBufferHandle();
	graphics->GetRenderPass()->SetRenderTarget(commands, depthTarget, renderTargets);
	commands->RSSetViewports(1, graphics->GetViewports().GetData(static_cast<uint32_t>(viewport)));
	commands->RSSetScissorRects(1, graphics->GetScissorRects().GetData(static_cast<uint32_t>(scissor)));
	commands->SetPipelineState(pipelines.GetPipelineState(pipeline));
	commands->SetGraphicsRootSignature(pipelines.GetRootSignature(pipeline));
	commands->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	commands->SetGraphicsRootDescriptorTable(pipelines.GetRootParameterIndex(pipeline, "meshVertices"), meshes.GetVertexTable());
	commands->SetGraphicsRootDescriptorTable(pipelines.GetRootParameterIndex(pipeline, "meshInstances"),
		resources.GetDescriptorHandleGPU(instances, ViewTypeFlags::ShaderResourceView));
	if (lightView != DirectXResourceHandle::Invalid) {
		commands->SetGraphicsRootConstantBufferView(pipelines.GetRootParameterIndex(pipeline, "LightView"),
			resources.GetGpuVirtualAddress(lightView));
	}
	const UINT drawRoot = pipelines.GetRootParameterIndex(pipeline, "MeshDraw");
	const UINT textureRoot = pipelines.GetRootParameterIndex(pipeline, "albedoTexture");
	for (size_t first = 0; first < items.size();) {
		const auto& item = items[first];
		size_t end = first + 1;
		// G-buffer の半透明が前後で入れ替わらないよう、呼び出し元の順番を保つ。
		while (end < items.size() && items[end].mesh == item.mesh && items[end].texture == item.texture) ++end;
		const auto& mesh = *meshes.Get(item.mesh);
		const auto indices = resources.GetIndexBufferView(mesh.indices);
		commands->IASetIndexBuffer(&indices);
		commands->SetGraphicsRootDescriptorTable(textureRoot,
			resources.GetDescriptorHandleGPU(item.texture, ViewTypeFlags::ShaderResourceView));
		const UINT drawConstants[] = { mesh.descriptorIndex, static_cast<UINT>(first) };
		commands->SetGraphicsRoot32BitConstants(drawRoot, 2, drawConstants, 0);
		commands->DrawIndexedInstanced(mesh.indexCount, static_cast<UINT>(end - first), 0, 0, 0);
		first = end;
	}
	return true;
}

bool QFE::GRAPHIC::DrawRayTracingPSO(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine, const QFE::GRAPHIC::RTPSOHandle& rtpsoHandle,
	QFE::GRAPHIC::DirectXResourceHandle renderUavBuffer, const QFE::GRAPHIC::DirectXResourceHandle& cameraPositionBufferHandle,
	const std::vector<QFE::GRAPHIC::DirectXResourceHandle>& rootResources) {

	// 使用機能の取得
	QFE::GRAPHIC::RenderPass* renderPass = ResolveD3D12GraphicEngine(graphicEngine)->GetRenderPass();
	QFE::GRAPHIC::DirectXCommandManager* commandManager = ResolveD3D12GraphicEngine(graphicEngine)->GetDirectXCommandManager();
	QFE::GRAPHIC::RaytracingPipelineManager* raytracingPipelineManager = ResolveD3D12GraphicEngine(graphicEngine)->GetRayTracingPipelineManager();
	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer = ResolveD3D12GraphicEngine(graphicEngine)->GetDirectXResourceContainer();
	QFE::GRAPHIC::RaytracingAccelerationStructure* accelerationStructure = ResolveD3D12GraphicEngine(graphicEngine)->GetRaytracingAccelerationStructure();
	QFE::GRAPHIC::RaytracingPSO* raytracingPSO =
		raytracingPipelineManager->GetRaytracingPipelineStateObject(rtpsoHandle);

	ID3D12GraphicsCommandList4* commandList4 = commandManager->GetCommandList4(D3D12_COMMAND_LIST_TYPE_DIRECT);
	ID3D12RootSignature* globalRootSignature = raytracingPSO->GetRootSignature();
	ID3D12StateObject* rtpsoptr = raytracingPSO->GetPipelineState();
	ID3D12Resource* rayGenShaderTable_ = raytracingPSO->GetRayGenShaderTable();
	ID3D12Resource* missShaderTable_ = raytracingPSO->GetMissShaderTable();
	ID3D12Resource* hitGroupShaderTable_ = raytracingPSO->GetHitGroupShaderTable();

	ID3D12GraphicsCommandList* commandList = commandManager->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT);
	resourceContainer->TransitionResource(renderUavBuffer, commandList, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);

	// 1. DXR用のパイプライン(RTPSO)とルートシグネチャをコマンドリストにセット
	commandList4->SetComputeRootSignature(globalRootSignature);
	commandList4->SetPipelineState1(rtpsoptr); // レイトレPSOはSetPipelineState1を使う

	// 2. ルートシグネチャへのリソースバインド
	D3D12_GPU_VIRTUAL_ADDRESS tlasResultBufferGPUHandle = accelerationStructure->GetTLASResultBuffer()->GetGPUVirtualAddress();
	commandList4->SetComputeRootShaderResourceView(1, tlasResultBufferGPUHandle);
	D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle = resourceContainer->GetDescriptorHandleGPU(renderUavBuffer, QFE::GRAPHIC::ViewTypeFlags::UnorderedAccessView);

	D3D12_GPU_VIRTUAL_ADDRESS cameraGpuHandle = resourceContainer->GetGpuVirtualAddress(cameraPositionBufferHandle);
	commandList4->SetComputeRootConstantBufferView(0, cameraGpuHandle);

	// レンダーターゲットのバリアをレンダーターゲットに設定する前に、必要に応じてリソースの状態を遷移させる
	for (QFE::GRAPHIC::DirectXResourceHandle renderTargetHandle : rootResources) {
		resourceContainer->TransitionResource(renderTargetHandle, commandList, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	}

	commandList4->SetComputeRootDescriptorTable(2, resourceContainer->GetDescriptorHandleGPU(rootResources[0], QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView));
	commandList4->SetComputeRootDescriptorTable(3, resourceContainer->GetDescriptorHandleGPU(rootResources[1], QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView));
	commandList4->SetComputeRootDescriptorTable(4, resourceContainer->GetDescriptorHandleGPU(rootResources[2], QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView));
	commandList4->SetComputeRootDescriptorTable(5, resourceContainer->GetDescriptorHandleGPU(rootResources[3], QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView));
	commandList4->SetComputeRootDescriptorTable(6, gpuHandle);

	// 3. シェーダーレコードのサイズ定義（前段で作った64バイトと同じ）
	const UINT shaderRecordSize = (D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES + D3D12_RAYTRACING_SHADER_RECORD_BYTE_ALIGNMENT - 1)
		& ~(D3D12_RAYTRACING_SHADER_RECORD_BYTE_ALIGNMENT - 1); // 64

	// 4. DispatchRays の設定構造体を埋める
	D3D12_DISPATCH_RAYS_DESC dispatchDesc{};

	// --- RayGeneration テーブルの指定 ---
	dispatchDesc.RayGenerationShaderRecord.StartAddress = rayGenShaderTable_->GetGPUVirtualAddress();
	dispatchDesc.RayGenerationShaderRecord.SizeInBytes = shaderRecordSize; // 64バイト

	// --- Miss テーブルの指定 ---
	dispatchDesc.MissShaderTable.StartAddress = missShaderTable_->GetGPUVirtualAddress();
	dispatchDesc.MissShaderTable.SizeInBytes = shaderRecordSize; // 1つ分なので64バイト
	dispatchDesc.MissShaderTable.StrideInBytes = shaderRecordSize; // 1つあたりの歩進サイズ

	// --- HitGroup テーブルの指定（今回はまだ空なので0） ---
	dispatchDesc.HitGroupTable.StartAddress = hitGroupShaderTable_->GetGPUVirtualAddress();
	dispatchDesc.HitGroupTable.SizeInBytes = shaderRecordSize; // 1つのレコードサイズ
	dispatchDesc.HitGroupTable.StrideInBytes = shaderRecordSize;

	// --- Callable テーブルの指定（使わないので0） ---
	dispatchDesc.CallableShaderTable.StartAddress = 0;
	dispatchDesc.CallableShaderTable.SizeInBytes = 0;
	dispatchDesc.CallableShaderTable.StrideInBytes = 0;

	// --- 追跡する画面の解像度を指定（このピクセル数分の光線が一斉に飛びます） ---
	dispatchDesc.Width = resourceContainer->GetResourceWidth(renderUavBuffer);
	dispatchDesc.Height = resourceContainer->GetResourceHeight(renderUavBuffer);
	dispatchDesc.Depth = 1;            // 2D画面なので 1

	// 5. コマンド発行
	commandList4->DispatchRays(&dispatchDesc);
	if (!DispatchBuiltInLinearToSrgb(graphicEngine, renderUavBuffer)) {
		return false;
	}

	// 6. スワップチェーンのバックバッファにコピー
	resourceContainer->TransitionResource(renderUavBuffer, commandList, D3D12_RESOURCE_STATE_COPY_SOURCE);
	renderPass->TransitionCurrentBackBufferBarrier(
		commandList, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_DEST);
	commandList->CopyResource(
		renderPass->GetCurrentBackBuffer(), resourceContainer->GetResource(renderUavBuffer));
	renderPass->TransitionCurrentBackBufferBarrier(
		commandList, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_RENDER_TARGET);

	return true;
}

bool QFE::GRAPHIC::DrawRayTracingPSO(QFE::GRAPHIC::IGraphicEngine* graphicEngine, const QFE::GRAPHIC::RTPSOHandle& rtpsoHandle, QFE::GRAPHIC::DirectXResourceHandle renderUavBuffer, const QFE::GRAPHIC::DirectXResourceHandle& cameraPositionBufferHandle, const std::vector<QFE::GRAPHIC::DirectXResourceHandle>& rootResources, const QFE::GRAPHIC::DirectXResourceHandle& renderTargetResourceHandle) {
	// 使用機能の取得
	QFE::GRAPHIC::DirectXCommandManager* commandManager = ResolveD3D12GraphicEngine(graphicEngine)->GetDirectXCommandManager();
	QFE::GRAPHIC::RaytracingPipelineManager* raytracingPipelineManager = ResolveD3D12GraphicEngine(graphicEngine)->GetRayTracingPipelineManager();
	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer = ResolveD3D12GraphicEngine(graphicEngine)->GetDirectXResourceContainer();
	QFE::GRAPHIC::RaytracingAccelerationStructure* accelerationStructure = ResolveD3D12GraphicEngine(graphicEngine)->GetRaytracingAccelerationStructure();

	ID3D12GraphicsCommandList4* commandList4 = commandManager->GetCommandList4(D3D12_COMMAND_LIST_TYPE_DIRECT);
	ID3D12RootSignature* globalRootSignature = raytracingPipelineManager->GetRaytracingPipelineStateObject(rtpsoHandle)->GetRootSignature();
	ID3D12StateObject* rtpsoptr = raytracingPipelineManager->GetRaytracingPipelineStateObject(rtpsoHandle)->GetPipelineState();
	ID3D12Resource* rayGenShaderTable_ = raytracingPipelineManager->GetRaytracingPipelineStateObject(rtpsoHandle)->GetRayGenShaderTable();
	ID3D12Resource* missShaderTable_ = raytracingPipelineManager->GetRaytracingPipelineStateObject(rtpsoHandle)->GetMissShaderTable();
	ID3D12Resource* hitGroupShaderTable_ = raytracingPipelineManager->GetRaytracingPipelineStateObject(rtpsoHandle)->GetHitGroupShaderTable();

	ID3D12GraphicsCommandList* commandList = commandManager->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT);
	resourceContainer->TransitionResource(renderUavBuffer, commandList, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);

	// 1. DXR用のパイプライン(RTPSO)とルートシグネチャをコマンドリストにセット
	commandList4->SetComputeRootSignature(globalRootSignature);
	commandList4->SetPipelineState1(rtpsoptr); // レイトレPSOはSetPipelineState1を使う

	// 2. ルートシグネチャへのリソースバインド
	D3D12_GPU_VIRTUAL_ADDRESS tlasResultBufferGPUHandle = accelerationStructure->GetTLASResultBuffer()->GetGPUVirtualAddress();
	commandList4->SetComputeRootShaderResourceView(1, tlasResultBufferGPUHandle);
	D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle = resourceContainer->GetDescriptorHandleGPU(renderUavBuffer, QFE::GRAPHIC::ViewTypeFlags::UnorderedAccessView);

	D3D12_GPU_VIRTUAL_ADDRESS cameraGpuHandle = resourceContainer->GetGpuVirtualAddress(cameraPositionBufferHandle);
	commandList4->SetComputeRootConstantBufferView(0, cameraGpuHandle);

	// レンダーターゲットのバリアをレンダーターゲットに設定する前に、必要に応じてリソースの状態を遷移させる
	for (QFE::GRAPHIC::DirectXResourceHandle renderTargetHandle : rootResources) {
		resourceContainer->TransitionResource(renderTargetHandle, commandList, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	}

	commandList4->SetComputeRootDescriptorTable(2, resourceContainer->GetDescriptorHandleGPU(rootResources[0], QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView));
	commandList4->SetComputeRootDescriptorTable(3, resourceContainer->GetDescriptorHandleGPU(rootResources[1], QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView));
	commandList4->SetComputeRootDescriptorTable(4, resourceContainer->GetDescriptorHandleGPU(rootResources[2], QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView));
	commandList4->SetComputeRootDescriptorTable(5, resourceContainer->GetDescriptorHandleGPU(rootResources[3], QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView));
	commandList4->SetComputeRootDescriptorTable(6, gpuHandle);

	// 3. シェーダーレコードのサイズ定義（前段で作った64バイトと同じ）
	const UINT shaderRecordSize = (D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES + D3D12_RAYTRACING_SHADER_RECORD_BYTE_ALIGNMENT - 1)
		& ~(D3D12_RAYTRACING_SHADER_RECORD_BYTE_ALIGNMENT - 1); // 64

	// 4. DispatchRays の設定構造体を埋める
	D3D12_DISPATCH_RAYS_DESC dispatchDesc{};

	// --- RayGeneration テーブルの指定 ---
	dispatchDesc.RayGenerationShaderRecord.StartAddress = rayGenShaderTable_->GetGPUVirtualAddress();
	dispatchDesc.RayGenerationShaderRecord.SizeInBytes = shaderRecordSize; // 64バイト

	// --- Miss テーブルの指定 ---
	dispatchDesc.MissShaderTable.StartAddress = missShaderTable_->GetGPUVirtualAddress();
	dispatchDesc.MissShaderTable.SizeInBytes = shaderRecordSize; // 1つ分なので64バイト
	dispatchDesc.MissShaderTable.StrideInBytes = shaderRecordSize; // 1つあたりの歩進サイズ

	// --- HitGroup テーブルの指定（今回はまだ空なので0） ---
	dispatchDesc.HitGroupTable.StartAddress = hitGroupShaderTable_->GetGPUVirtualAddress();
	dispatchDesc.HitGroupTable.SizeInBytes = shaderRecordSize; // 1つのレコードサイズ
	dispatchDesc.HitGroupTable.StrideInBytes = shaderRecordSize;

	// --- Callable テーブルの指定（使わないので0） ---
	dispatchDesc.CallableShaderTable.StartAddress = 0;
	dispatchDesc.CallableShaderTable.SizeInBytes = 0;
	dispatchDesc.CallableShaderTable.StrideInBytes = 0;

	// --- 追跡する画面の解像度を指定（このピクセル数分の光線が一斉に飛びます） ---
	dispatchDesc.Width = resourceContainer->GetResourceWidth(renderUavBuffer);
	dispatchDesc.Height = resourceContainer->GetResourceHeight(renderUavBuffer);
	dispatchDesc.Depth = 1;            // 2D画面なので 1

	// 5. コマンド発行
	commandList4->DispatchRays(&dispatchDesc);

	// 6. スワップチェーンのバックバッファにコピー
	resourceContainer->TransitionResource(renderUavBuffer, commandList, D3D12_RESOURCE_STATE_COPY_SOURCE);
	resourceContainer->TransitionResource(renderTargetResourceHandle, commandList, D3D12_RESOURCE_STATE_COPY_DEST);
	commandList->CopyResource(
		resourceContainer->GetResource(renderTargetResourceHandle), resourceContainer->GetResource(renderUavBuffer));
	resourceContainer->TransitionResource(renderTargetResourceHandle, commandList, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);

	return true;
}

bool QFE::GRAPHIC::DispatchShadowSpecularRayTracingPSO(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine,
	const QFE::GRAPHIC::RTPSOHandle& rtpsoHandle,
	QFE::GRAPHIC::DirectXResourceHandle renderUavBuffer,
	const QFE::GRAPHIC::DirectXResourceHandle& cameraPositionBufferHandle,
	const QFE::GRAPHIC::DirectXResourceHandle& lightBufferHandle,
	const QFE::GRAPHIC::DirectXResourceHandle& lightDataHandle,
	const QFE::GRAPHIC::DirectXResourceHandle& indexBufferHandle,
	const QFE::GRAPHIC::DirectXResourceHandle& uvBufferHandle,
	const QFE::GRAPHIC::DirectXResourceHandle& instanceMetaBufferHandle,
	const QFE::GRAPHIC::DirectXResourceHandle& firstTextureBufferHandle,
	const QFE::GRAPHIC::DirectXResourceHandle& skyBoxTextureHandle,
	const std::vector<QFE::GRAPHIC::DirectXResourceHandle>& rootResources) {

	// 出力の確保に失敗した場合は、無効なUAVをコマンドリストへ渡さない。
	if (renderUavBuffer == DirectXResourceHandle::Invalid) {
		return false;
	}
	// 使用機能の取得
	QFE::GRAPHIC::DirectXCommandManager* commandManager = ResolveD3D12GraphicEngine(graphicEngine)->GetDirectXCommandManager();
	QFE::GRAPHIC::RaytracingPipelineManager* raytracingPipelineManager = ResolveD3D12GraphicEngine(graphicEngine)->GetRayTracingPipelineManager();
	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer = ResolveD3D12GraphicEngine(graphicEngine)->GetDirectXResourceContainer();
	QFE::GRAPHIC::RaytracingAccelerationStructure* accelerationStructure = ResolveD3D12GraphicEngine(graphicEngine)->GetRaytracingAccelerationStructure();
	QFE::GRAPHIC::RaytracingPSO* raytracingPSO =
		raytracingPipelineManager->GetRaytracingPipelineStateObject(rtpsoHandle);
	QFE::GRAPHIC::RootParameter& rootParameters = raytracingPSO->GetRootParameter();

	ID3D12GraphicsCommandList4* commandList4 = commandManager->GetCommandList4(D3D12_COMMAND_LIST_TYPE_DIRECT);
	ID3D12RootSignature* globalRootSignature = raytracingPSO->GetRootSignature();
	ID3D12StateObject* rtpsoptr = raytracingPSO->GetPipelineState();
	ID3D12Resource* rayGenShaderTable_ = raytracingPSO->GetRayGenShaderTable();
	ID3D12Resource* missShaderTable_ = raytracingPSO->GetMissShaderTable();
	ID3D12Resource* hitGroupShaderTable_ = raytracingPSO->GetHitGroupShaderTable();

	ID3D12GraphicsCommandList* commandList = commandManager->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT);
	resourceContainer->TransitionResource(renderUavBuffer, commandList, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);

	// 1. DXR用のパイプライン(RTPSO)とルートシグネチャをコマンドリストにセット
	commandList4->SetComputeRootSignature(globalRootSignature);
	commandList4->SetPipelineState1(rtpsoptr); // レイトレPSOはSetPipelineState1を使う

	// 2. ルートシグネチャへのリソースバインド
	D3D12_GPU_VIRTUAL_ADDRESS tlasResultBufferGPUHandle = accelerationStructure->GetTLASResultBuffer()->GetGPUVirtualAddress();
	commandList4->SetComputeRootShaderResourceView(
		rootParameters.GetRootParameterIndex("g_scene"), tlasResultBufferGPUHandle);
	D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle = resourceContainer->GetDescriptorHandleGPU(renderUavBuffer, QFE::GRAPHIC::ViewTypeFlags::UnorderedAccessView);

	commandList4->SetComputeRootDescriptorTable(
		rootParameters.GetRootParameterIndex("g_globalTriIndices"),
		resourceContainer->GetDescriptorHandleGPU(indexBufferHandle, QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView));
	commandList4->SetComputeRootDescriptorTable(
		rootParameters.GetRootParameterIndex("g_globalVertexAttributes"),
		resourceContainer->GetDescriptorHandleGPU(uvBufferHandle, QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView));
	commandList4->SetComputeRootDescriptorTable(
		rootParameters.GetRootParameterIndex("g_instanceMeta"),
		resourceContainer->GetDescriptorHandleGPU(instanceMetaBufferHandle, QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView));
	commandList4->SetComputeRootDescriptorTable(
		rootParameters.GetRootParameterIndex("g_TextureArray"),
		resourceContainer->GetDescriptorHandleGPU(firstTextureBufferHandle, QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView));
	commandList4->SetComputeRootDescriptorTable(
		rootParameters.GetRootParameterIndex("g_skybox"),
		resourceContainer->GetDescriptorHandleGPU(skyBoxTextureHandle, QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView));

	D3D12_GPU_VIRTUAL_ADDRESS cameraGpuHandle = resourceContainer->GetGpuVirtualAddress(cameraPositionBufferHandle);
	commandList4->SetComputeRootConstantBufferView(
		rootParameters.GetRootParameterIndex("g_camera"), cameraGpuHandle);
	commandList4->SetComputeRootConstantBufferView(
		rootParameters.GetRootParameterIndex("g_directionalLight"),
		resourceContainer->GetGpuVirtualAddress(lightBufferHandle));
	commandList4->SetComputeRootDescriptorTable(
		rootParameters.GetRootParameterIndex("g_directionalLights"),
		resourceContainer->GetDescriptorHandleGPU(lightDataHandle, QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView));

	// G-bufferはレイ生成シェーダーから読み、位置は続くフォグのCSでも使う。
	for (QFE::GRAPHIC::DirectXResourceHandle renderTargetHandle : rootResources) {
		resourceContainer->TransitionResource(renderTargetHandle, commandList, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
	}

	commandList4->SetComputeRootDescriptorTable(
		rootParameters.GetRootParameterIndex("g_position"),
		resourceContainer->GetDescriptorHandleGPU(rootResources[0], QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView));
	commandList4->SetComputeRootDescriptorTable(
		rootParameters.GetRootParameterIndex("g_normal"),
		resourceContainer->GetDescriptorHandleGPU(rootResources[1], QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView));
	commandList4->SetComputeRootDescriptorTable(
		rootParameters.GetRootParameterIndex("g_albedo"),
		resourceContainer->GetDescriptorHandleGPU(rootResources[2], QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView));
	commandList4->SetComputeRootDescriptorTable(
		rootParameters.GetRootParameterIndex("g_material"),
		resourceContainer->GetDescriptorHandleGPU(rootResources[3], QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView));
	commandList4->SetComputeRootDescriptorTable(
		rootParameters.GetRootParameterIndex("g_output"), gpuHandle);


	// 3. シェーダーレコードのサイズ定義（前段で作った64バイトと同じ）
	const UINT shaderRecordSize = (D3D12_SHADER_IDENTIFIER_SIZE_IN_BYTES + D3D12_RAYTRACING_SHADER_RECORD_BYTE_ALIGNMENT - 1)
		& ~(D3D12_RAYTRACING_SHADER_RECORD_BYTE_ALIGNMENT - 1); // 64

	// 4. DispatchRays の設定構造体を埋める
	D3D12_DISPATCH_RAYS_DESC dispatchDesc{};

	// --- RayGeneration テーブルの指定 ---
	dispatchDesc.RayGenerationShaderRecord.StartAddress = rayGenShaderTable_->GetGPUVirtualAddress();
	dispatchDesc.RayGenerationShaderRecord.SizeInBytes = shaderRecordSize; // 64バイト

	// --- Miss テーブルの指定 ---
	dispatchDesc.MissShaderTable.StartAddress = missShaderTable_->GetGPUVirtualAddress();
	dispatchDesc.MissShaderTable.SizeInBytes = shaderRecordSize; // 1つ分なので64バイト
	dispatchDesc.MissShaderTable.StrideInBytes = shaderRecordSize; // 1つあたりの歩進サイズ

	// --- HitGroup テーブルの指定（今回はまだ空なので0） ---
	dispatchDesc.HitGroupTable.StartAddress = hitGroupShaderTable_->GetGPUVirtualAddress();
	dispatchDesc.HitGroupTable.SizeInBytes = shaderRecordSize; // 1つのレコードサイズ
	dispatchDesc.HitGroupTable.StrideInBytes = shaderRecordSize;

	// --- Callable テーブルの指定（使わないので0） ---
	dispatchDesc.CallableShaderTable.StartAddress = 0;
	dispatchDesc.CallableShaderTable.SizeInBytes = 0;
	dispatchDesc.CallableShaderTable.StrideInBytes = 0;

	// --- 追跡する画面の解像度を指定（このピクセル数分の光線が一斉に飛びます） ---
	dispatchDesc.Width = resourceContainer->GetResourceWidth(renderUavBuffer);
	dispatchDesc.Height = resourceContainer->GetResourceHeight(renderUavBuffer);
	dispatchDesc.Depth = 1;            // 2D画面なので 1

	// 5. コマンド発行
	commandList4->DispatchRays(&dispatchDesc);
	return true;
}

bool QFE::GRAPHIC::CopySceneColorToRenderTarget(
	QFE::GRAPHIC::IGraphicEngine* graphicEngine,
	QFE::GRAPHIC::DirectXResourceHandle renderUavBuffer,
	QFE::GRAPHIC::RenderTargetHandle finalRenderTargetHandle) {
	auto* engine = ResolveD3D12GraphicEngine(graphicEngine);
	if (engine == nullptr || renderUavBuffer == DirectXResourceHandle::Invalid ||
		finalRenderTargetHandle == RenderTargetHandle::Invalid) {
		return false;
	}
	auto* renderPass = engine->GetRenderPass();
	auto* resourceContainer = engine->GetDirectXResourceContainer();
	auto* commandList = engine->GetDirectXCommandManager()->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT);
	// 効果の合成中はリニア色を保ち、スワップチェーンへコピーする直前にsRGBへ変換する。
	if (finalRenderTargetHandle == QFE::GRAPHIC::RenderTargetHandle::SwapChain) {
		if (!DispatchBuiltInLinearToSrgb(graphicEngine, renderUavBuffer)) {
			return false;
		}
	}

	resourceContainer->TransitionResource(
		renderUavBuffer, commandList, D3D12_RESOURCE_STATE_COPY_SOURCE);

	if (finalRenderTargetHandle == QFE::GRAPHIC::RenderTargetHandle::SwapChain) {
		renderPass->TransitionCurrentBackBufferBarrier(
			commandList, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_DEST);
		commandList->CopyResource(
			renderPass->GetCurrentBackBuffer(), resourceContainer->GetResource(renderUavBuffer));
		renderPass->TransitionCurrentBackBufferBarrier(
			commandList, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_RENDER_TARGET);

		return true;
	} else {
		QFE::GRAPHIC::DirectXResourceHandle finalRenderTargetResourceHandle = renderPass->GetRenderTargetResourceHandle(finalRenderTargetHandle);
		resourceContainer->TransitionResource(finalRenderTargetResourceHandle, commandList, D3D12_RESOURCE_STATE_COPY_DEST);
		commandList->CopyResource(
			resourceContainer->GetResource(finalRenderTargetResourceHandle), resourceContainer->GetResource(renderUavBuffer));
		resourceContainer->TransitionResource(finalRenderTargetResourceHandle, commandList, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);

		return true;
	}
}

bool QFE::GRAPHIC::ShadowSpecularRayTracingPSO(
	IGraphicEngine* graphicEngine, const RTPSOHandle& rtpsoHandle, DirectXResourceHandle renderUavBuffer,
	const DirectXResourceHandle& cameraPositionBufferHandle, const DirectXResourceHandle& lightBufferHandle,
	const DirectXResourceHandle& lightDataHandle, const DirectXResourceHandle& indexBufferHandle,
	const DirectXResourceHandle& uvBufferHandle, const DirectXResourceHandle& instanceMetaBufferHandle,
	const DirectXResourceHandle& firstTextureBufferHandle, const DirectXResourceHandle& skyBoxTextureHandle,
	const std::vector<DirectXResourceHandle>& rootResources, RenderTargetHandle finalRenderTargetHandle) {
	// 従来の一括描画も、CSを挟む場合と同じ描画・転送処理を通す。
	return DispatchShadowSpecularRayTracingPSO(graphicEngine, rtpsoHandle, renderUavBuffer,
		cameraPositionBufferHandle, lightBufferHandle, lightDataHandle, indexBufferHandle, uvBufferHandle,
		instanceMetaBufferHandle, firstTextureBufferHandle, skyBoxTextureHandle, rootResources) &&
		CopySceneColorToRenderTarget(graphicEngine, renderUavBuffer, finalRenderTargetHandle);
}
