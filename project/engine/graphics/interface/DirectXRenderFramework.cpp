#include "DirectXRenderFramework.h"
#include "graphics/dx12/postprocess/ComputePostProcess.h"
#include "graphics/dx12/MeshRegister.h"
#include <bit>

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
#include "resources/shaders/shaderStructs/hlslTypeToCpp.h"

#include "DirectXResourceFramework.h"

namespace {
	// D3D12 型でも、初期化が済むまではコマンドリストやパイプラインを使えない。
	[[nodiscard]] bool IsRenderEngineReady(const QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine) {
		if (graphicEngine == nullptr || !graphicEngine->IsCoreSystemAvailable()) {
			QFE_LOG("A DirectX 12 graphic engine with an initialized core system is required.");
			return false;
		}
		return true;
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
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		QFE::GRAPHIC::DirectXResourceHandle uavHandle) {
		if (!IsRenderEngineReady(graphicEngine)) {
			QFE_LOG("The built-in compute pipeline state objects are not available.");
			return false;
		}

		const auto* postProcess = graphicEngine->GetComputePostProcess();
		if (postProcess == nullptr) {
			return false;
		}
		const auto& pipelines = *graphicEngine->GetComputePipelineManager();
		const auto linearToSrgbPsoHandle =
			pipelines.GetBuiltInComputePSOHandle(QFE::GRAPHIC::BuiltInComputePSOType::LinearToSRGB);
		// 色変換は1画素内で完結するため、シーンカラーをその場で更新する。
		return postProcess->ExecuteInPlace(*graphicEngine->GetDirectXResourceContainer(), pipelines,
			graphicEngine->GetDirectXCommandManager()->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT),
			linearToSrgbPsoHandle, uavHandle);
	}
}

bool QFE::GRAPHIC::CreateShaderPair(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, const std::string& vsDirName, const std::string& psDirName, const std::string& vsFileName, const std::string& psFileName, QFE::GRAPHIC::ShaderPairHandle& outShaderPairHandle) {
	if (!IsRenderEngineReady(graphicEngine)) {
		return false;
	}

	// シェーダーペア生成の設定
	QFE::GRAPHIC::ShaderPairElement shaderPairElement;
	shaderPairElement.vsDirName = vsDirName;
	shaderPairElement.psDirName = psDirName;
	shaderPairElement.vsFileName = vsFileName;
	shaderPairElement.psFileName = psFileName;

	// シェーダーペアを生成
	QFE::GRAPHIC::GraphicPipelineManager* pipelineManager = graphicEngine->GetGraphicPipelineManager();
	QFE::GRAPHIC::ShaderPairHandle shaderPairHandle = pipelineManager->GenerateShaderPair(shaderPairElement);
	outShaderPairHandle = shaderPairHandle;

	// シェーダーペアの生成に成功したかを返す
	return outShaderPairHandle != QFE::GRAPHIC::ShaderPairHandle::Invalid;
}

bool QFE::GRAPHIC::CreateGraphicPSO(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, const QFE::GRAPHIC::ShaderPairHandle& shaderPairHandle,
	const QFE::GRAPHIC::RasterizerType& rasterizerType, const QFE::GRAPHIC::BlendMode& blendMode,
	const QFE::GRAPHIC::DepthStencilDescType& depthStencilDescType, QFE::GRAPHIC::PSOHandle& outPSOHandle) {
	return CreateGraphicPSO(
		graphicEngine, shaderPairHandle, rasterizerType, blendMode, depthStencilDescType,
		DXGI_FORMAT_R16G16B16A16_FLOAT, outPSOHandle);
}

