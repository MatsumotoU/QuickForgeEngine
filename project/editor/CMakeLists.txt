# ゲームの実行処理をリンクせず 登録するコンポーネント定義だけを共有する
add_executable(SceneDataEditor WIN32 EXCLUDE_FROM_ALL
    "main.cpp"
    "SceneDataEditor.cpp"
    "SceneDataEditor.h"
    "EditorWorkingDirectory.h"
    "SceneFileData.h"
    "inspector/ColorPalette.h"
    "inspector/ColorPalette.cpp"
    "inspector/InspectorOptions.h"
    "inspector/ImGuiArchive.h"
    "inspector/ImGuiArchive.cpp"
    "window/AssetBrowser.cpp"
    "window/GameViewer.cpp"
    "window/GridPlacement.h"
    "window/SceneLines.h"
    "window/Hierarchy.cpp"
    "window/Inspector.cpp"
    "window/SceneViewer.cpp"
    "icon/WindowsApplicationProfile.rc"
    "icon/editor.ico"
)
qfe_set_source_group(SceneDataEditor)
qfe_add_standard_library_pch(SceneDataEditor)
target_include_directories(SceneDataEditor PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(SceneDataEditor PRIVATE ApplicationFramework MechaDungeonComponents ImGui comdlg32 shell32)
if(MSVC)
    # コンポーネント登録で生成されるテンプレートのセクション数に対応する
    target_compile_options(SceneDataEditor PRIVATE /bigobj)
endif()

# フォルダーを開く形式の F5 起動でも CMake の作業ディレクトリを参照できるようにする
target_compile_definitions(SceneDataEditor PRIVATE QFE_EDITOR_WORKING_DIRECTORY=L"${QFE_WORKING_DIRECTORY}")
add_custom_command(TARGET SceneDataEditor POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${sdk_bin}/${CMAKE_VS_PLATFORM_NAME}/dxcompiler.dll"
        "${sdk_bin}/${CMAKE_VS_PLATFORM_NAME}/dxil.dll"
        "$<TARGET_FILE_DIR:SceneDataEditor>"
    VERBATIM
)
