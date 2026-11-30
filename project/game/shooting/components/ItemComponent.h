#pragma once
#include "EngineDefines.h"
#include "math/vector/Vector3.h"
#include <cstdint>
#include <string>

namespace QFE::STG {
	/// 着地後にプレイヤーが触れると、指定したステータスを一度だけ変更する。
	struct ItemComponent {
		bool enabled = true;
		float pickupRadius = 0.4f;
		float floorClearance = 0.2f;
		std::string healthOperation = "Add";
		uint32_t healthValue = 1;
		std::string attackOperation = "None";
		uint32_t attackValue = 0;
		// 直接配置したアイテムは取得可能、宝箱から生成したものだけ放物線で飛ばす。
		bool airborne = false;
		bool consumed = false;
		float flightTime = 0.0f;
		float landTime = 0.0f;
		float floorY = 0.0f;
		float gravity = 9.8f;
		QFE::MATH::Vector3 flightOrigin{};
		QFE::MATH::Vector3 flightVelocity{};
		QFE_REFLECT_BEGIN(ItemComponent)
			QFE_REFLECT_MEMBER(enabled)
			QFE_REFLECT_MEMBER(pickupRadius)
			QFE_REFLECT_MEMBER(floorClearance)
			QFE_REFLECT_MEMBER(healthOperation)
			QFE_REFLECT_MEMBER(healthValue)
			QFE_REFLECT_MEMBER(attackOperation)
			QFE_REFLECT_MEMBER(attackValue)
		QFE_REFLECT_END()
	};
}
