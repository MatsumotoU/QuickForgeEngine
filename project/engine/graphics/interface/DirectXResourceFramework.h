#pragma once
#include "math/MathInclude.h"
#include "graphics/dx12/GraphicEngineHandleTypes.h"
#include "graphics/dx12/pipeline/pso/PipelineDescTypes.h"
#include "graphics/dx12/vram/descriptors/ViewTypeFlags.h"

#define NOMINMAX
#include <Windows.h>
#include <d3d12.h>
#include <memory>
#include <span>
#include <string>
#include <vector>
#include <utility>

struct MeshVertexData;

/// @file DirectXResourceFramework.h
/// @brief DirectXリソースに関するグラフィックエンジンAPIを提供するヘッダーファイル
namespace QFE::GRAPHIC {
	// リソース管理機能を直接使うため、エンジンを受け取る関数は D3D12 実装を要求する。
	class D3D12GraphicEngine;
	class DirectXResourceContainer;

	/// @brief ファイルからテクスチャを読み込む関数
	bool LoadTextureFromFile(
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		const std::string& filePath,
		QFE::GRAPHIC::DirectXResourceHandle& outTextureHandle);
	/// @brief 1x1の白色テクスチャのリソースハンドルを取得する関数
	bool GetWhite1x1TextureHandle(
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		QFE::GRAPHIC::DirectXResourceHandle& outTextureHandle);
	/// @brief 1x1の黒色キューブマップテクスチャのリソースハンドルを取得する関数
	bool GetBlackCubeMapTextureHandle(
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		QFE::GRAPHIC::DirectXResourceHandle& outTextureHandle);

	/// @brief UAVバリアの状態遷移を行う関数
	bool UAVBarrierTransition(
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		const QFE::GRAPHIC::DirectXResourceHandle& resourceHandle);

	/// @brief リソースの状態を変更する関数
	bool TransitionResourceToState(
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		const QFE::GRAPHIC::DirectXResourceHandle& resourceHandle,
		D3D12_RESOURCE_STATES newState);
	/// @brief リソースの配列サイズを取得する関数
	bool GetResourceArraySize(
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		QFE::GRAPHIC::DirectXResourceHandle resourceHandle,
		size_t& outResourceArraySize);
	/// @brief レンダーターゲットのリソースハンドルを取得する関数
	bool GetRenderResourceHandle(
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		QFE::GRAPHIC::RenderTargetHandle renderTargetHandle,
		QFE::GRAPHIC::DirectXResourceHandle& outResourceHandle);
	/// @brief 深度ステンシルバッファのリソースハンドルを取得する関数
	bool GetDepthStencilResourceHandle(
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		QFE::GRAPHIC::DirectXResourceHandle& outDepthStencilHandle);

	/// @brief Object3d.GBuffer.PS用のルートリソースを作成する関数
	bool CreateObject3dGBufferRootResources(
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		QFE::GRAPHIC::DirectXResourceHandle* rootResources,
		size_t rootResourcesSize);
	/// @brief カメラ位置バッファを作成する関数
	bool CreateCameraPosBuffer(
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		const std::wstring& name,
		QFE::GRAPHIC::DirectXResourceHandle& outCameraPosBufferHandle);

	/// @brief 定数バッファを割り当てる関数
	bool AllocateConstantBuffer(
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		const std::wstring& name,
		size_t bufferSize,
		QFE::GRAPHIC::DirectXResourceHandle& outConstantBufferHandle);
	/// @brief 構造化バッファを割り当てる関数
	bool AllocateStructuredBuffer(
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		const std::wstring& name,
		size_t elementCount,
		size_t elementStride,
		QFE::GRAPHIC::DirectXResourceHandle& outStructuredBufferHandle);
	/// @brief CSから書き込み、シェーダーから読み取れる永続構造化バッファを作成する。
	bool CreateReadWriteStructuredBuffer(
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		const std::wstring& name,
		size_t elementCount,
		size_t elementStride,
		QFE::GRAPHIC::DirectXResourceHandle& outStructuredBufferHandle);

	/// @brief 頂点バッファを作成する関数
	bool CreateVertexBuffer(
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		const std::vector<MeshVertexData>& vertexPositions,
		const std::string& meshName,
		QFE::GRAPHIC::DirectXResourceHandle& outVertexBufferHandle);
	/// @brief マップ済みの頂点バッファを同じ頂点数のデータで上書きする。GPU の使用完了後に呼ぶ。
	bool UpdateVertexBuffer(DirectXResourceContainer& resources, DirectXResourceHandle handle,
		std::span<const MeshVertexData> vertices);
	/// @brief インデックスバッファを作成する関数
	bool CreateIndexBuffer(
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		const std::vector<uint32_t>& indices,
		const std::string& meshName,
		QFE::GRAPHIC::DirectXResourceHandle& outIndexBufferHandle);

	/// @brief UAVテクスチャを作成し、後続のCSで読み取る場合はSRVも作成する。
	bool CreateUAVBuffer(
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		QFE::GRAPHIC::DirectXResourceHandle& outUAVBufferHandle,
		uint32_t width, uint32_t height, const std::wstring& name, bool createShaderResourceView = false);

	/// @brief Object3dのワールド行列とワールドビュー射影行列を更新する関数
	void UpdateObject3dWVPMatrix(
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		const QFE::GRAPHIC::DirectXResourceHandle& transformMatrixBufferHandle,
		const QFE::MATH::EulerTransform& transform, const QFE::MATH::Matrix4x4& viewProjectionMatrix);
	/// @brief Object3dのワールド行列とワールドビュー射影行列を更新する関数
	void UpdateObject3dWVPMatrix(
		QFE::GRAPHIC::D3D12GraphicEngine* graphicEngine,
		const QFE::GRAPHIC::DirectXResourceHandle& transformMatrixBufferHandle,
		const QFE::MATH::Matrix4x4& worldMatrix, const QFE::MATH::Matrix4x4& viewProjectionMatrix);
}
