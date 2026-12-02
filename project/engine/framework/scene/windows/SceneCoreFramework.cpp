#include "framework/scene/SceneCoreFramework.h"
#include "components/InputControlComponent.h"
#include "components/DeathScreenComponent.h"
#include "components/MovieComponent.h"
#include "framework/scene/DeathScreenTransition.h"
#include "core/logger/MyDebugLog.h"
#include "components/RoomCameraComponent.h"
#include "components/ParentComponent.h"
#include "components/TransformHierarchy.h"
#include <algorithm>
#include <cmath>
#include <numbers>

void QFE::FRAMEWORK::ForEachSceneEntities(SCENE::SceneManager& scene, const std::function<void(EntityManager&)>& callback) {
	if (!callback) return;
	for (const auto sceneId : scene.GetSceneIds()) {
		if (auto* entities = scene.GetSceneEntityManager(sceneId)) callback(*entities);
	}
}

bool QFE::FRAMEWORK::IsGameActionEnabled(SCENE::SceneManager& scene, const std::string& action) {
	bool permitted = true;
	for (const auto sceneId : scene.GetSceneIds()) {
		auto* entities = scene.GetSceneEntityManager(sceneId);
		if (!entities) continue;
		entities->Each<QFE::COMPONENTS::InputControlComponent>([&](uint32_t, QFE::COMPONENTS::InputControlComponent& control) {
			if (control.BlocksAction(action)) permitted = false;
		});
		entities->Each<SCENE::MovieComponent>([&](uint32_t, SCENE::MovieComponent& movie) {
			if (scene.IsSceneUpdating(sceneId) && movie.enabled && ((!movie.initialized && movie.playOnStart) || movie.request || movie.playing)) permitted = false;
		});
	}
	return permitted;
}

bool QFE::FRAMEWORK::HasBlockedGameInput(SCENE::SceneManager& scene) {
	bool blocked = false;
	for (const auto sceneId : scene.GetSceneIds()) {
		auto* entities = scene.GetSceneEntityManager(sceneId);
		if (!entities) continue;
		entities->Each<QFE::COMPONENTS::InputControlComponent>([&](uint32_t, QFE::COMPONENTS::InputControlComponent& control) {
			if (control.BlocksAnyAction()) blocked = true;
		});
		entities->Each<SCENE::MovieComponent>([&](uint32_t, SCENE::MovieComponent& movie) {
			if (scene.IsSceneUpdating(sceneId) && movie.enabled && ((!movie.initialized && movie.playOnStart) || movie.request || movie.playing)) blocked = true;
		});
	}
	return blocked;
}

bool QFE::FRAMEWORK::HasActiveMovie(SCENE::SceneManager& scene) {
	bool active = false;
	// 停止中のサブシーンは再生を進められないため、他シーンの操作を封じない。
	for (const auto sceneId : scene.GetSceneIds()) {
		if (!scene.IsSceneUpdating(sceneId)) continue;
		auto* entities = scene.GetSceneEntityManager(sceneId);
		if (!entities) continue;
		entities->Each<SCENE::MovieComponent>([&](uint32_t, SCENE::MovieComponent& movie) {
			if (movie.enabled && ((!movie.initialized && movie.playOnStart) || movie.request || movie.playing)) active = true;
		});
	}
	return active;
}

bool QFE::FRAMEWORK::HasActiveDeathScreen(SCENE::SceneManager& scene) {
	bool active = false;
	ForEachSceneEntities(scene, [&](EntityManager& entities) {
		entities.Each<SCENE::DeathScreenComponent>([&](uint32_t, SCENE::DeathScreenComponent& death) {
			if (death.enabled && death.active) active = true;
		});
	});
	return active;
}

float QFE::FRAMEWORK::GetDeathScreenTimeScale(SCENE::SceneManager& scene) {
	float scale = 1.0f;
	bool found = false;
	ForEachSceneEntities(scene, [&](EntityManager& entities) {
		entities.Each<SCENE::DeathScreenComponent>([&](uint32_t, SCENE::DeathScreenComponent& death) {
			if (!found && death.enabled && death.active) {
				scale = DeathScreenTimeScale(death);
				found = true;
			}
		});
	});
	return scale;
}

