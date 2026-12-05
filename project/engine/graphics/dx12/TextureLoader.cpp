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
	// 白テクスチャの登録と取得で同じキーを使う。
	const std::string kDummyWhite1x1TextureMapKey = "DummyWhite1x1Texture";
	std::filesystem::path Utf8Path(const std::string& text) {
		return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(text.data()), text.size()));
	}
	bool IsDds(const std::string& path) {
		std::string extension = Utf8Path(path).extension().string();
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
	CreateTextureFromScratchImage(CreateDummyWhite1x1Texture(), kDummyWhite1x1TextureMapKey, D3D12_SRV_DIMENSION_TEXTURE2D);
}
/// @brief 終了処理
void TextureLoader::Finalize() {
#ifdef QFE_OPTIMIZE_OFF
	QFE_LOG("TextureLoader: Finalize, releasing all textures");
	for (const auto& [name, data] : textureDataMap_) {
		QFE_LOG(std::format("TextureLoader: Releasing texture '{}', handle {}", name, static_cast<uint32_t>(data.resourceHandle)));
	}
#endif

	textureDataMap_.clear();	
	CoUninitialize();
}

DirectXResourceHandle TextureLoader::LoadTexture(const std::string& filePath) {
	QFE_LOG(std::format("TextureLoader: LoadPath {}", filePath));
	const auto normalized = Utf8Path(filePath).lexically_normal().generic_u8string();
	std::string fileName(reinterpret_cast<const char*>(normalized.data()), normalized.size());

	// 既に読み込み済みのファイルかどうかチェック（キーは一貫して fileName を使う）
	if (textureDataMap_.contains(fileName)) {
		DirectXResourceHandle existingHandle = textureDataMap_[fileName].resourceHandle;
		QFE_LOG(
			std::format("TextureLoader: Texture '{}' already loaded, returning existing handle {}",
			filePath, static_cast<uint32_t>(existingHandle)));
		return existingHandle;
	}

	// ファイルからScratchImageをロードする
	DirectX::ScratchImage scratchImage = LoadScratchImageFromFile(filePath);
	// 読み込めなかった画像は登録せず、描画側がこの要求だけを飛ばせるようにする。
	if (scratchImage.GetImageCount() == 0) return DirectXResourceHandle::Invalid;

	// DDSかそれ以外かでSRVの形を判定
	D3D12_SRV_DIMENSION dimension = D3D12_SRV_DIMENSION_TEXTURE2D;
	if (IsDds(filePath)) {
		dimension = D3D12_SRV_DIMENSION_TEXTURECUBE;
	}

	// 内部でリソース作成、SRV作成、アップロード、マップ保存
	return CreateTextureFromScratchImage(std::move(scratchImage), fileName, dimension);
}

DirectXResourceHandle TextureLoader::LoadMsdfAtlas(const std::string& filePath, uint32_t width, uint32_t height) {
	// 同じ PNG を通常のスプライトにも使えるよう、線形で読み込む場合は別のキーを使う。
	const std::string key = std::format("msdf:{}x{}:{}", width, height, filePath);
	if (const auto existing = textureDataMap_.find(key); existing != textureDataMap_.end()) {
		return existing->second.resourceHandle;
	}
	DirectX::ScratchImage image;
	const auto path = Utf8Path(filePath);
	if (FAILED(DirectX::LoadFromWICFile(path.c_str(), DirectX::WIC_FLAGS_IGNORE_SRGB, nullptr, image)) ||
		image.GetMetadata().width != width || image.GetMetadata().height != height) {
		return DirectXResourceHandle::Invalid;
	}
	return CreateTextureFromScratchImage(std::move(image), key, D3D12_SRV_DIMENSION_TEXTURE2D);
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
	return textureDataMap_.at(kDummyWhite1x1TextureMapKey).resourceHandle;
}

DirectX::ScratchImage QFE::GRAPHIC::TextureLoader::LoadScratchImageFromFile(const std::string& filePath) {
	// ファイルパスにファイルがあるかどうかを確認
	if (!QFE::FILE::HasFile(filePath)) {
		QFE_LOG(std::string("TextureLoader: File not found - ") + filePath);
		return {};
	}

	// テクスチャファイルを読み込んでScratchImageを作成する
	DirectX::ScratchImage image{};
	std::wstring filePathW = ConvertString(filePath);
	HRESULT hr;

	// ファイルの拡張子を確認して、DDSファイルならLoadFromDDSFile、そうでなければLoadFromWICFileを呼び出す
	if (IsDds(filePath)) {
		QFE_LOG(std::format("TextureLoader: Loading DDS file '{}'", filePath));
		hr = DirectX::LoadFromDDSFile(filePathW.c_str(), DirectX::DDS_FLAGS_NONE, nullptr, image);
	} else {
		QFE_LOG(std::format("TextureLoader: Loading WIC file '{}'", filePath));
		hr = DirectX::LoadFromWICFile(filePathW.c_str(), DirectX::WIC_FLAGS_FORCE_SRGB, nullptr, image);
	}
	if (FAILED(hr)) {
		QFE_LOG(std::string("TextureLoader: Failed to decode texture - ") + filePath);
		return {};
	}

#ifdef QFE_OPTIMIZE_OFF
	// 読み込んだテクスチャのメタデータをログに出力する（最適化オフのときのみ）
	const DirectX::TexMetadata& metadata = image.GetMetadata();
	QFE_LOG(std::format("TextureLoader: Loaded texture from '{}'", filePath));
	QFE_LOG(ConvertString(std::format(L"TextureLoader: width={},height={},arraySize={}", metadata.width, metadata.height, metadata.arraySize)));
#endif

	// ミップマップの生成が必要かチェック
	DirectX::ScratchImage finalImage{};
	if (image.GetMetadata().width * image.GetMetadata().height != 1) {
		if (DirectX::IsCompressed(image.GetMetadata().format)) {
			QFE_LOG(std::format("TextureLoader: Compressed texture, skipping runtime mipmap generation '{}'", filePath));
			finalImage = std::move(image);
		} else {
			QFE_LOG(std::format("TextureLoader: Generating mipmaps for texture '{}'", filePath));
			hr = DirectX::GenerateMipMaps(
				image.GetImages(), image.GetImageCount(), image.GetMetadata(),
				DirectX::TEX_FILTER_SRGB, 0, finalImage);
		}
	} else {
		// 1x1のテクスチャはそのまま
		hr = finalImage.InitializeFromImage(*image.GetImage(0, 0, 0));
	}
	// ミップマップ生成や画像のコピーに失敗した場合も、不完全なデータを GPU に渡さない。
	if (FAILED(hr)) return {};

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
	srvDesc.ViewDimension = texture;// 2Dテクスチャとして設定
	srvDesc.Texture2D.MipLevels = static_cast<UINT>(metadata.mipLevels);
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

