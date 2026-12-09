#include "framework/graphic/SceneLighting.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>
#include "graphics/D3D12GraphicEngine.h"
#include "graphics/RenderCommandContext.h"
#include "graphics/dx12/MeshRegister.h"
#include "graphics/interface/DirectXRenderFramework.h"
#include "graphics/interface/DirectXResourceFramework.h"
#include "resources/shaders/shaderStructs/hlslTypeToCpp.h"

using namespace QFE::FRAMEWORK;
using namespace QFE::GRAPHIC;
using QFE::MATH::Matrix4x4;
using QFE::MATH::Vector3;
using QFE::MATH::Vector4;

namespace {
	constexpr int32_t kShadowMapSize = 1024;
	constexpr float kShadowDistance = 120.0f;
	constexpr float kShadowCasterPadding = 120.0f;

	struct alignas(16) LightingConstants {
		Matrix4x4 inverseViewProjection;
		Matrix4x4 lightViewProjection;
		Vector3 cameraPosition;
		uint32_t lightCount;
		uint32_t shadowLightIndex;
		uint32_t skyVisible;
		uint32_t deathScreenActive;
		float inverseShadowDepthRange;
		uint32_t transparentBackground; // カメラを重ねる場合は、モデルのある画素だけを出力する。
		uint32_t padding[3]{}; // HLSL の16バイト境界に合わせる。
	};
	static_assert(offsetof(LightingConstants, transparentBackground) == 160);
	static_assert(sizeof(LightingConstants) == 176);

	bool FitShadowMap(LightingConstants& constants, const Vector3& lightDirection) {
		// 光の進行方向を+Zにした座標系で、カメラの手前側の視錐台を囲む。
		const Vector3 up = std::abs(lightDirection.y) > 0.98f ? Vector3{ 0, 0, 1 } : Vector3{ 0, 1, 0 };
		const Vector3 right = Vector3::Cross(up, lightDirection).Normalize();
		const Vector3 lightUp = Vector3::Cross(lightDirection, right);
		Matrix4x4 lightView = Matrix4x4::MakeIdentity4x4();
		lightView.m[0][0] = right.x; lightView.m[0][1] = lightUp.x; lightView.m[0][2] = lightDirection.x;
		lightView.m[1][0] = right.y; lightView.m[1][1] = lightUp.y; lightView.m[1][2] = lightDirection.y;
		lightView.m[2][0] = right.z; lightView.m[2][1] = lightUp.z; lightView.m[2][2] = lightDirection.z;

		const auto unproject = [&](float x, float y, float z) {
			const auto world = Vector4::EulerTransform({ x, y, z, 1.0f }, constants.inverseViewProjection);
			return world.xyz() / world.w;
		};
		const auto nearCenter = unproject(0.0f, 0.0f, 0.0f);
		const auto farCenter = unproject(0.0f, 0.0f, 1.0f);
		const float viewDepth = (farCenter - nearCenter).Length();
		if (!std::isfinite(viewDepth) || viewDepth <= 0.0f) return false;
		const float coverage = (std::min)(1.0f, kShadowDistance / viewDepth);
	const float limit = (std::numeric_limits<float>::max)();
		Vector3 minimum{ limit, limit, limit }, maximum{ -limit, -limit, -limit };
		for (const float y : { -1.0f, 1.0f }) {
			for (const float x : { -1.0f, 1.0f }) {
				const auto nearPoint = unproject(x, y, 0.0f);
				const auto farPoint = Vector3::Lerp(nearPoint, unproject(x, y, 1.0f), coverage);
				for (const auto point : { nearPoint, farPoint }) {
					const auto p = Vector4::EulerTransform({ point.x, point.y, point.z, 1.0f }, lightView);
					if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return false;
					minimum = { (std::min)(minimum.x, p.x), (std::min)(minimum.y, p.y), (std::min)(minimum.z, p.z) };
					maximum = { (std::max)(maximum.x, p.x), (std::max)(maximum.y, p.y), (std::max)(maximum.z, p.z) };
				}
			}
		}

		// 影の範囲をテクセル単位で移動させ、カメラの小さな移動による影のちらつきを抑える。
		const float radius = std::ceil((std::max)(maximum.x - minimum.x, maximum.y - minimum.y) * 0.5f) + 2.0f;
		const float texelSize = 2.0f * radius / kShadowMapSize;
		const float centerX = std::round((minimum.x + maximum.x) * 0.5f / texelSize) * texelSize;
		const float centerY = std::round((minimum.y + maximum.y) * 0.5f / texelSize) * texelSize;
		// カメラ外でも光源側にあるモデルの影を受け取れるよう、深度側に余白を加える。
		const float nearZ = minimum.z - kShadowCasterPadding;
		const float farZ = maximum.z + 2.0f;
		constants.lightViewProjection = lightView * Matrix4x4::MakeOrthographicMatrix(
			centerX - radius, centerY + radius, centerX + radius, centerY - radius, nearZ, farZ);
		constants.inverseShadowDepthRange = 1.0f / (farZ - nearZ);
		return true;
	}
}

