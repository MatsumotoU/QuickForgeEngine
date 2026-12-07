#pragma once

#include <span>
#include <string>
#include <unordered_map>
#include <vector>
#include "graphics/dx12/GraphicEngineHandleTypes.h"
#include "memory/SparseSets.h"

struct ID3D12Device;
struct MeshVertexData;

namespace QFE::GRAPHIC {
	class DirectXResourceContainer;

	struct MeshGpuBuffers {
		DirectXResourceHandle vertices = DirectXResourceHandle::Invalid;
		DirectXResourceHandle indices = DirectXResourceHandle::Invalid;
		uint32_t indexCount = 0;
	};

	// 頂点・インデックスのペアをメッシュとして登録し、名前とハンドルから参照できるようにする。
	class MeshRegister final {
	public:
		/// @brief メッシュの頂点・インデックスバッファを管理するため、登録数の上限を設定する。
		void Initialize(ID3D12Device& device, DirectXResourceContainer& resources, uint32_t capacity);

		/// @brief メッシュの頂点とインデックスをGPUにアップロードします
		MeshHandle Register(const std::string& name, std::span<const MeshVertexData> vertices, std::span<const uint32_t> indices);
		/// @brief 指定の名前のメッシュを検索します
		MeshHandle Find(const std::string& name) const;
		/// @brief 登録中のメッシュのバッファを返す。戻り値は登録内容が変わるまで有効。
		const MeshGpuBuffers* Get(MeshHandle handle) const;
		/// @brief 登録を解除し、使われていたバッファは描画完了まで保持する。
		void Remove(MeshHandle handle);
		/// @brief GPU の描画完了後に、登録し直したバッファの反映と解除済みのバッファの解放を行う。
		void EndFrame();

	private:
		struct Entry {
			std::string name;
			MeshGpuBuffers active;
			MeshGpuBuffers replacement;
		};
		void Release(MeshGpuBuffers& buffers);

		ID3D12Device* device_ = nullptr;
		DirectXResourceContainer* resources_ = nullptr;
		// ハンドルは SparseSet のキーに直接使い、名前からの検索だけ別に持つ。
		SparseSet<Entry> entries_;
		std::vector<MeshHandle> changedHandles_;
		std::unordered_map<std::string, MeshHandle> names_;
		uint32_t capacity_ = 0;
		uint32_t nextHandle_ = 0;
	};
}
