#include "ShaderCompiler.h"
#include "ShaderReflection.h"

#include <cassert>
#include <format>

#include "string/MyString.h"
#include "file/FileUtility.h"

using namespace QFE::GRAPHIC;

void ShaderCompiler::Initialize() {
	dxcBlobMap_.clear();
	dxcDevice_.Initialize();
}

IDxcBlob* ShaderCompiler::CompileShader(const std::wstring& filePath, const wchar_t* profile) {
	// すでにコンパイル済みならキャッシュから取得
	if (dxcBlobMap_.contains(filePath)) {
		QFE_LOG(std::format("Loaded file: {}", ConvertString(filePath)));
		return dxcBlobMap_.at(filePath).Get();
	}

	// バイナリを取得
	Microsoft::WRL::ComPtr<IDxcBlob> shaderBlob = CompileShaderBlob(filePath, profile);

	// 失敗結果を保存せず、次回もコンパイルできるようにする。
	if (shaderBlob == nullptr) return nullptr;
	dxcBlobMap_.emplace(filePath, shaderBlob);
	return shaderBlob.Get();
}

IDxcBlob* ShaderCompiler::ForceCompileShader(const std::wstring& filePath, const wchar_t* profile) {
	Microsoft::WRL::ComPtr<IDxcBlob> shaderBlob = CompileShaderBlob(filePath, profile);
	// 再コンパイルに失敗した場合は、最後に成功したバイナリを保持する。
	if (shaderBlob == nullptr) return nullptr;

	const bool inserted = dxcBlobMap_.insert_or_assign(filePath, shaderBlob).second;
	QFE_LOG(std::format("{} file: {}", inserted ? "Compiled" : "Recompiled", ConvertString(filePath)));
	return shaderBlob.Get();
}

Microsoft::WRL::ComPtr<IDxcBlob> ShaderCompiler::CompileShaderBlob(const std::wstring& filePath, const wchar_t* profile) {
	// 絶対パスを取得
	std::wstring absPath = QFE::FILE::GetAbsolutePath(filePath);
	QFE_LOG(ConvertString(std::format(L"Shader file absolute path: {}\n", absPath)));

	// hlslファイルをロード
	Microsoft::WRL::ComPtr<IDxcBlobEncoding> shaderSource;
	HRESULT hr = dxcDevice_.GetDxcUtils()->LoadFile(filePath.c_str(), nullptr, shaderSource.GetAddressOf());

	if (FAILED(hr)) {
		// 起動時の作業ディレクトリが異なる場合も実際の参照先を特定できるようにする
		QFE_REPORT_SYSTEM_ERROR(std::format("ShaderCompiler: Failed to load shader file: {} (HRESULT 0x{:08X})",
			ConvertString(absPath), static_cast<uint32_t>(hr)), SystemError::Abort);
	}

	// バッファ作成
	DxcBuffer shaderSourceBuffer;
	shaderSourceBuffer.Ptr = shaderSource->GetBufferPointer();
	shaderSourceBuffer.Size = shaderSource->GetBufferSize();
	shaderSourceBuffer.Encoding = DXC_CP_UTF8;

	// コンパイル引数
	LPCWSTR arguments[] = {
		filePath.c_str(),		// 入力hlslファイル
		L"-E",L"main",			// エントリーポイントmain
		L"-T",profile,			// ShaderProfile
		L"-Zi",L"-Qembed_debug",// デバッグ情報埋め込み
		L"-Od",					// 最適化無効
		L"-Zpr",				// 行優先パッキング
	};
	// シェーダーをコンパイル
	Microsoft::WRL::ComPtr<IDxcResult> shaderResult;
	hr = dxcDevice_.GetDxcCompiler()->Compile(
		&shaderSourceBuffer,		// 入力ファイル
		arguments,					// 引数
		_countof(arguments),		// 引数数
		dxcDevice_.GetIncludeHandler(),			// インクルードハンドラ
		IID_PPV_ARGS(shaderResult.GetAddressOf())	// 結果
	);
	if (FAILED(hr)) {
		QFE_REPORT_SYSTEM_ERROR("ShaderCompiler: DXC invocation failed.", SystemError::Abort);
		return nullptr;
	}

	// 警告も診断に含まれるため、ここではログに出してバイナリの取得へ進む。
	Microsoft::WRL::ComPtr<IDxcBlobUtf8> shaderError;
	hr = shaderResult->GetOutput(DXC_OUT_ERRORS, IID_PPV_ARGS(shaderError.GetAddressOf()), nullptr);
	if (SUCCEEDED(hr) && shaderError != nullptr && shaderError->GetStringLength() != 0) {
		QFE_LOG(std::format(
			"Shader compiler diagnostics for file: {}:\n{}",
			ConvertString(filePath), shaderError->GetStringPointer()));
	}

	// DXC の呼び出し結果とは別に、シェーダー自体のコンパイル成否を確認する。
	HRESULT compileStatus = E_FAIL;
	if (FAILED(shaderResult->GetStatus(&compileStatus)) || FAILED(compileStatus)) {
		QFE_REPORT_SYSTEM_ERROR(std::format("Shader compilation failed: {}", ConvertString(filePath)), SystemError::Abort);
		return nullptr;
	}

	// バイナリ出力を取得
	Microsoft::WRL::ComPtr<IDxcBlob> shaderBlob;
	hr = shaderResult->GetOutput(DXC_OUT_OBJECT, IID_PPV_ARGS(shaderBlob.GetAddressOf()), nullptr);
	if (FAILED(hr) || shaderBlob == nullptr || shaderBlob->GetBufferSize() == 0) {
		QFE_REPORT_SYSTEM_ERROR(std::format("Failed to get compiled shader binary: {}", ConvertString(filePath)), SystemError::Abort);
		return nullptr;
	}
	QFE_LOG(ConvertString(std::format(L"Compile Succeeded, path:{},profile:{}\n", filePath, profile)));

	return shaderBlob;
}

void ShaderCompiler::Finalize() {
	dxcDevice_.Finalize();

	QFE_LOG("=====ShaderFiles=====");

	for (const auto& [key, blob] : dxcBlobMap_) {
		QFE_LOG(std::format("Delete: {}", ConvertString(key)));
	}
	dxcBlobMap_.clear();

	QFE_LOG("=====================");
}
