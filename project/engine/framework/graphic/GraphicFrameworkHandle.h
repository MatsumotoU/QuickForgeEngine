#pragma once
#include <stdint.h>

namespace QFE::FRAMEWORK {
	/// @brief テクスチャの管理ハンドル
	enum class TextureHandle : uint32_t {
		Invalid = UINT32_MAX
	};

	/// @brief メッシュの管理ハンドル
	enum class MeshHandle : uint32_t {
		Invalid = UINT32_MAX
	};

}
