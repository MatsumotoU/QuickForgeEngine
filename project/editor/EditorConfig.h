#pragma once
#include <filesystem>
#include <string>

namespace QFE::EDITOR {
    struct EditorConfig {
        std::string projectRoot;
        // 基準の指定がない旧設定では、相対パスを作業ディレクトリから解決する。
        bool projectRootRelativeToExecutable = false;
        bool Load(const std::filesystem::path& path);
    };
}
