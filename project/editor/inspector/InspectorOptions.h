#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace QFE::EDITOR {
	/// @brief シーンの参照候補だけを保持し ゲーム設定の編集や実行には依存しない
	struct InspectorOptions {
		std::filesystem::path directory;
		std::vector<std::string> actions, tags, groups, models, images, skies, entities, scenes, clips;
		std::map<std::string, std::vector<std::string>> modelClips;
	};

}
