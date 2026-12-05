#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <string>
#include <type_traits>
#include <nlohmann/json.hpp>
#include "framework/graphic/ScenePostProcess.h"

namespace QFE::FRAMEWORK {
	struct EngineConfig {
		static constexpr const char* path = "engine/resources/EngineConfig.json";
		uint32_t directionalLightMaxNum = 16;
		uint32_t particleMaxNum = 65536;
		// 起動時にメッシュの頂点 SRV を連続して確保する。
		uint32_t meshMaxNum = 512;
		uint32_t windowWidth = 1280;
		uint32_t windowHeight = 720;
		std::string editorWindowName = "ShootingGameEditor";
		std::string runtimeWindowName = "ShootingGameRuntime";
		std::string assetDir = "resources/";
		std::string modelDir = "resources/";
		std::string psDirName = "engine/resources/shaders/ps/";
		std::string vsDirName = "engine/resources/shaders/vs/";
		std::string csDirName = "engine/resources/shaders/cs/";
		ScenePostProcessSettings postProcess;

		bool Load() {
			std::ifstream file(path);
			if (!file) return false;
			try {
				const auto json = nlohmann::json::parse(file);
				if (!json.is_object()) return false;
				auto number = [&](const char* key, uint32_t& target, uint32_t max) {
					auto it = json.find(key);
					if (it != json.end() && it->is_number_integer()) {
						const auto value = it->get<int64_t>();
						target = static_cast<uint32_t>((std::clamp)(value, int64_t{1}, static_cast<int64_t>(max)));
					}
				};
				auto str = [&](const char* key, std::string& target) {
					auto it = json.find(key);
					if (it != json.end() && it->is_string() && !it->get<std::string>().empty()) target = it->get<std::string>();
				};
				number("DirectionalLightMaxNum", directionalLightMaxNum, 4096);
				number("ParticleMaxNum", particleMaxNum, 1048576);
				number("MeshMaxNum", meshMaxNum, QFE::GRAPHIC::MaxMeshCount);
				number("WindowWidth", windowWidth, 8192);
				number("WindowHeight", windowHeight, 8192);
				str("EditorWindowName", editorWindowName); str("RuntimeWindowName", runtimeWindowName);
				str("AssetDir", assetDir); str("ModelDir", modelDir);
				str("PixelShaderDir", psDirName); str("VertexShaderDir", vsDirName);
				// 通常の描画で使うCSのディレクトリ。既存JSONの他のキーは保存時に保持する。
				str("ComputeShaderDir", csDirName);
				LoadPostProcess(json);
				auto normalizeDir = [](std::string& dir) {
					if (!dir.empty() && dir.back() != '/' && dir.back() != '\\') dir += '/';
				};
				normalizeDir(assetDir); normalizeDir(modelDir); normalizeDir(psDirName);
				normalizeDir(vsDirName); normalizeDir(csDirName);
				return true;
			} catch (const nlohmann::json::exception&) { return false; }
		}
		bool Save() const {
			nlohmann::json json = nlohmann::json::object();
			std::ifstream existing(path);
			if (existing) {
				try { json = nlohmann::json::parse(existing); } catch (const nlohmann::json::exception&) { return false; }
				if (!json.is_object()) return false;
			}
			existing.close();
			json["DirectionalLightMaxNum"] = directionalLightMaxNum; json["ParticleMaxNum"] = particleMaxNum;
			json["MeshMaxNum"] = (std::clamp)(meshMaxNum, 1u, QFE::GRAPHIC::MaxMeshCount);
			json["WindowWidth"] = windowWidth; json["WindowHeight"] = windowHeight;
			json["EditorWindowName"] = editorWindowName; json["RuntimeWindowName"] = runtimeWindowName;
			json["AssetDir"] = assetDir; json["ModelDir"] = modelDir;
			json["PixelShaderDir"] = psDirName; json["VertexShaderDir"] = vsDirName;
			json["ComputeShaderDir"] = csDirName;
			SavePostProcess(json);
			std::ofstream file(path, std::ios::trunc);
			if (!file) return false;
			file << json.dump(4) << '\n';
			return file.good();
		}

	private:
		static void NormalizePostProcess(ScenePostProcessSettings& settings) {
			// UIとJSONで同じ範囲を使い、シェーダーへ渡す各効果の値を正規化する。
			const ScenePostProcessSettings defaults;
			auto clamp = [](float& value, float minimum, float maximum, float defaultValue) {
				value = std::isfinite(value) ? (std::clamp)(value, minimum, maximum) : defaultValue;
			};
			clamp(settings.vignetteIntensity, 0.0f, 1.0f, defaults.vignetteIntensity);
			clamp(settings.vignetteStart, 0.0f, 0.99f, defaults.vignetteStart);
			clamp(settings.bloomThreshold, 0.0f, 1.0f, defaults.bloomThreshold);
			clamp(settings.bloomIntensity, 0.0f, 4.0f, defaults.bloomIntensity);
			clamp(settings.bloomRadius, 1.0f, 24.0f, defaults.bloomRadius);
			clamp(settings.fogStart, 0.0f, 10000.0f, defaults.fogStart);
			clamp(settings.fogRange, 0.01f, 10000.0f, defaults.fogRange);
			settings.pixelBlockSize = (std::clamp)(settings.pixelBlockSize,
				ScenePostProcessSettings::minPixelBlockSize, ScenePostProcessSettings::maxPixelBlockSize);
			for (size_t i = 0; i < settings.fogColor.size(); ++i) {
				clamp(settings.fogColor[i], 0.0f, 1.0f, defaults.fogColor[i]);
			}
			// タグごとに色と幅は一組なので、同じタグが重複した場合は先の設定を残す。
			std::vector<SceneOutlineStyle> styles;
			for (auto& outline : settings.outlineStyles) {
				if (styles.size() == ScenePostProcessSettings::maxOutlineStyles) break;
				if (outline.tag.empty() || std::ranges::find(styles, outline.tag, &SceneOutlineStyle::tag) != styles.end()) continue;
				outline.width = (std::clamp)(outline.width, 1, ScenePostProcessSettings::maxOutlineWidth);
				for (float& channel : outline.color) clamp(channel, 0.0f, 1.0f, 0.0f);
				styles.push_back(outline);
			}
			settings.outlineStyles = std::move(styles);
		}

