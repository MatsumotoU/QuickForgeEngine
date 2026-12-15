#pragma once
#include "framework/application/IQuickForgeEngine.h"
#include "core/graphic/GraphicEngineHandlers.h"

#ifdef USE_IMGUI
#include <imgui.h>

namespace QFE::FRAMEWORK {
	/// @brief テクスチャをImGuiで表示,ImGui::Imageを積んでいるに過ぎないのでImGui::Beginなどの介護が必要
	void DrawImGuiImage(
		QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::GRAPHIC::TextureHandle texture,
		float width, float height, QFE::MATH::Vector2 uvStart = {0.0f,0.0f}, QFE::MATH::Vector2 uvEnd = { 1.0f,1.0f });

	/// @brief 描画先をImGuiで表示,ImGui::Imageを積んでいるに過ぎないのでImGui::Beginなどの介護が必要
	void DrawImGuiImage(
		QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::GRAPHIC::RenderTargetHandle renderTarget,
		float width, float height, QFE::MATH::Vector2 uvStart = { 0.0f,0.0f }, QFE::MATH::Vector2 uvEnd = { 1.0f,1.0f });
}

#endif // USE_IMGUI
