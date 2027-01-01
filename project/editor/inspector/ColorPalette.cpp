#include "ColorPalette.h"
#include <filesystem>
#include <fstream>
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>

namespace QFE::EDITOR {
	/// @brief 作業ディレクトリやゲームのリソース配置に依存しない保存先を使う
	static std::filesystem::path PalettePath() {
		wchar_t folder[MAX_PATH]{};
		if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, folder))) return {};
		return std::filesystem::path(folder) / L"QuickForgeEngine" / L"SceneDataEditor" / L"Palette.hex";
	}

	/// @brief 読み込み済みの RGB だけを保存し 書き込み失敗時に前回の色を残す
	static bool SavePalette(const ColorPalette& palette) {
		const auto path = PalettePath();
		if (path.empty()) return false;
		std::error_code error;
		std::filesystem::create_directories(path.parent_path(), error);
		if (error) return false;
		auto temp = path;
		temp += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
		std::ofstream output(temp);
		if (!output) return false;
		constexpr char digits[] = "0123456789ABCDEF";
		for (const auto& color : palette.colors) {
			for (const float channel : { color.x, color.y, color.z }) {
				const auto value = static_cast<unsigned>(channel * 255.f + 0.5f);
				output << digits[value >> 4] << digits[value & 15];
			}
			output << '\n';
		}
		output.close();
		if (output && MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) return true;
		std::filesystem::remove(temp, error);
		return false;
	}

	void ColorPalette::Restore() {
		std::ifstream input(PalettePath());
		if (input) Read(input);
	}

	void ColorPalette::Import() {
		std::wstring file(32768, L'\0');
		OPENFILENAMEW dialog{};
		dialog.lStructSize = sizeof(dialog);
		dialog.hwndOwner = GetActiveWindow();
		dialog.lpstrFilter = L"HEX Palette (*.hex)\0*.hex\0";
		dialog.lpstrFile = file.data();
		dialog.nMaxFile = static_cast<DWORD>(file.size());
		dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
		if (!GetOpenFileNameW(&dialog)) {
			if (CommDlgExtendedError()) message = "Cannot open file dialog";
			return;
		}
		std::ifstream input(std::filesystem::path{ file.c_str() }, std::ios::binary);
		if (!Read(input)) return;
		input.close();
		if (!SavePalette(*this)) message = "Loaded for this session only";
	}

	void ColorPalette::Clear() {
		const auto path = PalettePath();
		std::error_code error;
		if (!path.empty()) std::filesystem::remove(path, error);
		colors.clear();
		message = error || path.empty() ? "Cannot remove saved palette" : "";
	}
}
