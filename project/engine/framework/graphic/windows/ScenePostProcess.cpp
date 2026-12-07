#include "framework/graphic/ScenePostProcess.h"

#include "graphics/D3D12GraphicEngine.h"
#include "graphics/dx12/command/DirectXCommandManager.h"
#include "graphics/dx12/postprocess/ComputePostProcess.h"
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
		float depthScale, depthBias;
		uint32_t perspectiveDepth, maxOutlineWidth;
		std::array<std::array<float, 4>, ScenePostProcessSettings::maxOutlineStyles> outlineStyles;
	};
	static_assert(sizeof(PostProcessConstants) == 336);
}

bool ScenePostProcess::Initialize(IGraphicEngine& engine,
	const std::string& shaderDirectory, uint32_t width, uint32_t height) {
	// 出力テクスチャの作成には D3D12 のリソース管理機能が必要。
	auto* graphics = dynamic_cast<D3D12GraphicEngine*>(&engine);
	if (graphics == nullptr) {
		return false;
	}
	// 輝点の周囲を読むため、ライティングCSの出力とは別のテクスチャへ書き込む。
	return CreateComputePSO(graphics, shaderDirectory, "ScenePostProcess.CS.hlsl", pso_) &&
		CreateUAVBuffer(graphics, output_, width, height, L"ScenePostProcessOutput", true);
}

DirectXResourceHandle ScenePostProcess::Apply(IGraphicEngine& engine,
	const ScenePostProcessSettings& settings, DirectXResourceHandle sceneColor,
	DirectXResourceHandle worldPosition, DirectXResourceHandle normalAndOutline, DirectXResourceHandle depth,
	const QFE::MATH::Matrix4x4& viewProjection, const QFE::MATH::Vector3& cameraPosition) const {
	auto* graphics = dynamic_cast<D3D12GraphicEngine*>(&engine);
	if (!settings.IsEnabled() || pso_ == ComputePSOHandle::Invalid ||
		output_ == DirectXResourceHandle::Invalid || graphics == nullptr) {
		return sceneColor;
	}

	// ポストプロセスはエンジンのコンピュート機能が有効な場合だけ使える。
	const auto* postProcess = graphics->GetComputePostProcess();
	if (postProcess == nullptr) {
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
		0.0f, 0.0f, 0u, 0u, {},
	};
	if (settings.HasOutlines()) {
		const auto inverse = viewProjection.Inverse();
		// 透視投影では逆変換後の同次座標 w が 1 / ビュー深度になる。
		// 平行投影では NDC 深度の差に、逆変換の Z 軸の長さを掛けて距離に戻す。
		if (inverse.m[2][3] != 0.0f) {
			constants->depthScale = inverse.m[2][3];
			constants->depthBias = inverse.m[3][3];
			constants->perspectiveDepth = 1u;
		} else {
			constants->depthScale = QFE::MATH::Vector3{ inverse.m[2][0], inverse.m[2][1], inverse.m[2][2] }.Length();
		}
		const size_t count = (std::min)(settings.outlineStyles.size(), static_cast<size_t>(ScenePostProcessSettings::maxOutlineStyles));
		for (size_t i = 0; i < count; ++i) {
			const auto& style = settings.outlineStyles[i];
			const auto width = static_cast<uint32_t>((std::clamp)(style.width, 1, ScenePostProcessSettings::maxOutlineWidth));
			constants->outlineStyles[i] = { style.color[0], style.color[1], style.color[2], static_cast<float>(width) };
			constants->maxOutlineWidth = (std::max)(constants->maxOutlineWidth, width);
		}
	}

	const bool applied = postProcess->Execute(*graphics->GetDirectXResourceContainer(), *graphics->GetComputePipelineManager(),
		graphics->GetDirectXCommandManager()->GetCommandList(D3D12_COMMAND_LIST_TYPE_DIRECT),
		pso_, sceneColor, output_, handle,
		{ worldPosition, normalAndOutline, depth });
	// 粒子など後続の描画は同じ深度バッファを DSV として使う。
	if (depth != DirectXResourceHandle::Invalid) {
		TransitionResourceToState(graphics, depth, D3D12_RESOURCE_STATE_DEPTH_WRITE);
	}
	return applied ? output_ : sceneColor;
}
