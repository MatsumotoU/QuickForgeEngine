#pragma once
#include <stdint.h>
#include <vector>
#include "resources/shaders/shaderStructs/hlslTypeToCpp.h"

namespace QFE::MATH {
	/// @brief インデックスで参照するメッシュの情報
	struct IndexedMeshData {
		std::vector<uint32_t> index;
		std::vector<MeshVertexData> vertex;
	};
}