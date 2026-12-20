#pragma once
#include "EngineDefines.h"
#include <string>

namespace QFE::STG {
	// 選択状態は実行中だけ保持し、見た目はシーン内のスプライトを使う。
	struct PauseMenuComponent {
		std::string openActionName = "Menu";
		std::string upActionName = "MenuUp";
		std::string downActionName = "MenuDown";
		std::string confirmActionName = "MenuConfirm";
		std::string cancelActionName = "MenuCancel";
		bool open = false;
		bool settingsOpen = false;
		bool returningTitle = false;
		uint32_t selected = 0;
		QFE_REFLECT_BEGIN(PauseMenuComponent)
			QFE_REFLECT_MEMBER(openActionName)
			QFE_REFLECT_MEMBER(upActionName)
			QFE_REFLECT_MEMBER(downActionName)
			QFE_REFLECT_MEMBER(confirmActionName)
			QFE_REFLECT_MEMBER(cancelActionName)
		QFE_REFLECT_END()
	};
}
