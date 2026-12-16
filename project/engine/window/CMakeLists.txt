# WindowingSystem のソースはこのフォルダーからの相対パスで明示する
add_library(WindowingSystem STATIC
    "GameWindow.cpp"
    "GameWindow.h"
    "GameWindowManager.cpp"
    "GameWindowManager.h"
    "WindowEventsManager/EventSystems/DropFileEvent.cpp"
    "WindowEventsManager/EventSystems/DropFileEvent.h"
    "WindowEventsManager/EventSystems/ExitAppEvent.cpp"
    "WindowEventsManager/EventSystems/ExitAppEvent.h"
    "WindowEventsManager/EventSystems/OnFocusEvent.cpp"
    "WindowEventsManager/EventSystems/OnFocusEvent.h"
    "WindowEventsManager/WindowEventsManager.cpp"
    "WindowEventsManager/WindowEventsManager.h"
    "WindowGenerator/Data/WindowConfigData.h"
    "WindowGenerator/WindowGenerator.cpp"
    "WindowGenerator/WindowGenerator.h"
    "interface/IEvent.cpp"
    "interface/IEvent.h"
    "interface/IGameWindow.h"
)
qfe_set_source_group(WindowingSystem)
qfe_add_standard_library_pch(WindowingSystem)
target_link_libraries(WindowingSystem PUBLIC EngineCore PRIVATE ImGui)
