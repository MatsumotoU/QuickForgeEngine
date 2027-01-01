#include "../editor/inspector/ColorPalette.h"
#include <sstream>

/// @brief 色見本の選択とパレットを開く操作を実際の ImGui 入力で確認する
int ColorPaletteTests() {
	// BOM と空行を許容し 途中で失敗した場合は直前の色と順序を維持する
	QFE::EDITOR::ColorPalette palette;
	std::istringstream sample("\xEF\xBB\xBF" "424649\r\n\n #c5E1CF ");
	if (!palette.Read(sample) || palette.colors.size() != 2 || palette.colors[1].z != 207.f / 255.f) return 10;
	for (const char* invalid : { "", " \r\n", "ffffff\n12G456", "#12345678" }) {
		std::istringstream input(invalid);
		if (palette.Read(input) || palette.colors.size() != 2 || palette.message.empty()) return 11;
	}
	ImGui::CreateContext();
	auto& io = ImGui::GetIO();
	io.IniFilename = nullptr;
	io.DisplaySize = { 800, 600 };
	io.Fonts->Build();
	float color[] = { 0.f, 1.f, 0.f, 0.25f };
	ImVec2 red, button, preview, hex, imported;
	const auto frame = [&](ImVec2 mouse, bool down) {
		io.AddMousePosEvent(mouse.x, mouse.y);
		io.AddMouseButtonEvent(0, down);
		ImGui::NewFrame();
		ImGui::SetNextWindowPos({ 0, 0 });
		ImGui::SetNextWindowSize({ 400, 500 });
		ImGui::Begin("Inspector");
		const auto start = ImGui::GetCursorScreenPos();
		const float side = ImGui::GetFrameHeight();
		// 鮮色の行の先頭を選び RGB 全体が置き換わることを確認する
		red = { start.x + side / 2, start.y + 2 * ImGui::GetFrameHeightWithSpacing() + side / 2 };
		QFE::EDITOR::DrawColorSwatches(color);
		const auto field = ImGui::GetCursorScreenPos();
		preview = { field.x + side / 2, field.y + side / 2 };
		button = { field.x + side + ImGui::GetStyle().ItemSpacing.x + 5, field.y + side / 2 };
		QFE::EDITOR::DrawColorPalette("Start Color", color, palette);
		QFE::EDITOR::DrawColorPalette("End Color", color, palette);
		// ポップアップの位置に依存せず同じ入力欄を操作する
		const auto input = ImGui::GetCursorScreenPos();
		hex = { input.x + 10, input.y + side / 2 };
		QFE::EDITOR::DrawHexColorInput(color);
		const auto pos = ImGui::GetCursorScreenPos();
		imported = { pos.x + side / 2, pos.y + side / 2 };
		QFE::EDITOR::DrawImportedSwatches(palette, color);
		const bool open = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
		ImGui::End();
		ImGui::Render();
		return open;
	};
	frame({ 0, 0 }, false);
	// 取り込んだ先頭色でも編集中の透明度を保つ
	frame(imported, true);
	frame(imported, false);
	if (color[0] != 66.f / 255.f || color[1] != 70.f / 255.f || color[2] != 73.f / 255.f || color[3] != 0.25f) return 12;
	frame(red, true);
	frame(red, false);
	if (color[0] != 1.f || color[1] != 0.f || color[2] != 0.f || color[3] != 0.25f) return 1;
	// 6桁では透明度を維持し Enter まで入力を確定しない
	frame(hex, true);
	frame(hex, false);
	io.AddInputCharactersUTF8("#00aAfF");
	frame(hex, false);
	if (color[0] != 1.f) return 5;
	io.AddKeyEvent(ImGuiKey_Enter, true);
	frame(hex, false);
	io.AddKeyEvent(ImGuiKey_Enter, false);
	frame(hex, false);
	if (color[0] != 0.f || color[1] != 170.f / 255.f || color[2] != 1.f || color[3] != 0.25f) return 6;
	// 8桁なら末尾を透明度として読み込み不正な入力では全成分を維持する
	if (!QFE::EDITOR::ApplyHexColor("FF008040", color)) return 7;
	for (const char* invalid : { "#ABC", "12345G", "#1122334", "123456789" }) {
		if (QFE::EDITOR::ApplyHexColor(invalid, color)) return 8;
	}
	if (color[0] != 1.f || color[1] != 0.f || color[2] != 128.f / 255.f || color[3] != 64.f / 255.f) return 9;
	frame(button, true);
	if (!frame(button, false)) return 2;
	// パレット外で閉じた後も色見本から再度開けることを確認する
	frame({ 750, 550 }, true);
	if (frame({ 750, 550 }, false)) return 3;
	frame(preview, true);
	if (!frame(preview, false)) return 4;
	ImGui::DestroyContext();
	return 0;
}
