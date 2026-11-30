#pragma once
#include "math/MathInclude.h"
#include "graphics/dx12/GraphicEngineHandleTypes.h"
#include "graphics/dx12/pipeline/pso/PipelineDescTypes.h"
#include "graphics/dx12/vram/descriptors/ViewTypeFlags.h"

#include "graphics/dx12/pipeline/rtpso/TLAS.h"

#define NOMINMAX
#include <Windows.h>
#include <d3d12.h>
#include <memory>
#include <string>
#include <vector>
#include <utility>

struct MeshVertexData;
struct RaytracingInstanceMeta;
using InstanceMetaCPU = RaytracingInstanceMeta;
struct RaytracingVertexAttribute;

namespace QFE::GRAPHIC {
	class IGraphicEngine;
}

/// @file DirectXResourceFramework.h
/// @brief DirectXリソースに関するグラフィックエンジンAPIを提供するヘッダーファイル
namespace QFE::GRAPHIC {

	/// @brief ファイルからテクスチャを読み込む関数
	bool LoadTextureFromFile(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		const std::string& filePath,
		QFE::GRAPHIC::DirectXResourceHandle& outTextureHandle);
	/// @brief 1x1の白色テクスチャのリソースハンドルを取得する関数
	bool GetWhite1x1TextureHandle(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		QFE::GRAPHIC::DirectXResourceHandle& outTextureHandle);
	/// @brief 1x1の黒色キューブマップテクスチャのリソースハンドルを取得する関数
	bool GetBlackCubeMapTextureHandle(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		QFE::GRAPHIC::DirectXResourceHandle& outTextureHandle);

	/// @brief UAVバリアの状態遷移を行う関数
	bool UAVBarrierTransition(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		const QFE::GRAPHIC::DirectXResourceHandle& resourceHandle);

	/// @brief リソースの状態を変更する関数
	bool TransitionResourceToState(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		const QFE::GRAPHIC::DirectXResourceHandle& resourceHandle,
		D3D12_RESOURCE_STATES newState);
	/// @brief リソースの配列サイズを取得する関数
	bool GetResourceArraySize(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		QFE::GRAPHIC::DirectXResourceHandle resourceHandle,
		size_t& outResourceArraySize);
	/// @brief レンダーターゲットのリソースハンドルを取得する関数
	bool GetRenderResourceHandle(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		QFE::GRAPHIC::RenderTargetHandle renderTargetHandle,
		QFE::GRAPHIC::DirectXResourceHandle& outResourceHandle);
	/// @brief 深度ステンシルバッファのリソースハンドルを取得する関数
	bool GetDepthStencilResourceHandle(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		QFE::GRAPHIC::DirectXResourceHandle& outDepthStencilHandle);

	/// @brief Object3d.GBuffer.PS用のルートリソースを作成する関数
	bool CreateObject3dGBufferRootResources(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		QFE::GRAPHIC::DirectXResourceHandle* rootResources,
		size_t rootResourcesSize);
	/// @brief カメラ位置バッファを作成する関数
	bool CreateCameraPosBuffer(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		const std::wstring& name,
		QFE::GRAPHIC::DirectXResourceHandle& outCameraPosBufferHandle);

	/// @brief 定数バッファを割り当てる関数
	bool AllocateConstantBuffer(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		const std::wstring& name,
		size_t bufferSize,
		QFE::GRAPHIC::DirectXResourceHandle& outConstantBufferHandle);
	/// @brief 構造化バッファを割り当てる関数
	bool AllocateStructuredBuffer(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		const std::wstring& name,
		size_t elementCount,
		size_t elementStride,
		QFE::GRAPHIC::DirectXResourceHandle& outStructuredBufferHandle);
	/// @brief CSから書き込み、シェーダーから読み取れる永続構造化バッファを作成する。
	bool CreateReadWriteStructuredBuffer(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		const std::wstring& name,
		size_t elementCount,
		size_t elementStride,
		QFE::GRAPHIC::DirectXResourceHandle& outStructuredBufferHandle);

