#pragma once
#include "graphics/dx12/GraphicEngineHandleTypes.h"
#include <vector>

struct ID3D12GraphicsCommandList;

namespace QFE::GRAPHIC {
	class ComputePipelineManager;
	class DirectXResourceContainer;

	/// @brief D3D12 の描画済み2Dテクスチャにコンピュートシェーダーで効果を適用する。
	/// @details エンジンへの参照は保持せず、テクスチャの検証とディスパッチに必要な管理クラスとコマンドリストを実行時に借りる。
	/// PSOとテクスチャは呼び出し側が用意し、GPUの処理が完了するまで保持する。
	/// 実行後に結果をコピーまたは描画に使うときは、呼び出し側で必要な状態に遷移する。
	class ComputePostProcess {
	public:
		/// @brief 同じ大きさの入力SRVと出力UAVを、それぞれ別のテクスチャとして使う。
		/// @details ビューは最上位ミップを参照し、CSはTexture2Dのt0とRWTexture2Dのu0を使う。
		/// numthreadsのZは1とし、
		/// グループ数の切り上げで画像の範囲外になったスレッドはCS側で除外する。
		/// 追加する入力はt1以降の順で渡す。定数バッファを使うCSはb0を使用する。
		[[nodiscard]] bool Execute(DirectXResourceContainer& resources,
			const ComputePipelineManager& pipelines, ID3D12GraphicsCommandList* commandList, ComputePSOHandle psoHandle,
			DirectXResourceHandle inputTexture, DirectXResourceHandle outputTexture,
			DirectXResourceHandle constants = DirectXResourceHandle::Invalid,
			const std::vector<DirectXResourceHandle>& additionalInputs = {}) const;

		/// @brief sRGB変換など、各スレッドが自分の画素だけを読み書きするCSを実行する。
		/// @details 最上位ミップをRWTexture2Dのu0で読み書きし、スレッドの条件はExecuteと同じ。
		[[nodiscard]] bool ExecuteInPlace(DirectXResourceContainer& resources,
			const ComputePipelineManager& pipelines, ID3D12GraphicsCommandList* commandList, ComputePSOHandle psoHandle,
			DirectXResourceHandle texture) const;
	};
}
