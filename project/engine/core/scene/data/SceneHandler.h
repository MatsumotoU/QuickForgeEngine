#pragma once
#include <cstdint>

namespace QFE::SCENE {
	/// 読み込みに失敗した場合に、有効なシーンと区別できる値を返す。
	enum class SceneHandle : uint32_t { Invalid = UINT32_MAX };
}