	/// @brief 頂点バッファを作成する関数
	bool CreateVertexBuffer(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		const std::vector<MeshVertexData>& vertexPositions,
		const std::string& meshName,
		QFE::GRAPHIC::DirectXResourceHandle& outVertexBufferHandle);
	/// @brief インデックスバッファを作成する関数
	bool CreateIndexBuffer(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		const std::vector<uint32_t>& indices,
		const std::string& meshName,
		QFE::GRAPHIC::DirectXResourceHandle& outIndexBufferHandle);
	/// @brief BLASを作成する関数
	bool CreateBLAS(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		const std::vector<MeshVertexData>& vertices,
		const std::vector<uint32_t>& indices,
		const std::string& name,
		QFE::GRAPHIC::BLASHandle& outBLASHandle,
		bool allowUpdate = false);
	/// @brief UAVテクスチャを作成し、後続のCSで読み取る場合はSRVも作成する。
	bool CreateUAVBuffer(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		QFE::GRAPHIC::DirectXResourceHandle& outUAVBufferHandle,
		uint32_t width, uint32_t height, const std::wstring& name, bool createShaderResourceView = false);

	/// @brief Object3dのワールド行列とワールドビュー射影行列を更新する関数
	void UpdateObject3dWVPMatrix(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		const QFE::GRAPHIC::DirectXResourceHandle& transformMatrixBufferHandle,
		const QFE::MATH::EulerTransform& transform, const QFE::MATH::Matrix4x4& viewProjectionMatrix);
	/// @brief Object3dのワールド行列とワールドビュー射影行列を更新する関数
	void UpdateObject3dWVPMatrix(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		const QFE::GRAPHIC::DirectXResourceHandle& transformMatrixBufferHandle,
		const QFE::MATH::Matrix4x4& worldMatrix, const QFE::MATH::Matrix4x4& viewProjectionMatrix);
	/// @brief BLASのインスタンスバッファを更新する関数
	bool UpdateBLASInstanceBuffer(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		const std::vector<QFE::GRAPHIC::RaytracingInstance>& instances);

	/// @brief 頂点のデータから頂点位置を取得する関数
	std::vector<QFE::MATH::Vector3> GetModelVertexPositions(
		const MeshVertexData* vertices, size_t vertexCount);

	/// @brief バッファの容量を確保し、データをアップロードする関数
	// モデル群（modelDataMap）からグローバルバッファを平坦化する。
	// - globalVertexAttributes: UV と法線を頂点順に格納
	// - globalTriIndices: flattened indices [i0,i1,i2, i3,i4,i5, ...] (各 tri は 3 要素)
	// - outInstanceMeta: メッシュ（またはメッシュ単位のエントリ）ごとのメタ情報（InstanceID と一致させること）
	bool EnsureBufferCapacityAndUpload(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		QFE::GRAPHIC::DirectXResourceHandle& inOutHandle,
		const void* data, size_t byteSize, UINT elementStride,
		const std::string& name);

	/// @brief グローバルメッシュバッファをアップロードする関数
	// GPU に平坦化済データをアップロードして StructuredBuffer (SRV) を作る。
	// 成功時に outXXXHandle にリソースハンドルを格納する。
	// 注意: CreateResourceView の srvDesc のフィールド名はプロジェクト実装に合わせて調整してください。
	bool UploadGlobalMeshBuffers(
		QFE::GRAPHIC::IGraphicEngine* graphicEngine,
		const std::vector<RaytracingVertexAttribute>& globalVertexAttributes,
		const std::vector<uint32_t>& globalTriIndices,
		const std::vector<RaytracingInstanceMeta>& instanceMeta,
		QFE::GRAPHIC::DirectXResourceHandle& outUVHandle,
		QFE::GRAPHIC::DirectXResourceHandle& outTriHandle,
		QFE::GRAPHIC::DirectXResourceHandle& outInstanceMetaHandle);
}
