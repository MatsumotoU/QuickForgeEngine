#pragma once
#include <imgui.h>
#include "core/graphic/GraphicEngineHandlers.h"

namespace QFE::GUI {
	/// @brief GUIマネージャーのインターフェース
	class IGuiManager {
	public:
		// * 複製禁止 * //
		IGuiManager() = default;
		IGuiManager(const IGuiManager&) = default;
		IGuiManager& operator=(const IGuiManager&) = default;
		IGuiManager(IGuiManager&&) noexcept = default;
		IGuiManager& operator=(IGuiManager&&) noexcept = default;
		virtual ~IGuiManager() = default;

		// * 処理順や呼び出し数が決められてる関数 * //
		virtual void Update() = 0;
		virtual void PreDraw() = 0;
		virtual void PostDraw() = 0;
		virtual void Shutdown() = 0;

		// * テクスチャIDを取得する * //
		virtual ImTextureID GetTextureID(QFE::GRAPHIC::TextureHandle textureHandle) = 0;
		virtual ImTextureID GetTextureID(QFE::GRAPHIC::RenderTargetHandle renderTargetHandle) = 0;
	};
}
