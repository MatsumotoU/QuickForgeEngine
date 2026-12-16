# main を含む既存の物理テストはライブラリから分離する
add_executable(PhysicsEngineSmokeTest "PhysicsEngineSmokeTest.cpp")
target_link_libraries(PhysicsEngineSmokeTest PRIVATE PhysicsEngine)
set_property(TARGET PhysicsEngineSmokeTest PROPERTY FOLDER "Tests")
add_test(NAME PhysicsEngineSmokeTest COMMAND PhysicsEngineSmokeTest)
