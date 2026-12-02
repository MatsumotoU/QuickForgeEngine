#include "framework/graphic/ScenePostProcess.h"

#include "graphics/D3D12GraphicEngine.h"
#include "graphics/interface/ComputePostProcess.h"
#include "graphics/interface/DirectXRenderFramework.h"
#include "graphics/interface/DirectXResourceFramework.h"
#include <algorithm>

using namespace QFE::FRAMEWORK;
using namespace QFE::GRAPHIC;

namespace {
	// HLSL側の定数バッファと同じ16バイト単位で並べ、boolのサイズ差を避ける。
	struct PostProcessConstants {
		float vignetteIntensity, vignetteStart, bloomThreshold, bloomIntensity;
		float bloomRadius, fogStart, fogRange, fogEnabled;
		float cameraPosition[3];
		uint32_t pixelBlockSize;
		float fogColor[3], padding1;
	};
	static_assert(sizeof(PostProcessConstants) == 64);
}

bool ScenePostProcess::Initialize(IGraphicEngine& engine,
	const std::string& shaderDirectory, uint32_t width, uint32_t height) {
	// 輝点の周囲を読むため、ライティングCSの出力とは別のテクスチャへ書き込む。
	return CreateComputePSO(&engine, shaderDirectory, "ScenePostProcess.CS.hlsl", pso_) &&
		CreateUAVBuffer(&engine, output_, width, height, L"ScenePostProcessOutput");
}

DirectXResourceHandle ScenePostProcess::Apply(IGraphicEngine& engine,
	const ScenePostProcessSettings& settings, DirectXResourceHandle sceneColor,
	DirectXResourceHandle worldPosition, const QFE::MATH::Vector3& cameraPosition) const {
	auto* graphics = dynamic_cast<D3D12GraphicEngine*>(&engine);
	if (!settings.IsEnabled() || pso_ == ComputePSOHandle::Invalid ||
		output_ == DirectXResourceHandle::Invalid || graphics == nullptr) {
		return sceneColor;
	}

	// カメラ位置は毎フレーム変わるため、既存のフレーム用定数バッファを使う。
	const auto handle = graphics->GetDirectXResourceAllocator()
		->AllocateConstantBuffer<PostProcessConstants>("ScenePostProcessConstants");
	auto* constants = graphics->GetConstantBufferData<PostProcessConstants>(handle);
	if (constants == nullptr) {
		return sceneColor;
	}
	// 無効時は1画素単位で読み込み、他のポストエフェクトと同じCSを使う。
	const uint32_t pixelBlockSize = settings.pixelationEnabled
		? static_cast<uint32_t>((std::clamp)(settings.pixelBlockSize,
			ScenePostProcessSettings::minPixelBlockSize, ScenePostProcessSettings::maxPixelBlockSize))
		: 1u;
	*constants = {
		settings.vignetteEnabled ? settings.vignetteIntensity : 0.0f, settings.vignetteStart,
		settings.bloomThreshold, settings.bloomEnabled ? settings.bloomIntensity : 0.0f,
		settings.bloomRadius, settings.fogStart, settings.fogRange, settings.fogEnabled ? 1.0f : 0.0f,
		{ cameraPosition.x, cameraPosition.y, cameraPosition.z }, pixelBlockSize,
		{ settings.fogColor[0], settings.fogColor[1], settings.fogColor[2] }, 0.0f,
	};
	return ComputePostProcess(engine).Execute(pso_, sceneColor, output_, handle, { worldPosition })
		? output_ : sceneColor;
}
