#pragma once

#include "ecs/component/StaticComponentRegistry.h"
#include "combat/DamageMotionComponent.h"
#include "combat/HealthComponent.h"
#include "combat/RicochetCombatComponent.h"
#include "combat/StatusComponent.h"
#include "enemy/EnemyAIComponent.h"
#include "enemy/EnemyAttackComponent.h"
#include "enemy/EntitySpawnerComponent.h"
#include "enemy/SpawnTriggerComponent.h"
#include "menu/PauseMenuComponent.h"
#include "menu/TitleMenuComponent.h"
#include "movement/AutoScrollComponent.h"
#include "movement/MoveLimitComponent.h"
#include "movement/PlayerTrackingComponent.h"
#include "room/RoomComponent.h"
#include "shooting/BulletComponent.h"
#include "shooting/BulletEmitterComponent.h"
#include "shooting/InputBulletEmitterTriggerComponent.h"
#include "shooting/PeriodicBulletEmitterTriggerComponent.h"
#include "shooting/ShootingPlayerComponent.h"
#include "treasure/ItemComponent.h"
#include "treasure/TreasureChestComponent.h"

namespace QFE::STG {
	/// @brief ゲームとエディタで保存済みシーンを共有するため同じ型名で登録する
	/// @return 全件の登録に成功した場合は true 失敗時はそれまでの登録を保持して false
	inline bool RegisterShootingComponents(StaticComponentRegistry& registry) {
		return
			registry.Regist<TitleMenuComponent>() &&
			registry.Regist<PauseMenuComponent>() &&
			registry.Regist<TreasureChestComponent>() &&
			registry.Regist<ItemComponent>() &&
			registry.Regist<BulletEmitterComponent>() &&
			registry.Regist<InputBulletEmitterTriggerComponent>() &&
			registry.Regist<PeriodicBulletEmitterTriggerComponent>() &&
			registry.Regist<ShootingPlayerComponent>() &&
			registry.Regist<BulletComponent>() &&
			registry.Regist<RicochetCombatComponent>() &&
			registry.Regist<RicochetBallComponent>() &&
			registry.Regist<RicochetLandingMarkerComponent>() &&
			registry.Regist<DamageMotionComponent>() &&
			registry.Regist<EnemyAttackComponent>() &&
			registry.Regist<EnemyBulletComponent>() &&
			registry.Regist<HealthComponent>() &&
			registry.Regist<MoveLimitComponent>() &&
			registry.Regist<PlayerTrackingComponent>() &&
			registry.Regist<AutoScrollComponent>() &&
			registry.Regist<EnemyAIComponent>() &&
			registry.Regist<StatusComponent>() &&
			registry.Regist<RoomComponent>() &&
			registry.Regist<EntitySpawnerComponent>() &&
			registry.Regist<SpawnTriggerComponent>();
	}
}
