# Scene のソースはこのフォルダーからの相対パスで明示する
add_library(Scene STATIC
    "SceneManager.cpp"
    "SceneManager.h"
    "SceneObject.cpp"
    "SceneObject.h"
)
qfe_set_source_group(Scene)
qfe_add_standard_library_pch(Scene)
target_link_libraries(Scene PUBLIC EngineCore PRIVATE Components)
