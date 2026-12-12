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

QFE::MATH::IndexedMeshData QFE::MATH::CreateBoard(const Vector3& p1, const Vector3& p2, const Vector3& p3, const Vector3& p4) {
	// p1 と p3 を結ぶ対角線で分け、両方の三角形を外周と同じ順序でたどる。
	const Vector3 diagonal = p3 - p1;
	const Vector3 firstFace = Vector3::Cross(p2 - p1, diagonal);
	const Vector3 secondFace = Vector3::Cross(diagonal, p4 - p1);
	if (Vector3::Dot(firstFace, secondFace) <= 0.0f) {
		// 面積ゼロの三角形や、対角線の同じ側に残りの2点が並ぶ入力を除く。
		return {};
	}
	const Vector3 normal = firstFace.Normalize();

	IndexedMeshData result;
	result.index = { 0, 1, 2, 0, 2, 3 };
	result.vertex.resize(4);
	result.vertex[0].position = { p1.x, p1.y, p1.z, 1.0f };
	result.vertex[1].position = { p2.x, p2.y, p2.z, 1.0f };
	result.vertex[2].position = { p3.x, p3.y, p3.z, 1.0f };
	result.vertex[3].position = { p4.x, p4.y, p4.z, 1.0f };
	// 既存の CreatePlane と同じく左下を UV (0, 1) とし、対角線の頂点は共有する。
	result.vertex[0].texcoord = { 0.0f, 1.0f };
	result.vertex[1].texcoord = { 0.0f, 0.0f };
	result.vertex[2].texcoord = { 1.0f, 0.0f };
	result.vertex[3].texcoord = { 1.0f, 1.0f };
	for (MeshVertexData& vertex : result.vertex) {
		vertex.normal = normal;
	}
	return result;
}
