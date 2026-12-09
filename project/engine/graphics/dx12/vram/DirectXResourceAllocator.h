#pragma once
#include <vector>
#include <unordered_map>
#include <string>
#include <typeindex>
#include <utility>
#include <d3d12.h>
#include "graphics/dx12/GraphicEngineHandleTypes.h"
#include "resources/DirectXResourceContainer.h"
#include "string/MyString.h"

namespace QFE::GRAPHIC {
    /// @brief GPUリソースの割り当てをするクラス
    class DirectXResourceAllocator {
    private:
        struct SizeBucket {
            std::vector<DirectXResourceHandle> resources;
            size_t currentOffset = 0;
        };

    public:
        /// @brief 初期化します
        void Initialize(DirectXResourceContainer* container, ID3D12Device* device);

		/// @brief 生のバイトサイズでCBVを割り当てる関数。
		DirectXResourceHandle AllocateConstantBuffer(size_t byteSize, const std::string& name = "RawBuffer");
		/// @brief 生のバイトサイズでSRV（構造化バッファ）を割り当てる関数。
		DirectXResourceHandle AllocateStructuredBuffer(size_t totalSize, size_t stride, const std::string& name = "RawStructuredBuffer");
        
        /// @brief プールのリセットをフレームの最後に行います
        void ResetFrame();

    private:
        void Grow(SizeBucket& bucket, size_t totalSize, size_t stride, bool isSRV, size_t elementCount, const std::string& name);

		bool isInitialized_ = false;

        DirectXResourceContainer* container_ = nullptr;
        ID3D12Device* device_ = nullptr;

        // CBVは「256Bアライメント済みの全体サイズ」で小分け
        std::unordered_map<size_t, SizeBucket> cbvPools_;

        // SRVは「型(T) と 要素数(num)」のコンボで完全に分離管理
        std::map<std::pair<std::size_t, size_t>, SizeBucket> srvPools_;
    };
}