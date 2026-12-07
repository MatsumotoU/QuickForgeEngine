#pragma once
#include "command/IRenderCommand.h"
#include "graphics/RenderCommandContext.h"
#include <memory>
#include <queue>
#include <vector>

namespace QFE::GRAPHIC {
	/// @brief コマンドの順序と、各コマンドが共有する描画状態を保持する。
	class RenderCommandExecuter final {
	public:
		/// @brief コマンドを積みます
		void Push(std::unique_ptr<IRenderCommand> command);

		/// @brief 同じエンジンと共有状態でキューを実行し、描画に渡すバッチを返す。
		[[nodiscard]] std::vector<ModelDrawBatch> Execute(D3D12GraphicEngine& engine);

		/// @brief エンジン終了時など、実行しないコマンドと描画状態を破棄する。
		void Clear() noexcept;

	private:
		std::queue<std::unique_ptr<IRenderCommand>> commands_;// コマンドキュー
		RenderCommandContext context_;
	};
}
