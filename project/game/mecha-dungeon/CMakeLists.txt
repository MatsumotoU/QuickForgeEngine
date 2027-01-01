# ゲームの更新処理を含めず エディタと登録処理を共有する
add_library(MechaDungeonComponents STATIC
    "MechaDungeonComponentRegister.h"
    "MechaDungeonComponentRegister.cpp"
    "player/PlayerMovementComponent.h"
    "physics/RigitBodyComponent.h"
 "camera/BlurryComponent.h" "camera/CameraLocaterComponent.h" "camera/CameraMovementComponent.h" )
qfe_set_source_group(MechaDungeonComponents)
qfe_add_standard_library_pch(MechaDungeonComponents)
target_include_directories(MechaDungeonComponents PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(MechaDungeonComponents PUBLIC EngineCore)

add_executable(MechaDungeon WIN32
    "main.cpp"
    "MechaDungeon.h"
    "MechaDungeon.cpp"
    "player/PlayerSystems.h"
    "player/PlayerSystems.cpp"
    "physics/PhysicsSystems.h"
    "physics/PhysicsSystems.cpp"
    "scene/GameSceneManager.h"
    "scene/SceneList.h"
    "scene/GameSceneManager.cpp"
 "camera/CameraSystems.h" "camera/CameraSystems.cpp")
qfe_set_source_group(MechaDungeon)
qfe_add_standard_library_pch(MechaDungeon)
target_link_libraries(MechaDungeon PRIVATE ApplicationFramework MechaDungeonComponents)

# ゲーム単体のビルドでも実行時のシェーダーコンパイルに必要な DLL を配置する
add_custom_command(TARGET MechaDungeon POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${sdk_bin}/${CMAKE_VS_PLATFORM_NAME}/dxcompiler.dll"
        "${sdk_bin}/${CMAKE_VS_PLATFORM_NAME}/dxil.dll"
        "$<TARGET_FILE_DIR:MechaDungeon>"
    VERBATIM
)
