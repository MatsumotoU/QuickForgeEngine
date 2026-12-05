#pragma once

#include "EngineDefines.h"
#include "math/MathInclude.h"

namespace QFE::SCENE {
	// フォント名は assets/fonts 内の、同名の JSON と PNG の拡張子を除いた名前。
	struct TextRenderSettings {
		std::string fontName;
		std::string text; ///< UTF-8 の横書き文字列。改行は次の行へ送る。
		MATH::Vector4 color{ 1.0f, 1.0f, 1.0f, 1.0f };
		bool visible = true;
	};

	// Transform の位置を行の左上に使う。文字サイズの単位は画面のピクセル。
	struct Text2DComponent : TextRenderSettings {
		float fontSize = 32.0f;
		QFE_REFLECT_BEGIN(Text2DComponent)
			QFE_REFLECT_MEMBER(fontName)
			QFE_REFLECT_MEMBER(text)
			QFE_REFLECT_MEMBER(color)
			QFE_REFLECT_MEMBER(visible)
			QFE_REFLECT_MEMBER(fontSize)
		QFE_REFLECT_END()
	};

	// Transform のローカル XY 平面を使う。文字サイズの単位はワールド単位。
	struct Text3DComponent : TextRenderSettings {
		float fontSize = 1.0f;
		QFE_REFLECT_BEGIN(Text3DComponent)
			QFE_REFLECT_MEMBER(fontName)
			QFE_REFLECT_MEMBER(text)
			QFE_REFLECT_MEMBER(color)
			QFE_REFLECT_MEMBER(visible)
			QFE_REFLECT_MEMBER(fontSize)
		QFE_REFLECT_END()
	};
}
