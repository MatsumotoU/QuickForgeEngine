#pragma once
#include "core/math/transform/Transform.h"

namespace QFE::MATH{
	/// @brief カメラのデータ
	class CameraData {
	public:
		// 単体で生成したデバッグカメラもシーンの既定値で描画できるようにする。
		EulerTransform transform{};
		float fov = 0.45f;
		float width = 1280.0f;
		float height = 720.0f;
		float nearClip = 0.1f;
		float farClip = 1000.0f;

		float aspect() const {
			if (height <= 0.0f) {
				return 0.0f;
			}
			return width / height;
		}
	};
}
