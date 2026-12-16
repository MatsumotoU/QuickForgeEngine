# PhysicsEngine のソースはこのフォルダーからの相対パスで明示する
add_library(PhysicsEngine STATIC
    "PhysicsEngine.cpp"
    "PhysicsEngine.h"
    "PhysicsEngineTypes.h"
    "PhysicsUtility.cpp"
    "PhysicsUtility.h"
    "data/Contact.h"
    "data/Force.h"
    "data/Friction.h"
    "data/PhysicsMaterial.h"
    "data/RigidBody.h"
    "data/SphereCollider.h"
)
qfe_set_source_group(PhysicsEngine)
qfe_add_standard_library_pch(PhysicsEngine)
target_link_libraries(PhysicsEngine PUBLIC EngineCore)