bool SceneLighting::Initialize(IGraphicEngine& engine, const std::string& vertexShaderDirectory,
	const std::string& pixelShaderDirectory, const std::string& computeShaderDirectory,
	uint32_t width, uint32_t height) {
	auto* graphics = dynamic_cast<D3D12GraphicEngine*>(&engine);
	if (graphics == nullptr) return false;

	// 影用に別の深度テクスチャを確保し、既存の DirectX 描画・読み取り処理にはリソース番号を渡す。
	shadowMap_ = static_cast<DirectXResourceHandle>(graphics->CreateDepthStencilBuffer(kShadowMapSize, kShadowMapSize));
	ShaderPairHandle shadowShaders = ShaderPairHandle::Invalid;
	if (shadowMap_ == DirectXResourceHandle::Invalid ||
		!CreateViewport(graphics, shadowViewport_, kShadowMapSize, kShadowMapSize) ||
		!CreateScissorRect(graphics, shadowScissor_, 0, 0, kShadowMapSize, kShadowMapSize) ||
		!CreateShaderPair(graphics, vertexShaderDirectory, pixelShaderDirectory,
			"ShadowMap.VS.hlsl", "ShadowMap.PS.hlsl", shadowShaders) ||
		!CreateGraphicPSO(graphics, shadowShaders, RasterizerType::Default, BlendMode::kBlendModeNormal,
			DepthStencilDescType::Default, shadowPso_) ||
		!CreateUAVBuffer(graphics, sceneColor_, width, height, L"SceneLightingColor", true) ||
		!CreateComputePSO(graphics, computeShaderDirectory, "SceneLighting.CS.hlsl", lightingPso_)) {
		return false;
	}
	width_ = width;
	height_ = height;
	return true;
}

DirectXResourceHandle SceneLighting::Render(IGraphicEngine& engine,
	const std::array<DirectXResourceHandle, 4>& gBuffer, const Matrix4x4& viewProjection,
	const Vector3& cameraPosition, DirectXResourceHandle skybox, bool skyVisible, bool deathScreenActive,
	std::span<const DirectionalLightGpu> lights, std::span<const MeshDrawItem> casters, bool transparentBackground) const {
	auto* graphics = dynamic_cast<D3D12GraphicEngine*>(&engine);
	if (graphics == nullptr || lightingPso_ == ComputePSOHandle::Invalid) return DirectXResourceHandle::Invalid;
	auto* allocator = graphics->GetDirectXResourceAllocator();
	const auto constantsHandle = allocator->AllocateConstantBuffer<LightingConstants>("SceneLightingConstants");
	auto* constants = graphics->GetConstantBufferData<LightingConstants>(constantsHandle);
	// ライト数が変動しても、フレーム用プールのサイズクラスがライト数分増えないようにする。
	const auto lightHandle = allocator->AllocateStructuredBuffer<DirectionalLightGpu>(
		std::bit_ceil((std::max)(size_t{1}, lights.size())), "SceneDirectionalLights");
	auto* lightData = graphics->GetDirectXResourceContainer()->GetMappedData<DirectionalLightGpu>(lightHandle);
	if (constants == nullptr || lightData == nullptr) return DirectXResourceHandle::Invalid;
	std::copy(lights.begin(), lights.end(), lightData);
	*constants = { viewProjection.Inverse(), Matrix4x4::MakeIdentity4x4(), cameraPosition,
		static_cast<uint32_t>(lights.size()), UINT32_MAX, skyVisible ? 1u : 0u, deathScreenActive ? 1u : 0u, 0.0f,
		transparentBackground ? 1u : 0u };

	// 軽量な描画経路ではシャドウマップを1枚とし、最も強い平行光源に割り当てる。
	const auto brightest = std::max_element(lights.begin(), lights.end(), [](const auto& lhs, const auto& rhs) {
		return lhs.directionAndIntensity.w < rhs.directionAndIntensity.w;
	});
	if (!deathScreenActive && brightest != lights.end() && brightest->directionAndIntensity.w > 0.0f &&
		std::any_of(casters.begin(), casters.end(), [](const auto& model) { return model.castShadow; }) &&
		FitShadowMap(*constants, brightest->directionAndIntensity.xyz())) {
		const auto shadowTransform = allocator->AllocateConstantBuffer<Matrix4x4>("ShadowViewProjection");
		if (auto* matrix = graphics->GetConstantBufferData<Matrix4x4>(shadowTransform);
			matrix && TransitionResourceToState(graphics, shadowMap_, D3D12_RESOURCE_STATE_DEPTH_WRITE)) {
			*matrix = constants->lightViewProjection;
			graphics->ClearDepthStencil(shadowMap_);
			// VS にモデルと光源の行列、PS に通常描画と同じ材質とテクスチャを渡す。
			constexpr std::array rootTypes{
				D3D12_ROOT_PARAMETER_TYPE_CBV, D3D12_ROOT_PARAMETER_TYPE_CBV,
				D3D12_ROOT_PARAMETER_TYPE_CBV, D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE };
			bool drewShadow = false;
			for (const auto& caster : casters) {
				if (!caster.castShadow) continue;
				const auto* mesh = graphics->GetMeshRegister().Get(caster.mesh);
				if (!mesh) continue;
				const std::array rootResources{ caster.transform, shadowTransform, caster.material, caster.texture };
				if (DrawGraphicPSO(graphics, shadowPso_, shadowViewport_, shadowScissor_,
					mesh->vertices, mesh->indices, rootResources, {}, rootTypes, shadowMap_)) drewShadow = true;
			}
			if (drewShadow) {
				constants->shadowLightIndex = static_cast<uint32_t>(brightest - lights.begin());
			}
		}
	}

	// 同じビュー種別のSRVはシェーダーのレジスタ順に渡す。
	const auto srv = ViewTypeFlags::ShaderResourceView;
	return DispatchComputePSO(graphics, lightingPso_,
		{ constantsHandle, gBuffer[0], gBuffer[1], gBuffer[2], gBuffer[3], skybox, lightHandle, shadowMap_, sceneColor_ },
		{ ViewTypeFlags::ConstantBufferView, srv, srv, srv, srv, srv, srv, srv, ViewTypeFlags::UnorderedAccessView },
		width_, height_) ? sceneColor_ : DirectXResourceHandle::Invalid;
}
