#include "StandardLibrary.h"
#include "framework/application/built-in/InputFramework.h"
#include "components/InputMovementComponent.h"
#include "components/PhysicsComponent.h"
#include "components/TransformComponent.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
	using QFE::COMPONENTS::InputMovementComponent;
	using QFE::MATH::Vector3;

	Vector3 GetMovementDirection(QFE::INPUT::InputInterface& input, const InputMovementComponent& movement) {
		// 固定のキーコードを使わず、エンティティごとのアクション割り当てを尊重する。
		const auto pressed = [&](const std::string& action) {
			return !action.empty() && input.GetKeyPress(action) ? 1.0f : 0.0f;
		};
		float horizontal = pressed(movement.rightActionName) - pressed(movement.leftActionName);
		float vertical = pressed(movement.forwardActionName) - pressed(movement.backwardActionName);
		if (movement.useGamePadLeftStick) {
			const auto stick = input.GetGamePadLeftStickDir();
			horizontal = std::clamp(horizontal + stick.x, -1.0f, 1.0f);
			vertical = std::clamp(vertical + stick.y, -1.0f, 1.0f);
		}

		// 斜め入力の速度を抑えつつ、スティックを浅く倒したときの入力の強さは残す。
		const Vector3 direction = movement.horizontalAxis * horizontal + movement.verticalAxis * vertical;
		return movement.normalizeInput && direction.LengthSq() > 1.0f ? direction.Normalize() : direction;
	}

	void UpdateFacing(InputMovementComponent& movement, Vector3& rotation, const Vector3& direction, float deltaTime) {
		if (!movement.alignRotationToMovement) {
			movement.rotatingToTarget = false;
			return;
		}
		// 入力が途切れても、最後に指定された向きまで回転を続ける。
		if (direction.LengthSq() > 0.0f) {
			movement.activeTargetRotation = Vector3::LookAt(Vector3::Zero(), direction);
			movement.rotatingToTarget = true;
		}
		if (!movement.rotatingToTarget) return;

		const float step = movement.rotationSpeed * deltaTime;
		movement.rotatingToTarget = false;
		const auto advance = [&](float& current, float target) {
			// ±π をまたぐときも短い方向に回し、未到達の軸があれば次フレームも更新する。
			const float difference = std::remainder(target - current, 2.0f * std::numbers::pi_v<float>);
			if (step <= 0.0f || std::abs(difference) <= step) {
				current = target;
			} else {
				current += std::copysign(step, difference);
				movement.rotatingToTarget = true;
			}
		};
		advance(rotation.x, movement.activeTargetRotation.x);
		advance(rotation.y, movement.activeTargetRotation.y);
		advance(rotation.z, movement.activeTargetRotation.z);
	}
}

void QFE::FRAMEWORK::UpdateInputMovement(IQuickForgeEngine* engine, SCENE::SceneInstanceHandle targetScene) {
	if (!engine) { 
		return;
	}
	auto* input = engine->GetInputInterface();
	auto* scenes = engine->GetSceneInterface();
	if (!input || !scenes) { 
		return;
	}
	auto* entities = scenes->GetEntityManager(targetScene);
	if (!entities) { 
		return;
	}

	float deltaTime = engine->GetDeltaTime();
	if (!std::isfinite(deltaTime) || deltaTime <= 0.0f) {
		return;
	}

	entities->Each<COMPONENTS::InputMovementComponent, SCENE::TransformComponent>(
		[&](uint32_t id, COMPONENTS::InputMovementComponent& movement, SCENE::TransformComponent& transform) {
			if (!movement.enabled) return;
			const auto direction = GetMovementDirection(*input, movement);
			UpdateFacing(movement, transform.transform.rotate, direction, deltaTime);

			auto* physics = entities->GetComponentPtr<COMPONENTS::PhysicsComponent>(id);
			if (!physics) {
				// 物理を使わない場合の amount は毎秒の移動距離。
				transform.transform.translate += direction * (movement.amount * deltaTime);
				return;
			}

			// 物理を使う場合は力として加え、入力を離した後も摩擦で減速させる。
			if (physics->mass > 0.0f) {
				physics->acceleration += direction * (movement.amount / physics->mass);
				physics->velocity += physics->acceleration * deltaTime;
				const float damping = std::clamp(1.0f - physics->friction * deltaTime, 0.0f, 1.0f);
				physics->velocity = physics->velocity * damping;
				transform.transform.translate += physics->velocity * deltaTime;
			}
			physics->acceleration = MATH::Vector3::Zero();
		});
}
