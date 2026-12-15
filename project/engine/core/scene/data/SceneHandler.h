#pragma once
#include <cstdint>

namespace QFE::SCENE {
	/// @brief シーンのインスタンスを表すハンドル
	enum class SceneInstanceHandle : uint32_t { Invalid = UINT32_MAX };
	/// @brief シーンの情報を表すハンドル
	enum class SceneDataHandle : uint32_t { Invalid = UINT32_MAX };
}
