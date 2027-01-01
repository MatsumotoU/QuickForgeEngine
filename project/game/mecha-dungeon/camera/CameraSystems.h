#pragma once
#include "framework\application\IQuickForgeEngine.h"

namespace QFE::APPLICATION {
	/// @brief 手振れを更新
	void BlurryUpdate(QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle);
	/// @brief カメラルート管理の更新
	void UpdateCameraLocater(QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle);
	/// @brief カメラのムーブメントを更新
	void UpdateCameraMovement(QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle);

	/// @brief すべてのカメラのロケーターを動かす
	void SetCameraLocater(QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle,uint32_t index);
	/// @brief 同じシーン内の他のカメラを動かさず指定したエンティティだけを移動する
	void SetCameraLocater(EntityManager& entities, uint32_t id, size_t index);

	/// @brief ロケータを持つエンティティごとの登録点数を返す
	std::map<uint32_t, size_t> GetLocatorIndex(QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle);
}
