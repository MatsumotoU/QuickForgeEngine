# EngineCoreのビット操作を検証するコンソールアプリ
add_executable(MyBitTests "MyBitTests.cpp")
target_link_libraries(MyBitTests PRIVATE EngineCore)
set_property(TARGET MyBitTests PROPERTY FOLDER "Tests")
add_test(NAME MyBitTests COMMAND MyBitTests)

# 描画環境を起動せずにエディタのシーン復元と再保存を検証する
add_executable(SceneFileDataTests "SceneFileDataTests.cpp")
target_link_libraries(SceneFileDataTests PRIVATE Scene)
set_property(TARGET SceneFileDataTests PROPERTY FOLDER "Tests")
add_test(NAME SceneFileDataTests COMMAND SceneFileDataTests)
