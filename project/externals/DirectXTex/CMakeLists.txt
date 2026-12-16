# DirectXTex のソースはこのフォルダーからの相対パスで明示する
add_library(DirectXTex STATIC
    "BC.cpp"
    "BC.h"
    "BC4BC5.cpp"
    "BC6HBC7.cpp"
    "BCDirectCompute.cpp"
    "BCDirectCompute.h"
    "DDS.h"
    "DirectXTex.h"
    "DirectXTexCompress.cpp"
    "DirectXTexCompressGPU.cpp"
    "DirectXTexConvert.cpp"
    "DirectXTexD3D11.cpp"
    "DirectXTexD3D12.cpp"
    "DirectXTexDDS.cpp"
    "DirectXTexFlipRotate.cpp"
    "DirectXTexHDR.cpp"
    "DirectXTexImage.cpp"
    "DirectXTexMipmaps.cpp"
    "DirectXTexMisc.cpp"
    "DirectXTexNormalMaps.cpp"
    "DirectXTexP.h"
    "DirectXTexPMAlpha.cpp"
    "DirectXTexResize.cpp"
    "DirectXTexTGA.cpp"
    "DirectXTexUtil.cpp"
    "DirectXTexWIC.cpp"
    "d3dx12.h"
    "filters.h"
    "scoped.h"
)
qfe_set_source_group(DirectXTex)
# 付属の FXC スクリプトを使い シェーダー生成物はソースツリーから分離する
set(tex_shader_dir "${CMAKE_CURRENT_SOURCE_DIR}/Shaders")
set(tex_output "${CMAKE_CURRENT_BINARY_DIR}/DirectXTexShaders")
add_custom_command(
    OUTPUT "${tex_output}/compiled.stamp"
    COMMAND "${CMAKE_COMMAND}" -E env "CompileShadersOutput=${tex_output}"
        "WindowsSdkVerBinPath=${sdk_bin}/"
        cmd /c CompileShaders.cmd
    COMMAND "${CMAKE_COMMAND}" -E touch "${tex_output}/compiled.stamp"
    WORKING_DIRECTORY "${tex_shader_dir}"
    DEPENDS "${tex_shader_dir}/CompileShaders.cmd" "${tex_shader_dir}/BC6HEncode.hlsl" "${tex_shader_dir}/BC7Encode.hlsl"
    VERBATIM
)
target_sources(DirectXTex PRIVATE "${tex_output}/compiled.stamp")
target_include_directories(DirectXTex PRIVATE "${tex_output}" "${CMAKE_CURRENT_SOURCE_DIR}")
