#include "StandardLibrary.h"
#include "Primitive3D.h"
#include <cmath>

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

QFE::MATH::IndexedMeshData QFE::MATH::CreateBox(float width, float height, float depth) {
	if (!std::isfinite(width) || !std::isfinite(height) || !std::isfinite(depth) ||
		width <= 0.0f || height <= 0.0f || depth <= 0.0f) {
		return {};
	}
	const float x = width * 0.5f;
	const float y = height * 0.5f;
	const float z = depth * 0.5f;

	// 角の位置が同じでも、面ごとに法線と UV が異なるため頂点は共有しない。
	IndexedMeshData result;
	result.vertex.reserve(24);
	result.index.reserve(36);
	const auto addFace = [&](const Vector3& normal, const Vector3& a, const Vector3& b,
		const Vector3& c, const Vector3& d) {
		const auto base = static_cast<uint32_t>(result.vertex.size());
		const Vector3 corners[] = { a, b, c, d };
		for (const auto& p : corners) {
			auto& vertex = result.vertex.emplace_back();
			vertex.position = { p.x, p.y, p.z, 1.0f };
			vertex.normal = normal;
		}
		// CreateBoard と同じ左下始まりの UV と対角線を使う。
		result.vertex[base].texcoord = { 0, 1 };
		result.vertex[base + 1].texcoord = { 0, 0 };
		result.vertex[base + 2].texcoord = { 1, 0 };
		result.vertex[base + 3].texcoord = { 1, 1 };
		result.index.insert(result.index.end(), { base, base + 1, base + 2, base, base + 2, base + 3 });
	};

	// 各三角形の辺の外積が外向きの法線と一致する順で並べる。
	addFace({ 0, 0,-1 }, {-x,-y,-z}, {-x, y,-z}, { x, y,-z}, { x,-y,-z});
	addFace({ 0, 0, 1 }, { x,-y, z}, { x, y, z}, {-x, y, z}, {-x,-y, z});
	addFace({-1, 0, 0 }, {-x,-y, z}, {-x, y, z}, {-x, y,-z}, {-x,-y,-z});
	addFace({ 1, 0, 0 }, { x,-y,-z}, { x, y,-z}, { x, y, z}, { x,-y, z});
	addFace({ 0, 1, 0 }, {-x, y,-z}, {-x, y, z}, { x, y, z}, { x, y,-z});
	addFace({ 0,-1, 0 }, {-x,-y, z}, {-x,-y,-z}, { x,-y,-z}, { x,-y, z});
	return result;
}
