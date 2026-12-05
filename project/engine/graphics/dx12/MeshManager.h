#pragma once

#include <d3d12.h>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>
#include "graphics/dx12/GraphicEngineHandleTypes.h"
#include "graphics/dx12/vram/descriptors/DescriptorHandles.h"

struct MeshVertexData;

namespace QFE::GRAPHIC {
	class DirectXResourceContainer;

	struct MeshGpuBuffers {
		DirectXResourceHandle vertices = DirectXResourceHandle::Invalid;
		DirectXResourceHandle indices = DirectXResourceHandle::Invalid;
		uint32_t vertexCount = 0;
		uint32_t indexCount = 0;
		uint32_t descriptorIndex = UINT32_MAX;
	};

	// TextureLoader と同じ描画リソースの管理側で、CPU の頂点とインデックスを名前付き GPU メッシュにする。
	class MeshManager final {
	public:
		void Initialize(ID3D12Device& device, DirectXResourceContainer& resources, std::vector<DescriptorHandles> descriptors);
		// 同名の登録はハンドルを維持し、新しいデータをフレーム完了後に公開する。
		MeshHandle Register(const std::string& name, std::span<const MeshVertexData> vertices, std::span<const uint32_t> indices);
		MeshHandle Find(const std::string& name) const;
		const MeshGpuBuffers* Get(MeshHandle handle) const;
		// 毎フレーム姿勢が変わる専用メッシュの頂点を、描画命令を積む前に更新する。
		bool UpdateVertices(MeshHandle handle, std::span<const MeshVertexData> vertices);
		void Remove(MeshHandle handle);
		void EndFrame();
		D3D12_GPU_DESCRIPTOR_HANDLE GetVertexTable() const;
		uint32_t GetCapacity() const { return static_cast<uint32_t>(slots_.size()); }

	private:
		struct Slot {
			std::string name;
			DescriptorHandles descriptor{};
			MeshGpuBuffers active;
			MeshGpuBuffers replacement;
		};
		void Publish(Slot& slot);
		void Release(MeshGpuBuffers& buffers);

		ID3D12Device* device_ = nullptr;
		DirectXResourceContainer* resources_ = nullptr;
		std::vector<Slot> slots_;
		std::vector<uint32_t> freeSlots_;
		std::vector<uint32_t> changedSlots_;
		std::unordered_map<std::string, MeshHandle> names_;
		std::unordered_map<MeshHandle, uint32_t> handles_;
		uint32_t nextHandle_ = 0;
	};
}
