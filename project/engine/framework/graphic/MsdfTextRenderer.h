#pragma once

#include "graphics/dx12/GraphicEngineHandleTypes.h"
#include "math/MathInclude.h"

#include <filesystem>
#include <string>
#include <unordered_map>

namespace QFE::GRAPHIC { class IGraphicEngine; }

namespace QFE::FRAMEWORK {
	// 同じフォントの字形情報とテクスチャを、2D・3D と各シーンで共有する。
	class MsdfTextRenderer {
	public:
		bool Initialize(GRAPHIC::IGraphicEngine& graphics, const std::string& vsDir, const std::string& psDir);
		void Draw(GRAPHIC::IGraphicEngine& graphics, const std::filesystem::path& fontPath,
			const std::string& text, float size, const MATH::Vector4& color,
			const MATH::Matrix4x4& worldViewProjection, bool screenSpace,
			GRAPHIC::ViewPortHandle viewport, GRAPHIC::ScissorRectHandle scissor,
			GRAPHIC::DirectXResourceHandle quad, GRAPHIC::RenderTargetHandle target);

	private:
		struct Glyph {
			float advance = 0.0f;
			MATH::Vector4 plane{}; // ベースラインから各辺への距離。Y は下向きを正とする。
			MATH::Vector4 uv{};
			bool hasImage = false;
		};
		struct Font {
			std::unordered_map<uint32_t, Glyph> glyphs;
			std::unordered_map<uint64_t, float> kerning;
			GRAPHIC::DirectXResourceHandle texture = GRAPHIC::DirectXResourceHandle::Invalid;
			uint32_t width = 0;
			uint32_t height = 0;
			float ascender = 0.0f;
			float lineHeight = 0.0f;
			float distanceRange = 0.0f;
			float distanceCenter = 0.5f;
		};
		Font LoadFont(GRAPHIC::IGraphicEngine& graphics, const std::filesystem::path& fontPath);

		std::unordered_map<std::filesystem::path, Font> fonts_;
		GRAPHIC::PSOHandle screenUnorm_ = GRAPHIC::PSOHandle::Invalid;
		GRAPHIC::PSOHandle screenSrgb_ = GRAPHIC::PSOHandle::Invalid;
		GRAPHIC::PSOHandle worldUnorm_ = GRAPHIC::PSOHandle::Invalid;
		GRAPHIC::PSOHandle worldSrgb_ = GRAPHIC::PSOHandle::Invalid;
	};
}
