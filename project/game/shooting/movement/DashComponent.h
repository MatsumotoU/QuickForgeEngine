#pragma once
#include "EngineDefines.h"
#include "math/vector/Vector3.h"

namespace QFE::STG {
	// ブーツ取得後だけ付与する。タップ履歴とダッシュの進行状況は保存しない。
	struct DashComponent {
		float tapWindow = 0.25f;
		float duration = 0.15f;
		float speed = 14.0f;
		float tapRemaining[4]{};
		float remaining = 0.0f;
		QFE::MATH::Vector3 direction{};
		QFE_REFLECT_BEGIN(DashComponent)
			QFE_REFLECT_MEMBER(tapWindow)
			QFE_REFLECT_MEMBER(duration)
			QFE_REFLECT_MEMBER(speed)
		QFE_REFLECT_END()
	};
}
