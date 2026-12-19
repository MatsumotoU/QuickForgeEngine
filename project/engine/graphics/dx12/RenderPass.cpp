#include "RenderPass.h"
#include "SwapChain.h"

#include "EngineDefines.h"

using namespace QFE::GRAPHIC;

namespace {
	const float kClearColor[4] = { 0.1f, 0.25f, 0.5f, 1.0f };
	const float kOffscreenClearColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
}

QFE::GRAPHIC::RenderPass::RenderPass() = default;
QFE::GRAPHIC::RenderPass::~RenderPass() = default;

void RenderPass::Initialize(const RenderPassInitializeInfo& initializeInfo) {
	// 引数の検査
	if (!initializeInfo.device) {
		QFE_REPORT_SYSTEM_ERROR("Device is null in RenderPass::Initialize", SystemError::Abort);
		return;
	}
	if (!initializeInfo.dxgiFactory) {
		QFE_REPORT_SYSTEM_ERROR("DXGI Factory is null in RenderPass::Initialize", SystemError::Abort);
		return;
	}
	if (!initializeInfo.commandQueue) {
		QFE_REPORT_SYSTEM_ERROR("Command Queue is null in RenderPass::Initialize", SystemError::Abort);
		return;
	}
	QFE_LOG(std::format("Initializing RenderPass with width: {}, height: {}", initializeInfo.width, initializeInfo.height));

	if(!initializeInfo.getResourceDsvFunc) {
		QFE_REPORT_SYSTEM_ERROR("GetResourceDsvFunc is not set in RenderPass::Initialize", SystemError::Abort);
		return;
	}

	// SwapChainの初期化
	swapChain_ = std::make_unique<SwapChain>();
	swapChain_->Initialize(
		initializeInfo.hwnd,initializeInfo.width,initializeInfo.height,
		initializeInfo.dxgiFactory,initializeInfo.commandQueue);
	// レンダービューに登録
	D3D12_RENDER_TARGET_VIEW_DESC rtvDesc = {};
	rtvDesc.Format = SwapChainRtvFormat;
	rtvDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
	for (uint32_t i = 0; i < swapChain_->GetBackBufferCount(); ++i) {
		D3D12_CPU_DESCRIPTOR_HANDLE handle = initializeInfo.assginRtvFunc(swapChain_->GetBackBuffer(i),&rtvDesc);
		swapChain_->AssignDescriptorHandles(handle, i);
	}

	// RenderPassの初期化情報を保存
	initializeInfo_ = initializeInfo;
}

void RenderPass::PreDraw(ID3D12GraphicsCommandList* commandList) {
	// スワップチェーンのバックバッファを描画用に変更するバリアを発行
	D3D12_RESOURCE_BARRIER barrier{};
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	barrier.Transition.pResource = swapChain_->GetCurrentBackBuffer();
	barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
	commandList->ResourceBarrier(1, &barrier);
	
	// バックバッファをクリア
	commandList->ClearRenderTargetView(swapChain_->GetCurrentBackBufferView(), kClearColor, 0, nullptr);
	// オフスクリーンをクリア
	if (!ClearOffScreen(commandList)) {
		throw std::runtime_error("Faild Clear OffScreen");
	}
	// 深度値バッファをクリア
	if (!ClearDepthStencilBuffer(commandList)) {
		throw std::runtime_error("Faild Clear DepthStencilBuffer");
	}
}

void RenderPass::PostDraw(ID3D12GraphicsCommandList* commandList) {
	// スワップチェーンのバックバッファを読み込み用に変更するバリアを発行
	D3D12_RESOURCE_BARRIER barrier{};
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	barrier.Transition.pResource = swapChain_->GetCurrentBackBuffer();
	barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
	barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
	barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
	commandList->ResourceBarrier(1, &barrier);

	// オフスクリーン全てを読み込み用に変更するバリアを発行
	for (const auto& offscreenHandle : offscreenRenderTargetsHandle_) {
		if (!initializeInfo_.transitionFunc(offscreenHandle, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE)) {
			QFE_REPORT_SYSTEM_ERROR("Failed to transition offscreen render target to pixel shader resource state", SystemError::Abort);
			return;
		}
	}
}

void RenderPass::Present() {
	swapChain_->Present();
}

RenderTargetHandle RenderPass::CreateOffscreenRenderTarget(uint32_t width, uint32_t height, DXGI_FORMAT format) {
	offscreenRenderTargetsHandle_.push_back(initializeInfo_.createOffscreenFunc(width, height, format));
	return static_cast<RenderTargetHandle>(offscreenRenderTargetsHandle_.size());
}

DepthStencilHandle RenderPass::CreateDepthStencilBuffer(uint32_t width, uint32_t height) {
	depthStencilBuffers_.push_back(initializeInfo_.createDepthStencilBuffer_(width, height));
	return static_cast<DepthStencilHandle>(depthStencilBuffers_.size() - 1);
}

