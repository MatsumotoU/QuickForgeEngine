#include "CameraSystems.h"
#include "components/AllComponent.h"
#include "BlurryComponent.h"
#include "CameraMovementComponent.h"
#include "CameraLocaterComponent.h"

namespace {
	QFE::EntityManager* GetEntitymanager(
		QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle) {
		return engine.GetSceneInterface()->GetEntityManager(sceneHandle);
	}
}

void QFE::APPLICATION::BlurryUpdate(QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle) {
	// エンティティマネージャを呼び出す
	QFE::EntityManager* entityManager = GetEntitymanager(engine, sceneHandle);
	if (!entityManager) {
		QFE_LOG("PlayerMoveUpdate: Invalid SceneHandle.");
		return;
	}
	// DeltaTimeを取得する
	float delaTime = engine.GetDeltaTime();
	// 移動できるコンポーネントを更新処理
	entityManager->Each<QFE::APPLICATION::CameraMovementComponent, QFE::APPLICATION::BlurryComponent>(
		[&](uint32_t, QFE::APPLICATION::CameraMovementComponent& movement, QFE::APPLICATION::BlurryComponent& blurry) {
			blurry.count += delaTime * blurry.speed;
			CameraMoveReqest reqest;
			reqest.moveMode = CameraMovementMode::Additive;
			reqest.point.Reset();

			reqest.point.rotate.x += sinf(blurry.count*2.0f) * blurry.power * 0.1f;
			reqest.point.rotate.y += sinf(blurry.count) * blurry.power * 0.1f;

			movement.moveRequests.push_back(reqest);

			return;
		});
}

void QFE::APPLICATION::UpdateCameraLocater(
	QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle) {

	// エンティティマネージャを呼び出す
	QFE::EntityManager* entityManager = GetEntitymanager(engine, sceneHandle);
	if (!entityManager) {
		QFE_LOG("PlayerMoveUpdate: Invalid SceneHandle.");
		return;
	}
	// DeltaTimeを取得する
	float delaTime = engine.GetDeltaTime();
	// 移動できるコンポーネントを更新処理
	entityManager->Each<QFE::APPLICATION::CameraMovementComponent, QFE::APPLICATION::CameraLocaterComponent>(
		[&](uint32_t, QFE::APPLICATION::CameraMovementComponent& movement, QFE::APPLICATION::CameraLocaterComponent& locator) {
			if (!locator.moving) return;
			if (locator.nextPointIndex >= locator.points.size()) {
				locator.moving = false;
				return;
			}

			// 到着したフレームで終点を確定し 次の指示に使う区間を切り替える
			locator.currentTime -= delaTime;
			if (locator.currentTime <= 0.f) {
				locator.currentTime = 0.f;
				locator.currentPointIndex = locator.nextPointIndex;
				locator.moving = false;
			}
			const float t = locator.moving ? 1.f - locator.currentTime / locator.moveTime : 1.f;
			const auto& target = locator.points[locator.nextPointIndex].point;
			movement.moveRequests.push_back({
				MATH::EaseOutQuart(locator.currentPoint.point, target, t), CameraMovementMode::Overwrite });
		});
}

void QFE::APPLICATION::UpdateCameraMovement(
	QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle) {

	// エンティティマネージャを呼び出す
	QFE::EntityManager* entityManager = GetEntitymanager(engine, sceneHandle);
	if (!entityManager) {
		QFE_LOG("PlayerMoveUpdate: Invalid SceneHandle.");
		return;
	}
	// 移動できるコンポーネントを更新処理
	entityManager->Each<QFE::APPLICATION::CameraMovementComponent, QFE::SCENE::TransformComponent>(
		[&](uint32_t, QFE::APPLICATION::CameraMovementComponent& movement, QFE::SCENE::TransformComponent& transform) {
			if (!movement.isInitalized) {
				movement.currentTransform = transform.transform;
				movement.isInitalized = true;
			}
			
			// 移動処理
			std::vector<CameraMoveReqest*> overiteRequest;
			std::vector<CameraMoveReqest*> addRequest;

			for (CameraMoveReqest& reqest : movement.moveRequests) {
				if (reqest.moveMode == CameraMovementMode::Overwrite) {
					overiteRequest.push_back(&reqest);
					continue;
				} else {
					addRequest.push_back(&reqest);
				}
			}

			// 平均を取って中央に設定
			if (!overiteRequest.empty()) {
				QFE::MATH::EulerTransform average{};
				average.scale = { 0.0f, 0.0f, 0.0f };

				for (const CameraMoveReqest* request : overiteRequest) {
					average.translate += request->point.translate;
					average.rotate += request->point.rotate;
					average.scale += request->point.scale;
				}

				const float count = static_cast<float>(overiteRequest.size());

				average.translate = average.translate / count;
				average.rotate = average.rotate / count;
				average.scale = average.scale / count;

				movement.currentTransform = average;
			}

			// 加算前の基準姿勢を復元
			transform.transform = movement.currentTransform;

			// 加算
			for (const CameraMoveReqest* request : addRequest) {
				transform.transform.translate += request->point.translate;
				transform.transform.rotate += request->point.rotate;
				transform.transform.scale *= request->point.scale;
			}

			// 処理済みのリクエストを破棄
			movement.moveRequests.clear();
			return;
		});
}

void QFE::APPLICATION::SetCameraLocater(
	QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle, uint32_t index) {

	// エンティティマネージャを呼び出す
	QFE::EntityManager* entityManager = GetEntitymanager(engine, sceneHandle);
	if (!entityManager) {
		QFE_LOG("PlayerMoveUpdate: Invalid SceneHandle.");
		return;
	}
	// 移動できるコンポーネントを更新処理
	entityManager->Each<QFE::APPLICATION::CameraLocaterComponent>(
		[&](uint32_t id, CameraLocaterComponent&) {
			SetCameraLocater(*entityManager, id, index);
		});
}

void QFE::APPLICATION::SetCameraLocater(EntityManager& entities, uint32_t id, size_t index) {
	auto* locator = entities.GetComponentPtr<CameraLocaterComponent>(id);
	const auto* movement = entities.GetComponentPtr<CameraMovementComponent>(id);
	const auto* transform = entities.GetComponentPtr<SCENE::TransformComponent>(id);
	if (!locator || !movement || !transform || index >= locator->points.size()) return;
	if (locator->currentPointIndex >= locator->points.size()) locator->currentPointIndex = 0;

	// 最後に到着した点の移動時間を使い 現在の基準姿勢から移動を開始する
	locator->currentPoint.point = movement->isInitalized ? movement->currentTransform : transform->transform;
	locator->nextPointIndex = index;
	locator->moveTime = locator->points[locator->currentPointIndex].nextMoveTime;
	locator->currentTime = locator->moveTime;
	locator->moving = true;
}

std::map<uint32_t, size_t> QFE::APPLICATION::GetLocatorIndex(QFE::FRAMEWORK::IQuickForgeEngine& engine, QFE::SCENE::SceneInstanceHandle sceneHandle) {
	std::map<uint32_t, size_t> result;

	// エンティティマネージャを呼び出す
	QFE::EntityManager* entityManager = GetEntitymanager(engine, sceneHandle);
	if (!entityManager) {
		QFE_LOG("PlayerMoveUpdate: Invalid SceneHandle.");
		return result;
	}
	// 移動できるコンポーネントを更新処理
	entityManager->Each<QFE::APPLICATION::CameraLocaterComponent>(
		[&](uint32_t id, QFE::APPLICATION::CameraLocaterComponent& locate) {
			result[id] = locate.points.size();
		});

	return result;
}
