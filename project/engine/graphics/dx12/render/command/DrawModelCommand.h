#pragma once
#include "graphics/dx12/render/command/IRenderCommand.h"
#include "graphics/dx12/GraphicEngineHandleTypes.h"
#include "resources/shaders/shaderStructs/hlslTypeToCpp.h"

namespace QFE::GRAPHIC {
	/// @brief 指定時点のモデル、ワールド変換、材質をキューに保持する。
	class DrawModelCommand final : public IRenderCommand {
	public:
		DrawModelCommand(MeshHandle mesh, DirectXResourceHandle texture, const QFE::MATH::Matrix4x4& world,
			const MaterialGpuData& material, bool castShadow);
		void Execute(RenderCommandContext& context, D3D12GraphicEngine& engine) const override;

	private:
		// メッシュとテクスチャのハンドル、個体の材質とワールド変換を依頼時点で保持する。
		MeshHandle mesh_;
		DirectXResourceHandle texture_;
		QFE::MATH::Matrix4x4 world_;
		MaterialGpuData material_;
		bool castShadow_;
	};
}
