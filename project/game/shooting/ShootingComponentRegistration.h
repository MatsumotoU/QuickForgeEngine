#pragma once

#include "components/AllShootingComponents.h"
#include "ecs/component/StaticComponentRegistry.h"
#include <nlohmann/json.hpp>

namespace QFE::GAME {
	inline bool RegisterRoomComponent(StaticComponentRegistry& registry) {
		// 旧カメラ部屋の範囲を優先し、カメラ部屋がなければ旧戦闘範囲を引き継ぐ。
		return registry.RegisterComponent<STG::RoomComponent>("RoomComponent", "Gameplay",
			[](const nlohmann::json& components) -> nlohmann::json {
				const auto camera = components.find("CameraRoomComponent");
				const auto encounter = components.find("EncounterRoomComponent");
				const bool hasCamera = camera != components.end() && camera->is_object();
				const bool hasEncounter = encounter != components.end() && encounter->is_object();
				if (!hasCamera && !hasEncounter) return nullptr;
				auto room = hasEncounter ? *encounter : nlohmann::json::object();
				room["roomType"] = hasEncounter ? "Enemy" : "Empty";
				room["cameraEnabled"] = hasCamera;
				if (room.contains("enabled")) room["encounterEnabled"] = room["enabled"];
				if (hasCamera) {
					room.erase("halfExtents");
					if (camera->contains("halfExtents")) room["halfExtents"] = (*camera)["halfExtents"];
					if (camera->contains("cameraOffset")) room["cameraOffset"] = (*camera)["cameraOffset"];
				} else if (!room.contains("halfExtents")) {
					// 旧敵部屋で範囲が省略されていた場合は、旧初期値を使う。
					room["halfExtents"] = { { "x", 5.0f }, { "y", 5.0f }, { "z", 5.0f } };
				}
				return room;
			});
	}

	/// @brief Shootingゲーム固有のコンポーネントを登録する。
	inline bool RegisterShootingGameComponents(StaticComponentRegistry& registry) {
		return
			registry.RegisterComponent<STG::TitleMenuComponent>("TitleMenuComponent", "Gameplay") &&
			registry.RegisterComponent<STG::PauseMenuComponent>("PauseMenuComponent", "Gameplay") &&
			registry.RegisterComponent<STG::TreasureChestComponent>("TreasureChestComponent", "Gameplay") &&
			registry.RegisterComponent<STG::ItemComponent>("ItemComponent", "Gameplay") &&
			registry.RegisterComponent<STG::BulletEmitterComponent>("BulletEmitterComponent", "Gameplay") &&
			registry.RegisterComponent<STG::InputBulletEmitterTriggerComponent>("InputBulletEmitterTriggerComponent", "Gameplay") &&
			registry.RegisterComponent<STG::PeriodicBulletEmitterTriggerComponent>("PeriodicBulletEmitterTriggerComponent", "Gameplay") &&
			registry.RegisterComponent<STG::ShootingPlayerComponent>("ShootingPlayerComponent", "Gameplay") &&
			registry.RegisterComponent<STG::BulletComponent>("BulletComponent", "Gameplay") &&
			registry.RegisterComponent<STG::RicochetCombatComponent>("RicochetCombatComponent", "Gameplay") &&
			registry.RegisterComponent<STG::RicochetBallComponent>("RicochetBallComponent", "Gameplay") &&
			registry.RegisterComponent<STG::RicochetLandingMarkerComponent>("RicochetLandingMarkerComponent", "Gameplay") &&
			registry.RegisterComponent<STG::DamageMotionComponent>("DamageMotionComponent", "Gameplay") &&
			registry.RegisterComponent<STG::EnemyAttackComponent>("EnemyAttackComponent", "Gameplay") &&
			registry.RegisterComponent<STG::EnemyBulletComponent>("EnemyBulletComponent", "Gameplay") &&
			registry.RegisterComponent<STG::HealthComponent>("HealthComponent", "Gameplay") &&
			registry.RegisterComponent<STG::MoveLimitComponent>("MoveLimitComponent", "Gameplay") &&
			registry.RegisterComponent<STG::PlayerTrackingComponent>("PlayerTrackingComponent", "Gameplay") &&
			registry.RegisterComponent<STG::AutoScrollComponent>("AutoScrollComponent", "Gameplay") &&
			registry.RegisterComponent<STG::EnemyAIComponent>("EnemyAIComponent", "Gameplay") &&
			registry.RegisterComponent<STG::StatusComponent>("StatusComponent", "Gameplay") &&
			RegisterRoomComponent(registry) &&
			registry.RegisterComponent<STG::EntitySpawnerComponent>("EntitySpawnerComponent", "Gameplay") &&
			registry.RegisterComponent<STG::SpawnTriggerComponent>("SpawnTriggerComponent", "Gameplay");
	}
}
