#pragma once
#define NOMINMAX
#include <windows.h>
#include <wrl.h>
#include <dxgi1_6.h>
#include <d3d12.h>

#include <memory>
#include <vector>
#include <span>
#include <functional>

#include "GraphicEngineHandleTypes.h"

namespace QFE::GRAPHIC {
	class SwapChain;

	/// @brief 描画パスの初期化に必要な情報をまとめた構造体
	struct RenderPassInitializeInfo {
		uint32_t width;
		uint32_t height;
		HWND hwnd;
		ID3D12Device* device;
		IDXGIFactory7* dxgiFactory;
		ID3D12CommandQueue* commandQueue;

		std::function<DirectXResourceHandle(uint32_t, uint32_t, DXGI_FORMAT)> createOffscreenFunc;
		std::function<DirectXResourceHandle(uint32_t, uint32_t)> createDepthStencilBuffer_;

		std::function<D3D12_CPU_DESCRIPTOR_HANDLE(ID3D12Resource*, const D3D12_RENDER_TARGET_VIEW_DESC*)>assginRtvFunc;
		std::function<const D3D12_CPU_DESCRIPTOR_HANDLE*(DirectXResourceHandle)>getResourceDsvFunc;// Dsvをリソースハンドルから取得する関数
		std::function<const D3D12_CPU_DESCRIPTOR_HANDLE* (DirectXResourceHandle)> getResourceRtvFunc;// Rtvをリソースハンドルから取得する関数
		std::function<bool(DirectXResourceHandle, D3D12_RESOURCE_STATES)> transitionFunc;// リソースの状態を変更する関数
	};

	/// @brief 描画先のバリア、管理するクラス
	class RenderPass final {
	public:
		// バックバッファ用の PSO は、スワップチェーン本体ではなく RTV の形式に合わせる。
		static constexpr DXGI_FORMAT SwapChainRtvFormat = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;

		RenderPass();
		~RenderPass();
		RenderPass(const RenderPass&) = delete;
		RenderPass& operator=(const RenderPass&) = delete;
		RenderPass(RenderPass&&) = delete;
		RenderPass& operator=(RenderPass&&) = delete;

	public:
		/// @brief 描画先のリソースを生成し、描画先のバリアを管理するクラスを初期化します。
		void Initialize(const RenderPassInitializeInfo& initializeInfo);
		/// @brief 描画先のリソースを描画用に変更するバリアを発行します.登録されているレンダーターゲット、及び深度値を初期化します
		void PreDraw(ID3D12GraphicsCommandList* commandList);
		/// @brief 描画先のリソースを読み込み用に変更するバリアを発行します。
		void PostDraw(ID3D12GraphicsCommandList* commandList);
		/// @brief バックバッファを画面に表示します。
		void Present();

		/// @brief オフスクリーンのレンダーターゲットを生成します。戻り値はRenderTargetHandleです。
		RenderTargetHandle CreateOffscreenRenderTarget(uint32_t width, uint32_t height, DXGI_FORMAT format);
		/// @brief 深度バッファを生成します
		DepthStencilHandle CreateDepthStencilBuffer(uint32_t width, uint32_t height);

		/// @brief 描画先を決定します. デプス不使用ならInvaild.描画先が未指定ならスワップチェインになる
		void SetRenderTarget(
			ID3D12GraphicsCommandList* commandList, DepthStencilHandle depthStencilHandle,
			RenderTargetHandle renderTargetHandle = RenderTargetHandle::SwapChain);
		/// @brief 深度値だけを設定します
		void SetDepthStencilOnly(ID3D12GraphicsCommandList* commandList, DepthStencilHandle depthStencilHandle);

		/// @brief スワップチェーンのバックバッファの数を取得します。
		UINT GetSwapChainBufferCount() const;

		/// @brief スワップチェーンのバックバッファの状態を変更するバリアを発行します。
		void TransitionCurrentBackBufferBarrier(ID3D12GraphicsCommandList* commandList, D3D12_RESOURCE_STATES beforeState, D3D12_RESOURCE_STATES afterState);
		/// @brief スワップチェーンのバックバッファを取得します。
		ID3D12Resource* GetCurrentBackBuffer() const;

		/// @brief RenderTargetHandleからDirectXResourceHandleを取得します。
		DirectXResourceHandle GetRenderTargetResourceHandle(RenderTargetHandle renderTargetHandle) const;
		/// @brief RenderTargetHandleからDirectXResourceHandleをShaderで読み取れる形にして返します。
		DirectXResourceHandle GetOffscreenBarrierShaderResourceHandle(RenderTargetHandle renderTargetHandle) const;
		/// @brief DepthStencilHandleからDirectXResourceHandleを取得します。
		DirectXResourceHandle GetDepthStencilResourceHandle(DepthStencilHandle depthStencilHandle) const;
		/// @brief DepthStencilHandleからDirectXResourceHandleをShaderで読み取れる形にして返します。
		DirectXResourceHandle GetDepthStencilBarrierShaderResourceHandle(DepthStencilHandle depthStencilHandle) const;

	private:
		/// @brief オフスクリーンをすべて描画可能にしてクリアします
		bool ClearOffScreen(ID3D12GraphicsCommandList* commandList);
		/// @brief 深度値バッファを描画可能にしてクリアします
		bool ClearDepthStencilBuffer(ID3D12GraphicsCommandList* commandList);

		void SetRenderTargets(
			ID3D12GraphicsCommandList* commandList,
			const std::vector<RenderTargetHandle>& renderTargetHandles,
			const D3D12_CPU_DESCRIPTOR_HANDLE* depthStencilView);

		std::unique_ptr<SwapChain> swapChain_;
		RenderPassInitializeInfo initializeInfo_;

		// OffscreenRenderTargetのハンドルを管理するための配列
		std::vector<DirectXResourceHandle> offscreenRenderTargetsHandle_;
		// 深度値バッファを毎フレームクリアするための記録
		std::vector<DirectXResourceHandle> depthStencilBuffers_;
	};
}
