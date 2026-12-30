#pragma once
#include "framework\application\IQuickForgeEngine.h"

namespace QFE::APPLICATION{
	/// @brief 剛体コンポーネントとTransformコンポーネントがあれば移動させます
	void UpdateRigitBodyComponent(QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle);

}
