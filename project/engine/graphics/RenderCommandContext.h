#pragma once
#include "math/matrix/Matrix4x4.h"
#include "graphics/dx12/GraphicEngineHandleTypes.h"
#include "resources/shaders/shaderStructs/hlslTypeToCpp.h"
#include <vector>

namespace QFE::GRAPHIC {
	struct MeshDrawItem {
		MeshHandle mesh;
		DirectXResourceHandle texture;
		MeshInstanceGpuData instance;
		bool castShadow;
	};

	// カメラを切り替えた後も、先に積んだモデルは元のカメラで描画する。
	struct ModelDrawBatch {
		QFE::MATH::Matrix4x4 viewProjection;
		QFE::MATH::Vector3 cameraPosition;
		std::vector<MeshDrawItem> items;
	};

	/// @brief 描画コマンドが順番に共有する、フレーム内の状態。
	struct RenderCommandContext {
		QFE::MATH::Matrix4x4 currentViewProjection = QFE::MATH::Matrix4x4::MakeIdentity4x4();

		void SetCamera(const QFE::MATH::Matrix4x4& viewProjection, const QFE::MATH::Vector3& position);
		void AddModel(const MeshDrawItem& item);

	private:
		friend class RenderCommandExecuter;
		std::vector<ModelDrawBatch> TakeBatches();
		void Clear() noexcept;

		QFE::MATH::Vector3 cameraPosition_{};
		bool startNewBatch_ = true;
		std::vector<ModelDrawBatch> batches_;
	};
}
