#include "framework/graphic/MsdfTextRenderer.h"

#include "EngineDefines.h"
#include "graphics/D3D12GraphicEngine.h"
#include "graphics/dx12/TextureLoader.h"
#include "graphics/interface/DirectXRenderFramework.h"
#include "resources/shaders/shaderStructs/hlslTypeToCpp.h"
#include "string/MyString.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <vector>

namespace {
	uint64_t GlyphPair(uint32_t left, uint32_t right) {
		return (static_cast<uint64_t>(left) << 32) | right;
	}

	std::string PathUtf8(const std::filesystem::path& path) {
		const auto utf8 = path.generic_u8string();
		return { reinterpret_cast<const char*>(utf8.data()), utf8.size() };
	}
}

bool QFE::FRAMEWORK::MsdfTextRenderer::Initialize(GRAPHIC::IGraphicEngine& graphics,
	const std::string& vsDir, const std::string& psDir) {
	using namespace GRAPHIC;
	fonts_.clear();
	ShaderPairHandle shaders = ShaderPairHandle::Invalid;
	if (!CreateShaderPair(&graphics, vsDir, psDir, "Font.VS.hlsl", "MSDF.PS.hlsl", shaders)) return false;
	// 画面テキストは深度なし、空間テキストは半透明なので深度の参照だけを行う。
	const auto create = [&](DepthStencilDescType depth, DXGI_FORMAT format, PSOHandle& pso) {
		return CreateGraphicPSO(&graphics, shaders, RasterizerType::CullNone,
			BlendMode::kBlendModeNormal, depth, format, pso);
	};
	return create(DepthStencilDescType::None, DXGI_FORMAT_R8G8B8A8_UNORM, screenUnorm_) &&
		create(DepthStencilDescType::None, DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, screenSrgb_) &&
		create(DepthStencilDescType::Translucent, DXGI_FORMAT_R8G8B8A8_UNORM, worldUnorm_) &&
		create(DepthStencilDescType::Translucent, DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, worldSrgb_);
}

QFE::FRAMEWORK::MsdfTextRenderer::Font QFE::FRAMEWORK::MsdfTextRenderer::LoadFont(
	GRAPHIC::IGraphicEngine& graphics, const std::filesystem::path& fontPath) {
	Font font;
	auto jsonPath = fontPath;
	jsonPath += L".json";
	try {
		std::ifstream stream(jsonPath);
		const auto data = nlohmann::json::parse(stream);
		const auto& atlas = data.at("atlas");
		const auto origin = atlas.at("yOrigin").get<std::string>();
		font.width = atlas.at("width").get<uint32_t>();
		font.height = atlas.at("height").get<uint32_t>();
		font.distanceRange = atlas.at("distanceRange").get<float>();
		if (atlas.at("type") != "msdf" || (origin != "top" && origin != "bottom") ||
			font.width == 0 || font.height == 0 || !std::isfinite(font.distanceRange) || font.distanceRange <= 0.0f) {
			throw std::runtime_error("Invalid MSDF atlas metrics");
		}
		font.distanceCenter = 0.5f - atlas.value("distanceRangeMiddle", 0.0f) / font.distanceRange;
		const bool yDown = origin == "top";
		const auto& metrics = data.at("metrics");
		font.ascender = metrics.at("ascender").get<float>() * (yDown ? -1.0f : 1.0f);
		font.lineHeight = metrics.at("lineHeight").get<float>();
		const float width = static_cast<float>(font.width);
		const float height = static_cast<float>(font.height);
		for (const auto& entry : data.at("glyphs")) {
			Glyph glyph;
			glyph.advance = entry.at("advance").get<float>();
			if (entry.contains("planeBounds") && entry.contains("atlasBounds")) {
				const auto& plane = entry.at("planeBounds");
				const auto& bounds = entry.at("atlasBounds");
				// JSON の上下方向を、画面座標と PNG の UV に合わせて正規化する。
				const float sign = yDown ? 1.0f : -1.0f;
				glyph.plane = { plane.at("left").get<float>(), sign * plane.at("top").get<float>(),
					plane.at("right").get<float>(), sign * plane.at("bottom").get<float>() };
				const float top = bounds.at("top").get<float>() / height;
				const float bottom = bounds.at("bottom").get<float>() / height;
				glyph.uv = { bounds.at("left").get<float>() / width, yDown ? top : 1.0f - top,
					bounds.at("right").get<float>() / width, yDown ? bottom : 1.0f - bottom };
				glyph.hasImage = true;
			}
			font.glyphs.emplace(entry.at("unicode").get<uint32_t>(), glyph);
		}
		if (const auto pairs = data.find("kerning"); pairs != data.end()) {
			for (const auto& entry : *pairs) {
				font.kerning.emplace(GlyphPair(entry.at("unicode1").get<uint32_t>(),
					entry.at("unicode2").get<uint32_t>()), entry.at("advance").get<float>());
			}
		}
		auto png = fontPath;
		png += L".png";
		auto& d3d = static_cast<GRAPHIC::D3D12GraphicEngine&>(graphics);
		font.texture = d3d.GetTextureLoader()->LoadMsdfAtlas(PathUtf8(png), font.width, font.height);
		if (font.texture == GRAPHIC::DirectXResourceHandle::Invalid) {
			throw std::runtime_error("Missing MSDF PNG or atlas dimensions do not match");
		}
	} catch (const std::exception& error) {
		QFE_LOG("MSDF font " + PathUtf8(jsonPath) + ": " + error.what(), LogLevel::Warning);
		return {};
	}
	return font;
}

