#pragma once
#include "graphics/dx12/render/command/IRenderCommand.h"
#include "graphics/dx12/GraphicEngineHandleTypes.h"
#include "resources/shaders/shaderStructs/hlslTypeToCpp.h"

namespace QFE::GRAPHIC {
	struct MeshDrawItem;

	/// @brief 指定時点のモデル、ワールド変換、材質をキューに保持する。
	class DrawModelCommand final : public IRenderCommand {
	public:
		explicit DrawModelCommand(const MeshDrawItem& item);
		void Execute(RenderCommandContext& context, D3D12GraphicEngine& engine) const override;

	private:
		// メッシュとテクスチャのハンドル、個体の材質とワールド変換を依頼時点で保持する。
		MeshHandle mesh_;
		DirectXResourceHandle texture_;
		MeshInstanceGpuData instance_;
		bool castShadow_;
	};
}