float QFE::FRAMEWORK::UpdateDeathScreen(SCENE::SceneManager& scene, float realDeltaTime, bool& sceneChanged) {
	sceneChanged = false;
	SCENE::DeathScreenComponent* active = nullptr;
	ForEachSceneEntities(scene, [&](EntityManager& entities) {
		entities.Each<SCENE::DeathScreenComponent>([&](uint32_t, SCENE::DeathScreenComponent& death) {
			if (!active && death.enabled && death.active) active = &death;
		});
	});
	if (!active) return 1.0f;
	// 完全に黒いフレームを一度描いてからシーンを入れ替える。
	if (DeathScreenProgress(*active) >= 1.0f && !active->transitionFailed) {
		const std::string title = active->titleScene;
		const auto path = ResolveSceneSpawnAsset(title);
		const auto utf8 = path.u8string();
		const std::string pathString(reinterpret_cast<const char*>(utf8.data()), utf8.size());
		if (!path.empty() && scene.ReplaceScene(SCENE::MainSceneId, pathString)) {
			scene.ClearSubScenes();
			sceneChanged = true;
			return 1.0f;
		}
		active->transitionFailed = true;
		QFE_LOG("Failed to load death screen title scene: " + title, QFE::LogLevel::Error);
	}
	if (std::isfinite(realDeltaTime) && realDeltaTime > 0.0f) active->elapsed += realDeltaTime;
	return DeathScreenTimeScale(*active);
}
bool QFE::FRAMEWORK::IsInsideRoomBounds(const MATH::Vector3& position, const MATH::Vector3& center, const MATH::Vector3& halfExtents) {
	const auto offset = position - center;
	return std::abs(offset.x) <= std::abs(halfExtents.x) &&
		std::abs(offset.y) <= std::abs(halfExtents.y) &&
		std::abs(offset.z) <= std::abs(halfExtents.z);
}

