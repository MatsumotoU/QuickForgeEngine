# Animation のソースはこのフォルダーからの相対パスで明示する
add_library(Animation STATIC
    "AnimationClip.cpp"
    "AnimationClip.h"
    "skinning/Joint.h"
    "skinning/Node.h"
    "skinning/Skeleton.h"
    "skinning/SkinningUtility.cpp"
    "skinning/SkinningUtility.h"
)
qfe_set_source_group(Animation)
qfe_add_standard_library_pch(Animation)
target_link_libraries(Animation PUBLIC EngineCore)
