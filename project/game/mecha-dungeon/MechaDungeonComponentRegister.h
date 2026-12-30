#pragma once
#include "core/ecs/component/StaticComponentRegistry.h"

namespace QFE::APPLICATION{
	/// @brief メカダンジョンで使うコンポーネント登録関数を提供する,エンジンのコンフィグに使ってる
	[[nodiscard]] const std::function<bool(QFE::StaticComponentRegistry&)> CreateRegistFunction();
}
