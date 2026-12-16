# GUIEngine のソースはこのフォルダーからの相対パスで明示する
add_library(GUIEngine STATIC
    "D3D12GuiManager.cpp"
    "D3D12GuiManager.h"
)
qfe_set_source_group(GUIEngine)
qfe_add_standard_library_pch(GUIEngine)
target_link_libraries(GUIEngine PUBLIC EngineCore PRIVATE ImGui)
