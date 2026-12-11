#include "StandardLibrary.h"
#include "Primitive3D.h"

QFE::MATH::IndexedMeshData QFE::MATH::CreateTriangle(const Vector3& p1, const Vector3& p2, const Vector3& p3) {
	// インデックス順と同じ順序で辺の外積を取る。p2 と p3 を入れ替えると法線も反転する。
	const Vector3 faceDirection = Vector3::Cross(p2 - p1, p3 - p1);
	if (faceDirection.LengthSq() == 0.0f) {
		// 面積がゼロなら面の向きが決まらないため、空のメッシュを返す。
		return {};
	}
	const Vector3 normal = faceDirection.Normalize();

	IndexedMeshData result;
	result.index = { 0, 1, 2 };
	result.vertex.resize(3);
	result.vertex[0].position = { p1.x, p1.y, p1.z, 1.0f };
	result.vertex[1].position = { p2.x, p2.y, p2.z, 1.0f };
	result.vertex[2].position = { p3.x, p3.y, p3.z, 1.0f };
	result.vertex[0].texcoord = { 0.0f, 1.0f };
	result.vertex[1].texcoord = { 0.5f, 0.0f };
	result.vertex[2].texcoord = { 1.0f, 1.0f };
	// 3頂点で法線を共有し、三角形の内側でも同じ向きで照明を計算する。
	for (MeshVertexData& vertex : result.vertex) {
		vertex.normal = normal;
	}
	return result;
}
