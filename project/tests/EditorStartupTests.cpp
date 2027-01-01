#include "../editor/EditorWorkingDirectory.h"
#include "graphics/dx12/pipeline/pso/ShaderCompiler.h"
#include "graphics/dx12/pipeline/pso/ShaderReflection.h"
#include <stdexcept>

/// @brief エディタと同じ作業ディレクトリで起動時のシェーダーを取得できることを確認する
int EditorStartupTests() {
	QFE::EDITOR::SetEditorWorkingDirectory();
	QFE::GRAPHIC::ShaderCompiler compiler;
	compiler.Initialize();
	auto* blob = compiler.CompileShader(L"engine/resources/shaders/cs/LinearToSRGB.CS.hlsl", L"cs_6_0");
	if (!blob) return 1;
	QFE::GRAPHIC::ShaderReflection reflection;
	if (reflection.GetRootParameterElement(blob).empty()) return 2;
#ifndef QFE_OPTIMIZE_OFF
	// Debug は例外より先にブレークするため 最適化構成でのみ失敗経路を検証する
	try {
		compiler.CompileShader(L"engine/resources/shaders/cs/MissingForStartupTest.hlsl", L"cs_6_0");
		return 3;
	} catch (const std::runtime_error& error) {
		if (std::string(error.what()).find("MissingForStartupTest.hlsl") == std::string::npos) return 4;
	}
#endif
	compiler.Finalize();
	return 0;
}
