#pragma once
#include "IRenderCommand.h"
#include "math/transform/Transform.h"

namespace QFE::GRAPHIC {
	/// @brief この後に続く描画で使うカメラを切り替える。
	class TargetingCameraCommand final : public IRenderCommand {
	public:
		/// @brief 透視投影で幅と高さをともに 0 にすると、実行時の描画領域を使う。
		explicit TargetingCameraCommand(
			const QFE::MATH::EulerTransform& transform,
			float width, float height, float fov, float nearClip, float farClip,
			bool isPerspective);

		/// @brief 共有用の現在のViewProjection行列を更新します
		void Execute(RenderCommandContext& context, D3D12GraphicEngine& engine) const override;

	private:
		QFE::MATH::EulerTransform transform_;
		float width_;
		float height_;
		float fov_;
		float nearClip_;
		float farClip_;
		bool isPerspective_;
	};
}
