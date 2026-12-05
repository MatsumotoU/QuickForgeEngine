#include  "DirectXResource.h"

#include "EngineDefines.h"

using namespace QFE::GRAPHIC;

bool DirectXResource::CreateResource(
	ID3D12Device* device, const D3D12_RESOURCE_DESC& resourceDesc, D3D12_RESOURCE_STATES initialState, D3D12_HEAP_TYPE heapType, const D3D12_CLEAR_VALUE* clearValue) {
	// 引数の検査
	if (!device) {
		QFE_REPORT_SYSTEM_ERROR("Device is null in DirectXResource::CreateResource", SystemError::Abort);
		return false;
	}
	if (resourceDesc.Dimension == D3D12_RESOURCE_DIMENSION_UNKNOWN) {
		QFE_REPORT_SYSTEM_ERROR("Resource dimension is unknown in DirectXResource::CreateResource", SystemError::Abort);
		return false;
	}
	if (resourceDesc.Width == 0 || resourceDesc.Height == 0 || resourceDesc.DepthOrArraySize == 0) {
		QFE_REPORT_SYSTEM_ERROR("Resource size is invalid in DirectXResource::CreateResource", SystemError::Abort);
		return false;
	}


	// ヒーププロパティの設定
	D3D12_HEAP_PROPERTIES heapProps{};
	heapProps.Type = heapType;

	// リソースの生成
	HRESULT hr = device->CreateCommittedResource(
		&heapProps,
		D3D12_HEAP_FLAG_NONE,
		&resourceDesc,
		initialState,
		clearValue,
		IID_PPV_ARGS(resource_.GetAddressOf())
	);
	if (FAILED(hr)) {
		QFE_REPORT_SYSTEM_ERROR("Failed to create resource in DirectXResource::CreateResource", SystemError::Abort);
		return false;
	}

	// リソースの説明を保存
	resourceDesc_ = resourceDesc;

	// 初期状態を保存
	currentState_ = initialState;
	
	return true;
}

bool DirectXResource::SetExternalResource(Microsoft::WRL::ComPtr<ID3D12Resource> resource, D3D12_RESOURCE_STATES initialState) {
	if (!resource) {
		QFE_REPORT_SYSTEM_ERROR("External resource is null in DirectXResource::SetExternalResource", SystemError::Abort);
		return false;
	}

	resource_ = resource;
	currentState_ = initialState;
	beforeState_ = initialState;

	return true;
}

bool QFE::GRAPHIC::DirectXResource::SetName(const std::wstring& name) {
	if(!resource_) {
		QFE_REPORT_SYSTEM_ERROR("Resource is null in DirectXResource::SetName", SystemError::Abort);
		return false;
	}

	HRESULT hr = resource_->SetName(name.c_str());
	if(hr != S_OK) {
		QFE_REPORT_SYSTEM_ERROR("Failed to set resource name in DirectXResource::SetName", SystemError::Abort);
		return false;
	}

	return true;	
}

bool DirectXResource::MapResource(UINT subresource, const D3D12_RANGE* readRange) {
	// リソースが生成されているかの確認
	if(resourceDesc_.Dimension == D3D12_RESOURCE_DIMENSION_UNKNOWN) {
		QFE_REPORT_SYSTEM_ERROR("Resource dimension is unknown in DirectXResource::MapResource", SystemError::Abort);
		return false;
	}

	// リソースのマップ
	mappedData_ = nullptr;
	HRESULT hr = resource_->Map(subresource, readRange, &mappedData_);
	if (FAILED(hr)) {
		QFE_REPORT_SYSTEM_ERROR("Failed to map resource in DirectXResource::MapResource", SystemError::Abort);
		return false;
	}

	return true;
}

bool DirectXResource::UnmapResource() {
	// リソースが生成されているかの確認
	if (resourceDesc_.Dimension == D3D12_RESOURCE_DIMENSION_UNKNOWN) {
		QFE_LOG("Resource dimension is unknown in DirectXResource::UnmapResource");
		return false;
	}

	// リソースのアンマップ
	resource_->Unmap(0, nullptr);
	mappedData_ = nullptr;
	return true;
}

bool DirectXResource::TransitionResource(ID3D12GraphicsCommandList* commandList, D3D12_RESOURCE_STATES newState) {
	// 引数の検査
	if (!commandList) {
		QFE_REPORT_SYSTEM_ERROR("Command list is null in DirectXResource::TransitionResource", SystemError::Abort);
		return false;
	}
	// リソースが生成されているかの確認
	if (resourceDesc_.Dimension == D3D12_RESOURCE_DIMENSION_UNKNOWN) {
		QFE_REPORT_SYSTEM_ERROR("Resource dimension is unknown in DirectXResource::TransitionResource", SystemError::Abort);
		return false;
	}
	// UPLOAD上のライト用SRVなどはGENERIC_READのままCSから読める。
	// すでに含まれる読み取り状態へはバリアを出さず、実際の状態を保持する。
	if (currentState_ == newState || (currentState_ == D3D12_RESOURCE_STATE_GENERIC_READ &&
		newState != D3D12_RESOURCE_STATE_COMMON && (currentState_ & newState) == newState)) {
		beforeState_ = currentState_;
		return true;
	}

	// 状態の遷移
	D3D12_RESOURCE_BARRIER barrier{};
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;// 状態遷移のバリア
	barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;// バリアのフラグ
	barrier.Transition.pResource = resource_.Get();// 遷移するリソース
	barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;// 遷移するサブリソース
	barrier.Transition.StateBefore = currentState_;// 遷移前の状態
	barrier.Transition.StateAfter = newState;// 遷移後の状態
	commandList->ResourceBarrier(1, &barrier);
	beforeState_ = currentState_;
	currentState_ = newState;

	return true;
}

