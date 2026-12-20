# ゲームとエディタで同じ型定義を使い ゲームの実行処理には依存させない
add_library(ShootingComponents INTERFACE
    "ShootingComponentRegistration.h"
    "combat/DamageMotionComponent.h"
    "combat/HealthComponent.h"
    "combat/RicochetCombatComponent.h"
    "combat/StatusComponent.h"
    "enemy/EnemyAIComponent.h"
    "enemy/EnemyAttackComponent.h"
    "enemy/EntitySpawnerComponent.h"
    "enemy/SpawnTriggerComponent.h"
    "menu/PauseMenuComponent.h"
    "menu/TitleMenuComponent.h"
    "movement/AutoScrollComponent.h"
    "movement/MoveLimitComponent.h"
    "movement/PlayerTrackingComponent.h"
    "room/RoomComponent.h"
    "shooting/BulletComponent.h"
    "shooting/BulletEmitterComponent.h"
    "shooting/InputBulletEmitterTriggerComponent.h"
    "shooting/PeriodicBulletEmitterTriggerComponent.h"
    "shooting/ShootingPlayerComponent.h"
    "treasure/ItemComponent.h"
    "treasure/TreasureChestComponent.h"
)
qfe_set_source_group(ShootingComponents)
target_include_directories(ShootingComponents INTERFACE "${PROJECT_SOURCE_DIR}/project")
target_link_libraries(ShootingComponents INTERFACE EngineCore)
