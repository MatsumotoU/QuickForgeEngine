#pragma once
#include <functional>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <dxgidebug.h>
#include <dxcapi.h>
#include <string>

#include <map>
#include <memory>
#include <vector>

#include "memory/MultidimensionalArray.h"
#include "memory/SparseSets.h"

#include "graphics/dx12/GraphicEngineHandleTypes.h"
#include "graphics/dx12/vram/descriptors/ViewTypeFlags.h"
#include "pso/PipelineDescTypes.h"
#include "pso/InputElement.h"
#include "pso/RootParameterElement.h"
#include "pso/PipelineStateObject.h"

namespace QFE::GRAPHIC {
	/// @brief グラフィックスパイプラインを作るためのクラス群の前方宣言
	class ShaderReflection;
	class StaticSamplerTemplate;
	class ShaderPair;
	class RasterizerTemplate;
	class BlendStateTemplate;
	class DepthStencilDescTemplate;

	/// @brief グラフィックスパイプラインマネージャーの初期化情報をまとめた構造体
	struct GraphicPipelineManagerInitializeInfo {
		std::function<std::vector<InputElement>(IDxcBlob* shaderBlob)> getInputLayoutFunc;
		std::function<std::vector<RootParameterElement>(IDxcBlob* shaderBlob)> getRootParameterFunc;
		std::function<UINT(IDxcBlob* shaderBlob)> getRenderTargetCountFunc;
		std::function<IDxcBlob*(const std::wstring&, const wchar_t*)> compileFunc;
		ID3D12Device* device;
	};

	/// @brief グラフィックスパイプラインおよびルートシグネチャの管理クラス
	class GraphicPipelineManager final {
	public:
		explicit GraphicPipelineManager();
		~GraphicPipelineManager();
		GraphicPipelineManager(const GraphicPipelineManager&) = delete;
		GraphicPipelineManager& operator=(const GraphicPipelineManager&) = delete;
		GraphicPipelineManager(GraphicPipelineManager&&) = delete;
		GraphicPipelineManager& operator=(GraphicPipelineManager&&) = delete;

	public:
		/// @brief 初期化処理
		/// 初期化情報はメンバへコピーして保持する。
		void Initialize(const GraphicPipelineManagerInitializeInfo& initializeInfo);
		/// @brief 終了処理
		void Finalize();

		/// @brief BuiltInのPSOを生成します
		void CreateBuiltInPipelineStateObjects(ID3D12Device* device);

		/// @brief シェーダーペアを生成します
		ShaderPairHandle GenerateShaderPair(
			const ShaderPairElement& element);
		/// @brief パイプラインステートオブジェクトを生成します
		/// 各設定は参照で受け取り、新規作成時にだけ生成用の構造体へコピーする。
		PSOHandle GeneratePipelineStateObject(
			ShaderPairHandle shaderHandle, ID3D12Device* device,
			D3D12_PRIMITIVE_TOPOLOGY_TYPE topologyType, const D3D12_RASTERIZER_DESC& rasterizerDesc,
			const D3D12_BLEND_DESC& blendDesc, const D3D12_DEPTH_STENCIL_DESC& depthStencilDesc,
			DXGI_FORMAT renderTargetFormat = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB);
		/// @brief シェーダーペアと各種情報からパイプラインステートオブジェクトを生成します
		PSOHandle GeneratePipelineStateObject(
			ID3D12Device* device, ShaderPairHandle shaderHandle, BlendMode blendMode,
			RasterizerType rasterizerType, DepthStencilDescType depthStencilDescType,
			DXGI_FORMAT renderTargetFormat = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB,
			D3D12_PRIMITIVE_TOPOLOGY_TYPE topologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE);

		/// @brief PSOハンドルからパイプラインステートオブジェクトを取得します
		PipelineStateObject* GetPipelineStateObject(PSOHandle psoHandle) const;
		/// @brief PSOハンドルからパイプラインステートを取得します
		ID3D12PipelineState* GetPipelineState(PSOHandle psoHandle) const;
		/// @brief PSOハンドルからルートシグネチャを取得します
		ID3D12RootSignature* GetRootSignature(PSOHandle psoHandle) const;
		/// @brief PSOハンドルからルートパラメータのタイプを取得します
		std::vector<D3D12_ROOT_PARAMETER_TYPE> GetRootParameterTypes(PSOHandle psoHandle) const;
		/// @brief PSOハンドルから各ルートパラメータが要求するビュータイプを取得します
		std::vector<ViewTypeFlags> GetRootParameterViewTypes(PSOHandle psoHandle) const;
		UINT GetRootParameterIndex(PSOHandle pso, const std::string& name) const;
		/// @brief 共通のパイプライン管理クラスにビルトインの登録があるか確認する。
		[[nodiscard]] bool HasBuiltInPipelineStateObjects() const noexcept {
			return !builtInPairHandles_.empty();
		}

		/// @brief BuiltInのシェーダーペアと各情報からPSOハンドルを取得します
		PSOHandle GetBuiltInPSOHandle(
			BuiltInShaderPair builtInShaderPair, BlendMode blendMode,
			RasterizerType rasterizerType, DepthStencilDescType depthStencilDescType) const;
		
	private: // メンバ変数
		/// @brief BuiltInのシェーダーペアを生成します
		void GenerateBuiltInShaderPairs();
		/// @brief BuiltInのPSOを各情報すべてから生成します
		void GenerateBuiltInPSO(ID3D12Device* device);

		GraphicPipelineManagerInitializeInfo initializeInfo_;// 初期化情報を保持する構造体

		// グラフィックスパイプラインを管理するためのメンバ変数
		uint32_t shaderPairKeyCounter_ = 0;// シェーダーペアのキーを管理するカウンター
		std::map<std::string, uint32_t> shaderPairNameToKeyMap_;// シェーダーペアの名前からキーを取得するためのマップ
		SparseSet<std::unique_ptr<ShaderPair>> shaderPairs_;// シェーダーペアのマップ
		uint32_t pipelineStateObjectKeyCounter_ = 0;// パイプラインステートオブジェクトのキーを管理するカウンター
		std::map<std::string, uint32_t> pipelineStateObjectNameToKeyMap_;// パイプラインステートオブジェクトの名前からキーを取得するためのマップ
		SparseSet<std::unique_ptr<PipelineStateObject>> pipelineStateObjects_;// パイプラインステートオブジェクトのマップ
		std::map<BuiltInShaderPair, ShaderPairHandle> builtInPairHandles_;// BuiltInのPSOのハンドルを管理するマップ
		// pairHandle,blend,rasterize,depthの順番
		MultidimensionalArray<PSOHandle, 4> BuiltInPSOs_;// ビルトインのPSOを管理する多次元配列

		std::unique_ptr<StaticSamplerTemplate> staticSamplers_;// 静的サンプラーの管理クラス
		std::unique_ptr<RasterizerTemplate> rasterizerState_;// ラスタライザーステートの管理クラス
		std::unique_ptr<BlendStateTemplate> blendStates_;// ブレンドステートの管理クラス
		std::unique_ptr<DepthStencilDescTemplate> depthStencilDescTemplate_;// 深度ステンシルステートの管理クラス
	};
}
