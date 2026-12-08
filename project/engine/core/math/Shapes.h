#pragma once
#include "vector/Vector3.h"

namespace QFE::MATH {

	/// @brief 球
	struct Sphere
	{
		Vector3 center;
		float radius;
		int subdivision;
	};
	/// @brief 軸平行境界ボックス
	struct AABB
	{
		Vector3 center;
		Vector3 size;
	};
	/// @brief 任意方向境界ボックス
	struct OBB
	{
		Vector3 center;
		Vector3 orientations[3];
		Vector3 size;
	};
	/// @brief 平面
	struct Plane
	{
		Vector3 normal; // 法線
		float distance; // 距離

		float DistanceToPoint(const Vector3& point);
	};
	/// 三角形
	struct Triangle {
		Vector3 vertices[3];
	};
	/// @brief 直線
	struct Line
	{
		Vector3 origin; // 直線上の基準点
		Vector3 diff; // 方向ベクトル
	};
	/// @brief 半直線
	struct Ray
	{
		Vector3 origin; //!< 始点
		Vector3 diff; //!< 方向ベクトル
	};
	/// @brief 線分
	struct Segment
	{
		Vector3 origin; //!< 始点
		Vector3 diff; //!< 始点から終点への差分ベクトル
	};
	/// カプセル
	struct Capsule
	{
		Segment segment;
		float radius;
	};

}
