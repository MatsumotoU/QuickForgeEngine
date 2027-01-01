#pragma once
#include "framework\application\IQuickForgeEngine.h"

namespace QFE::APPLICATION {
	/// @brief 手振れを更新
	void BlurryUpdate(QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle);
}
