#pragma once
#include <array>
#include <cstdint>
#include <string>
#include "graphics/dx12/GraphicEngineHandleTypes.h"
#include "math/vector/Vector3.h"

namespace QFE::GRAPHIC {
	class IGraphicEngine;
}

namespace QFE::FRAMEWORK {
	/// @brief 3Dシーンに適用する効果の設定。旧設定でも従来の映像になるよう無効から始める。
	struct ScenePostProcessSettings {
		static constexpr int minPixelBlockSize = 2;
		static constexpr int maxPixelBlockSize = 32;

		bool vignetteEnabled = false;
		float vignetteIntensity = 0.45f;
		float vignetteStart = 0.45f;
		bool bloomEnabled = false;
		float bloomThreshold = 0.65f;
		float bloomIntensity = 0.8f;
		float bloomRadius = 6.0f;
		bool fogEnabled = false;
		float fogStart = 15.0f;
		float fogRange = 75.0f;
		std::array<float, 3> fogColor{ 0.5f, 0.55f, 0.65f };
		bool pixelationEnabled = false;
		int pixelBlockSize = 4; ///< 画面上で同じ色にまとめる正方形の一辺（ピクセル）。

		[[nodiscard]] bool IsEnabled() const { return vignetteEnabled || bloomEnabled || fogEnabled || pixelationEnabled; }
	};

	/// @brief フォグ、ブルーム、ビネット、ピクセル化の設定とシーンのテクスチャをCSに渡す。
	class ScenePostProcess {
	public:
		[[nodiscard]] bool Initialize(QFE::GRAPHIC::IGraphicEngine& engine,
			const std::string& shaderDirectory, uint32_t width, uint32_t height);

		/// @brief 成功時に処理済みテクスチャを返す。効果が無効または失敗した場合は元の映像を使う。
		[[nodiscard]] QFE::GRAPHIC::DirectXResourceHandle Apply(QFE::GRAPHIC::IGraphicEngine& engine,
			const ScenePostProcessSettings& settings, QFE::GRAPHIC::DirectXResourceHandle sceneColor,
			QFE::GRAPHIC::DirectXResourceHandle worldPosition, const QFE::MATH::Vector3& cameraPosition) const;

	private:
		QFE::GRAPHIC::ComputePSOHandle pso_ = QFE::GRAPHIC::ComputePSOHandle::Invalid;
		QFE::GRAPHIC::DirectXResourceHandle output_ = QFE::GRAPHIC::DirectXResourceHandle::Invalid;
	};
}