void QFE::FRAMEWORK::UpdateRoomCameras(EntityManager& entities, float deltaTime, std::span<const RoomRegion> regions) {
	if (deltaTime <= 0.0f || regions.empty()) return;
	constexpr float followRate = 0.25f;
	constexpr float maxFollowAngle = 6.0f * std::numbers::pi_v<float> / 180.0f;
	constexpr float fullTurn = 2.0f * std::numbers::pi_v<float>;
	constexpr float minDirectionLengthSq = 1.0e-6f;
	entities.Each<SCENE::RoomCameraComponent, SCENE::TransformComponent>(
		[&](uint32_t cameraId, SCENE::RoomCameraComponent& camera, SCENE::TransformComponent& transform) {
			if (!camera.enabled || camera.moveSpeed <= 0.0f || camera.target.IsEmpty()) return;
			// 目的位置はワールド座標なので、親付きカメラを誤った座標へ移動しない。
			const auto* parent = entities.GetComponentPtr<SCENE::ParentComponent>(cameraId);
			if (parent && parent->HasParent()) return;
			uint32_t targetId;
			if (!SCENE::TryGetEntityIdByUuid(entities, camera.target.uuid, targetId) ||
				!entities.HasComponent<SCENE::TransformComponent>(targetId)) return;
			const auto targetWorld = SCENE::GetWorldMatrix(entities, targetId);
			const MATH::Vector3 target{ targetWorld.m[3][0], targetWorld.m[3][1], targetWorld.m[3][2] };
			const RoomRegion* current = nullptr;
			const RoomRegion* destinationRoom = nullptr;
			for (const auto& room : regions) {
				if (!room.cameraEnabled) continue;
				if (room.entityId == camera.currentRoom) current = &room;
				if (!IsInsideRoomBounds(target, room.center, room.halfExtents)) continue;
				// 重なった範囲では現在の部屋を優先し、境界上で揺れないようにする。
				if (room.entityId == camera.currentRoom || !destinationRoom ||
					(destinationRoom->entityId != camera.currentRoom && room.entityId < destinationRoom->entityId)) {
					destinationRoom = &room;
				}
			}
			const bool targetInsideRoom = destinationRoom != nullptr;
			if (destinationRoom) camera.currentRoom = destinationRoom->entityId;
			if (!destinationRoom) destinationRoom = current;
			if (!destinationRoom || !entities.IsActiveEntity(camera.currentRoom)) return;
			const auto destination = destinationRoom->center + destinationRoom->cameraOffset;
			// フレーム時間によらず滑らかに近づき、目的位置を行き過ぎない。
			const float blend = 1.0f - std::exp(-camera.moveSpeed * deltaTime);
			transform.transform.translate += (destination - transform.transform.translate) * blend;

			auto& rotation = transform.transform.rotate;
			if (!camera.basePitchYaw) camera.basePitchYaw.emplace(rotation.x, rotation.y);
			MATH::Vector2 pitchYaw = *camera.basePitchYaw;
			const auto toCenter = destinationRoom->center - destination;
			const auto toTarget = target - destination;
			// 部屋を出たら基準角へ戻す。部屋の中心から見た差分だけを加え、元の構図を保つ。
			if (targetInsideRoom && toCenter.LengthSq() > minDirectionLengthSq && toTarget.LengthSq() > minDirectionLengthSq) {
				const auto centerAngles = MATH::Vector3::LookAt(destination, destinationRoom->center);
				const auto targetAngles = MATH::Vector3::LookAt(destination, target);
				pitchYaw.x += std::clamp((targetAngles.x - centerAngles.x) * followRate, -maxFollowAngle, maxFollowAngle);
				// 真上・真下では左右の角度が定まらないため、その軸は基準角を使う。
				if (toCenter.x * toCenter.x + toCenter.z * toCenter.z > minDirectionLengthSq &&
					toTarget.x * toTarget.x + toTarget.z * toTarget.z > minDirectionLengthSq) {
					const float yawDifference = std::remainder(targetAngles.y - centerAngles.y, fullTurn);
					pitchYaw.y += std::clamp(yawDifference * followRate, -maxFollowAngle, maxFollowAngle);
				}
			}
			rotation.x += (pitchYaw.x - rotation.x) * blend;
			rotation.y += (pitchYaw.y - rotation.y) * blend;
		});
}

// アプリケーションからの操作をここで受け、モジュールへの依存を吸収する。
void QFE::FRAMEWORK::InitializeScene(SCENE::SceneManager& scene) { scene.Initialize(); }
uint32_t QFE::FRAMEWORK::CreateSceneCamera(SCENE::SceneManager& scene) { return scene.CreateCameraEntity(); }
uint32_t QFE::FRAMEWORK::CreateSceneDirectionalLight(SCENE::SceneManager& scene) { return scene.CreateDirectionalLightEntity(); }
QFE::EntityManager& QFE::FRAMEWORK::GetSceneEntities(SCENE::SceneManager& scene) { return scene.GetCurrentSceneEntityManager(); }
const std::string& QFE::FRAMEWORK::GetScenePath(const SCENE::SceneManager& scene) { return scene.GetCurrentScenePath(); }
void QFE::FRAMEWORK::LoadScene(SCENE::SceneManager& scene, const std::string& path) { scene.LoadCurrentSceneFromJson(path); }
bool QFE::FRAMEWORK::LoadScene(SCENE::SceneManager& scene, const nlohmann::json& data) { return scene.LoadCurrentSceneFromJson(data); }
void QFE::FRAMEWORK::SaveScene(SCENE::SceneManager& scene, const std::string& path) { scene.SaveCurrentSceneToJson(path); }
nlohmann::json QFE::FRAMEWORK::ReadSceneJson(SCENE::SceneManager& scene, const std::string& path) { return scene.LoadCurrentSceneToJson(path); }
QFE::SCENE::SceneSnapshot QFE::FRAMEWORK::CaptureScene(SCENE::SceneManager& scene) { return scene.CreateSnapshot(); }
bool QFE::FRAMEWORK::RestoreScene(SCENE::SceneManager& scene, const SCENE::SceneSnapshot& snapshot) { return scene.RestoreSnapshot(snapshot); }
uint32_t QFE::FRAMEWORK::LoadSceneEntity(SCENE::SceneManager& scene, const std::string& path) { return scene.LoadEntityOnCurrentSceneFromJsonObject(path); }
uint32_t QFE::FRAMEWORK::AppendScene(SCENE::SceneManager& scene, const std::string& path, const QFE::MATH::Vector3& origin) { return scene.AppendScene(path, origin); }
#include "framework/scene/SceneCoreFramework.h"
#include "scene/SceneManager.h"
#include "components/AllComponent.h"
#include "components/TransformHierarchy.h"

