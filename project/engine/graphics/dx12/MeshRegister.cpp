#include "MeshRegister.h"

#include "vram/resources/DirectXResourceContainer.h"
#include "core/graphic/data/IndexedMeshData.h"
#include "string/MyString.h"
#include <algorithm>
#include <cstring>
#include <span>

using namespace QFE::GRAPHIC;

void MeshRegister::Initialize(ID3D12Device& device, DirectXResourceContainer& resources, uint32_t capacity) {
	device_ = &device;
	resources_ = &resources;
	// GPU が使用中の解除済みメッシュも、解放するフレームまでは登録枠に数える。
	capacity_ = capacity;
}

MeshHandle MeshRegister::RegisterIndexedMesh(const std::string& name, const QFE::MATH::IndexedMeshData& meshData, bool internal) {
	// Core の配列をコピーせずに参照し、GPU に送るバイト数を取得する。
	const std::span<const MeshVertexData> vertices = meshData.vertex;
	const std::span<const uint32_t> indices = meshData.index;
	if (!resources_ || name.empty() || vertices.empty() || indices.empty() ||
		vertices.size_bytes() > UINT32_MAX || indices.size_bytes() > UINT32_MAX ||
		std::ranges::any_of(indices, [&](uint32_t index) { return index >= vertices.size(); })) return MeshHandle::Invalid;
	const MeshHandle existing = Find(name);
	if (existing == MeshHandle::Invalid && (entries_.size() >= capacity_ || nextHandle_ == UINT32_MAX)) {
		return MeshHandle::Invalid;
	}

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
	next.indexCount = static_cast<uint32_t>(indices.size());
	if (existing != MeshHandle::Invalid) {
		// 記録済みの描画が使う頂点・インデックスバッファは、GPU が読み終わるまで保持する。
		auto& entry = entries_.at(static_cast<uint32_t>(existing));
		if (entry.replacement.vertices == DirectXResourceHandle::Invalid) changedHandles_.push_back(existing);
		Release(entry.replacement);
		entry.replacement = next;
		return existing;
	}

	// 古い描画依頼が別のメッシュを指さないよう、解除済みのキーは再利用しない。
	const auto handle = static_cast<MeshHandle>(nextHandle_++);
	entries_.Insert(static_cast<uint32_t>(handle), Entry{ name, next, {}, internal });
	names_.emplace(name, handle);
	return handle;
}

MeshHandle MeshRegister::Find(const std::string& name) const {
	const auto it = names_.find(name);
	return it == names_.end() ? MeshHandle::Invalid : it->second;
}

std::vector<std::string> MeshRegister::GetRegisteredNames() const {
	std::vector<std::string> names;
	names.reserve(names_.size());
	// 解放待ちのバッファを含む entries_ ではなく 検索可能な名前を基準にする
	for (const auto& [name, handle] : names_) {
		const auto* entry = entries_.Get(static_cast<uint32_t>(handle));
		if (entry && !entry->internal) names.push_back(name);
	}
	std::sort(names.begin(), names.end());
	return names;
}

const MeshGpuBuffers* MeshRegister::Get(MeshHandle handle) const {
	const auto* entry = entries_.Get(static_cast<uint32_t>(handle));
	return entry && !entry->name.empty() ? &entry->active : nullptr;
}

void MeshRegister::Remove(MeshHandle handle) {
	auto* entry = entries_.Get(static_cast<uint32_t>(handle));
	if (!entry || entry->name.empty()) return;
	names_.erase(entry->name);
	// 名前を消すと参照できなくなる。バッファの解放と SparseSet の削除は GPU 完了後に行う。
	entry->name.clear();
	if (entry->replacement.vertices == DirectXResourceHandle::Invalid) changedHandles_.push_back(handle);
}

void MeshRegister::EndFrame() {
	for (const auto handle : changedHandles_) {
		const auto key = static_cast<uint32_t>(handle);
		auto& entry = entries_.at(key);
		Release(entry.active);
		if (entry.name.empty()) {
			Release(entry.replacement);
			entries_.Remove(key);
		} else {
			entry.active = entry.replacement;
			entry.replacement = {};
		}
	}
	changedHandles_.clear();
}

void MeshRegister::Release(MeshGpuBuffers& buffers) {
	resources_->RemoveResource(buffers.vertices);
	resources_->RemoveResource(buffers.indices);
	buffers = {};
}
