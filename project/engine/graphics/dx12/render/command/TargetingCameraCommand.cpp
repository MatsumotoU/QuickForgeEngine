#include "TargetingCameraCommand.h"
#include "graphics/D3D12GraphicEngine.h"
#include "graphics/RenderCommandContext.h"
#include "graphics/dx12/vram/resources/DirectXResourceContainer.h"
#include <numbers>

using namespace QFE::GRAPHIC;
using QFE::MATH::Matrix4x4;

TargetingCameraCommand::TargetingCameraCommand(
	const QFE::MATH::EulerTransform& transform,
	float width, float height, float fov, float nearClip, float farClip, bool isPerspective)
	: transform_(transform), width_(width), height_(height), fov_(fov),
	  nearClip_(nearClip), farClip_(farClip), isPerspective_(isPerspective) {
}

void TargetingCameraCommand::Execute(RenderCommandContext& context, D3D12GraphicEngine& engine) const {
	float width = width_;
	float height = height_;
	if (isPerspective_ && width == 0.0f && height == 0.0f) {
		if (!engine.IsCoreSystemAvailable()) {
			return;
		}
		// 既定のカメラは、実行時にエンジンがシーン描画で使う深度バッファのサイズに合わせる。
		const auto depth = engine.GetDepthStencilBufferHandle();
		const auto& resources = *engine.GetDirectXResourceContainer();
		width = static_cast<float>(resources.GetResourceWidth(depth));
		height = static_cast<float>(resources.GetResourceHeight(depth));
	}

	// 投影行列を作れない指定が来た場合は、直前のカメラを維持する。
	if (!(width > 0.0f && height > 0.0f && farClip_ > nearClip_)) {
		return;
	}
	if (isPerspective_ && !(nearClip_ > 0.0f && fov_ > 0.0f && fov_ < std::numbers::pi_v<float>)) {
		return;
	}

	const auto view = Matrix4x4::MakeAffineMatrix(transform_).Inverse();
	const auto projection = isPerspective_
		? Matrix4x4::MakePerspectiveFovMatrix(fov_, width / height, nearClip_, farClip_)
		: Matrix4x4::MakeOrthographicMatrix(0.0f, 0.0f, width, height, nearClip_, farClip_);
	context.SetCamera(Matrix4x4::Multiply(view, projection), transform_.translate);
}
