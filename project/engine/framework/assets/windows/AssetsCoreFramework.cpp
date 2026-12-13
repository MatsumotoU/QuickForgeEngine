#include "framework/assets/AssetsCoreFramework.h"
#include "assetfactory/game-data/AssetManager.h"
#include "assetfactory/game-data/GameProjectPaths.h"
#include "assetfactory/model/ModelLoader.h"
#include "assetfactory/model/PrimitiveFactoryFuncs.h"

namespace QFE::FRAMEWORK::ASSETS {
	// エラー内容と一覧順は AssetManager の結果をそのまま返す。
	bool OpenProject(QFE::ASSET::AssetManager& assets, const std::filesystem::path& root, std::string& error) {
		return assets.Open(root, error);
	}
	bool ImportFile(QFE::ASSET::AssetManager& assets, const std::filesystem::path& source, std::string& error) {
		return assets.ImportRawFile(source, error);
	}
	std::vector<std::string> ListProjectFiles(const QFE::ASSET::AssetManager& assets, std::string& error) {
		return assets.ListProjectFiles(error);
	}
	void InitializeModelLoader(QFE::ASSET::ModelLoader& models) { models.Initialize(); }
	bool GetModelPreviewTriangles(QFE::ASSET::ModelLoader& models, const std::string& name,
		std::vector<QFE::MATH::Vector3>& triangles, std::string& error) {
		triangles.clear();
		const auto asset = models.LoadModel(name, GetProjectAssets(), error);
		if (!asset || !asset->data) return false;
		for (const auto& mesh : asset->data->meshes) {
			// プレビュー用に描画順で頂点を展開する。範囲外の番号があれば途中までの結果も破棄する。
			const QFE::MATH::IndexedMeshData& geometry = mesh.indexedMeshData;
			for (const uint32_t index : geometry.index) {
				if (index >= geometry.vertex.size()) { error = "Invalid model index"; triangles.clear(); return false; }
				const auto& vertex = geometry.vertex[index].position;
				triangles.push_back({ vertex.x, vertex.y, vertex.z });
			}
		}
		return !triangles.empty();
	}
	std::vector<std::string> GetPrimitiveMeshNames() { return QFE::ASSET::GetPrimitiveMeshNames(); }
	std::vector<std::string> GetModelAnimationNames(QFE::ASSET::ModelLoader& models,
		const std::string& name, const std::filesystem::path& directory, std::string& error) {
		// ローダーの寿命はモデル資産が保持する。組み込みモデルなど GLB がない場合は空を返す。
		const auto asset = models.LoadModel(name, directory, error);
		return asset && asset->loader ? asset->loader->GetGlbAnimationNames(asset->sourcePath) : std::vector<std::string>{};
	}
	void SetProjectRoot(const std::filesystem::path& root) { QFE::PROJECT::SetRoot(root); }
	std::filesystem::path GetProjectRoot() { return QFE::PROJECT::Root(); }
	std::filesystem::path GetProjectAssets() { return QFE::PROJECT::Assets(); }
	std::filesystem::path ResolveProjectAsset(const std::filesystem::path& path) { return QFE::PROJECT::Resolve(path); }
	bool IsPathWithin(const std::filesystem::path& path, const std::filesystem::path& directory) {
		return QFE::PROJECT::IsWithin(path, directory);
	}
}
