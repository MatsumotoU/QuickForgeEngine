#pragma once

#include "components/AnimationComponent.h"
#include "BGMComponent.h"
#include "CameraComponent.h"
#include "CinematicBarsComponent.h"
#include "MovieComponent.h"
#include "RoomCameraComponent.h"
#include "DirectionalLightComponent.h"
#include "CollisionTriggerComponent.h"
#include "EventComponent.h"
#include "InputMovementComponent.h"
#include "InputControlComponent.h"
#include "MaterialComponent.h"
#include "ModelRenderComponent.h"
#include "SkeletonAnimationComponent.h"
#include "ObjectInfoComponent.h"
#include "ParentComponent.h"
#include "ParticleEmitterComponent.h"
#include "PhysicsComponent.h"
#include "SceneChangeComponent.h"
#include "SceneRenderingComponent.h"
#include "SubSceneComponent.h"
#include "SceneSpawnComponent.h"
#include "SceneEntitySpawnerComponent.h"
#include "SceneControlComponent.h"
#include "SEComponent.h"
#include "ShaderComponent.h"
#include "SkyBoxComponent.h"
#include "SphereColliderComponent.h"
#include "AABBColliderComponent.h"
#include "OBBColliderComponent.h"
#include "SplineMoveToPointComponent.h"
#include "SplineMovementComponent.h"
#include "SpriteRenderComponent.h"
#include "TransformComponent.h"
#include "VertexComponent.h"
#include "ecs/component/StaticComponentRegistry.h"

namespace QFE {
	/// @brief エンジンが標準提供するコンポーネントを登録する。
	inline bool RegisterEngineComponents(StaticComponentRegistry& registry) {
		return
			registry.Regist<SCENE::TransformComponent>() &&
			registry.Regist<SCENE::ParentComponent>() &&
			registry.Regist<SCENE::ObjectInfoComponent>() &&
			registry.Regist<SCENE::VertexComponent>() &&
			registry.Regist<SCENE::MaterialComponent>() &&
			registry.Regist<SCENE::ModelRenderComponent>() &&
			registry.Regist<SCENE::ShaderComponent>() &&
			registry.Regist<SCENE::SkyBoxComponent>() &&
			registry.Regist<SCENE::SpriteRenderComponent>() &&
			registry.Regist<SCENE::CinematicBarsComponent>() &&
			registry.Regist<SCENE::CameraComponent>() &&
			registry.Regist<SCENE::RoomCameraComponent>() &&
			registry.Regist<SCENE::DirectionalLightComponent>() &&
			registry.Regist<SCENE::AnimationComponent>() &&
			registry.Regist<SCENE::SkeletonAnimationComponent>() &&
			registry.Regist<SCENE::ParticleEmitterComponent>() &&
			registry.Regist<SCENE::SphereColliderComponent>() &&
			registry.Regist<SCENE::AABBColliderComponent>() &&
			registry.Regist<SCENE::OBBColliderComponent>() &&
			registry.Regist<COMPONENTS::PhysicsComponent>() &&
			registry.Regist<SCENE::CollisionTriggerComponent>() &&
			registry.Regist<SCENE::BGMComponent>() &&
			registry.Regist<SCENE::SEComponent>() &&
			registry.Regist<COMPONENTS::InputMovementComponent>() &&
			registry.Regist<COMPONENTS::InputControlComponent>() &&
			registry.Regist<SCENE::SplineMovementComponent>() &&
			registry.Regist<SCENE::SplineMoveToPointComponent>() &&
			registry.Regist<SCENE::EventComponent>() &&
			registry.Regist<SCENE::MovieComponent>() &&
			registry.Regist<SCENE::SceneChangeComponent>() &&
			registry.Regist<SCENE::SceneRenderingComponent>() &&
			registry.Regist<SCENE::SubSceneComponent>() &&
			registry.Regist<SCENE::SceneSpawnComponent>() &&
			registry.Regist<SCENE::SceneEntitySpawnerComponent>() &&
			registry.Regist<SCENE::SceneControlComponent>();
	}
}
