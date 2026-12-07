#include "DrawModelCommand.h"
#include "graphics/D3D12GraphicEngine.h"
#include "graphics/RenderCommandContext.h"

using namespace QFE::GRAPHIC;

DrawModelCommand::DrawModelCommand(MeshHandle mesh, DirectXResourceHandle texture, const QFE::MATH::Matrix4x4& world,
	const MaterialGpuData& material, bool castShadow)
	: mesh_(mesh), texture_(texture), world_(world), material_(material), castShadow_(castShadow) {
}

void DrawModelCommand::Execute(RenderCommandContext& context, D3D12GraphicEngine& engine) const {
	// カメラが確定してからモデル個別の CB を書き、色と影の両方で使う。
	auto* allocator = engine.GetDirectXResourceAllocator();
	const auto transformHandle = allocator->AllocateConstantBuffer<ObjectTransformGpuData>();
	const auto materialHandle = allocator->AllocateConstantBuffer<MaterialGpuData>();
	auto* transform = engine.GetConstantBufferData<ObjectTransformGpuData>(transformHandle);
	auto* material = engine.GetConstantBufferData<MaterialGpuData>(materialHandle);
	if (!transform || !material) return;
	transform->World = world_;
	transform->WVP = QFE::MATH::Matrix4x4::Multiply(world_, context.currentViewProjection);
	*material = material_;
	context.AddModel({ mesh_, transformHandle, materialHandle, texture_, castShadow_ });
}
