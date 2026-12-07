#pragma once
#include "core/module-interface/IGraphicEngine.h"
#include "dx12/vram/descriptors/DescriptorHandles.h"
#include "dx12/GraphicEngineHandleTypes.h"
#include "dx12/pipeline/pso/PipelineDescTypes.h"

#include "dx12/DirectXDevice.h"
#include "dx12/vram/resources/DirectXResourceContainer.h"
#include "dx12/vram/DirectXResourceAllocator.h"

#include "memory/UniqueContainer.h"
#include "resources/shaders/shaderStructs/hlslTypeToCpp.h"

#include "string/MyString.h"

#define NOMINMAX
#include <windows.h>
#include <d3d12.h>
#include <wrl.h>
#include <stdint.h>
#include <string>
#include <utility>
#include <vector>
#include <memory>
#include <cstddef>

namespace QFE::GRAPHIC {
	class RenderCommandExecuter;
	/// @brief DirectX12のグラフィックエンジンの実装クラスで使用しているクラス
	class DirectX12DebugCore;
	//class DirectXDevice;
	//class DirectXResourceContainer;
	class DescriptorHeapManager;
	class DirectXCommandManager;
	class Fence;
	class ShaderReflection;
	class ShaderCompiler;
	class GraphicPipelineManager;
	class ComputePipelineManager;
	class ComputePostProcess;
	class TextureLoader;
	class RenderPass;
	class MeshRegister;

	/// @brief ビルトインテクスチャの種類を表す列挙型
	enum class BuiltInTextureType {
		DummyBlackCubeMap,
		DummyWhite1x1Texture
	};

	/// @brief DirectX12を使用したグラフィック機能の提供窓口
	class D3D12GraphicEngine : public IGraphicEngine {
	public:
		/// @brief 描画先となる Windows ウィンドウのハンドルを受け取る。
		explicit D3D12GraphicEngine(HWND hwnd);
		~D3D12GraphicEngine() override;
		D3D12GraphicEngine(const D3D12GraphicEngine&) = delete;
		D3D12GraphicEngine& operator=(const D3D12GraphicEngine&) = delete;
		D3D12GraphicEngine(D3D12GraphicEngine&&) = delete;
		D3D12GraphicEngine& operator=(D3D12GraphicEngine&&) = delete;

		/// @brief 共通の描画基盤を作り、シーン描画を使う場合は必要なリソースも初期化する。
		bool Initialize(uint32_t meshCapacity, bool enableSceneRendering);

		/// @brief 描画の前処理を行います.描画の前に呼び出してください.
		void PreDraw();
		/// @brief 描画の後処理を行います.描画の後に呼び出してください.
		void PostDraw();
		/// @brief 終了処理を行います.グラフィックエンジンの終了時に呼び出してください.
		void Shutdown();

		/// @brief 描画の基盤が初期化済みかを確認する。
		[[nodiscard]] bool IsCoreSystemAvailable() const noexcept;
		/// @brief コンピュート描画を呼ぶ前に、パイプライン管理が利用可能かを確認する。
		[[nodiscard]] bool IsComputePipelineAvailable() const noexcept;

		/// @brief この描画エンジンが所有するフレーム用の描画コマンドを受け渡す。
		[[nodiscard]] RenderCommandExecuter& GetRenderCommand() noexcept;

		/// @brief 次のフレームに描画するワールド空間の線を追加します。
		void DrawLine(
			const QFE::MATH::Vector3& start,
			const QFE::MATH::Vector3& end,
			const QFE::MATH::Vector4& color = { 1.0f, 1.0f, 1.0f, 1.0f });
		/// @brief キューに追加された線を現在のフレームに描画します。
		void RenderLines(
			const QFE::MATH::Matrix4x4& viewProjection,
			ViewPortHandle viewportHandle,
			ScissorRectHandle scissorRectHandle,
			RenderTargetHandle renderTargetHandle);

		/// @brief 定数バッファのデータを取得する.データの型はテンプレートで指定する.
		template<typename T>
		T* GetConstantBufferData(DirectXResourceHandle handle) {
			return resourceContainer_->template GetMappedData<T>(handle);
		}

