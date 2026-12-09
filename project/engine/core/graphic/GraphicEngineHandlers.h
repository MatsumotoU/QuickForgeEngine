#pragma once
#include <stdint.h>

namespace QFE::GRAPHIC{
	/// @brief 描画用のPSOを識別する管理ハンドル
	enum class PSOHandle : uint32_t { Invalid = UINT32_MAX };
	/// @brief CS用のPSOを識別するハンドル
	enum class ComputePSOHandle : uint32_t { Invalid = UINT32_MAX };
	/// @brief メッシュを識別するハンドル
	enum class MeshHandle : uint32_t { Invalid = UINT32_MAX };
	/// @brief テクスチャを識別するハンドル
	enum class TextureHandle : uint32_t{ Invalid = UINT32_MAX };
	/// @brief 描画先を識別するハンドル
	enum class RenderTargetHandle : uint32_t { Invalid = UINT32_MAX, SwapChain = 0 };
	/// @brief 深度ステンシルリソースを識別するハンドルを表します。Invalid は無効なハンドルを示します。
	enum class DepthStencilHandle : uint32_t { Invalid = UINT32_MAX };
}
