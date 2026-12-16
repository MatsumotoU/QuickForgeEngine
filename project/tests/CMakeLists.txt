# EngineCoreのビット操作を検証するコンソールアプリ
add_executable(MyBitTests "MyBitTests.cpp")
target_link_libraries(MyBitTests PRIVATE EngineCore)
set_property(TARGET MyBitTests PROPERTY FOLDER "Tests")
add_test(NAME MyBitTests COMMAND MyBitTests)
