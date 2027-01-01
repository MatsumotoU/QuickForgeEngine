#========================================
# ソリューション全般
#========================================

# CMakeのバージョンを指定する
cmake_minimum_required(VERSION 3.25)
# Assimp に同梱された zlib などは C としてコンパイルする
project(QuickForgeEngine LANGUAGES C CXX)
enable_testing()
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# C++20 より古い規格へのフォールバックを禁止する
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ビルドオプションを適用
if(MSVC)
    add_compile_options(/utf-8 /MP)
    set(CMAKE_MSVC_RUNTIME_LIBRARY
        "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
endif()

# defineを追加する
add_compile_definitions(
    $<$<CONFIG:Debug>:QFE_OPTIMIZE_OFF>
    $<$<CONFIG:Debug>:QFE_MODE_DEBUG>
    $<$<CONFIG:Debug>:USE_DEBUGLAYER>

    $<$<CONFIG:Debug,RelWithDebInfo>:USE_IMGUI>
    $<$<CONFIG:Debug,RelWithDebInfo>:USE_LOG>
)

# VS2022 の既存パスを維持しつつ別のプリセットから成果物の保存先を分離できるようにする
set(QFE_OUTPUT_ROOT "${CMAKE_SOURCE_DIR}/generated/outputs" CACHE PATH "ビルド成果物の出力ルート")
set(QFE_OUTPUT_DIR
    "${QFE_OUTPUT_ROOT}/${CMAKE_VS_PLATFORM_NAME}/$<CONFIG>"
)

# 実行時に使用するファイル
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${QFE_OUTPUT_DIR}")

# リンク時に使用するファイル
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${QFE_OUTPUT_DIR}/lib")
#========================================
# 共有関数
#========================================
# 呼び出し元に依存せず共通のプリコンパイルヘッダーを使う
function(qfe_add_standard_library_pch target)
    # StandardLibrary.h を直接参照する実装にも対応する
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/project/pch")
    target_precompile_headers(${target} PRIVATE
        "${PROJECT_SOURCE_DIR}/project/pch/StandardLibrary.h"
    )
endfunction()

# 各ターゲットの配置先を基準に VS のフィルターを実フォルダーに合わせる
function(qfe_set_source_group target)
    get_target_property(sources ${target} SOURCES)
    source_group(
        TREE "${CMAKE_CURRENT_SOURCE_DIR}"
        FILES ${sources}
    )
endfunction()

# DirectXTex のシェーダー生成と Sandbox の DLL 配置で同じ SDK を使う
# MSBuild の変数展開で空白を含むパスが分割されないよう SDK の場所を先に確定する
cmake_host_system_information(RESULT sdk_root QUERY WINDOWS_REGISTRY
    "HKLM/SOFTWARE/Microsoft/Windows Kits/Installed Roots" VALUE KitsRoot10)
file(TO_CMAKE_PATH "${sdk_root}" sdk_root)
set(sdk_bin "${sdk_root}/bin/${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}")

#========================================
# External
#========================================
add_subdirectory(project/externals/assimp)
add_subdirectory(project/externals/imgui)
add_subdirectory(project/externals/DirectXTex)
add_subdirectory(project/externals/magic_enum SYSTEM)

# ヘッダー専用の上流ターゲットを VS でも参照できるようにする
file(GLOB magic_enum_headers CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/project/externals/magic_enum/include/magic_enum/*.hpp")
target_sources(magic_enum PRIVATE ${magic_enum_headers})

# エンジン側は従来の Win32 ワイド文字 API を選び 警告をエラーとして扱う
if(MSVC)
    foreach(external IN ITEMS Assimp ImGui DirectXTex)
        target_compile_options(${external} PRIVATE /W0 /WX-)
    endforeach()
    add_compile_options(/W4 /WX)
    add_compile_definitions(UNICODE _UNICODE)
endif()

#========================================
# Core / Components
#========================================
add_subdirectory(project/engine/resources)
add_subdirectory(project/engine/core)
add_subdirectory(project/engine/components)

#========================================
# Modulars
#========================================
add_subdirectory(project/engine/window)
add_subdirectory(project/engine/graphics)
add_subdirectory(project/engine/gui)
add_subdirectory(project/engine/input)
add_subdirectory(project/engine/physics)
add_subdirectory(project/engine/assetfactory)
add_subdirectory(project/engine/scene)
add_subdirectory(project/engine/audio)
add_subdirectory(project/engine/network)
add_subdirectory(project/engine/animation)

#========================================
# Frameworks
#========================================
add_subdirectory(project/engine/framework/application)

#========================================
# Applications
#========================================
# 実行時のシェーダーとアセットは同じ project を起点に解決する
set(QFE_WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}/project")
add_subdirectory(project/sandbox)
add_subdirectory(project/game/mecha-dungeon)
add_subdirectory(project/editor)

# CMake 4 以降の共通デバッガー設定と従来の Visual Studio 生成設定を揃える
set_target_properties(Sandbox SceneDataEditor MechaDungeon PROPERTIES
    DEBUGGER_WORKING_DIRECTORY "${QFE_WORKING_DIRECTORY}"
    VS_DEBUGGER_WORKING_DIRECTORY "${QFE_WORKING_DIRECTORY}"
)

#========================================
# Tests
#========================================
add_subdirectory(project/tests)

# VS のソリューション表示を既存の層に揃え 初回の F5 では Sandbox を起動する
set_target_properties(Assimp DirectXTex ImGui magic_enum PROPERTIES FOLDER "External")
set_target_properties(EngineCore EngineResources Components PROPERTIES FOLDER "00_System")
set_target_properties(WindowingSystem GraphicEngine GUIEngine Input PhysicsEngine
    EngineAssetsFactory Scene Audio Network Animation PROPERTIES FOLDER "01_Modulars")
set_target_properties(ApplicationFramework PROPERTIES FOLDER "02_Frameworks")
set_target_properties(MechaDungeonComponents PROPERTIES FOLDER "03_GameModules")
set_target_properties(Sandbox SceneDataEditor MechaDungeon PROPERTIES FOLDER "04_Applications")
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT Sandbox)
