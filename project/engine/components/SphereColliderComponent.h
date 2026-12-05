#pragma once
#include <string>
#include <stdint.h>
#include "EngineDefines.h"

namespace QFE::SCENE {
	/// @brief 球形コライダーコンポーネントの情報を保持する構造体
	struct SphereColliderComponent {
		float radius = 0.5f;
		uint32_t mask = 0; // 旧シーンの互換性維持用。
		std::string collisionGroup = "All";
		
		std::string onCollisionEnterScriptFunctionName;

		QFE_REFLECT_BEGIN(SphereColliderComponent)
			if (ar.IsLoading() && !ar.HasField("collisionGroup")) collisionGroup.clear();
			QFE_REFLECT_MEMBER(radius)
			QFE_REFLECT_MEMBER(mask)
			QFE_REFLECT_MEMBER(collisionGroup)
			QFE_REFLECT_MEMBER(onCollisionEnterScriptFunctionName)
		QFE_REFLECT_END()
	};
}
