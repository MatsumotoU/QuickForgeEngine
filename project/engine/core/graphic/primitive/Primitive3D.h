#pragma once
#include "core/graphic/data/IndexedMeshData.h"

namespace QFE::MATH {
	/// @brief 3点をインデックス順に結び、各頂点に同じ面法線を持つ三角形を作ります。
	/// @return 3点が同一直線上にある場合や重なる場合は空のメッシュを返します。
	IndexedMeshData CreateTriangle(const Vector3& p1, const Vector3& p2, const Vector3& p3);
}
