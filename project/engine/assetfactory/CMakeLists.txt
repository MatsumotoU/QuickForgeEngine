# EngineAssetsFactory のソースはこのフォルダーからの相対パスで明示する
add_library(EngineAssetsFactory STATIC
    "game-data/AssetManager.cpp"
    "game-data/AssetManager.h"
    "game-data/GameProjectPaths.h"
    "model/AssimpModelLoader.cpp"
    "model/AssimpModelLoader.h"
    "model/PrimitiveFactoryFuncs.cpp"
    "model/PrimitiveFactoryFuncs.h"
)
qfe_set_source_group(EngineAssetsFactory)
qfe_add_standard_library_pch(EngineAssetsFactory)
target_link_libraries(EngineAssetsFactory PUBLIC EngineCore PRIVATE Assimp)
