#pragma once
namespace QFE::GRAPHIC {
	struct RenderCommandContext;
	class D3D12GraphicEngine;

	/// @brief キュー内の位置に応じて、描画状態を変えるか描画依頼を追加する。
	class IRenderCommand {
	public:
		virtual ~IRenderCommand() = default;
		/// @brief 共有する描画状態と、必要に応じて実行元エンジンの機能を使う。
		virtual void Execute(RenderCommandContext& context, D3D12GraphicEngine& engine) const = 0;
	};
}
