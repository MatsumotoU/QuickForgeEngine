#pragma once

#include "math/vector/Vector3.h"
#include <cstdint>

namespace QFE { class EntityManager; }
namespace QFE::SCENE { struct CollisionGroupSettings; }
namespace QFE::FRAMEWORK {
	class WindowsQuickForgeEngineSystems;
	class WindowsEngineResources;
}

namespace QFE::GAMESYSTEM {
	/// @brief 入力に応じて位置を移動するか、PhysicsComponentへ力を加える。
	bool InputMovementSystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	/// @brief PhysicsComponentの速度と加速度をTransformへ反映する。
	bool PhysicsComponentSystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	/// @brief プレイヤーの自動スクロール処理を行うシステム関数。
	bool AutoScrollSystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	/// @brief プレイヤーの自動トラッキング処理を行うシステム関数。
	bool PlayerTrackingSystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	/// @brief 移動制限コンポーネントの処理を行うシステム関数。
	bool MoveLimitSystem(
		QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	// 入力移動・物理移動・入室演出で同じ壁判定を使う。
	MATH::Vector3 MoveInputCollider(EntityManager& entities, uint32_t id,
		const MATH::Vector3& movement, const SCENE::CollisionGroupSettings& groups, MATH::Vector3* velocity = nullptr);
}
