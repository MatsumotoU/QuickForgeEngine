# Input のソースはこのフォルダーからの相対パスで明示する
add_library(Input STATIC
    "DirectInput/DirectInputKeyboard.cpp"
    "DirectInput/DirectInputKeyboard.h"
    "DirectInput/DirectInputManager.cpp"
    "DirectInput/DirectInputManager.h"
    "DirectInput/DirectInputMouse.cpp"
    "DirectInput/DirectInputMouse.h"
    "KeyConfig.cpp"
    "KeyConfig.h"
    "Logger/InputLogData.h"
    "Logger/InputLogger.cpp"
    "Logger/InputLogger.h"
    "WindowsInput.cpp"
    "WindowsInput.h"
    "XInput/XInputController.cpp"
    "XInput/XInputController.h"
)
qfe_set_source_group(Input)
qfe_add_standard_library_pch(Input)
target_link_libraries(Input PUBLIC EngineCore)