bool DirectXResource::TransitionResourceToBeforeState(ID3D12GraphicsCommandList* commandList) {
	// 引数の検査
	if (!commandList) {
		QFE_REPORT_SYSTEM_ERROR("Command list is null in DirectXResource::TransitionResourceToBeforeState", SystemError::Abort);
		return false;
	}
	// リソースが生成されているかの確認
	if (resourceDesc_.Dimension == D3D12_RESOURCE_DIMENSION_UNKNOWN) {
		QFE_REPORT_SYSTEM_ERROR("Resource dimension is unknown in DirectXResource::TransitionResourceToBeforeState", SystemError::Abort);
		return false;
	}
	// 同じ状態への遷移は不要
	if (currentState_ == beforeState_) {
		return true;
	}

	// 状態の遷移
	D3D12_RESOURCE_BARRIER barrier{};
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;// 状態遷移のバリア
	barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;// バリアのフラグ
	barrier.Transition.pResource = resource_.Get();// 遷移するリソース
	barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;// 遷移するサブリソース
	barrier.Transition.StateBefore = currentState_;// 遷移前の状態
	barrier.Transition.StateAfter = beforeState_;// 遷移後の状態
	commandList->ResourceBarrier(1, &barrier);
	currentState_ = beforeState_;
	return true;
}

D3D12_GPU_VIRTUAL_ADDRESS DirectXResource::GetGpuVirtualAddress() const {
	// リソースが生成されているかの確認
	if (resourceDesc_.Dimension == D3D12_RESOURCE_DIMENSION_UNKNOWN) {
		QFE_REPORT_SYSTEM_ERROR("Resource dimension is unknown in DirectXResource::GetGpuVirtualAddress",SystemError::Abort);
		return UINT64_MAX;
	}
	return resource_->GetGPUVirtualAddress();
}

ID3D12Resource* DirectXResource::GetResource() const {
	// リソースが生成されているかの確認
	if (resourceDesc_.Dimension == D3D12_RESOURCE_DIMENSION_UNKNOWN) {
		QFE_REPORT_SYSTEM_ERROR("Resource dimension is unknown in DirectXResource::GetResource", SystemError::Abort);
		return nullptr;
	}
	return resource_.Get();
}

bool QFE::GRAPHIC::DirectXResource::AddDescriptorHandle(ViewTypeFlags viewType, const DescriptorHandles& handles) {
	// 引数の検査
	if (viewType == ViewTypeFlags::None) {
		QFE_REPORT_SYSTEM_ERROR("View type is None in DirectXResource::AddDescriptorHandle", SystemError::Abort);
		return false;
	}

	// デスクリプタハンドルを追加
	descriptorHandles_[viewType] = handles;
	// ビューフラグを更新
	viewTypes_ = static_cast<ViewTypeFlags>(static_cast<uint32_t>(viewTypes_) | static_cast<uint32_t>(viewType));
	return true;
}

const DescriptorHandles* QFE::GRAPHIC::DirectXResource::GetDescriptorHandle(ViewTypeFlags viewType) const {
	// 引数の検査
	if (viewType == ViewTypeFlags::None) {
		QFE_REPORT_SYSTEM_ERROR("View type is None in DirectXResource::GetDescriptorHandle", SystemError::Abort);
		return nullptr;
	}
	// デスクリプタハンドルを取得
	auto it = descriptorHandles_.find(viewType);
	if (it != descriptorHandles_.end()) {
		return &it->second;
	}
	return nullptr;
}

ViewTypeFlags DirectXResource::GetViewTypes() const {
	return viewTypes_;
}

bool DirectXResource::HasTypeOfView(ViewTypeFlags viewType) const {
	// 引数の検査
	if (viewType == ViewTypeFlags::None) {
		QFE_REPORT_SYSTEM_ERROR("View type is None in DirectXResource::HasTypeOfView", SystemError::Abort);
		return false;
	}
	// 複数のビューを持つリソースでも、指定されたビューフラグが含まれていれば使用可能。
	if ((viewTypes_ & viewType) == viewType) {
		return true;
	}
	QFE_LOG("Resource does not have the specified view type in DirectXResource::HasTypeOfView");
	return false;
}

size_t QFE::GRAPHIC::DirectXResource::GetStrideInBytes() const {
	if(isSetStrideInBytes_ == false) {
		QFE_REPORT_SYSTEM_ERROR("Stride in bytes is not set in DirectXResource::GetStrideInBytes", SystemError::Abort);
		return 0;
	}
	return strideInBytes_;
}

void QFE::GRAPHIC::DirectXResource::SetStrideInBytes(size_t strideInBytes) {
	strideInBytes_ = strideInBytes;
	isSetStrideInBytes_ = true;
}

size_t QFE::GRAPHIC::DirectXResource::GetResourceSizeInBytes() const {
	if(isSetStrideInBytes_ == false) {
		QFE_REPORT_SYSTEM_ERROR("Stride in bytes is not set in DirectXResource::GetResourceSizeInBytes", SystemError::Abort);
		return 0;
	}

	D3D12_RESOURCE_DESC desc = resource_->GetDesc();
	uint64_t resourceSize = desc.Width;
	return static_cast<size_t>(resourceSize);
}

UINT QFE::GRAPHIC::DirectXResource::GetResourceWidth() const {
	D3D12_RESOURCE_DESC desc = resource_->GetDesc();
	uint64_t resourceSize = desc.Width;
	return static_cast<UINT>(resourceSize);
}

UINT QFE::GRAPHIC::DirectXResource::GetResourceHeight() const {
	D3D12_RESOURCE_DESC desc = resource_->GetDesc();
	uint64_t resourceSize = desc.Height;
	return static_cast<UINT>(resourceSize);
}
