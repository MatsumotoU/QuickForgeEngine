#include "DrawModelCommand.h"
#include "graphics/RenderCommandContext.h"

using namespace QFE::GRAPHIC;

DrawModelCommand::DrawModelCommand(const MeshDrawItem& item)
	: mesh_(item.mesh), texture_(item.texture), instance_(item.instance), castShadow_(item.castShadow) {
}

void DrawModelCommand::Execute(RenderCommandContext& context, D3D12GraphicEngine&) const {
	// 先に実行されたカメラ指定を参照し、このモデルの描画に必要な WVP を計算する。
	MeshDrawItem item{ mesh_, texture_, instance_, castShadow_ };
	auto& transform = item.instance.transform;
	transform.WVP = QFE::MATH::Matrix4x4::Multiply(transform.World, context.currentViewProjection);
	context.AddModel(item);
}