		// * 各機能の取得 * //
		/// @brief DirectX12のデバイスラップクラスを取得する
		[[nodiscard]] DirectXDevice* GetDirectXDevice() const;
		/// @brief DirectX12のリソースコンテナクラスを取得する
		[[nodiscard]] DirectXResourceContainer* GetDirectXResourceContainer() const;
		/// @brief DirectX12のリソース割り当てクラスを取得する
		[[nodiscard]] DirectXResourceAllocator* GetDirectXResourceAllocator() const;
		/// @brief DirectX12のデスクリプタヒープ管理クラスを取得する
		[[nodiscard]] DescriptorHeapManager* GetDescriptorHeapManager() const;
		/// @brief DirectX12のコマンド管理クラスを取得する
		[[nodiscard]] DirectXCommandManager* GetDirectXCommandManager() const;
		/// @brief DirectX12のフェンス管理クラスを取得する
		[[nodiscard]] Fence* GetFence() const;
		/// @brief DirectX12のシェーダーリフレクションクラスを取得する
		[[nodiscard]] ShaderReflection* GetShaderReflection() const;
		/// @brief DirectX12のシェーダーコンパイルクラスを取得する
		[[nodiscard]] ShaderCompiler* GetShaderCompiler() const;
		/// @brief DirectX12のグラフィックパイプライン管理クラスを取得する
		[[nodiscard]] GraphicPipelineManager* GetGraphicPipelineManager() const;
		/// @brief DirectX12のコンピュートパイプライン管理クラスを取得する
		[[nodiscard]] ComputePipelineManager* GetComputePipelineManager() const;
		/// @brief シーン描画用のポストプロセスを取得する。コンピュート機能の初期化前と終了後は nullptr を返す。
		[[nodiscard]] ComputePostProcess* GetComputePostProcess() const noexcept;
		/// @brief DirectX12のテクスチャ管理クラスを取得する
		[[nodiscard]] TextureLoader* GetTextureLoader() const;
		/// @brief DirectX12のビューポートのコンテナを取得する
		[[nodiscard]] QFE::UniqueContainer<D3D12_VIEWPORT>& GetViewports();
		/// @brief DirectX12のシザリング矩形のコンテナを取得する
		[[nodiscard]] QFE::UniqueContainer<D3D12_RECT>& GetScissorRects();
		/// @brief DirectX12のレンダーターゲット管理クラスを取得する
		[[nodiscard]] RenderPass* GetRenderPass() const;
		/// @brief 頂点・インデックスバッファの登録情報を持つ MeshRegister を取得する。
		[[nodiscard]] MeshRegister& GetMeshRegister() const;

		/// @brief DirectX12の深度ステンシルバッファのリソースハンドルを取得する
		DirectXResourceHandle GetDepthStencilBufferHandle() const;

		/// @brief 描画用DSVとシェーダー用SRVを持つ深度テクスチャを作る。
		DirectXResourceHandle CreateDepthStencilBuffer(uint32_t width, uint32_t height);
		/// @brief 書き込み状態の深度テクスチャをクリアする。
		void ClearDepthStencil(DirectXResourceHandle depthStencilHandle);

	private:
		// シーン描画で使うリソースの構築は、共通の描画基盤を用意した後に行う。
		void InitializeTextureLoader();
		void InitializeComputePipeline();
		void InitializeLineRenderingPipeline();

		HWND hwnd_;// ウィンドウハンドル
		std::unique_ptr<DirectX12DebugCore> debugCore_;// DirectX12のデバッグコアクラス

		std::unique_ptr<DirectXDevice> directXDevice_;// DirectX12の共通管理クラス
		std::unique_ptr<DirectXResourceContainer> resourceContainer_;// DirectX12のリソース管理クラス
		std::unique_ptr<DirectXResourceAllocator> resourceAllocator_;// DirectX12のリソース割り当てクラス
		std::unique_ptr<MeshRegister> meshRegister_;
		std::unique_ptr<DescriptorHeapManager> descriptorHeapManager_;// デスクリプタヒープ管理クラス
		std::unique_ptr<DirectXCommandManager> commandManager_;// コマンド管理クラス
		std::unique_ptr<RenderPass> renderPass_;// 描画先管理クラス
		std::unique_ptr<Fence> fence_;// フェンス管理クラス

		std::unique_ptr<ShaderReflection> shaderReflection_;// シェーダーリフレクションクラス
		std::unique_ptr<ShaderCompiler> shaderCompiler_;// シェーダーコンパイルクラス
		std::unique_ptr<GraphicPipelineManager> graphicPipelineManager_;// グラフィックパイプライン管理クラス
		std::unique_ptr<ComputePipelineManager> computePipelineManager_;// コンピュートパイプライン管理クラス
		std::unique_ptr<ComputePostProcess> computePostProcess_; // コンピュート機能と同時に生成するポストプロセス

		std::unique_ptr<TextureLoader> textureLoader_;// テクスチャ管理クラス

		QFE::UniqueContainer<D3D12_VIEWPORT> viewports_;// ビューポートのコンテナ
		QFE::UniqueContainer<D3D12_RECT> scissorRects_;// シザリング矩形のコンテナ

		DirectXResourceHandle depthStencilBufferHandle_ = DirectXResourceHandle::Invalid;// 深度ステンシルバッファのリソースハンドル

#if defined(QFE_MODE_DEBUG) || defined(QFE_MODE_DEVELOPMENT)
		static constexpr std::size_t kMaxLineCount_ = 32768;
#else
		static constexpr std::size_t kMaxLineCount_ = 1024;
#endif
		// コマンドの実装からエンジンを参照しても、実行機のヘッダーへの依存は持ち込まない。
		std::unique_ptr<RenderCommandExecuter> renderCommand_;
		std::vector<LineVertex> lineVertices_;
		DirectXResourceHandle lineVertexBufferHandle_ = DirectXResourceHandle::Invalid;
		PSOHandle linePsoHdrHandle_ = PSOHandle::Invalid;
		PSOHandle linePsoSrgbHandle_ = PSOHandle::Invalid;
		PSOHandle linePsoUnormHandle_ = PSOHandle::Invalid;
	};
}
