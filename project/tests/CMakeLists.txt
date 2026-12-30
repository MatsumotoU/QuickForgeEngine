# EngineCoreのビット操作を検証するコンソールアプリ
add_executable(MyBitTests "MyBitTests.cpp")
target_link_libraries(MyBitTests PRIVATE EngineCore)
set_property(TARGET MyBitTests PROPERTY FOLDER "Tests")
add_test(NAME MyBitTests COMMAND MyBitTests)

# 描画環境を起動せずにエディタのシーン復元と再保存を検証する
add_executable(SceneFileDataTests "SceneFileDataTests.cpp")
target_link_libraries(SceneFileDataTests PRIVATE Scene)
set_property(TARGET SceneFileDataTests PROPERTY FOLDER "Tests")
add_test(NAME SceneFileDataTests COMMAND SceneFileDataTests)

# GPU を使わず ImGui の描画頂点から当たり判定の表示範囲を検証する
add_executable(SceneLinesTests "SceneLinesTests.cpp")
target_link_libraries(SceneLinesTests PRIVATE EngineCore ImGui)
set_property(TARGET SceneLinesTests PROPERTY FOLDER "Tests")
add_test(NAME SceneLinesTests COMMAND SceneLinesTests)

# GPU なしで色見本のクリックと透明度の維持を検証する
add_executable(ColorPaletteTests "ColorPaletteTests.cpp")
target_link_libraries(ColorPaletteTests PRIVATE ImGui)
set_property(TARGET ColorPaletteTests PROPERTY FOLDER "Tests")
add_test(NAME ColorPaletteTests COMMAND ColorPaletteTests)

# F5 で exe の配置先から起動した場合を GPU なしで再現する
add_executable(EditorStartupTests "EditorStartupTests.cpp")
target_link_libraries(EditorStartupTests PRIVATE GraphicEngine)
target_compile_definitions(EditorStartupTests PRIVATE QFE_EDITOR_WORKING_DIRECTORY=L"${QFE_WORKING_DIRECTORY}")
set_property(TARGET EditorStartupTests PROPERTY FOLDER "Tests")
add_custom_command(TARGET EditorStartupTests POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${sdk_bin}/${CMAKE_VS_PLATFORM_NAME}/dxcompiler.dll"
        "${sdk_bin}/${CMAKE_VS_PLATFORM_NAME}/dxil.dll"
        "$<TARGET_FILE_DIR:EditorStartupTests>"
    VERBATIM
)
add_test(NAME EditorStartupTests COMMAND EditorStartupTests WORKING_DIRECTORY "$<TARGET_FILE_DIR:EditorStartupTests>")
