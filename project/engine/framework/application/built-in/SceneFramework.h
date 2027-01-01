#pragma once
#include "framework/application/IQuickForgeEngine.h"
#include "core/scene/data/SceneHandler.h"

namespace QFE::FRAMEWORK {
	/// @brief シーンのインスタンスをデータから構築します
	QFE::SCENE::SceneInstanceHandle CreateScene(QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneDataHandle dataHandle);
	/// @brief シーンのインスタンスをシーン名から構築します
	QFE::SCENE::SceneInstanceHandle CreateScene(QFE::FRAMEWORK::IQuickForgeEngine& engine, const std::string& sceneName);
	/// @brief シーンをリセットします
	bool ResetScene(QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle);
}