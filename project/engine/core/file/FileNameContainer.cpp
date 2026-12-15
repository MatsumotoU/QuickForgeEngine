#include "FileNameContainer.h"
#include "FileUtility.h"
#include "string/MyString.h"

using namespace QFE::FILE;

void FileNameContainer::Initialize() {
	fileNamesByExtension_.clear();
}

void FileNameContainer::AddFileName(const std::filesystem::path& path) {
	// UTF-8 に揃えてから拡張子で分類する。
	const auto fileName = GetFileName(path);
	size_t lastDotPos = fileName.find_last_of('.');
	if (lastDotPos == std::string::npos) {
		return;
	}
	std::string extension = fileName.substr(lastDotPos);

	fileNamesByExtension_[extension].push_back(fileName);
}

void FileNameContainer::AddFileNamesByDirectory(const std::filesystem::path& directoryPath) {
	std::vector<std::string> files = GetFilesInDirectory(directoryPath);
	for (const std::string& file : files) {
		AddFileName(QFE::ConvertString(file));
	}
}

void FileNameContainer::AddFileNamesByExtension(const std::filesystem::path& directoryPath, const std::string& extension) {
	std::vector<std::string> files = GetFilesInDirectory(directoryPath, extension);
	for (const std::string& file : files) {
		// ファイル名から拡張子を抽出
		size_t lastDotPos = file.find_last_of('.');
		if (lastDotPos == std::string::npos) {
			return;
		}
		std::string fileExtension = file.substr(lastDotPos);

		// 拡張子が一致しない場合はスキップ
		if(fileExtension != extension) {
			continue;
		}
		AddFileName(QFE::ConvertString(file));
	}
}