void QFE::FRAMEWORK::MsdfTextRenderer::Draw(GRAPHIC::IGraphicEngine& graphics,
	const std::filesystem::path& fontPath, const std::string& text, float size,
	const MATH::Vector4& color, const MATH::Matrix4x4& worldViewProjection, bool screenSpace,
	GRAPHIC::ViewPortHandle viewport, GRAPHIC::ScissorRectHandle scissor,
	GRAPHIC::DirectXResourceHandle quad, GRAPHIC::RenderTargetHandle target) {
	using namespace GRAPHIC;
	const bool srgb = target == RenderTargetHandle::SwapChain;
	const auto pipeline = screenSpace ? (srgb ? screenSrgb_ : screenUnorm_) : (srgb ? worldSrgb_ : worldUnorm_);
	if (pipeline == PSOHandle::Invalid || quad == DirectXResourceHandle::Invalid || text.empty() ||
		!std::isfinite(size) || size <= 0.0f || color.w <= 0.0f) return;
	const auto [where, inserted] = fonts_.try_emplace(fontPath);
	if (inserted) where->second = LoadFont(graphics, fontPath);
	const Font& font = where->second;
	if (font.texture == DirectXResourceHandle::Invalid) return;

	const auto utf16 = Utf8ToUtf16(text);
	std::vector<GlyphForGPU> instances;
	instances.reserve(utf16.size());
	float x = 0.0f;
	float y = font.ascender;
	uint32_t previous = 0;
	for (size_t index = 0; index < utf16.size(); ++index) {
		uint32_t code = utf16[index];
		// Windows の UTF-16 で補助平面の文字は 2 要素を消費する。
		if (code >= 0xd800 && code <= 0xdbff && index + 1 < utf16.size()) {
			const uint32_t low = utf16[index + 1];
			if (low >= 0xdc00 && low <= 0xdfff) {
				code = 0x10000 + ((code - 0xd800) << 10) + low - 0xdc00;
				++index;
			}
		}
		if (code == '\r' || code == '\n') {
			if (code == '\r' && index + 1 < utf16.size() && utf16[index + 1] == L'\n') ++index;
			x = 0.0f;
			y += font.lineHeight;
			previous = 0;
			continue;
		}
		auto found = font.glyphs.find(code);
		if (found == font.glyphs.end()) found = font.glyphs.find('?');
		if (found == font.glyphs.end()) {
			x += 0.5f;
			previous = 0;
			continue;
		}
		if (const auto kern = font.kerning.find(GlyphPair(previous, found->first)); kern != font.kerning.end()) {
			x += kern->second;
		}
		const Glyph& glyph = found->second;
		if (glyph.hasImage) {
			const auto& b = glyph.plane;
			// 四角形の原点は中心。3D では下方向がローカル -Y になる。
			const float ySign = screenSpace ? 1.0f : -1.0f;
			const auto local = MATH::Matrix4x4::MakeAffineMatrix(
				{ (b.z - b.x) * size, -ySign * (b.w - b.y) * size, 1.0f }, MATH::Vector3{},
				{ (x + (b.x + b.z) * 0.5f) * size, ySign * (y + (b.y + b.w) * 0.5f) * size, 0.0f });
			instances.push_back({ MATH::Matrix4x4::Multiply(local, worldViewProjection), glyph.uv });
		}
		x += glyph.advance;
		previous = found->first;
	}
	if (instances.empty()) return;

	auto& d3d = static_cast<D3D12GraphicEngine&>(graphics);
	auto& allocator = *d3d.GetDirectXResourceAllocator();
	// 桁数が変わる表示で、文字数ごとに別のバッファが増えないよう容量を丸める。
	const auto glyphs = allocator.AllocateStructuredBuffer<GlyphForGPU>(std::bit_ceil(instances.size()), "MSDF glyphs");
	auto* mapped = d3d.GetDirectXResourceContainer()->GetMappedData<GlyphForGPU>(glyphs);
	const auto parameters = allocator.AllocateConstantBuffer<MsdfFontParameters>("MSDF parameters");
	auto* constants = d3d.GetConstantBufferData<MsdfFontParameters>(parameters);
	if (!mapped || !constants) return;
	std::copy(instances.begin(), instances.end(), mapped);
	*constants = { color, { static_cast<float>(font.width), static_cast<float>(font.height) },
		font.distanceRange, font.distanceCenter };
	DrawGraphicPSO(&graphics, pipeline, viewport, scissor, quad,
		{ glyphs, parameters, font.texture }, { target }, static_cast<uint32_t>(instances.size()));
}
