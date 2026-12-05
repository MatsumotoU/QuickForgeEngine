#pragma once
#include <stdint.h>

namespace QFE::FRAMEWORK {
	/// @brief メッシュの管理ハンドル
	enum class MeshHandle : uint32_t {
		INVAID = UINT32_MAX
	};

	/// @brief マテリアルの管理ハンドル
	enum class MaterialHandle : uint32_t {
		INVAID = UINT32_MAX
	};

	/// @brief シェーダーを識別するためのハンドル型です。
	enum class ShaderHandle : uint32_t {
		INVAID = UINT32_MAX
	};

}
