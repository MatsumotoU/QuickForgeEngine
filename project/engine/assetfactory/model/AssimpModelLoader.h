#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <memory>
#include <unordered_map>

#include "core/asset/model/IModelLoader.h"
#include "core/asset/model/ModelData.h"
#include "core/asset/model/SkinningModelData.h"

namespace QFE::ASSET {
	struct AnimatedGlbScene;// TODO: これを消す
	/// @brief Assimpを使用してモデルデータを読み込むクラス,基本はモデルをキャッシュする
	class AssimpModelLoader : public IModelLoader {
	public:
		/// @brief キャッシュを初期化します
		void Initialize() override;

		/// @brief 指定されたファイルパスからモデルデータを読み込む関数,キャッシュに存在する場合はキャッシュから返す,キャッシュに存在しない場合は新たに読み込む
		bool LoadModel(const std::filesystem::path& filePath, ModelData& modelData) override;
		/// @brief 指定されたファイルパスからモデルデータを読み込む関数,キャッシュに存在する場合はキャッシュから返す
		ModelData& LoadModel(const std::filesystem::path& filePath) override;
		/// @brief 指定されたファイルパスからスキニングモデルデータを読み込む関数,キャッシュに存在する場合はキャッシュから返す
		SkinningModelData& LoadSkinningModel(const std::filesystem::path& filePath) override;

		/// @brief 指定されたファイルパスからモデルデータを強制的に読み込む関数,キャッシュを無視して新たに読み込む,キャッシュに存在する場合は上書きする
		ModelData& ForceLoadModel(const std::filesystem::path& filePath) override;
		/// @brief キャッシュにモデルデータが存在するかどうかを確認する関数
		bool IsModelCached(const std::filesystem::path& filePath) const override;
		/// @brief GLB に含まれるクリップ名をファイル順で返す。名前が空なら生成名を返す。
		std::vector<std::string> GetGlbAnimationNames(const std::filesystem::path& filePath) const override;
		/// @brief GLB内の画像をファイル内の順序で返す。非圧縮画像は空データとして返す。
		std::vector<EmbeddedImageData> GetGlbEmbeddedImages(const std::filesystem::path& filePath) const override;
		double GetGlbAnimationDuration(const std::filesystem::path& filePath, const std::string& clipName) const override;
		/// @brief 指定時刻のボーン/ノード変形を頂点へ適用する。空の名前は先頭クリップ。
		bool SampleGlbAnimation(const std::filesystem::path& filePath, const std::string& clipName,
			double timeSeconds, std::vector<MeshVertexData>& outVertices) const override;

	private:
		/// @brief 指定されたファイルパスからモデルデータを読み込む関数
		bool LoadModelData(const std::filesystem::path& filePath, ModelData& modelData);
		/// @brief 指定されたファイルパスからスキニングモデルデータを読み込む関数
		bool LoadSkinningModelData(const std::filesystem::path& filePath, SkinningModelData& skinningModelData);

		std::unordered_map<std::filesystem::path, ModelData> modelCache; // モデルデータのキャッシュ
		std::unordered_map<std::filesystem::path, SkinningModelData> skinningModelCache; // スキニングモデルデータのキャッシュ
		std::unordered_map<std::filesystem::path, std::shared_ptr<AnimatedGlbScene>> animatedGlbCache;
		ModelData invalidModelData; // 無効なモデルデータを返すためのメンバ変数
	};

}
