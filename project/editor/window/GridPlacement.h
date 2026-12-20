#pragma once

#include "framework/application/IQuickForgeEngine.h"
#include <cmath>

namespace QFE::EDITOR {
	/// @brief ギズモとペイントで共有する配置面
	enum class GridPlane { XZ, XY, YZ };

	/// @brief 原点から配置面までの距離をマス数で保持する
	struct GridPlacement {
		bool enabled = false;
		GridPlane plane = GridPlane::XZ;
		float spacing = 1.0f;
		int layer = 0;
	};

	/// @brief 負の座標でも原点を基準に丸める
	inline float SnapGridCoordinate(float value, float spacing) {
		return std::round(value / spacing) * spacing;
	}

	/// @brief 最寄りの格子点を求める
	inline MATH::Vector3 SnapGridPosition(MATH::Vector3 position, float spacing) {
		position.x = SnapGridCoordinate(position.x, spacing);
		position.y = SnapGridCoordinate(position.y, spacing);
		position.z = SnapGridCoordinate(position.z, spacing);
		return position;
	}

	/// @brief ビューポート上の座標から配置面への交点を求める
	inline bool IntersectGrid(const GridPlacement& grid, const MATH::Matrix4x4& viewProjection,
		float x, float y, MATH::Vector3& result, bool snap = true) {
		if (!std::isfinite(grid.spacing) || grid.spacing <= 0.0f) return false;
		const auto inverse = viewProjection.Inverse();
		const auto nearPoint = MATH::Vector3::EulerTransform({ x * 2.0f - 1.0f, 1.0f - y * 2.0f, 0.0f }, inverse);
		const auto farPoint = MATH::Vector3::EulerTransform({ x * 2.0f - 1.0f, 1.0f - y * 2.0f, 1.0f }, inverse);
		const auto direction = farPoint - nearPoint;
		const float origin = grid.plane == GridPlane::XZ ? nearPoint.y : grid.plane == GridPlane::XY ? nearPoint.z : nearPoint.x;
		const float normal = grid.plane == GridPlane::XZ ? direction.y : grid.plane == GridPlane::XY ? direction.z : direction.x;
		const float height = static_cast<float>(grid.layer) * grid.spacing;
		// 視錐台の外や配置面と平行な場合は配置しない
		if (!std::isfinite(normal) || std::fabs(normal) < 1.0e-6f) return false;
		const float t = (height - origin) / normal;
		if (!std::isfinite(t) || t < 0.0f || t > 1.0f) return false;
		result = nearPoint + direction * t;
		if (snap) result = SnapGridPosition(result, grid.spacing);
		if (grid.plane == GridPlane::XZ) result.y = height;
		else if (grid.plane == GridPlane::XY) result.z = height;
		else result.x = height;
		return std::isfinite(result.x) && std::isfinite(result.y) && std::isfinite(result.z);
	}
}
