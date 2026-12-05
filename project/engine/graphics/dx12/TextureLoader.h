/**
 * @file TextureLoader.h
 * @brief テクスチャの読み込みとSRV管理を行うクラス
 */

#pragma once
#include <string>
#include <cstddef>
#include <cstdint>
#include <vector>
#include <functional>
#include <unordered_map>
#include <d3d12.h>

#include "DirectXTex/d3dx12.h"
#include "DirectXTex/DirectXTex.h"

#include "math/vector/Vector2.h"
#include "graphics/dx12/vram/descriptors/DescriptorHandles.h"

#include "graphics/dx12/GraphicEngineHandleTypes.h"

namespace QFE::GRAPHIC {
	/// @brief TextureLoaderクラスの初期化に必要な情報と関数をまとめた構造体
	struct TextureLoaderInitializeInfo {
		ID3D12Device* device;
		std::function<DirectXResourceHandle(const D3D12_RESOURCE_DESC&)> createResourceFunc;// テクスチャリソースを作成する関数
		std::function<bool(DirectXResourceHandle, const D3D12_SHADER_RESOURCE_VIEW_DESC&)> createShaderResourceViewFunc;// シェーダーリソースビューを作成する関数
		std::function<void(DirectXResourceHandle)> removeResourceFunc; // 作成に失敗したリソースを解放する。
		std::function<void(DirectXResourceHandle,const std::vector<D3D12_SUBRESOURCE_DATA>&)> uploadTextureDataFunc;// テクスチャデータをGPUにアップロードする関数
	};

	/// @brief このクラスで保持する画像データ
	struct ImageData {
		ImageData() = default;
		ImageData(const ImageData&) = delete;
		ImageData& operator=(const ImageData&) = delete;
		ImageData(ImageData&&) = default;
		ImageData& operator=(ImageData&&) = default;

		DirectXResourceHandle resourceHandle = DirectXResourceHandle::Invalid;// 結びついているテクスチャリソースのハンドル
		DirectX::ScratchImage scratchImage;
	};

	/// @brief テクスチャの読み込み、リソースのハンドルとテクスチャ名を結び付けて保存するクラス
	class TextureLoader final {
	public:
		/// @brief 初期化処理
		void Initialize(TextureLoaderInitializeInfo info);
		/** @brief 終了処理 */
		void Finalize();

		/// @brief 画像ファイルを読み込む、返り値はリソースハンドル
		[[nodiscard]] DirectXResourceHandle LoadTexture(const std::string& filePath);
		/// @brief MSDF の距離値を線形のまま読み込み、離れた文字が混ざるのでミップを作らない。
		[[nodiscard]] DirectXResourceHandle LoadMsdfAtlas(const std::string& filePath, uint32_t width, uint32_t height);
		/// @brief PNG/JPEG 等の画像ファイルをメモリから読み込む
		[[nodiscard]] DirectXResourceHandle LoadTextureFromMemory(
			const std::string& key, const uint8_t* data, size_t size);
		/// @brief ダミーの黒いキューブマップのハンドルを取得
		[[nodiscard]] DirectXResourceHandle GetDummyBlackCubeMapHandle() const;
		/// @brief ダミーの白い1x1テクスチャのハンドルを取得
		[[nodiscard]] DirectXResourceHandle GetDummyWhite1x1TextureHandle() const;

	private:
		/// @brief 画像ファイルを読み込んでDirectX::ScratchImageを作成する関数
		DirectX::ScratchImage LoadScratchImageFromFile(const std::string& filePath);
		/// @brief metadataを元にテクスチャリソースを作成し、リソースハンドルを返す関数
		DirectXResourceHandle CreateResourceFromMetadata(const DirectX::TexMetadata& metadata);
		/// @brief テクスチャデータをGPUにアップロードする関数
		void UploadTextureData(DirectXResourceHandle resourceHandle,const DirectX::ScratchImage& mipImages);
		/// @brief metadataを元にSRVを作成する関数
		bool CreateShaderResourceView(
			const DirectX::TexMetadata& metadata, D3D12_SRV_DIMENSION texture, DirectXResourceHandle resourceHandle);
		/// @brief ScratchImageと名前からテクスチャとして使えるようにする関数。SRVにも登録する
		DirectXResourceHandle CreateTextureFromScratchImage(
			DirectX::ScratchImage scratchImage, const std::string& name, D3D12_SRV_DIMENSION texture);

		/// @brief ダミーの黒いキューブマップを作成する
		DirectX::ScratchImage CreateDummyBlackCubeMap();
		/// @brief ダミーの白い1x1テクスチャを作成する
		DirectX::ScratchImage CreateDummyWhite1x1Texture();

		TextureLoaderInitializeInfo initializeInfo_;
		std::unordered_map<std::string, ImageData> textureDataMap_;// ファイル名と画像データの対応を管理するマップ
	};

}