void QFE::GRAPHIC::RenderPass::SetRenderTarget(
	ID3D12GraphicsCommandList* commandList, DepthStencilHandle depthStencilHandle, RenderTargetHandle renderTargetHandle) {

	// 深度値バッファを取得
	const D3D12_CPU_DESCRIPTOR_HANDLE* depthHandle = nullptr;
	if (depthStencilHandle != DepthStencilHandle::Invalid) {
		depthHandle = initializeInfo_.getResourceDsvFunc(depthStencilBuffers_.at(static_cast<size_t>(depthStencilHandle)));
	}

	// 描画先によって変える
	if (renderTargetHandle == RenderTargetHandle::SwapChain) {
		commandList->OMSetRenderTargets(1, swapChain_->GetCurrentBackBufferViewPtr(), FALSE, depthHandle);
	} else {
		// オフスクリーンのバリアをレンダーターゲット用に変更するバリアを発行
		if (!initializeInfo_.transitionFunc(GetRenderTargetResourceHandle(renderTargetHandle), D3D12_RESOURCE_STATE_RENDER_TARGET)) {
			QFE_REPORT_SYSTEM_ERROR("Failed to transition offscreen render target to render target state", SystemError::Abort);
			return;
		}
		// オフスクリーンのレンダーターゲットを設定
		const D3D12_CPU_DESCRIPTOR_HANDLE* rtvHandle = initializeInfo_.getResourceRtvFunc(GetRenderTargetResourceHandle(renderTargetHandle));
		commandList->OMSetRenderTargets(1, rtvHandle, FALSE, depthHandle);
	}
}

void RenderPass::SetDepthStencilOnly(ID3D12GraphicsCommandList* commandList, DepthStencilHandle depthStencilHandle) {
	// 深度値バッファを取得
	const D3D12_CPU_DESCRIPTOR_HANDLE* depthHandle = nullptr;
	if (depthStencilHandle != DepthStencilHandle::Invalid) {
		depthHandle = initializeInfo_.getResourceDsvFunc(depthStencilBuffers_.at(static_cast<size_t>(depthStencilHandle)));
	}

	commandList->OMSetRenderTargets(0, nullptr, FALSE, depthHandle);
}

void RenderPass::SetRenderTargets(
	ID3D12GraphicsCommandList* commandList,
	const std::vector<RenderTargetHandle>& renderTargetHandles,
	const D3D12_CPU_DESCRIPTOR_HANDLE* depthStencilView) {
	// レンダーターゲットの数を取得
	const uint32_t numRenderTargets =
		static_cast<uint32_t>(renderTargetHandles.size());
	// レンダーターゲットのハンドルを格納する配列の確認
	// シャドウマップではカラーバッファを使わず、深度だけを描画する。
	if (numRenderTargets == 0 && depthStencilView == nullptr) {
		QFE_REPORT_SYSTEM_ERROR("No render targets provided in RenderPass::SetRenderTarget", SystemError::Abort);
		return;
	}

	// RTVハンドルの配列を作成
	std::vector<D3D12_CPU_DESCRIPTOR_HANDLE> rtvHandles;
	for(const RenderTargetHandle handle : renderTargetHandles) {
		if (handle == RenderTargetHandle::SwapChain) {
			rtvHandles.push_back(*swapChain_->GetCurrentBackBufferViewPtr());
		} else {
			// オフスクリーンのバリアをレンダーターゲット用に変更するバリアを発行
			if (!initializeInfo_.transitionFunc(GetRenderTargetResourceHandle(handle),  D3D12_RESOURCE_STATE_RENDER_TARGET)) {
				QFE_REPORT_SYSTEM_ERROR("Failed to transition offscreen render target to render target state", SystemError::Abort);
				return;
			}
			rtvHandles.push_back(*initializeInfo_.getResourceRtvFunc(GetRenderTargetResourceHandle(handle)));
		}
	}

	// レンダーターゲットを設定
	commandList->OMSetRenderTargets(
		numRenderTargets, rtvHandles.data(), FALSE, depthStencilView);
}

UINT RenderPass::GetSwapChainBufferCount() const {
	return swapChain_->GetBackBufferCount();
}

void RenderPass::TransitionCurrentBackBufferBarrier(ID3D12GraphicsCommandList* commandList, D3D12_RESOURCE_STATES beforeState, D3D12_RESOURCE_STATES afterState) {
		D3D12_RESOURCE_BARRIER barrier{};
		barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
		barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
		barrier.Transition.pResource = swapChain_->GetCurrentBackBuffer();
		barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
		barrier.Transition.StateBefore = beforeState;
		barrier.Transition.StateAfter = afterState;
		commandList->ResourceBarrier(1, &barrier);
}

