#pragma once
#include <imgui.h>
#include <charconv>
#include <istream>
#include <string>
#include <string_view>
#include <vector>

namespace QFE::EDITOR {
	/// @brief HEX 全体を検証してから反映し RGB のみなら現在の透明度を維持する
	inline bool ApplyHexColor(std::string_view text, float rgba[4]) {
		if (text.starts_with('#')) text.remove_prefix(1);
		if (text.size() != 6 && text.size() != 8) return false;
		unsigned int packed = 0;
		const auto end = text.data() + text.size();
		const auto result = std::from_chars(text.data(), end, packed, 16);
		if (result.ec != std::errc{} || result.ptr != end) return false;
		for (size_t i = text.size() / 2; i > 0; --i) {
			rgba[i - 1] = static_cast<float>(packed & 0xffu) / 255.f;
			packed >>= 8;
		}
		return true;
	}

	/// @brief シーンやアセット一覧の再読み込みをまたいで全ての色欄で共有する色見本
	struct ColorPalette {
		std::vector<ImVec4> colors;
		std::string message;

		/// @brief RGB を1行ずつ読み取り 全行が正しい場合だけ現在の色見本を置き換える
		bool Read(std::istream& input) {
			std::vector<ImVec4> next;
			std::string line;
			size_t number = 0;
			while (std::getline(input, line)) {
				++number;
				std::string_view hex(line);
				if (number == 1 && hex.starts_with("\xEF\xBB\xBF")) hex.remove_prefix(3);
				const auto first = hex.find_first_not_of(" \t\r");
				if (first == std::string_view::npos) continue;
				hex = hex.substr(first, hex.find_last_not_of(" \t\r") - first + 1);
				float rgb[4] = { 0, 0, 0, 1 };
				if (hex.size() != (hex.starts_with('#') ? 7u : 6u) || !ApplyHexColor(hex, rgb)) {
					message = "Invalid RGB at line " + std::to_string(number);
					return false;
				}
				next.emplace_back(rgb[0], rgb[1], rgb[2], 1.f);
			}
			if (input.bad() || !input.eof() || next.empty()) {
				message = next.empty() && input.eof() ? "Empty palette" : "Cannot read palette";
				return false;
			}
			colors.swap(next);
			message.clear();
			return true;
		}

		/// @brief 前回取り込んだ色を元ファイルに依存せず復元する
		void Restore();
		/// @brief Windows のファイル選択で取り込んだ色をユーザー別に保存する
		void Import();
		/// @brief エディタが保存した色だけを削除する
		void Clear();
	};

	/// @brief 入力途中の桁を色として扱わず確定時にだけ読み込む
	inline void DrawHexColorInput(float rgba[4]) {
		constexpr char digits[] = "0123456789ABCDEF";
		char text[64] = "#";
		const auto color = ImGui::ColorConvertFloat4ToU32({ rgba[0], rgba[1], rgba[2], rgba[3] });
		constexpr int shifts[] = { IM_COL32_R_SHIFT, IM_COL32_G_SHIFT, IM_COL32_B_SHIFT, IM_COL32_A_SHIFT };
		for (int i = 0; i < 4; ++i) {
			const auto channel = (color >> shifts[i]) & 0xffu;
			text[1 + i * 2] = digits[channel >> 4];
			text[2 + i * 2] = digits[channel & 15u];
		}
		const bool enter = ImGui::InputText("HEX", text, sizeof(text),
			ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue);
		if (enter || ImGui::IsItemDeactivatedAfterEdit()) ApplyHexColor(text, rgba);
		ImGui::SetItemTooltip("#RRGGBB or #RRGGBBAA\nPress Enter to apply");
	}

