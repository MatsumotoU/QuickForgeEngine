#include "MeshManager.h"

#include "vram/resources/DirectXResourceContainer.h"
#include "resources/shaders/shaderStructs/hlslTypeToCpp.h"
#include "string/MyString.h"
#include <algorithm>
#include <cstring>

using namespace QFE::GRAPHIC;

namespace {
	D3D12_SHADER_RESOURCE_VIEW_DESC VertexView(uint32_t count) {
		D3D12_SHADER_RESOURCE_VIEW_DESC view{};
		view.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
		view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		view.Buffer.NumElements = count;
		view.Buffer.StructureByteStride = sizeof(MeshVertexData);
		return view;
	}
}

void MeshManager::Initialize(ID3D12Device& device, DirectXResourceContainer& resources, std::vector<DescriptorHandles> descriptors) {
	device_ = &device;
	resources_ = &resources;
	slots_.resize(descriptors.size());
	const auto nullView = VertexView(1);
	// テーブルの未登録スロットも有効な null SRV にしておく。
	for (uint32_t i = GetCapacity(); i != 0; --i) {
		const uint32_t index = i - 1;
		slots_[index].descriptor = descriptors[index];
		device.CreateShaderResourceView(nullptr, &nullView, descriptors[index].cpuHandle_);
		freeSlots_.push_back(index);
	}
}

MeshHandle MeshManager::Register(const std::string& name, std::span<const MeshVertexData> vertices, std::span<const uint32_t> indices) {
	if (!resources_ || name.empty() || vertices.empty() || indices.empty() ||
		vertices.size_bytes() > UINT32_MAX || indices.size_bytes() > UINT32_MAX ||
		std::ranges::any_of(indices, [&](uint32_t index) { return index >= vertices.size(); })) return MeshHandle::Invalid;
	const MeshHandle existing = Find(name);
	if (existing == MeshHandle::Invalid && (freeSlots_.empty() || nextHandle_ == UINT32_MAX)) return MeshHandle::Invalid;
	const uint32_t slotIndex = existing == MeshHandle::Invalid ? freeSlots_.back() : handles_.at(existing);

	auto upload = [&](const void* data, size_t size, uint32_t stride, const std::string& suffix) {
		const auto handle = resources_->CreateBuffer(device_, size);
		if (handle == DirectXResourceHandle::Invalid) return handle;
		resources_->SetResourceStrideInBytes(handle, stride);
		resources_->MapResource(handle);
		auto* mapped = resources_->GetMappedData<std::byte>(handle);
		if (!mapped) {
			resources_->RemoveResource(handle);
			return DirectXResourceHandle::Invalid;
		}
		std::memcpy(mapped, data, size);
		resources_->SetResourceName(handle, QFE::ConvertString(name + suffix));
		return handle;
	};
	MeshGpuBuffers next;
	next.vertices = upload(vertices.data(), vertices.size_bytes(), sizeof(MeshVertexData), " vertices");
	if (next.vertices == DirectXResourceHandle::Invalid) return MeshHandle::Invalid;
	next.indices = upload(indices.data(), indices.size_bytes(), sizeof(uint32_t), " indices");
	if (next.indices == DirectXResourceHandle::Invalid) {
		Release(next);
		return MeshHandle::Invalid;
	}
	next.vertexCount = static_cast<uint32_t>(vertices.size());
	next.indexCount = static_cast<uint32_t>(indices.size());
	next.descriptorIndex = slotIndex;
	auto& slot = slots_[slotIndex];
	if (existing != MeshHandle::Invalid) {
		// 同じスロットを参照済みの命令があり得るので、完了までは古い SRV とインデックスを保持する。
		if (slot.replacement.vertices == DirectXResourceHandle::Invalid) changedSlots_.push_back(slotIndex);
		Release(slot.replacement);
		slot.replacement = next;
		return existing;
	}

	freeSlots_.pop_back();
	const auto handle = static_cast<MeshHandle>(nextHandle_++);
	names_.emplace(name, handle);
	handles_.emplace(handle, slotIndex);
	slot.name = name;
	slot.active = next;
	Publish(slot);
	return handle;
}

MeshHandle MeshManager::Find(const std::string& name) const {
	const auto it = names_.find(name);
	return it == names_.end() ? MeshHandle::Invalid : it->second;
}

const MeshGpuBuffers* MeshManager::Get(MeshHandle handle) const {
	const auto it = handles_.find(handle);
	return it == handles_.end() ? nullptr : &slots_[it->second].active;
}

bool MeshManager::UpdateVertices(MeshHandle handle, std::span<const MeshVertexData> vertices) {
	const auto* mesh = Get(handle);
	if (!mesh || vertices.size() != mesh->vertexCount) return false;
	auto* mapped = resources_->GetMappedData<MeshVertexData>(mesh->vertices);
	if (!mapped) return false;
	std::memcpy(mapped, vertices.data(), vertices.size_bytes());
	return true;
}

void MeshManager::Remove(MeshHandle handle) {
	const auto it = handles_.find(handle);
	if (it == handles_.end()) return;
	const uint32_t index = it->second;
	auto& slot = slots_[index];
	names_.erase(slot.name);
	handles_.erase(it);
	slot.name.clear();
	// 削除スロットも描画完了後に再利用し、古いコマンドが別モデルを参照しないようにする。
	if (slot.replacement.vertices == DirectXResourceHandle::Invalid) changedSlots_.push_back(index);
}

void MeshManager::EndFrame() {
	for (const auto index : changedSlots_) {
		auto& slot = slots_[index];
		Release(slot.active);
		if (slot.name.empty()) {
			Release(slot.replacement);
			freeSlots_.push_back(index);
		} else {
			slot.active = slot.replacement;
			slot.replacement = {};
		}
		Publish(slot);
	}
	changedSlots_.clear();
}

D3D12_GPU_DESCRIPTOR_HANDLE MeshManager::GetVertexTable() const {
	return slots_.empty() ? D3D12_GPU_DESCRIPTOR_HANDLE{} : slots_.front().descriptor.gpuHandle_;
}

void MeshManager::Publish(Slot& slot) {
	auto* resource = slot.active.vertices == DirectXResourceHandle::Invalid ? nullptr : resources_->GetResource(slot.active.vertices);
	const auto view = VertexView((std::max)(slot.active.vertexCount, 1u));
	device_->CreateShaderResourceView(resource, &view, slot.descriptor.cpuHandle_);
}

void MeshManager::Release(MeshGpuBuffers& buffers) {
	resources_->RemoveResource(buffers.vertices);
	resources_->RemoveResource(buffers.indices);
	buffers = {};
}
