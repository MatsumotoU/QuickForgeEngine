#include "RenderCommandExecuter.h"

#include <utility>

using namespace QFE::GRAPHIC;

void QFE::GRAPHIC::RenderCommandExecuter::Push(std::unique_ptr<IRenderCommand> command) {
	if (command) {
		commands_.push(std::move(command));
	}
}

std::vector<ModelDrawBatch> RenderCommandExecuter::Execute(D3D12GraphicEngine& engine) {
	// 実行時に参照を渡すので、キュー内のコマンドはエンジンを保持しない。
	while (!commands_.empty()) {
		commands_.front()->Execute(context_, engine);
		commands_.pop();
	}
	return context_.TakeBatches();
}

void RenderCommandExecuter::Clear() noexcept {
	// 終了時は残っている依頼と、そのフレームの共有状態を破棄する。
	while (!commands_.empty()) {
		commands_.pop();
	}
	context_.Clear();
}
