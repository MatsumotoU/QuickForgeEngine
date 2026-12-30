#pragma once
#include <filesystem>

namespace QFE::EDITOR {
	/// @brief 配布先のシェーダーを優先し 起動元にない場合だけ開発用の配置に戻す
	inline void SetEditorWorkingDirectory() {
		const std::filesystem::path shaders = "engine/resources/shaders";
		const std::filesystem::path project = QFE_EDITOR_WORKING_DIRECTORY;
		if (!std::filesystem::is_directory(shaders) && std::filesystem::is_directory(project / shaders)) {
			std::filesystem::current_path(project);
		}
	}
}
