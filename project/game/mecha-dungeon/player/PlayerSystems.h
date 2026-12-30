#pragma once
#include "framework\application\IQuickForgeEngine.h"

namespace QFE::APPLICATION{
	/// @brief プレイヤーの移動を更新します
	void PlayerMoveUpdate(QFE::FRAMEWORK::IQuickForgeEngine& engine,QFE::SCENE::SceneInstanceHandle sceneHandle);
}
