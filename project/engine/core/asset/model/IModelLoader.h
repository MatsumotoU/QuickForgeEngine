#pragma once
#include <filesystem>
#include <cstdint>
#include <string>
#include <vector>

// Core がシェーダーや AssetFactory の実装ヘッダーに依存しないようにする。
struct MeshVertexData;

namespace QFE::ASSET {
	struct ModelData;
	struct SkinningModelData;

	// 呼び出し側がローダーの実装を知らずに埋め込み画像を扱えるようにする。
	struct EmbeddedImageData {
		std::string format;
		std::vector<std::uint8_t> bytes;
	};

	/// @brief モデルの読み込みと GLB の画像・アニメーション取得に共通の窓口を提供する。
	class IModelLoader {
	public:
		virtual ~IModelLoader() = default;

		/// @brief キャッシュを初期化します
		virtual void Initialize() = 0;

		/// @brief 指定されたファイルパスからモデルデータを読み込む関数,キャッシュに存在する場合はキャッシュから返す,キャッシュに存在しない場合は新たに読み込む
		virtual bool LoadModel(const std::filesystem::path& filePath, ModelData& modelData) = 0;
		/// @brief 指定されたファイルパスからモデルデータを読み込む関数,キャッシュに存在する場合はキャッシュから返す
		virtual ModelData& LoadModel(const std::filesystem::path& filePath) = 0;
		/// @brief 指定されたファイルパスからスキニングモデルデータを読み込む関数,キャッシュに存在する場合はキャッシュから返す
		virtual SkinningModelData& LoadSkinningModel(const std::filesystem::path& filePath) = 0;
		/// @brief 指定されたファイルパスからモデルデータを強制的に読み込む関数,キャッシュを無視して新たに読み込む,キャッシュに存在する場合は上書きする
		virtual ModelData& ForceLoadModel(const std::filesystem::path& filePath) = 0;

		/// @brief キャッシュにモデルデータが存在するかどうかを確認する関数
		virtual bool IsModelCached(const std::filesystem::path& filePath) const = 0;
		/// @brief GLB に含まれるクリップ名をファイル順で返す。名前が空なら生成名を返す。
		virtual std::vector<std::string> GetGlbAnimationNames(const std::filesystem::path& filePath) const = 0;
		/// @brief GLB内の画像をファイル内の順序で返す。非圧縮画像は空データとして返す。
		virtual std::vector<EmbeddedImageData> GetGlbEmbeddedImages(const std::filesystem::path& filePath) const = 0;
		virtual double GetGlbAnimationDuration(const std::filesystem::path& filePath, const std::string& clipName) const = 0;
		/// @brief 指定時刻のボーン/ノード変形を頂点へ適用する。空の名前は先頭クリップ。
		virtual bool SampleGlbAnimation(const std::filesystem::path& filePath, const std::string& clipName,
			double timeSeconds, std::vector<MeshVertexData>& outVertices) const = 0;
	};
}
