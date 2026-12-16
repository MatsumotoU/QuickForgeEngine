# ApplicationFramework のソースはこのフォルダーからの相対パスで明示する
add_library(ApplicationFramework STATIC
    "IQuickForgeEngine.h"
    "QuickForgeEngineConfig.h"
    "built-in/ImGuiUtilityFramework.h"
    "built-in/InputFramework.h"
    "built-in/RenderingFramework.h"
    "built-in/SceneFramework.h"
    "built-in/windows/ImGuiUtilityFramework.cpp"
    "built-in/windows/InputFramework.cpp"
    "built-in/windows/RenderingFramework.cpp"
    "built-in/windows/SceneFramework.cpp"
    "windows/WindowsQuickForgeEngine.cpp"
    "windows/WindowsQuickForgeEngine.h"
)
qfe_set_source_group(ApplicationFramework)
qfe_add_standard_library_pch(ApplicationFramework)
# 実装で使う各モジュールは Framework の利用側に公開しない
target_link_libraries(ApplicationFramework
    PUBLIC EngineCore
    PRIVATE GraphicEngine GUIEngine Input Scene WindowingSystem PhysicsEngine
            Audio Network Animation EngineAssetsFactory ImGui Components
)
if(MSVC)
    target_compile_options(ApplicationFramework PRIVATE /bigobj)
endif()
