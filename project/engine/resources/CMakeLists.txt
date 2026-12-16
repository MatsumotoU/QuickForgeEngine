# EngineResources のソースはこのフォルダーからの相対パスで明示する
add_library(EngineResources INTERFACE
    "shaders/shaderStructs/hlslTypeToCpp.h"
)
qfe_set_source_group(EngineResources)
target_include_directories(EngineResources INTERFACE "${PROJECT_SOURCE_DIR}/project/engine")
