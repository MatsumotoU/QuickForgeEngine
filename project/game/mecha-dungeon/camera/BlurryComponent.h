#pragma once
namespace QFE::APPLICATION{
	struct BlurryComponent {
		float speed;
		float power;

		float count;

		QFE_REFLECT_BEGIN(BlurryComponent)
			QFE_REFLECT_MEMBER(speed)
			QFE_REFLECT_MEMBER(power)
		QFE_REFLECT_END()
	};
}