bool QFE::GRAPHIC::CreateGraphicPSO(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, const QFE::GRAPHIC::ShaderPairHandle& shaderPairHandle,
	const QFE::GRAPHIC::RasterizerType& rasterizerType, const QFE::GRAPHIC::BlendMode& blendMode,
	const QFE::GRAPHIC::DepthStencilDescType& depthStencilDescType, DXGI_FORMAT renderTargetFormat,
	QFE::GRAPHIC::PSOHandle& outPSOHandle) {
	if (!IsRenderEngineReady(graphicEngine)) {
		return false;
	}

	// 使用するパイプラインマネージャを取得
	QFE::GRAPHIC::GraphicPipelineManager* pipelineManager = graphicEngine->GetGraphicPipelineManager();
	// パイプラインステートオブジェクトを生成
	QFE::GRAPHIC::PSOHandle psoHandle = pipelineManager->GeneratePipelineStateObject(
		graphicEngine->GetDirectXDevice()->GetDevice(),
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
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, const QFE::GRAPHIC::PSOHandle& psoHandle,
	std::vector<D3D12_ROOT_PARAMETER_TYPE>& outRootParameterTypeList) {
	if (!IsRenderEngineReady(graphicEngine)) {
		return false;
	}


	// 使用するパイプラインマネージャを取得
	QFE::GRAPHIC::GraphicPipelineManager* pipelineManager = graphicEngine->GetGraphicPipelineManager();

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
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
	const std::string& csDirPath,
	const std::string& csFileName,
	QFE::GRAPHIC::ComputePSOHandle& outPSOHandle) {

	outPSOHandle = QFE::GRAPHIC::ComputePSOHandle::Invalid;
	if (!IsRenderEngineReady(graphicEngine) || !graphicEngine->IsComputePipelineAvailable()) {
		QFE_LOG("The compute pipeline is not available.");
		return false;
	}

	QFE::GRAPHIC::ComputePipelineManager* computePipelineManager =
		graphicEngine->GetComputePipelineManager();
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
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
	const QFE::GRAPHIC::ComputePSOHandle& psoHandle,
	const QFE::GRAPHIC::DirectXResourceHandle& uavHandle) {

	if (!IsRenderEngineReady(graphicEngine) || !graphicEngine->IsComputePipelineAvailable()) {
		QFE_LOG("The compute pipeline is not available.");
		return false;
	}
	if (psoHandle == QFE::GRAPHIC::ComputePSOHandle::Invalid ||
		uavHandle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) {
		QFE_LOG("A valid compute PSO and UAV resource are required.");
		return false;
	}

	QFE::GRAPHIC::ComputePipelineManager* computePipelineManager =
		graphicEngine->GetComputePipelineManager();
	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer =
		graphicEngine->GetDirectXResourceContainer();
	QFE::GRAPHIC::DirectXCommandManager* commandManager =
		graphicEngine->GetDirectXCommandManager();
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

	// 直前のUAV書き込みを、このdispatchより前に完了させる。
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
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
	const QFE::GRAPHIC::ComputePSOHandle& psoHandle,
	const std::vector<QFE::GRAPHIC::DirectXResourceHandle>& rootResources,
	const std::vector<QFE::GRAPHIC::ViewTypeFlags>& resourceViewTypes,
	uint32_t workItemCountX,
	uint32_t workItemCountY,
	uint32_t workItemCountZ) {
	if (!IsRenderEngineReady(graphicEngine) || !graphicEngine->IsComputePipelineAvailable()) {
		return false;
	}

	QFE::GRAPHIC::ComputePipelineManager* computePipelineManager =
		graphicEngine->GetComputePipelineManager();
	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer =
		graphicEngine->GetDirectXResourceContainer();
	QFE::GRAPHIC::DirectXCommandManager* commandManager =
		graphicEngine->GetDirectXCommandManager();
	if (computePipelineManager == nullptr || resourceContainer == nullptr || commandManager == nullptr) {
		return false;
	}

	// エンジン経由の呼び出しも、ポストプロセスと同じディスパッチ処理を通す。
	return DispatchComputePSO(*resourceContainer, *computePipelineManager,
		commandManager->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT), psoHandle,
		rootResources, resourceViewTypes, workItemCountX, workItemCountY, workItemCountZ);
}

