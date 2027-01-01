#pragma once
#include <vector>

namespace QFE::APPLICATION{
	enum class CameraMovementMode {
		Overwrite,
		Additive
	};

	struct CameraMoveReqest {
		QFE::MATH::EulerTransform point;
		CameraMovementMode moveMode;
	};

	/// @brief カメラの移動リクエストを処理するコンポーネント
	struct CameraMovementComponent {
		std::vector<CameraMoveReqest> moveRequests;
		QFE::MATH::EulerTransform currentTransform;
		bool isInitalized = false;

		QFE_REFLECT_BEGIN(CameraMovementComponent)
			(void)ar;
		QFE_REFLECT_END()
	};
}
