#pragma once
#include <vector>
#include <cstdint>
#include "resources/shaders/shaderStructs/hlslTypeToCpp.h"
#include "memory/SafeVector.h"
#include "core/graphic/data/IndexedMeshData.h"

namespace QFE::ASSET {
	/// @brief モデルに使用されているテクスチャの名前を保持する構造体
	struct ModelMaterialData {
		std::string textureName;
		std::vector<uint8_t> embeddedTextureData; // GLB に格納された画像ファイルのバイト列
		int embeddedTextureIndex = -1; // GLB内の画像番号。外部画像の場合は-1。
		QFE::MATH::Vector4 baseColor{ 1.0f, 1.0f, 1.0f, 1.0f };
	};

	/// @brief モデルのメッシュデータを保持する構造体
	struct MeshData {
		QFE::MATH::IndexedMeshData indexedMeshData;// 頂点データたち
		ModelMaterialData material;// メッシュのマテリアルデータ
	};

	/// @brief モデルデータを保持する構造体
	struct ModelData {
		std::string name;// モデルの名前
		SafeVector<MeshData> meshes;// モデルのメッシュデータの配列
	};
}
