#include "ComputePostProcess.h"

#include "DirectXRenderFramework.h"
#include "graphics/D3D12GraphicEngine.h"
#include "graphics/dx12/vram/resources/DirectXResourceContainer.h"

using namespace QFE::GRAPHIC;

namespace {
	ID3D12Resource* GetEffectTexture(const DirectXResourceContainer& resources,
		DirectXResourceHandle handle, ViewTypeFlags viewType) {
		// バッファ・配列・MSAAではTexture2D/RWTexture2Dとビューの形が合わない。
		if (handle == DirectXResourceHandle::Invalid || !resources.HasResourceType(handle, viewType)) {
			return nullptr;
		}
		ID3D12Resource* texture = resources.GetResource(handle);
		if (texture == nullptr) {
			return nullptr;
		}
		const auto desc = texture->GetDesc();
		return desc.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE2D &&
			desc.DepthOrArraySize == 1 && desc.SampleDesc.Count == 1 ? texture : nullptr;
	}
}

ComputePostProcess::ComputePostProcess(IGraphicEngine& graphicEngine)
	: graphicEngine_(graphicEngine) {}

bool ComputePostProcess::Execute(ComputePSOHandle psoHandle,
	DirectXResourceHandle inputTexture, DirectXResourceHandle outputTexture,
	DirectXResourceHandle constants, const std::vector<DirectXResourceHandle>& additionalInputs) const {
	auto* engine = dynamic_cast<D3D12GraphicEngine*>(&graphicEngine_);
	if (engine == nullptr || !engine->IsCoreSystemAvailable()) {
		return false;
	}
	const auto& resources = *engine->GetDirectXResourceContainer();
	auto* input = GetEffectTexture(resources, inputTexture, ViewTypeFlags::ShaderResourceView);
	auto* output = GetEffectTexture(resources, outputTexture, ViewTypeFlags::UnorderedAccessView);
	if (input == nullptr || output == nullptr || input == output) {
		// 近傍画素を参照する効果でも、別スレッドが更新した値を読まないようにする。
		return false;
	}
	const auto inputDesc = input->GetDesc();
	const auto outputDesc = output->GetDesc();
	if (inputDesc.Width != outputDesc.Width || inputDesc.Height != outputDesc.Height) {
		return false;
	}
	// Dispatchは同じビュー種別の入力を渡された順に割り当てるため、t0から順に並べる。
	std::vector<DirectXResourceHandle> handles{ inputTexture };
	std::vector<ViewTypeFlags> views{ ViewTypeFlags::ShaderResourceView };
	for (const auto handle : additionalInputs) {
		const auto* texture = GetEffectTexture(resources, handle, ViewTypeFlags::ShaderResourceView);
		if (texture == nullptr || texture == output) {
			return false;
		}
		handles.push_back(handle);
		views.push_back(ViewTypeFlags::ShaderResourceView);
	}
	if (constants != DirectXResourceHandle::Invalid) {
		handles.push_back(constants);
		views.push_back(ViewTypeFlags::ConstantBufferView);
	}
	handles.push_back(outputTexture);
	views.push_back(ViewTypeFlags::UnorderedAccessView);
	// numthreadsの取得、SRV/UAVの状態遷移と書き込みの同期は既存のDispatchに任せる。
	return DispatchComputePSO(&graphicEngine_, psoHandle, handles, views,
		static_cast<uint32_t>(outputDesc.Width), outputDesc.Height);
}

bool ComputePostProcess::ExecuteInPlace(ComputePSOHandle psoHandle,
	DirectXResourceHandle texture) const {
	auto* engine = dynamic_cast<D3D12GraphicEngine*>(&graphicEngine_);
	if (engine == nullptr || !engine->IsCoreSystemAvailable()) {
		return false;
	}
	auto* output = GetEffectTexture(*engine->GetDirectXResourceContainer(),
		texture, ViewTypeFlags::UnorderedAccessView);
	if (output == nullptr) {
		return false;
	}
	const auto desc = output->GetDesc();
	// UAVの型も照合し、SRVだけを要求するCSにはこのテクスチャを渡さない。
	return DispatchComputePSO(&graphicEngine_, psoHandle, { texture },
		{ ViewTypeFlags::UnorderedAccessView }, static_cast<uint32_t>(desc.Width), desc.Height);
}
