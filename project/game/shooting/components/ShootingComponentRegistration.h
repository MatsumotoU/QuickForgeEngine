#pragma once

#include "AllShootingComponents.h"
#include "ecs/component/StaticComponentRegistry.h"

namespace QFE::GAME {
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
			registry.RegisterComponent<STG::DamageMotionComponent>("DamageMotionComponent", "Gameplay") &&
			registry.RegisterComponent<STG::EnemyAttackComponent>("EnemyAttackComponent", "Gameplay") &&
			registry.RegisterComponent<STG::EnemyBulletComponent>("EnemyBulletComponent", "Gameplay") &&
			registry.RegisterComponent<STG::HealthComponent>("HealthComponent", "Gameplay") &&
			registry.RegisterComponent<STG::MoveLimitComponent>("MoveLimitComponent", "Gameplay") &&
			registry.RegisterComponent<STG::PlayerTrackingComponent>("PlayerTrackingComponent", "Gameplay") &&
			registry.RegisterComponent<STG::AutoScrollComponent>("AutoScrollComponent", "Gameplay") &&
			registry.RegisterComponent<STG::EnemyAIComponent>("EnemyAIComponent", "Gameplay") &&
			registry.RegisterComponent<STG::StatusComponent>("StatusComponent", "Gameplay") &&
			registry.RegisterComponent<STG::EncounterRoomComponent>("EncounterRoomComponent", "Gameplay") &&
			registry.RegisterComponent<STG::EntitySpawnerComponent>("EntitySpawnerComponent", "Gameplay") &&
			registry.RegisterComponent<STG::SpawnTriggerComponent>("SpawnTriggerComponent", "Gameplay");
	}
}
