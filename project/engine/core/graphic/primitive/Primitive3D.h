#pragma once
#include "core/graphic/data/IndexedMeshData.h"

namespace QFE::MATH {
	/// @brief 3点をインデックス順に結び、各頂点に同じ面法線を持つ三角形を作ります。
	/// @return 3点が同一直線上にある場合や重なる場合は空のメッシュを返します。
	IndexedMeshData CreateTriangle(const Vector3& p1, const Vector3& p2, const Vector3& p3);
	/// @brief 同一平面上の凸四角形を、対角線 p1–p3 で分けて板ポリを作ります。
	/// @details 4点は外周順に渡します。既定の UV は左下、左上、右上、右下の順です。
	/// @return どちらかの三角形の面積がゼロ、または2面の向きが逆なら空のメッシュを返します。
	IndexedMeshData CreateBoard(const Vector3& p1, const Vector3& p2, const Vector3& p3, const Vector3& p4);
	/// @brief 原点を中心に、幅（X）・高さ（Y）・奥行き（Z）を全長で指定して直方体を作ります。
	/// @return いずれかの辺が正の有限値でない場合は空のメッシュを返します。
	IndexedMeshData CreateBox(float width, float height, float depth);
}
