# Audio のソースはこのフォルダーからの相対パスで明示する
add_library(Audio STATIC
    "AudioEngine.cpp"
    "AudioEngine.h"
)
qfe_set_source_group(Audio)
qfe_add_standard_library_pch(Audio)
target_link_libraries(Audio PUBLIC EngineCore)