#include <algorithm>

uint32_t QFE::FRAMEWORK::CreateEntity(QFE::SCENE::SceneManager& sceneManager, const std::string& name) {
	QFE::EntityManager& entityManager = sceneManager.GetCurrentSceneEntityManager();
	uint32_t entity = entityManager.CreateEntity();
	entityManager.EmplaceComponent<QFE::SCENE::ObjectInfoComponent>(entity);
	entityManager.EmplaceComponent<QFE::SCENE::TransformComponent>(entity);
	entityManager.GetComponent<QFE::SCENE::ObjectInfoComponent>(entity).name = name;
	return entity;
}

uint32_t QFE::FRAMEWORK::CreateEntityWithMaterial(QFE::SCENE::SceneManager& sceneManager, const std::string& name, const QFE::MATH::Vector4& albedoColor) {
	uint32_t entity = CreateEntity(sceneManager, name);
	EntityManager& entityManager = sceneManager.GetCurrentSceneEntityManager();
	entityManager.EmplaceComponent<QFE::SCENE::MaterialComponent>(entity);
	entityManager.GetComponent<QFE::SCENE::MaterialComponent>(entity).albedoColor = albedoColor;
	return entity;
}

QFE::MATH::Matrix4x4 QFE::FRAMEWORK::UpdateMainCamera(
	QFE::SCENE::SceneManager& sceneManager, QFE::MATH::Vector3* outCameraPosition) {
	QFE::MATH::Matrix4x4 viewProjection = QFE::MATH::Matrix4x4::MakeIdentity4x4();
	QFE::EntityManager& entityManager = sceneManager.GetCurrentSceneEntityManager();
	const SCENE::DeathScreenComponent* activeDeath = nullptr;
	// プレイヤーとカメラが別シーンでも、死亡演出をメインカメラへ反映する。
	ForEachSceneEntities(sceneManager, [&](EntityManager& entities) {
		entities.Each<SCENE::DeathScreenComponent>([&](uint32_t, SCENE::DeathScreenComponent& death) {
			if (!activeDeath && death.enabled && death.active) activeDeath = &death;
		});
	});
	entityManager.Each<QFE::SCENE::CameraComponent>(
		[&](uint32_t entityId, QFE::SCENE::CameraComponent& camera) {
			if (!camera.isMainCamera || !entityManager.HasComponent<QFE::SCENE::TransformComponent>(entityId)) {
				return;
			}
			const QFE::MATH::Matrix4x4 cameraWorld = QFE::SCENE::GetWorldMatrix(entityManager, entityId);
			camera.viewMatrix = cameraWorld.Inverse();
			if (outCameraPosition != nullptr) {
				*outCameraPosition = { cameraWorld.m[3][0], cameraWorld.m[3][1], cameraWorld.m[3][2] };
			}
			const float height = camera.top_ - camera.bottom_;
			camera.aspectRatio_ = height != 0.0f
				? fabsf((camera.right_ - camera.left_) / height)
				: 1.0f;
			const float fov = activeDeath ? DeathScreenFov(*activeDeath, camera.fovY_) : camera.fovY_;
			camera.projectionMatrix = QFE::MATH::Matrix4x4::MakePerspectiveFovMatrix(
				fov, camera.aspectRatio_, camera.nearZ_, camera.farZ_);
			viewProjection = QFE::MATH::Matrix4x4::Multiply(camera.viewMatrix, camera.projectionMatrix);
		});
	return viewProjection;
}

