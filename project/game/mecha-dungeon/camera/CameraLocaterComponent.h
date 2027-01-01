#pragma once
namespace QFE::APPLICATION{
	struct CameraLocaterComponent {
		std::vector<QFE::MATH::SplineControlPoint> points;
		/// @brief 移動中の再指定でも手振れを含めずに補間を開始する姿勢
		QFE::MATH::SplineControlPoint currentPoint{};
		size_t currentPointIndex = 0;
		size_t nextPointIndex = 0;
		float currentTime = 0.f;
		float moveTime = 0.f;
		/// @brief 0秒での移動指示と待機中を区別する
		bool moving = false;

		QFE_REFLECT_BEGIN(CameraLocaterComponent)
			QFE_REFLECT_MEMBER(points)
		QFE_REFLECT_END()
	};
}
