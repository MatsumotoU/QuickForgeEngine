#pragma once

#include "EngineDefines.h"
#include <nlohmann/json.hpp>
#include <string>
#include <vector>
#include <unordered_map>

namespace QFE::SCENE {
	// 同じエンティティの EventComponent を時刻指定で再生し、生成・削除と終了を管理する。
	struct MovieComponent {
		bool enabled = true;
		bool playOnStart = true;
		bool request = false;
		float duration = 5.0f;
		std::string skipActionName = "MovieSkip";
		std::string nextScene;
		nlohmann::json movieCommands = nlohmann::json::array();
		// 実行中の状態はシーンへ保存しない。
		bool initialized = false;
		bool playing = false;
		bool completed = false;
		float elapsed = 0.0f;
		std::vector<bool> executed;
		// 生成ごとに変わる UUID とエディター上の参照を対応付ける。
		std::unordered_map<std::string, std::string> spawnedUuids;
		QFE_REFLECT_BEGIN(MovieComponent)
			QFE_REFLECT_MEMBER(enabled)
			QFE_REFLECT_MEMBER(playOnStart)
			QFE_REFLECT_MEMBER(request)
			QFE_REFLECT_MEMBER(duration)
			QFE_REFLECT_MEMBER(skipActionName)
			QFE_REFLECT_MEMBER(nextScene)
			QFE_REFLECT_MEMBER(movieCommands)
		QFE_REFLECT_END()
	};
}
