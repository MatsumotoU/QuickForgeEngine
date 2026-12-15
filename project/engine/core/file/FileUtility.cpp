#include "FileUtility.h"
#include "string/MyString.h"
#include "EngineDefines.h"
#include <cassert>
#include <windows.h>

namespace QFE::FILE {

	std::vector<std::string> GetFilesInDirectory(const std::filesystem::path& directoryPath, const std::string& extension) {
		std::vector<std::string> files;
		namespace fs = std::filesystem;

		std::error_code error;
		const fs::directory_iterator end;
		for (fs::directory_iterator iterator(
			directoryPath, fs::directory_options::skip_permission_denied, error);
			iterator != end;
			iterator.increment(error)) {
			if (error) {
				error.clear();
				continue;
			}
			const auto& entry = *iterator;
			if (entry.is_regular_file()) {
				if (extension.empty() || entry.path().extension() == extension) {
					files.push_back(GetFileName(entry.path()));
				}
			}
		}
		return files;
	}

	std::vector<std::string> GetDirectoriesInDirectory(const std::filesystem::path& directoryPath) {
		std::vector<std::string> directories;
		namespace fs = std::filesystem;

		std::error_code error;
		const fs::directory_iterator end;
		for (fs::directory_iterator iterator(
			directoryPath, fs::directory_options::skip_permission_denied, error);
			iterator != end;
			iterator.increment(error)) {
			if (error) {
				error.clear();
				continue;
			}
			const auto& entry = *iterator;
			if (entry.is_directory()) {
				directories.push_back(GetFileName(entry.path()));
			}
		}
		return directories;
	}

	bool OpenFileOnExe(const std::filesystem::path& exePath, const std::filesystem::path& filePath) {
		// ShellExecuteWの戻り値が32以下なら失敗
		HINSTANCE result = ShellExecuteW(
			NULL,           // ウィンドウハンドル
			L"open",         // 操作
			exePath.c_str(),// 実行するexe
			filePath.c_str(),// 引数（ここでは開きたいファイルパス）
			NULL,           // カレントディレクトリ
			SW_SHOWNORMAL   // ウィンドウ表示方法
		);
		return reinterpret_cast<intptr_t>(result) > 32;
	}

	bool LoadFileToJson(const std::filesystem::path& filePath, nlohmann::json& json) {
		std::ifstream ifs(filePath);
		if (ifs.is_open()) {
			try {
				ifs >> json;
				ifs.close();
				return true;
			}
			catch (const nlohmann::json::parse_error& e) {
				ifs.close();
				QFE_LOG(std::format("Failed to parse JSON '{}': {}", WideToUTF8(filePath.wstring()), e.what()), LogLevel::Error);
			}
		}
		return false;
	}

	bool HasExtension(const std::string& fileName, const std::string& extension) {
		if (fileName.empty() || extension.empty()) {
			return false;
		}
		return fileName.size() >= extension.size() &&
			fileName.compare(fileName.size() - extension.size(), extension.size(), extension) == 0;
	}

	bool LoadCSVToVector(const std::filesystem::path& filePath, std::vector<std::vector<uint32_t>>& map) {
		std::ifstream ifs(filePath);
		if (ifs.is_open()) {
			std::string line;
			while (std::getline(ifs, line)) {
				std::istringstream ss(line);
				std::string cell;
				std::vector<uint32_t> row;
				while (std::getline(ss, cell, ',')) {
					row.push_back(static_cast<uint32_t>(std::stoul(cell)));
				}
				map.push_back(row);
			}
			ifs.close();
			return true;
		}
		return false;
	}

	bool SaveJSONToFile(const std::filesystem::path& filePath, const nlohmann::json& json) {
		try {
			std::ofstream ofs(filePath);
			if (ofs.is_open()) {
				ofs << json.dump(4); // インデント幅4で整形して保存
				ofs.close();
				// 書き込み失敗時はキャッシュも更新しない。
				return !ofs.fail();
			}
			return false;
		}
		catch (std::runtime_error&) {
			return false;
		}
	}

	std::string WideToUTF8(const std::wstring& wstr)
	{
		if (wstr.empty()) return {};
		int size = WideCharToMultiByte(CP_UTF8, 0, wstr.data(), static_cast<int>(wstr.size()), nullptr, 0, nullptr, nullptr);
		std::string result(static_cast<std::size_t>(size), '\0');
		WideCharToMultiByte(CP_UTF8, 0, wstr.data(), (int)wstr.size(), &result[0], size, nullptr, nullptr);
		return result;
	}

	std::wstring GetAbsolutePath(const std::filesystem::path& relativePath) {
		wchar_t fullPath[MAX_PATH];
		DWORD ret = GetFullPathNameW(relativePath.c_str(), MAX_PATH, fullPath, nullptr);
		if (ret == 0 || ret > MAX_PATH) {
			return relativePath.wstring(); // 失敗時はそのまま返す
		}
		return std::wstring(fullPath);
	}

	bool SaveJsonAsMsgPack(const nlohmann::json& jsonFile, const std::filesystem::path& msgPackSavePath) {
		nlohmann::json::binary_t msgPackData = nlohmann::json::to_msgpack(jsonFile);
		std::ofstream ofs(msgPackSavePath, std::ios::binary);
		if (ofs.is_open()) {
			ofs.write(reinterpret_cast<const char*>(msgPackData.data()),
				static_cast<std::streamsize>(msgPackData.size()));
			ofs.close();
			return true;
		}
		return false;
	}

	bool LoadMsgPackToJson(const std::filesystem::path& msgPackFilePath, nlohmann::json& json) {
		std::ifstream ifs(msgPackFilePath, std::ios::binary);
		if (ifs.is_open()) {
			std::vector<uint8_t> buffer((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
			ifs.close();
			try {
				json = nlohmann::json::from_msgpack(buffer);
				return true;
			}
			catch (const nlohmann::json::parse_error& e) {
				QFE_LOG(std::format("Failed to parse MessagePack '{}': {}", WideToUTF8(msgPackFilePath.wstring()), e.what()), LogLevel::Error);
			}
		}
		return false;
	}

	bool HasDirectory(const std::filesystem::path& directoryPath) {
		return std::filesystem::exists(directoryPath) && std::filesystem::is_directory(directoryPath);
	}

	bool HasFile(const std::filesystem::path& filePath)
	{
		std::error_code error;
		return std::filesystem::is_regular_file(filePath, error) && !error;
	}

	std::string GetFileName(const std::filesystem::path& filePath) {
		// 検索用のファイル名だけを UTF-8 に変換する。
		const auto name = filePath.filename().u8string();
		return std::string(reinterpret_cast<const char*>(name.data()), name.size());
	}

	bool HasObjModelFiles(const std::filesystem::path& directoryPath, const std::string& modelName) {
		// 既に拡張子がモデル名に含まれている場合はmodelNameから拡張子を取り除く
		std::string baseModelName = modelName;
		size_t lastDotPos = modelName.find_last_of('.');
		if (lastDotPos != std::string::npos) {
			baseModelName = modelName.substr(0, lastDotPos);
		}

		// 末尾の区切り文字の有無に依存せずモデル名を結合する。
		const auto base = directoryPath / QFE::ConvertString(baseModelName);
		const auto objFilePath = base.wstring() + L".obj";
		const auto mtlFilePath = base.wstring() + L".mtl";
		if (HasFile(objFilePath) && HasFile(mtlFilePath)) {
			return true;
		}
		return false;
	}

}
