#pragma once
#include "WindowsQuickForgeEngineSystems.h"
#include "framework/audio/AudioFrameWork.h"
#include "WindowsEngineResources.h"


#include <string>
#include <filesystem>
#include <unordered_map>
#include <map>
#include <vector>

namespace QFE::ASSET {
	struct ModelData;
}

namespace QFE::GRAPHIC {
	enum class DirectXResourceHandle : uint32_t;
	enum class BLASHandle : uint32_t;
}

namespace QFE {
	class EntityManager;
	class IGameSystem;
}

/// @file WindowsEngineFramework.h
/// @brief Windowsアプリケーション用のQuickForgeエンジンフレームワークを提供するヘッダーファイル。
namespace QFE::FRAMEWORK {
	/// @brief 実行ファイルのパスを返す。取得できない場合は空パス。
	std::filesystem::path GetApplicationExecutablePath();
	/// @brief プログラム名を含むコマンドライン引数を順番に返す。取得失敗時は空。
	std::vector<std::wstring> GetApplicationArguments();

	struct RoomRegion;
	// 部屋を使うゲームが、共通の更新と描画にカメラの範囲を渡す。
	using RoomRegionProvider = std::vector<RoomRegion> (*)(const EntityManager&);

	/// @brief Windowsアプリケーション用のQuickForgeエンジンシステムを作成する関数。
	bool CreateWindowsQuickForgeEngineSystems(
		HINSTANCE hInstance,
		const std::string& mainWindowName,
		uint32_t mainWindowWidth,
		uint32_t mainWindowHeight,
		WindowsQuickForgeEngineSystems& outSystems,
		IGameSystem* gameSystem = nullptr, uint32_t meshCapacity = 512);

	/// @brief 入力とフレーム計測を開始する。
	bool BeginWindowsEngineFrame(WindowsQuickForgeEngineSystems& systems);
	/// @brief 現在のシーンのエンジン共通イベント・生成・アニメーション・遷移を更新する。
	void UpdateWindowsSceneSystems(WindowsQuickForgeEngineSystems& systems, WindowsEngineResources& resources, float deltaTime,
		RoomRegionProvider collectRoomRegions = nullptr);
	/// ムービーの時刻を進め、スキップ時も予定された処理を順に実行する。
	void UpdateMovieComponents(WindowsQuickForgeEngineSystems& systems, WindowsEngineResources& resources, float deltaTime);
	/// @brief シーン、入力、描画、フレーム計測の終了処理を行う。
	void EndWindowsEngineFrame(WindowsQuickForgeEngineSystems& systems);
	/// @brief 各エンジンシステムを依存関係の逆順で終了する。
	void ShutdownWindowsQuickForgeEngineSystems(WindowsQuickForgeEngineSystems& systems);
	/// @brief Windowsアプリケーション用のQuickForgeエンジンを初期化する関数。
	void EngineInitialize(WindowsQuickForgeEngineSystems& systems, WindowsEngineResources& resources);
	/// @brief 初期化済みのモデル用シェーダーペアに描画設定を組み合わせ、DrawModel で使う PSO を返す。
	[[nodiscard]] PSOHandle CreateModelPSO(WindowsQuickForgeEngineSystems& systems, WindowsEngineResources& resources,
		ShaderPairHandle shaderPair, ModelRasterizer rasterizer = ModelRasterizer::Solid);
	/// @brief Windowsアプリケーション用のQuickForgeエンジンの描画前処理を行う関数。
	void EnginePreDraw(WindowsQuickForgeEngineSystems& systems, WindowsEngineResources& resources,
		RoomRegionProvider collectRoomRegions = nullptr);
	/// @brief Windowsアプリケーション用のQuickForgeエンジンの描画後処理を行う関数。
	void EnginePostDraw(WindowsQuickForgeEngineSystems& systems, WindowsEngineResources& resources);


	/// @brief 指定したテクスチャを読み込み、描画に使うリソースハンドルを保存する。
	bool LoadTexture(
		WindowsQuickForgeEngineSystems& systems,
		const std::string& textureDir, const std::string& textureName,
		std::map<std::string, TextureHandle>& textureHandles);
}