	/// @brief 透明度を維持して白黒と明度や彩度の異なる基本色を選べるようにする
	inline void DrawColorSwatches(float rgba[4]) {
		constexpr float hues[] = { 0.f, 30.f, 60.f, 120.f, 180.f, 240.f, 275.f, 325.f };
		const float side = ImGui::GetFrameHeight();
		for (int row = 0; row < 4; ++row) {
			for (int column = 0; column < 8; ++column) {
				if (column) ImGui::SameLine(0.f, ImGui::GetStyle().ItemInnerSpacing.x);
				const float gray = 1.f - static_cast<float>(column) / 7.f;
				ImVec4 sample(gray, gray, gray, 1.f);
				if (row != 0) {
					ImGui::ColorConvertHSVtoRGB(hues[column] / 360.f, row == 1 ? 0.4f : 1.f,
						row == 3 ? 0.55f : 1.f, sample.x, sample.y, sample.z);
				}
				ImGui::PushID(row * 8 + column);
				if (ImGui::ColorButton("##swatch", sample, ImGuiColorEditFlags_NoAlpha, { side, side })) {
					// パーティクルの終了色など透明度に意味がある設定を保つ
					rgba[0] = sample.x;
					rgba[1] = sample.y;
					rgba[2] = sample.z;
				}
				ImGui::PopID();
			}
		}
	}

	/// @brief ファイルの並びを維持し 既存の透明度を変えずに色を適用する
	inline void DrawImportedSwatches(const ColorPalette& palette, float rgba[4]) {
		const float side = ImGui::GetFrameHeight();
		ImGui::PushID("Imported");
		for (size_t i = 0; i < palette.colors.size(); ++i) {
			if (i % 8) ImGui::SameLine(0.f, ImGui::GetStyle().ItemInnerSpacing.x);
			const auto& sample = palette.colors[i];
			ImGui::PushID(static_cast<int>(i));
			if (ImGui::ColorButton("##swatch", sample, ImGuiColorEditFlags_NoAlpha, { side, side })) {
				rgba[0] = sample.x;
				rgba[1] = sample.y;
				rgba[2] = sample.z;
			}
			ImGui::PopID();
		}
		ImGui::PopID();
	}

	/// @brief 色見本とボタンから同じパレットを開き数値入力も残す
	inline void DrawColorPalette(const char* label, float rgba[4], ColorPalette& palette) {
		ImGui::PushID(label);
		const bool preview = ImGui::ColorButton("##preview", { rgba[0], rgba[1], rgba[2], rgba[3] },
			ImGuiColorEditFlags_AlphaPreviewHalf);
		ImGui::SameLine();
		if (ImGui::Button("Palette") || preview) ImGui::OpenPopup("ColorPalette");
		ImGui::SameLine();
		ImGui::TextUnformatted(label);
		if (ImGui::BeginPopup("ColorPalette")) {
			ImGui::TextUnformatted(label);
			const float width = 8.f * ImGui::GetFrameHeight() + 7.f * ImGui::GetStyle().ItemInnerSpacing.x;
			ImGui::SetNextItemWidth(width - ImGui::CalcTextSize("HEX").x - ImGui::GetStyle().ItemInnerSpacing.x);
			DrawHexColorInput(rgba);
			if (ImGui::Button("Load .hex...")) palette.Import();
			if (!palette.colors.empty()) {
				ImGui::SameLine();
				if (ImGui::Button("Clear")) palette.Clear();
			}
			if (!palette.message.empty()) ImGui::TextUnformatted(palette.message.c_str());
			if (!palette.colors.empty()) {
				// 大きなパレットでも標準色とピッカーを画面内に残す
				if (palette.colors.size() > 32) {
					if (ImGui::BeginChild("Samples", { width + ImGui::GetStyle().ScrollbarSize,
						4.f * ImGui::GetFrameHeightWithSpacing() })) DrawImportedSwatches(palette, rgba);
					ImGui::EndChild();
				} else DrawImportedSwatches(palette, rgba);
				ImGui::Separator();
			}
			DrawColorSwatches(rgba);
			ImGui::Separator();
			// 標準の HEX 欄と二重に表示せず RGB と HSV の調整は残す
			ImGui::SetNextItemWidth(width);
			ImGui::ColorPicker4("##picker", rgba, ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoSidePreview
				| ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_DisplayHSV);
			ImGui::EndPopup();
		}
		ImGui::SetNextItemWidth(-1.f);
		ImGui::ColorEdit4("##rgba", rgba, ImGuiColorEditFlags_NoSmallPreview | ImGuiColorEditFlags_NoPicker);
		ImGui::PopID();
	}
}