ID3D12Resource* RenderPass::GetCurrentBackBuffer() const {
	return swapChain_->GetCurrentBackBuffer();
}

DirectXResourceHandle QFE::GRAPHIC::RenderPass::GetRenderTargetResourceHandle(RenderTargetHandle renderTargetHandle) const {
	// スワップチェインのリソースは返さない
	if (renderTargetHandle == RenderTargetHandle::SwapChain) {
		QFE_REPORT_SYSTEM_ERROR("RenderTargetHandle::SwapChain is not supported in RenderPass::GetRenderTargetResourceHandle", SystemError::Abort);
		return DirectXResourceHandle::Invalid;
	}

	// オフスクリーンのリソースを返す
	if (static_cast<size_t>(renderTargetHandle) - 1 < offscreenRenderTargetsHandle_.size()) {
		return offscreenRenderTargetsHandle_[static_cast<size_t>(renderTargetHandle) - 1];
	} else {
		QFE_REPORT_SYSTEM_ERROR("Invalid RenderTargetHandle in RenderPass::GetRenderTargetResourceHandle", SystemError::Abort);
		return DirectXResourceHandle::Invalid;
	}
}

DirectXResourceHandle QFE::GRAPHIC::RenderPass::GetOffscreenBarrierShaderResourceHandle(RenderTargetHandle renderTargetHandle) const {
	// スワップチェインのリソースは返さない
	if(renderTargetHandle == RenderTargetHandle::SwapChain) {
		QFE_REPORT_SYSTEM_ERROR("RenderTargetHandle::SwapChain is not supported in RenderPass::GetOffscreenBarrierShaderResourceHandle", SystemError::Abort);
		return DirectXResourceHandle::Invalid;
	}	
	// オフスクリーンのリソースを返す
	DirectXResourceHandle resourceHandle = GetRenderTargetResourceHandle(renderTargetHandle);
	// オフスクリーンのバリアを読み込み用に変更するバリアを発行
	initializeInfo_.transitionFunc(resourceHandle, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	return resourceHandle;
}

DirectXResourceHandle QFE::GRAPHIC::RenderPass::GetDepthStencilResourceHandle(DepthStencilHandle depthStencilHandle) const {
	// 深度値リソースを返す
	if (static_cast<size_t>(depthStencilHandle) - 1 < depthStencilBuffers_.size()) {
		return depthStencilBuffers_[static_cast<size_t>(depthStencilHandle)];
	} else {
		QFE_REPORT_SYSTEM_ERROR("Invalid RenderTargetHandle in RenderPass::GetRenderTargetResourceHandle", SystemError::Abort);
		return DirectXResourceHandle::Invalid;
	}
}

DirectXResourceHandle QFE::GRAPHIC::RenderPass::GetDepthStencilBarrierShaderResourceHandle(DepthStencilHandle depthStencilHandle) const {
	// 深度値リソースを返す
	DirectXResourceHandle resourceHandle = GetDepthStencilResourceHandle(depthStencilHandle);
	// オフスクリーンのバリアを読み込み用に変更するバリアを発行
	initializeInfo_.transitionFunc(resourceHandle, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
	return resourceHandle;
}

bool QFE::GRAPHIC::RenderPass::ClearOffScreen(ID3D12GraphicsCommandList* commandList) {
	for (const auto target : offscreenRenderTargetsHandle_) {
		// レンダーターゲットをすべて描画待機状態にする
		if (target == DirectXResourceHandle::Invalid ||
			!initializeInfo_.transitionFunc(target, D3D12_RESOURCE_STATE_RENDER_TARGET)) {
			return false;
		}

		// 初期化
		const auto* rtv = initializeInfo_.getResourceRtvFunc(target);
		if (!rtv) { 
			return false;
		}
		commandList->ClearRenderTargetView(*rtv, kOffscreenClearColor, 0, nullptr);
	}
	return true;
}

bool QFE::GRAPHIC::RenderPass::ClearDepthStencilBuffer(ID3D12GraphicsCommandList* commandList) {
	for (DirectXResourceHandle bufferHandle : depthStencilBuffers_) {
		// 書きこみ用意
		if (bufferHandle == DirectXResourceHandle::Invalid ||
			!initializeInfo_.transitionFunc(bufferHandle, D3D12_RESOURCE_STATE_DEPTH_WRITE)) {
			return false;
		}

		// DSVの取得
		const D3D12_CPU_DESCRIPTOR_HANDLE* depthCpuHandle = initializeInfo_.getResourceDsvFunc(bufferHandle);
		if (!depthCpuHandle) {
			return false;
		}
		// 初期化
		commandList->ClearDepthStencilView(
			*depthCpuHandle, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);
	}
	return true;
}
