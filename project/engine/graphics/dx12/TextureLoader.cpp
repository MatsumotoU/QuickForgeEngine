#include "TextureLoader.h"
#include <cassert>
#include <filesystem>
#include <algorithm>
#include <cctype>

#include "string/MyString.h"

#include "EngineDefines.h"
#include "file/FileUtility.h"

using namespace QFE::GRAPHIC;

namespace {
	const std::string kDummyBlackCubeMapKey = "DummyBlackCubeMap";
	const std::string kDummyDummyWhite1x1TextureMapKey = "DummyWhite1x1Texture";
	bool IsDds(const std::filesystem::path& path) {
		std::string extension = path.extension().string();
		std::transform(extension.begin(), extension.end(), extension.begin(),
			[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		return extension == ".dds";
	}
}

void TextureLoader::Initialize(TextureLoaderInitializeInfo info) {
	initializeInfo_ = std::move(info);

	// COMの初期化
	HRESULT hr = CoInitializeEx(0, COINIT_MULTITHREADED);
	assert(SUCCEEDED(hr));
	static_cast<void>(hr);

	// ダミーの黒いキューブマップを作成して保存する
	CreateTextureFromScratchImage(CreateDummyBlackCubeMap(), kDummyBlackCubeMapKey, D3D12_SRV_DIMENSION_TEXTURECUBE);
	// ダミーの白い1x1テクスチャを作成して保存する
	CreateTextureFromScratchImage(CreateDummyWhite1x1Texture(), kDummyDummyWhite1x1TextureMapKey, D3D12_SRV_DIMENSION_TEXTURE2D);
}
/// @brief 終了処理
void TextureLoader::Finalize() {
// ログ専用の情報収集は出力時だけ行う。
#if defined(USE_LOG) || defined(QFE_OPTIMIZE_OFF)
	QFE_LOG("TextureLoader: Finalize, releasing all textures");
	for (const auto& [name, data] : textureDataMap_) {
		QFE_LOG(std::format("TextureLoader: Releasing texture '{}', handle {}", name, static_cast<uint32_t>(data.resourceHandle)));
	}
#endif

	textureDataMap_.clear();	
	CoUninitialize();
}

DirectXResourceHandle TextureLoader::Find(const std::string& name, bool cube) const {
	// 旧シーンの相対パスも登録時と同じファイル名で検索する。
	const auto it = textureDataMap_.find(name.substr(name.find_last_of("/\\") + 1));
	if (it == textureDataMap_.end() || it->second.sourcePath.empty() ||
		it->second.scratchImage.GetMetadata().IsCubemap() != cube) return DirectXResourceHandle::Invalid;
	return it->second.resourceHandle;
}

std::vector<std::string> TextureLoader::GetRegisteredNames(bool cube) const {
	std::vector<std::string> names;
	names.reserve(textureDataMap_.size());
	for (const auto& [name, data] : textureDataMap_) {
		// ダミー画像とメモリ由来の内部キーはファイル名で検索できない
		if (!data.sourcePath.empty() && data.scratchImage.GetMetadata().IsCubemap() == cube) {
			names.push_back(name);
		}
	}
	std::sort(names.begin(), names.end());
	return names;
}

DirectXResourceHandle TextureLoader::LoadTexture(const std::filesystem::path& filePath, bool* isCubeMap) {
	const auto fileName = QFE::FILE::GetFileName(filePath);
	if (const auto it = textureDataMap_.find(fileName); it != textureDataMap_.end()) {
		const ImageData& cached = it->second;
		// 名前だけの取得はカレントディレクトリに依存させない。
		// 登録元の指定がある場合は別フォルダの同名画像、または内部用キーとの衝突を拒否する。
		if (cached.sourcePath.empty() ||
			(filePath.has_parent_path() && cached.sourcePath != std::filesystem::absolute(filePath).lexically_normal())) {
			QFE_LOG("Duplicate texture: " + fileName, LogLevel::Error);
			return DirectXResourceHandle::Invalid;
		}
		if (isCubeMap) {
			*isCubeMap = cached.scratchImage.GetMetadata().IsCubemap();
		}
		return cached.resourceHandle;
	}

	// ファイルからScratchImageをロードする
	DirectX::ScratchImage scratchImage = LoadScratchImageFromFile(filePath);

	// 2D と単一のキューブマップだけを対応する SRV で公開する。
	const DirectX::TexMetadata& metadata = scratchImage.GetMetadata();
	const bool cube = metadata.IsCubemap();
	if (isCubeMap) {
		*isCubeMap = cube;
	}
	if (metadata.dimension != DirectX::TEX_DIMENSION_TEXTURE2D || metadata.arraySize != (cube ? 6u : 1u)) {
		return DirectXResourceHandle::Invalid;
	}
	const D3D12_SRV_DIMENSION dimension = cube ? D3D12_SRV_DIMENSION_TEXTURECUBE : D3D12_SRV_DIMENSION_TEXTURE2D;

	// 内部でリソース作成、SRV作成、アップロード、マップ保存
	const auto handle = CreateTextureFromScratchImage(std::move(scratchImage), fileName, dimension);
	if (handle != DirectXResourceHandle::Invalid) {
		textureDataMap_.at(fileName).sourcePath = std::filesystem::absolute(filePath).lexically_normal();
	}
	return handle;
}

DirectXResourceHandle TextureLoader::LoadTextureFromMemory(
	const std::string& key, const uint8_t* data, size_t size) {
	if (const auto existing = textureDataMap_.find(key); existing != textureDataMap_.end()) {
		return existing->second.resourceHandle;
	}
	if (data == nullptr || size == 0) return DirectXResourceHandle::Invalid;

	DirectX::ScratchImage image;
	HRESULT hr = DirectX::LoadFromWICMemory(
		data, size, DirectX::WIC_FLAGS_FORCE_SRGB, nullptr, image);
	if (FAILED(hr)) {
		QFE_LOG(std::format("TextureLoader: Failed to decode embedded texture '{}'", key));
		return DirectXResourceHandle::Invalid;
	}

	DirectX::ScratchImage finalImage;
	if (image.GetMetadata().width * image.GetMetadata().height == 1) {
		hr = finalImage.InitializeFromImage(*image.GetImage(0, 0, 0));
	} else {
		hr = DirectX::GenerateMipMaps(
			image.GetImages(), image.GetImageCount(), image.GetMetadata(),
			DirectX::TEX_FILTER_SRGB, 0, finalImage);
	}
	if (FAILED(hr)) {
		QFE_LOG(std::format("TextureLoader: Failed to prepare embedded texture '{}'", key));
		return DirectXResourceHandle::Invalid;
	}
	return CreateTextureFromScratchImage(
		std::move(finalImage), key, D3D12_SRV_DIMENSION_TEXTURE2D);
}

DirectXResourceHandle TextureLoader::GetDummyBlackCubeMapHandle() const {
	return textureDataMap_.at(kDummyBlackCubeMapKey).resourceHandle;
}

DirectXResourceHandle TextureLoader::GetDummyWhite1x1TextureHandle() const {
	return textureDataMap_.at(kDummyDummyWhite1x1TextureMapKey).resourceHandle;
}

DirectX::ScratchImage QFE::GRAPHIC::TextureLoader::LoadScratchImageFromFile(const std::filesystem::path& filePath) {
	// ファイルパスにファイルがあるかどうかを確認
	if (!QFE::FILE::HasFile(filePath)) {
		QFE_REPORT_SYSTEM_ERROR(std::string("TextureLoader: File not found - ") + ConvertString(filePath.wstring()), SystemError::Abort);
	}

	// テクスチャファイルを読み込んでScratchImageを作成する
	DirectX::ScratchImage image{};
	// Windows API にはネイティブのワイド文字パスを直接渡す。
	HRESULT hr;

	// ファイルの拡張子を確認して、DDSファイルならLoadFromDDSFile、そうでなければLoadFromWICFileを呼び出す
	if (IsDds(filePath)) {
		QFE_LOG(std::format("TextureLoader: Loading DDS file '{}'", ConvertString(filePath.wstring())));
		hr = DirectX::LoadFromDDSFile(filePath.c_str(), DirectX::DDS_FLAGS_NONE, nullptr, image);
		// 自動探索中に壊れた DDS があっても他の画像は読み込めるようにする。
		if (FAILED(hr)) {
			QFE_LOG(std::format("TextureLoader: Failed to load DDS '{}'", ConvertString(filePath.wstring())));
			return {};
		}
	} else {
		QFE_LOG(std::format("TextureLoader: Loading WIC file '{}'", ConvertString(filePath.wstring())));
		hr = DirectX::LoadFromWICFile(filePath.c_str(), DirectX::WIC_FLAGS_FORCE_SRGB, nullptr, image);
	}
	assert(SUCCEEDED(hr));

// ログ専用の情報収集は出力時だけ行う。
#if defined(USE_LOG) || defined(QFE_OPTIMIZE_OFF)
	// 読み込んだテクスチャのメタデータをログに出力する
	const DirectX::TexMetadata& metadata = image.GetMetadata();
	QFE_LOG(std::format("TextureLoader: Loaded texture from '{}'", ConvertString(filePath.wstring())));
	QFE_LOG(ConvertString(std::format(L"TextureLoader: width={},height={},arraySize={}", metadata.width, metadata.height, metadata.arraySize)));
#endif

	// ミップマップの生成が必要かチェック
	DirectX::ScratchImage finalImage{};
	if (image.GetMetadata().width * image.GetMetadata().height != 1) {
		if (DirectX::IsCompressed(image.GetMetadata().format)) {
			QFE_LOG(std::format("TextureLoader: Compressed texture, skipping runtime mipmap generation '{}'", ConvertString(filePath.wstring())));
			finalImage = std::move(image);
		} else {
			QFE_LOG(std::format("TextureLoader: Generating mipmaps for texture '{}'", ConvertString(filePath.wstring())));
			hr = DirectX::GenerateMipMaps(
				image.GetImages(), image.GetImageCount(), image.GetMetadata(),
				DirectX::TEX_FILTER_SRGB, 0, finalImage);
		}
		assert(SUCCEEDED(hr));
	} else {
		// 1x1 のキューブマップでも全6面とメタデータを維持する。
		finalImage = std::move(image);
	}

	return finalImage; // 読み込み・加工が済んだScratchImageをそのまま返す
}

DirectXResourceHandle TextureLoader::CreateResourceFromMetadata(const DirectX::TexMetadata& metadata) {
	// メタデータの内容をもとにリソース記述子を設定
	D3D12_RESOURCE_DESC resourceDesc = {};
	resourceDesc.Width = static_cast<UINT>(metadata.width); // 横幅
	resourceDesc.Height = static_cast<UINT>(metadata.height); // 縦幅
	resourceDesc.MipLevels = static_cast<UINT16>(metadata.mipLevels); // ミップマップのレベル数
	resourceDesc.DepthOrArraySize = static_cast<UINT16>(metadata.arraySize); // 配列サイズまたは深度
	resourceDesc.Format = metadata.format;// DXGI_FORMATで指定されたフォーマット
	resourceDesc.SampleDesc.Count = 1;// サンプル数（マルチサンプリングを使用しない場合は1）
	resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION(metadata.dimension);// リソースの次元（1D、2D、3Dなど）

	// メタデータの整合性を確認
	if (resourceDesc.Width == 0 || resourceDesc.Height == 0 || resourceDesc.MipLevels == 0 || resourceDesc.DepthOrArraySize == 0) {
		QFE_REPORT_SYSTEM_ERROR(std::string("TextureLoader: Invalid texture metadata - width, height, mipLevels, and arraySize must be greater than 0"), SystemError::Abort);
	}

	// リソースの作成
	return initializeInfo_.createResourceFunc(resourceDesc);
}

void TextureLoader::UploadTextureData(DirectXResourceHandle resourceHandle, const DirectX::ScratchImage& mipImages) {
	std::vector<D3D12_SUBRESOURCE_DATA> subresources;
	subresources.clear();
	// サブリソースデータを準備
	DirectX::PrepareUpload(initializeInfo_.device, mipImages.GetImages(), mipImages.GetImageCount(), mipImages.GetMetadata(), subresources);
	// テクスチャデータをGPUにアップロードする関数を呼び出す
	initializeInfo_.uploadTextureDataFunc(resourceHandle, subresources);
}

bool QFE::GRAPHIC::TextureLoader::CreateShaderResourceView(
	const DirectX::TexMetadata& metadata, D3D12_SRV_DIMENSION texture, DirectXResourceHandle resourceHandle) {

	// メタデータを元にSRVの記述子を設定
	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
	srvDesc.Format = metadata.format;
	srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	srvDesc.ViewDimension = texture;
	// ビューの種類に対応する共用体メンバーにミップ数を設定する。
	if (texture == D3D12_SRV_DIMENSION_TEXTURECUBE) {
		srvDesc.TextureCube.MipLevels = static_cast<UINT>(metadata.mipLevels);
	} else {
		srvDesc.Texture2D.MipLevels = static_cast<UINT>(metadata.mipLevels);
	}
	// SRVの作成
	return initializeInfo_.createShaderResourceViewFunc(resourceHandle, srvDesc);
}

DirectXResourceHandle QFE::GRAPHIC::TextureLoader::CreateTextureFromScratchImage(
	DirectX::ScratchImage scratchImage, const std::string& name, D3D12_SRV_DIMENSION texture) {
	// ScratchImageからメタデータを取得
	const DirectX::TexMetadata& metadata = scratchImage.GetMetadata();
	// リソースの作成
	DirectXResourceHandle resourceHandle = CreateResourceFromMetadata(metadata);
	if (resourceHandle == DirectXResourceHandle::Invalid) return resourceHandle;
	// SRVの作成
	if (!CreateShaderResourceView(metadata, texture, resourceHandle)) {
		initializeInfo_.removeResourceFunc(resourceHandle);
		return DirectXResourceHandle::Invalid;
	}
	// データのアップロード
	UploadTextureData(resourceHandle, scratchImage);

	// マップに保存
	textureDataMap_[name] = ImageData{};
	textureDataMap_[name].resourceHandle = resourceHandle;
	textureDataMap_[name].scratchImage = std::move(scratchImage);
	return resourceHandle;
}

DirectX::ScratchImage TextureLoader::CreateDummyBlackCubeMap() {
	// 空のScratchImageを作成
	DirectX::ScratchImage scratchImage{};
	
	// 1x1サイズ、RGBA8ビット、1キューブ(6面)、ミップマップレベル1で初期化
	HRESULT hr = scratchImage.InitializeCube(DXGI_FORMAT_R8G8B8A8_UNORM, 1, 1, 1, 1);
	if (!SUCCEEDED(hr)) {
		QFE_REPORT_SYSTEM_ERROR("TextureLoader: Failed to initialize dummy cube map", SystemError::Abort);
	}

	// 全ての面のピクセルデータを0（黒）で塗りつぶす
	const DirectX::Image* images = scratchImage.GetImages();
	for (size_t i = 0; i < scratchImage.GetImageCount(); ++i) {
		memset(images[i].pixels, 0, images[i].rowPitch * images[i].height);
	}

	return scratchImage;
}

DirectX::ScratchImage TextureLoader::CreateDummyWhite1x1Texture() {
	DirectX::ScratchImage scratchImage{};

	// 普通の2Dテクスチャとして初期化する（幅1, 高1, 配列数1, ミップ1）
	HRESULT hr = scratchImage.Initialize2D(DXGI_FORMAT_R8G8B8A8_UNORM, 1, 1, 1, 1);
	if (!FAILED(hr)) { /* エラー処理 */ }

	// 1枚だけなので、images[0]（先頭）を白(255)で塗りつぶす
	const DirectX::Image* images = scratchImage.GetImages();
	std::memset(images[0].pixels, 255, images[0].rowPitch * images[0].height);

	return scratchImage; // 安全に外へ返却
}

