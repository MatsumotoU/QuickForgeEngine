#pragma once
#include "core/graphic/IGraphicEngine.h"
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
	class TextureLoader;
	class RenderPass;
	class MeshRegister;
	class RenderCommandExecuter;

	/// @brief ビルトインテクスチャの種類を表す列挙型
	enum class BuiltInTextureType {
		DummyBlackCubeMap,
		DummyWhite1x1Texture
	};

	/// @brief GUI が既存の描画コマンドとヒープを共有するための情報。リソースの所有権はグラフィックエンジンに残る。
	struct D3D12GuiRenderResources {
		ID3D12Device* device;
		ID3D12GraphicsCommandList* commandList;
		UINT backBufferCount;
		DXGI_FORMAT rtvFormat;
		ID3D12DescriptorHeap* srvHeap;
		DescriptorHandles fontSrv;

		// ImTexture生成用のGet関数
		std::function<D3D12_GPU_DESCRIPTOR_HANDLE(QFE::GRAPHIC::TextureHandle)> getSrvGpuHandleFromTextureHandleFunc;
		std::function < D3D12_GPU_DESCRIPTOR_HANDLE(QFE::GRAPHIC::RenderTargetHandle)> getSrvGpuHandleFromRenderTargetHandleFunc;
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

		// * D3D12専用関数 * //
		/// @brief 初期化済みの描画基盤から GUI 用の情報とフォント用の SRV 枠を取得します。
		[[nodiscard]] D3D12GuiRenderResources AllocateGuiRenderResources();

		// * 呼び出し順と呼び出し回数が決まっている関数たち * //
		/// @brief 共通の描画基盤を作り、シーン描画を使う場合は必要なリソースも初期化する。
		void Initialize(const GraphicEngineConfig& config) override;
		/// @brief 描画の前処理を行います.描画の前に呼び出してください.
		void PreDraw() override;
		/// @brief 描画の後処理を行います.描画の後に呼び出してください.
		void PostDraw() override;
		/// @brief 終了処理を行います.グラフィックエンジンの終了時に呼び出してください.
		void Shutdown();

		// * 生成系関数 * //
		/// @brief 描画先を設定します
		RenderTargetHandle CreateOffscreen(uint32_t width, uint32_t height) override;
		/// @brief 描画パスから指定されたサイズで深度テクスチャを確保する。
		DepthStencilHandle CreateDepthStencilBuffer(uint32_t width, uint32_t height) override;

		// * ロード関数たち * //
		/// @brief テクスチャをファイルからGPUへアップロードする関数
		TextureHandle LoadTextureFromFile(const std::filesystem::path& texturePath, bool* isCubeMap = nullptr) override;
		/// @brief Core のメッシュデータを使って頂点とインデックスを GPU へ登録します。
		MeshHandle RegisterIndexedMesh(const std::string& meshName,
			const QFE::MATH::IndexedMeshData& meshData) override;
		/// @brief レンダーターゲットのテクスチャを取得します。
		TextureHandle GetRenderTargetTexture(RenderTargetHandle renderTarget);

		// * キャッシュ取得関数 * //
		/// @brief 既にロードされているテクスチャを取得します
		TextureHandle GetTexture(const std::string& name, bool cube) const override;
		/// @brief 既にロードされているメッシュを取得します
		MeshHandle GetMesh(const std::string& name) const override;
		/// @brief テクスチャローダーから指定種別のファイル名を取得する
		std::vector<std::string> GetRegisteredTextureNames(bool cube = false) const override;
		/// @brief メッシュ登録先からアセットの検索名を取得する
		std::vector<std::string> GetRegisteredMeshNames() const override;

		//* 描画用関数 *//
		/// @brief これから先の描画指令がどこに対して行うかを決める関数,再度変更があるまで変更を保持します.設定されていない場合Swapchainに書きこまれます
		void SetRenderTarget(RenderTargetHandle target, DepthStencilHandle depth) override;
		/// @brief 姿勢と投影条件をまとめて反映し、次のカメラ設定まで使用する。
		void SetCamera(const QFE::MATH::CameraData& camera) override;
		/// @brief これから先の描画指令が受けるライトの方向を設定します.ないなら真上当てられる.
		void SetDirectionalLight(
			const QFE::MATH::Vector3& dir, const QFE::MATH::Vector4& color, float intensity) override;
		/// @brief 3Dモデルの環境反射に使用するキューブマップを切り替える。
		void SetSkyBox(TextureHandle skyBox) override;

		/// @brief スカイボックスの描画
		void DrawSkyBox() override;
		/// @brief BuiltInシェーダで3Dメッシュを描画します,事前にカメラや照明、描画先の設定をしてください
		void DrawMesh3D(
			MeshHandle mesh, const QFE::MATH::EulerTransform& transform,
			const QFE::MATH::Vector4& color, TextureHandle texture,
			const QFE::MATH::EulerTransform& uvTransform, bool isPerspective = true,
			float metallic = 0.0f, float smoothness = 0.0f) override;
		/// @brief シーン階層を反映したワールド行列で描画する
		void DrawMesh3D(
			MeshHandle mesh, const MATH::Matrix4x4& world,
			const MATH::Vector4& color, TextureHandle texture,
			const MATH::EulerTransform& uvTransform, bool isPerspective,
			float metallic, float smoothness) override;
		/// @brief BuiltInシェーダーでスプライトを表示します,カメラと描画先の設定をしてください
		void DrawSprite2D(
			TextureHandle texture, const QFE::MATH::EulerTransform& transform, 
			const QFE::MATH::Vector4& color, const QFE::MATH::EulerTransform& uvTransform,
			bool isPerspective = false) override;
		/// @brief ある視点からの深度値を書きます
		void DrawDepth3D(
			const DepthStencilHandle depth, const MeshHandle mesh,
			const QFE::MATH::EulerTransform& objTransform,
			const QFE::MATH::CameraData& cameraData) override;

	private:
		// シーン描画で使うリソースの構築は、共通の描画基盤を用意した後に行う。
		void InitializeTextureLoader();
		void InitializeComputePipeline();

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

		std::unique_ptr<TextureLoader> textureLoader_;// テクスチャ管理クラス
		std::unique_ptr<RenderCommandExecuter> renderCommandExecuter_;// 描画のコマンドを積むクラス
	};
}
