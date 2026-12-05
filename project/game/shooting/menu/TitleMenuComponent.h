#pragma once
#include "EngineDefines.h"
#include <string>

namespace QFE::STG {
	// タイトル固有の選択状態。画面表示はスプライトのコンポーネントに任せる。
	struct TitleMenuComponent {
		std::string upActionName = "MenuUp";
		std::string downActionName = "MenuDown";
		std::string confirmActionName = "MenuConfirm";
		std::string cancelActionName = "MenuCancel";
		bool initialized = false;
		bool settingsOpen = false;
		uint32_t selected = 0;
		QFE_REFLECT_BEGIN(TitleMenuComponent)
			QFE_REFLECT_MEMBER(upActionName)
			QFE_REFLECT_MEMBER(downActionName)
			QFE_REFLECT_MEMBER(confirmActionName)
			QFE_REFLECT_MEMBER(cancelActionName)
		QFE_REFLECT_END()
	};
}
