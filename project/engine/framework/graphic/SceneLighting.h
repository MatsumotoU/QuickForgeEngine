#pragma once
#include <array>
#include <span>
#include <string>
#include "graphics/dx12/GraphicEngineHandleTypes.h"
#include "math/MathInclude.h"

struct DirectionalLightGpu;

namespace QFE::GRAPHIC {
	class IGraphicEngine;
	struct MeshDrawItem;
}

namespace QFE::FRAMEWORK {
	/// @brief 深度マップを描き、G-bufferからシーンのリニア色をCSで合成する。
	class SceneLighting {
	public:
		[[nodiscard]] bool Initialize(QFE::GRAPHIC::IGraphicEngine& engine, const std::string& vertexShaderDirectory,
			const std::string& pixelShaderDirectory, const std::string& computeShaderDirectory,
			uint32_t width, uint32_t height);

		[[nodiscard]] QFE::GRAPHIC::DirectXResourceHandle Render(QFE::GRAPHIC::IGraphicEngine& engine,
			const std::array<QFE::GRAPHIC::DirectXResourceHandle, 4>& gBuffer,
			const QFE::MATH::Matrix4x4& viewProjection, const QFE::MATH::Vector3& cameraPosition,
			QFE::GRAPHIC::DirectXResourceHandle skybox, bool skyVisible, bool deathScreenActive,
			std::span<const DirectionalLightGpu> lights, std::span<const QFE::GRAPHIC::MeshDrawItem> casters,
			bool transparentBackground = false) const;

	private:
		QFE::GRAPHIC::ComputePSOHandle lightingPso_ = QFE::GRAPHIC::ComputePSOHandle::Invalid;
		QFE::GRAPHIC::PSOHandle shadowPso_ = QFE::GRAPHIC::PSOHandle::Invalid;
		QFE::GRAPHIC::DirectXResourceHandle sceneColor_ = QFE::GRAPHIC::DirectXResourceHandle::Invalid;
		QFE::GRAPHIC::DirectXResourceHandle shadowMap_ = QFE::GRAPHIC::DirectXResourceHandle::Invalid;
		QFE::GRAPHIC::ViewPortHandle shadowViewport_ = QFE::GRAPHIC::ViewPortHandle::Invalid;
		QFE::GRAPHIC::ScissorRectHandle shadowScissor_ = QFE::GRAPHIC::ScissorRectHandle::Invalid;
		uint32_t width_ = 0;
		uint32_t height_ = 0;
	};
}
