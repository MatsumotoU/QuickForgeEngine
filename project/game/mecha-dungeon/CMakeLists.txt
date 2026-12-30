add_executable(MechaDungeon WIN32
    "main.cpp"
 "MechaDungeon.h" "MechaDungeon.cpp" "MechaDungeonComponentRegister.h" "MechaDungeonComponentRegister.cpp" "Player/PlayerMovementComponent.h")
qfe_set_source_group(MechaDungeon)
qfe_add_standard_library_pch(MechaDungeon)
target_link_libraries(MechaDungeon PRIVATE ApplicationFramework)

# Sandbox と同じ project/resource を相対パスで参照する
set_property(TARGET MechaDungeon PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}/project")

# ゲーム単体のビルドでも実行時のシェーダーコンパイルに必要な DLL を配置する
add_custom_command(TARGET MechaDungeon POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${sdk_bin}/${CMAKE_VS_PLATFORM_NAME}/dxcompiler.dll"
        "${sdk_bin}/${CMAKE_VS_PLATFORM_NAME}/dxil.dll"
        "$<TARGET_FILE_DIR:MechaDungeon>"
    VERBATIM
)
