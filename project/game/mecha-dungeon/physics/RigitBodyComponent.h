#pragma once
namespace QFE::APPLICATION {
	/// @brief 剛体
	struct RigitBodyComponent {
		QFE::MATH::Vector3 reqestForce;
		QFE::MATH::Vector3 acceleation;
		QFE::MATH::Vector3 velocity;
		float mass;
		float damping;
		float gravity;

		QFE_REFLECT_BEGIN(RigitBodyComponent)
			QFE_REFLECT_MEMBER(mass)
			QFE_REFLECT_MEMBER(damping)
			QFE_REFLECT_MEMBER(gravity)
		QFE_REFLECT_END()
	};
}