		void LoadPostProcess(const nlohmann::json& json) {
			// 旧ファイルや部分的な設定では、欠けている項目ごとに既定値を使う。
			postProcess = {};
			const auto section = json.find("PostProcess");
			if (section == json.end() || !section->is_object()) return;
			auto read = [&](const char* key, auto& value) {
				using Value = std::decay_t<decltype(value)>;
				const auto field = section->find(key);
				if (field != section->end() &&
					(std::is_same_v<Value, bool> ? field->is_boolean() : field->is_number())) {
					value = field->get<Value>();
				}
			};
			read("VignetteEnabled", postProcess.vignetteEnabled);
			read("VignetteIntensity", postProcess.vignetteIntensity);
			read("VignetteStart", postProcess.vignetteStart);
			read("BloomEnabled", postProcess.bloomEnabled);
			read("BloomThreshold", postProcess.bloomThreshold);
			read("BloomIntensity", postProcess.bloomIntensity);
			read("BloomRadius", postProcess.bloomRadius);
			read("FogEnabled", postProcess.fogEnabled);
			read("FogStart", postProcess.fogStart);
			read("FogRange", postProcess.fogRange);
			read("PixelationEnabled", postProcess.pixelationEnabled);
			read("OutlineEnabled", postProcess.outlineEnabled);
			const auto outlines = section->find("OutlineStyles");
			if (outlines != section->end() && outlines->is_array()) {
				for (const auto& entry : *outlines) {
					if (!entry.is_object()) continue;
					const auto tag = entry.find("Tag");
					if (tag == entry.end() || !tag->is_string()) continue;
					SceneOutlineStyle outline;
					outline.tag = tag->get<std::string>();
					const auto width = entry.find("Width");
					if (width != entry.end() && width->is_number_integer()) {
						outline.width = static_cast<int>((std::clamp)(width->get<double>(), 1.0,
							static_cast<double>(ScenePostProcessSettings::maxOutlineWidth)));
					}
					const auto rgb = entry.find("Color");
					if (rgb != entry.end() && rgb->is_array() && rgb->size() == outline.color.size()) {
						for (size_t i = 0; i < outline.color.size(); ++i) {
							if ((*rgb)[i].is_number()) outline.color[i] = (*rgb)[i].get<float>();
						}
					}
					postProcess.outlineStyles.push_back(std::move(outline));
				}
			}
			// 大きな整数でも先に範囲を絞ってから int に変換する。
			const auto blockSize = section->find("PixelBlockSize");
			if (blockSize != section->end() && blockSize->is_number_integer()) {
				postProcess.pixelBlockSize = static_cast<int>((std::clamp)(blockSize->get<double>(),
					static_cast<double>(ScenePostProcessSettings::minPixelBlockSize),
					static_cast<double>(ScenePostProcessSettings::maxPixelBlockSize)));
			}
			const auto color = section->find("FogColor");
			if (color != section->end() && color->is_array() && color->size() == postProcess.fogColor.size()) {
				for (size_t i = 0; i < postProcess.fogColor.size(); ++i) {
					if ((*color)[i].is_number()) postProcess.fogColor[i] = (*color)[i].get<float>();
				}
			}
			NormalizePostProcess(postProcess);
		}

		void SavePostProcess(nlohmann::json& json) const {
			auto settings = postProcess;
			NormalizePostProcess(settings);
			// 他の設定と同様に、保存時も既存ファイルの未知の項目を引き継ぐ。
			auto& section = json["PostProcess"];
			if (!section.is_object()) section = nlohmann::json::object();
			section.update({
				{ "VignetteEnabled", settings.vignetteEnabled },
				{ "VignetteIntensity", settings.vignetteIntensity },
				{ "VignetteStart", settings.vignetteStart },
				{ "BloomEnabled", settings.bloomEnabled },
				{ "BloomThreshold", settings.bloomThreshold },
				{ "BloomIntensity", settings.bloomIntensity },
				{ "BloomRadius", settings.bloomRadius },
				{ "FogEnabled", settings.fogEnabled },
				{ "FogStart", settings.fogStart },
				{ "FogRange", settings.fogRange },
				{ "FogColor", settings.fogColor },
				{ "PixelationEnabled", settings.pixelationEnabled },
				{ "PixelBlockSize", settings.pixelBlockSize },
				{ "OutlineEnabled", settings.outlineEnabled },
			});
			// 一覧を作り直し、エディターで削除したタグの設定を残さない。
			auto outlines = nlohmann::json::array();
			for (const auto& outline : settings.outlineStyles) {
				outlines.push_back({ { "Tag", outline.tag }, { "Color", outline.color }, { "Width", outline.width } });
			}
			section["OutlineStyles"] = std::move(outlines);
		}
	};
}
