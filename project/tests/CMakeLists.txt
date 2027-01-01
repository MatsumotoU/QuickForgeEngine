# 各 cpp にファイル名と同じ名前の int 関数を定義する
# 実行ファイルを共有しつつ CTest ではテストごとにプロセスを分ける
function(qfe_add_test_suite target)
    set(declarations "")
    set(entries "")
    set(driver "${CMAKE_CURRENT_BINARY_DIR}/${target}Main.cpp")
    add_executable(${target} "${driver}" ${ARGN})
    set_target_properties(${target} PROPERTIES FOLDER "Tests")
    foreach(source IN LISTS ARGN)
        get_filename_component(name "${source}" NAME_WE)
        string(APPEND declarations "/// @brief ${name} の終了コードを返す\nint ${name}();\n")
        string(APPEND entries "        {\"${name}\", &${name}},\n")
        add_test(NAME ${name} COMMAND ${target} ${name})
        set_tests_properties(${name} PROPERTIES LABELS ${target})
    endforeach()
    configure_file(TestMain.cpp.in "${driver}" @ONLY)
endfunction()

qfe_add_test_suite(CoreTests
    EasingTests.cpp
    MyBitTests.cpp
    MyContainerTests.cpp
)
target_link_libraries(CoreTests PRIVATE EngineCore)

qfe_add_test_suite(ModuleTests
    SceneFileDataTests.cpp
    SceneLinesTests.cpp
    ColorPaletteTests.cpp
    ../engine/physics/tests/PhysicsEngineSmokeTest.cpp
    EditorStartupTests.cpp
)
target_sources(ModuleTests PRIVATE ../editor/inspector/ColorPalette.cpp)
target_link_libraries(ModuleTests PRIVATE Scene ImGui PhysicsEngine GraphicEngine comdlg32 shell32)

# エディタ起動の検証だけは exe の配置先をカレントディレクトリにする
target_compile_definitions(ModuleTests PRIVATE QFE_EDITOR_WORKING_DIRECTORY=L"${QFE_WORKING_DIRECTORY}")
set_tests_properties(EditorStartupTests PROPERTIES WORKING_DIRECTORY "$<TARGET_FILE_DIR:ModuleTests>")
add_custom_command(TARGET ModuleTests POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${sdk_bin}/${CMAKE_VS_PLATFORM_NAME}/dxcompiler.dll"
        "${sdk_bin}/${CMAKE_VS_PLATFORM_NAME}/dxil.dll"
        "$<TARGET_FILE_DIR:ModuleTests>"
    VERBATIM
)
