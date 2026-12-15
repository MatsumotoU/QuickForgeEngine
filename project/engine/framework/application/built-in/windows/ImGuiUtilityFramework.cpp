#include "StandardLibrary.h"
#include "framework/application/built-in/ImGuiUtilityFramework.h"

#ifdef USE_IMGUI
void QFE::FRAMEWORK::DrawImGuiImage(
	QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::GRAPHIC::TextureHandle texture,
	float width, float height, QFE::MATH::Vector2 uvStart, QFE::MATH::Vector2 uvEnd) {

	ImTextureRef ref = engine.GetGuiInterface()->GetTextureID(texture);
	ImVec2 size = { width,height };
	ImVec2 uv1 = { uvStart.x,uvStart.y };
	ImVec2 uv2 = { uvEnd.x,uvEnd.y };
	ImGui::Image(ref, size, uv1, uv2);
}

void QFE::FRAMEWORK::DrawImGuiImage(
	QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::GRAPHIC::RenderTargetHandle renderTarget,
	float width, float height, QFE::MATH::Vector2 uvStart, QFE::MATH::Vector2 uvEnd) {

	ImTextureRef ref = engine.GetGuiInterface()->GetTextureID(renderTarget);
	ImVec2 size = { width,height };
	ImVec2 uv1 = { uvStart.x,uvStart.y };
	ImVec2 uv2 = { uvEnd.x,uvEnd.y };
	ImGui::Image(ref, size, uv1, uv2);
}
#endif // USE_IMGUI