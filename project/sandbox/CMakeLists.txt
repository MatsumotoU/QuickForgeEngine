# Sandbox のソースはこのフォルダーからの相対パスで明示する
add_executable(Sandbox WIN32
    "main.cpp"
)
qfe_set_source_group(Sandbox)
qfe_add_standard_library_pch(Sandbox)
target_link_libraries(Sandbox PRIVATE ApplicationFramework "$<$<CONFIG:Debug,RelWithDebInfo>:ImGui>")
# Sandbox は project/resource を作業ディレクトリからの相対パスで参照する
set_property(TARGET Sandbox PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}/project")
# 実行時の HLSL コンパイルに必要な SDK の DLL を exe の隣に配置する
add_custom_command(TARGET Sandbox POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${sdk_bin}/${CMAKE_VS_PLATFORM_NAME}/dxcompiler.dll"
        "${sdk_bin}/${CMAKE_VS_PLATFORM_NAME}/dxil.dll"
        "$<TARGET_FILE_DIR:Sandbox>"
    VERBATIM
)