void QFE::FRAMEWORK::DrawSceneModels(
	QFE::SCENE::SceneManager& sceneManager,
	QFE::GRAPHIC::IGraphicEngine* graphicEngine,
	QFE::GRAPHIC::PSOHandle psoHandle,
	QFE::GRAPHIC::ViewPortHandle viewportHandle,
	QFE::GRAPHIC::ScissorRectHandle scissorRectHandle,
	const std::vector<QFE::GRAPHIC::RenderTargetHandle>& renderTargets,
	const std::vector<D3D12_ROOT_PARAMETER_TYPE>& rootParameterTypes) {
	if (!graphicEngine) return;
	QFE::EntityManager& entityManager = sceneManager.GetCurrentSceneEntityManager();
	entityManager.Each<QFE::SCENE::ModelRenderComponent>(
		[&](uint32_t, QFE::SCENE::ModelRenderComponent& model) {
			if (!model.canRender) return;
			const std::vector<QFE::GRAPHIC::DirectXResourceHandle> rootResources = {
				static_cast<QFE::GRAPHIC::DirectXResourceHandle>(model.transformMatrixBufferHandle),
				static_cast<QFE::GRAPHIC::DirectXResourceHandle>(model.materialResourceHandle),
				static_cast<QFE::GRAPHIC::DirectXResourceHandle>(model.textureResourceHandle)
			};
			QFE::GRAPHIC::DrawGraphicPSO(
				graphicEngine, psoHandle, viewportHandle, scissorRectHandle,
				static_cast<QFE::GRAPHIC::DirectXResourceHandle>(model.vertexResourceHandle),
				static_cast<QFE::GRAPHIC::DirectXResourceHandle>(model.indexResourceHandle),
				rootResources, renderTargets, rootParameterTypes);
		});
}

void QFE::FRAMEWORK::DrawSceneSprites(
	QFE::SCENE::SceneManager& sceneManager,
	QFE::GRAPHIC::IGraphicEngine* graphicEngine,
	QFE::GRAPHIC::PSOHandle psoHandle,
	QFE::GRAPHIC::ViewPortHandle viewportHandle,
	QFE::GRAPHIC::ScissorRectHandle scissorRectHandle,
	QFE::GRAPHIC::DirectXResourceHandle vertexBufferHandle,
	QFE::GRAPHIC::RenderTargetHandle renderTarget) {
	if (!graphicEngine || vertexBufferHandle == QFE::GRAPHIC::DirectXResourceHandle::Invalid) return;

	struct SpriteDrawItem {
		uint32_t entityId;
		QFE::SCENE::SpriteRenderComponent* sprite;
	};

	QFE::EntityManager& entityManager = sceneManager.GetCurrentSceneEntityManager();
	std::vector<SpriteDrawItem> drawItems;
	entityManager.Each<QFE::SCENE::SpriteRenderComponent>(
		[&](uint32_t entityId, QFE::SCENE::SpriteRenderComponent& sprite) {
			if (sprite.visible && sprite.canRender) {
				drawItems.push_back({ entityId, &sprite });
			}
		});

	std::stable_sort(drawItems.begin(), drawItems.end(),
		[](const SpriteDrawItem& lhs, const SpriteDrawItem& rhs) {
			if (lhs.sprite->drawOrder != rhs.sprite->drawOrder) {
				return lhs.sprite->drawOrder < rhs.sprite->drawOrder;
			}
			return lhs.entityId < rhs.entityId;
		});

	for (const SpriteDrawItem& item : drawItems) {
		const QFE::SCENE::SpriteRenderComponent& sprite = *item.sprite;
		const std::vector<QFE::GRAPHIC::DirectXResourceHandle> rootResources = {
			static_cast<QFE::GRAPHIC::DirectXResourceHandle>(sprite.transformMatrixBufferHandle),
			static_cast<QFE::GRAPHIC::DirectXResourceHandle>(sprite.materialResourceHandle),
			static_cast<QFE::GRAPHIC::DirectXResourceHandle>(sprite.textureResourceHandle)
		};
		QFE::GRAPHIC::DrawGraphicPSO(
			graphicEngine, psoHandle, viewportHandle, scissorRectHandle,
			vertexBufferHandle, rootResources, { renderTarget });
	}
}

