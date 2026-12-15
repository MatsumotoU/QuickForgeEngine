#pragma once
#include "framework/application/IQuickForgeEngine.h"

namespace QFE::FRAMEWORK {
	/// @brief 指定シーンで有効な InputMovementComponent と TransformComponent を持つエンティティを操作する。
	/// @param deltaTime 前フレームの経過秒数。StartFrame の後、描画前にシーンごとに一度だけ呼ぶ。
	/// @details 対象の PhysicsComponent は速度と位置まで更新するため、同じフレームで二重に積分しないこと。衝突判定は行わない。
	void UpdateInputMovement(IQuickForgeEngine* engine, SCENE::SceneInstanceHandle targetScene, float deltaTime);
}