bool QFE::GRAPHIC::DispatchComputePSO(
	DirectXResourceContainer& resourceContainer,
	const ComputePipelineManager& computePipelineManager,
	ID3D12GraphicsCommandList* commandList,
	const ComputePSOHandle& psoHandle,
	const std::vector<DirectXResourceHandle>& rootResources,
	const std::vector<ViewTypeFlags>& resourceViewTypes,
	uint32_t workItemCountX,
	uint32_t workItemCountY,
	uint32_t workItemCountZ) {
	if (commandList == nullptr || psoHandle == ComputePSOHandle::Invalid ||
		rootResources.size() != resourceViewTypes.size() ||
		workItemCountX == 0 || workItemCountY == 0 || workItemCountZ == 0) {
		return false;
	}

	const std::vector<D3D12_ROOT_PARAMETER_TYPE> rootParameterTypes =
		computePipelineManager.GetRootParameterTypes(psoHandle);
	const std::vector<QFE::GRAPHIC::ViewTypeFlags> expectedViewTypes =
		computePipelineManager.GetRootParameterViewTypes(psoHandle);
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
	if (!computePipelineManager.GetThreadGroupSize(
		psoHandle, threadGroupSizeX, threadGroupSizeY, threadGroupSizeZ) ||
		threadGroupSizeX == 0 || threadGroupSizeY == 0 || threadGroupSizeZ == 0) {
		return false;
	}

	ID3D12PipelineState* pipelineState = computePipelineManager.GetPipelineState(psoHandle);
	ID3D12RootSignature* rootSignature = computePipelineManager.GetRootSignature(psoHandle);
	if (pipelineState == nullptr || rootSignature == nullptr) {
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
			if (!resourceContainer.HasResourceType(resource, viewType)) {
				return false;
			}
			resourceContainer.TransitionResource(
				resource, commandList, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
			D3D12_RESOURCE_BARRIER barrier{};
			barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
			barrier.UAV.pResource = resourceContainer.GetResource(resource);
			uavBarriers.push_back(barrier);
		} else if (viewType == QFE::GRAPHIC::ViewTypeFlags::ShaderResourceView) {
			if (!resourceContainer.HasResourceType(resource, viewType)) {
				return false;
			}
			resourceContainer.TransitionResource(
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
				rootIndex, resourceContainer.GetGpuVirtualAddress(orderedResources[index]));
		} else if (rootType == D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE) {
			commandList->SetComputeRootDescriptorTable(
				rootIndex,
				resourceContainer.GetDescriptorHandleGPU(
					orderedResources[index], orderedViewTypes[index]));
		} else if (rootType == D3D12_ROOT_PARAMETER_TYPE_SRV) {
			commandList->SetComputeRootShaderResourceView(
				rootIndex, resourceContainer.GetGpuVirtualAddress(orderedResources[index]));
		} else if (rootType == D3D12_ROOT_PARAMETER_TYPE_UAV) {
			commandList->SetComputeRootUnorderedAccessView(
				rootIndex, resourceContainer.GetGpuVirtualAddress(orderedResources[index]));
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

bool QFE::GRAPHIC::CreateOffScreenRenderTarget(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
	QFE::GRAPHIC::RenderTargetHandle& outRenderTargetHandle,
	uint32_t width, uint32_t height, DXGI_FORMAT format) {
	if (!IsRenderEngineReady(graphicEngine)) {
		return false;
	}

	// 使用するレンダーパスを取得
	QFE::GRAPHIC::RenderPass* renderPass = graphicEngine->GetRenderPass();
	outRenderTargetHandle = renderPass->CreateOffscreenRenderTarget(width, height, format);
	// 成否の確認
	if (outRenderTargetHandle == QFE::GRAPHIC::RenderTargetHandle::Invalid) {
		QFE_LOG("Failed to create offscreen render target.");
		return false;
	}
	return true;
}

bool QFE::GRAPHIC::CreateEditorSceneTexture(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
	QFE::GRAPHIC::RenderTargetHandle& outRenderTargetHandle,
	QFE::GRAPHIC::DirectXResourceHandle& outResourceHandle,
	uintptr_t& outGuiTextureId,
	uint32_t width,
	uint32_t height) {
	if (!IsRenderEngineReady(graphicEngine)) {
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
		graphicEngine->GetDirectXResourceContainer()->GetDescriptorHandleGPU(
			outResourceHandle, D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE);
	outGuiTextureId = static_cast<uintptr_t>(gpuHandle.ptr);
	return true;
}

bool QFE::GRAPHIC::CreateViewport(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, QFE::GRAPHIC::ViewPortHandle& outViewportHandle, uint32_t width, uint32_t height) {
	if (!IsRenderEngineReady(graphicEngine)) {
		return false;
	}

	// ビューポートコンテナを取得
	QFE::UniqueContainer<D3D12_VIEWPORT>& viewports_ = graphicEngine->GetViewports();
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
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, QFE::GRAPHIC::ScissorRectHandle& outScissorRectHandle,
	int32_t left, int32_t top, int32_t right, int32_t bottom) {
	if (!IsRenderEngineReady(graphicEngine)) {
		return false;
	}

	// シザリング矩形コンテナを取得
	QFE::UniqueContainer<D3D12_RECT>& scissorRects_ = graphicEngine->GetScissorRects();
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
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, const QFE::GRAPHIC::DirectXResourceHandle& depthStencilBufferHandle,
	const std::vector<QFE::GRAPHIC::RenderTargetHandle>& renderTargets) {
	if (!IsRenderEngineReady(graphicEngine)) {
		return false;
	}

	// 使用機能の取得
	QFE::GRAPHIC::RenderPass* renderPass = graphicEngine->GetRenderPass();
	QFE::GRAPHIC::DirectXCommandManager* commandManager = graphicEngine->GetDirectXCommandManager();

	// カラーターゲットが空の場合、RenderPass は深度ステンシルだけを設定する。
	// TODO: 成否の確認を行う必要がある
	renderPass->SetRenderTarget(
		commandManager->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT), depthStencilBufferHandle, renderTargets);

	return true;
}

bool QFE::GRAPHIC::SetRenderTarget(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
	const std::vector<QFE::GRAPHIC::RenderTargetHandle>& renderTargets) {
	if (!IsRenderEngineReady(graphicEngine) || renderTargets.empty()) {
		return false;
	}

	QFE::GRAPHIC::RenderPass* renderPass =
		graphicEngine->GetRenderPass();
	QFE::GRAPHIC::DirectXCommandManager* commandManager =
		graphicEngine->GetDirectXCommandManager();
	if (renderPass == nullptr || commandManager == nullptr) {
		return false;
	}

	renderPass->SetRenderTarget(
		commandManager->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT),
		renderTargets);
	return true;
}

bool QFE::GRAPHIC::DrawGraphicPSO(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, const QFE::GRAPHIC::PSOHandle& psoHandle,
	const QFE::GRAPHIC::ViewPortHandle& viewportHandle, const QFE::GRAPHIC::ScissorRectHandle& scissorRectHandle,
	const QFE::GRAPHIC::DirectXResourceHandle& vertexBufferHandle, const std::vector<QFE::GRAPHIC::DirectXResourceHandle>& rootResources,
	const std::vector<QFE::GRAPHIC::RenderTargetHandle>& renderTargets,
	uint32_t instanceCount, uint32_t startInstanceLocation) {
	if (!IsRenderEngineReady(graphicEngine)) {
		return false;
	}

	// 使用機能の取得
	QFE::GRAPHIC::DirectXCommandManager* commandManager = graphicEngine->GetDirectXCommandManager();
	QFE::GRAPHIC::RenderPass* renderPass = graphicEngine->GetRenderPass();
	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer = graphicEngine->GetDirectXResourceContainer();
	QFE::GRAPHIC::GraphicPipelineManager* graphicPipelineManager = graphicEngine->GetGraphicPipelineManager();
	QFE::UniqueContainer<D3D12_VIEWPORT>& viewports = graphicEngine->GetViewports();
	QFE::UniqueContainer<D3D12_RECT>& scissorRects = graphicEngine->GetScissorRects();

	QFE::GRAPHIC::DirectXResourceHandle depthStencilBufferHandle = graphicEngine->GetDepthStencilBufferHandle();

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
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, const QFE::GRAPHIC::PSOHandle& psoHandle,
	const QFE::GRAPHIC::ViewPortHandle& viewportHandle, const QFE::GRAPHIC::ScissorRectHandle& scissorRectHandle,
	const QFE::GRAPHIC::DirectXResourceHandle& vertexBufferHandle, const std::vector<QFE::GRAPHIC::DirectXResourceHandle>& rootResources,
	const std::vector<QFE::GRAPHIC::RenderTargetHandle>& renderTargets, const std::vector<D3D12_ROOT_PARAMETER_TYPE>& rootParameterTypes) {
	if (!IsRenderEngineReady(graphicEngine)) {
		return false;
	}


	// 使用機能の取得
	QFE::GRAPHIC::DirectXCommandManager* commandManager = graphicEngine->GetDirectXCommandManager();
	QFE::GRAPHIC::RenderPass* renderPass = graphicEngine->GetRenderPass();
	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer = graphicEngine->GetDirectXResourceContainer();
	QFE::GRAPHIC::GraphicPipelineManager* graphicPipelineManager = graphicEngine->GetGraphicPipelineManager();
	QFE::UniqueContainer<D3D12_VIEWPORT>& viewports = graphicEngine->GetViewports();
	QFE::UniqueContainer<D3D12_RECT>& scissorRects = graphicEngine->GetScissorRects();

	QFE::GRAPHIC::DirectXResourceHandle depthStencilBufferHandle = graphicEngine->GetDepthStencilBufferHandle();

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
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine, const QFE::GRAPHIC::PSOHandle& psoHandle,
	const QFE::GRAPHIC::ViewPortHandle& viewportHandle, const QFE::GRAPHIC::ScissorRectHandle& scissorRectHandle,
	const QFE::GRAPHIC::DirectXResourceHandle& vertexBufferHandle, const QFE::GRAPHIC::DirectXResourceHandle& indexBufferHandle,
	const std::vector<QFE::GRAPHIC::DirectXResourceHandle>& rootResources, const std::vector<QFE::GRAPHIC::RenderTargetHandle>& renderTargets,
	const std::vector<D3D12_ROOT_PARAMETER_TYPE>& rootParameterTypes, DirectXResourceHandle depthTarget) {
	if (!IsRenderEngineReady(graphicEngine)) {
		return false;
	}

	// 使用機能の取得
	QFE::GRAPHIC::DirectXCommandManager* commandManager = graphicEngine->GetDirectXCommandManager();
	QFE::GRAPHIC::RenderPass* renderPass = graphicEngine->GetRenderPass();
	QFE::GRAPHIC::DirectXResourceContainer* resourceContainer = graphicEngine->GetDirectXResourceContainer();
	QFE::GRAPHIC::GraphicPipelineManager* graphicPipelineManager = graphicEngine->GetGraphicPipelineManager();
	QFE::UniqueContainer<D3D12_VIEWPORT>& viewports = graphicEngine->GetViewports();
	QFE::UniqueContainer<D3D12_RECT>& scissorRects = graphicEngine->GetScissorRects();

	// シャドウマップは画面用の深度とは別のテクスチャに描く。
	const auto depthStencilBufferHandle = depthTarget != DirectXResourceHandle::Invalid
		? depthTarget : graphicEngine->GetDepthStencilBufferHandle();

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

bool QFE::GRAPHIC::DrawMeshInstances(D3D12GraphicEngine& engine, PSOHandle pipeline, ViewPortHandle viewport,
	ScissorRectHandle scissor, const std::vector<RenderTargetHandle>& renderTargets, std::span<const MeshDrawItem> items,
	DirectXResourceHandle depthTarget, DirectXResourceHandle lightView) {
	if (items.empty()) return true;
	if (!IsRenderEngineReady(&engine) || items.size() > UINT32_MAX / 2u) return false;
	auto& meshes = engine.GetMeshRegister();
	auto& resources = *engine.GetDirectXResourceContainer();
	auto& pipelines = *engine.GetGraphicPipelineManager();
	if (pipeline == PSOHandle::Invalid) return false;

	// 実体ごとのデータを一つの SRV に詰め、バッチにはその先頭位置だけを渡す。
	const auto instances = engine.GetDirectXResourceAllocator()->AllocateStructuredBuffer<MeshInstanceGpuData>(
		std::bit_ceil(items.size()), "MeshInstances");
	auto* mapped = resources.GetMappedData<MeshInstanceGpuData>(instances);
	if (!mapped) return false;
	for (size_t i = 0; i < items.size(); ++i) {
		if (!meshes.Get(items[i].mesh)) return false;
		// 描画依頼の値をそのまま共有 SRV に書き込む。
		mapped[i] = items[i].instance;
	}

	auto* commands = engine.GetDirectXCommandManager()->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT);
	if (depthTarget == DirectXResourceHandle::Invalid) depthTarget = engine.GetDepthStencilBufferHandle();
	engine.GetRenderPass()->SetRenderTarget(commands, depthTarget, renderTargets);
	commands->RSSetViewports(1, engine.GetViewports().GetData(static_cast<uint32_t>(viewport)));
	commands->RSSetScissorRects(1, engine.GetScissorRects().GetData(static_cast<uint32_t>(scissor)));
	commands->SetPipelineState(pipelines.GetPipelineState(pipeline));
	commands->SetGraphicsRootSignature(pipelines.GetRootSignature(pipeline));
	commands->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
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
		// 頂点属性の読み出しを Input Assembler に任せるため、VBV と IBV を同じメッシュからセットする。
		const auto vertices = resources.GetVertexBufferView(mesh.vertices);
		commands->IASetVertexBuffers(0, 1, &vertices);
		const auto indices = resources.GetIndexBufferView(mesh.indices);
		commands->IASetIndexBuffer(&indices);
		commands->SetGraphicsRootDescriptorTable(textureRoot,
			resources.GetDescriptorHandleGPU(item.texture, ViewTypeFlags::ShaderResourceView));
		commands->SetGraphicsRoot32BitConstant(drawRoot, static_cast<UINT>(first), 0);
		commands->DrawIndexedInstanced(mesh.indexCount, static_cast<UINT>(end - first), 0, 0, 0);
		first = end;
	}
	return true;
}

bool QFE::GRAPHIC::CopySceneColorToRenderTarget(
	QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
	QFE::GRAPHIC::DirectXResourceHandle renderUavBuffer,
	QFE::GRAPHIC::RenderTargetHandle finalRenderTargetHandle) {
	if (!IsRenderEngineReady(graphicEngine) || renderUavBuffer == DirectXResourceHandle::Invalid ||
		finalRenderTargetHandle == RenderTargetHandle::Invalid) {
		return false;
	}
	auto* renderPass = graphicEngine->GetRenderPass();
	auto* resourceContainer = graphicEngine->GetDirectXResourceContainer();
	auto* commandList = graphicEngine->GetDirectXCommandManager()->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT);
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
