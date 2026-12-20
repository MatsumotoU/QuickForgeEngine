#pragma once
#include <string>
#include <vector>

#include "framework/application/QuickForgeEngineConfig.h"
#include "core/timer/FPSCounter.h"
#include "core/graphic/GraphicEngineHandlers.h"
#include "core/ecs/component/StaticComponentRegistry.h"
#include "core/graphic/IGraphicEngine.h"
#include "core/window/IGameWindowManager.h"
#include "core/gui/IGuiManager.h"
#include "core/input/InputInterface.h"
#include "core/scene/ISceneManager.h"
#include "core/asset/model/IModelLoader.h"

namespace QFE::FRAMEWORK {
	class QuickForgeEngineConfig;

	/// @brief アプリケーションと組み込み処理がOS固有の実装に依存せずエンジンを利用するための窓口.各機能の寿命管理,実行順を担保する
	class IQuickForgeEngine {
	public:
		virtual ~IQuickForgeEngine() = default;

		// * 呼び出し順や呼び出す回数が決まっている関数 * //
		/// @brief 渡された設定でエンジンを初期化する。
		virtual void SetUp(const QuickForgeEngineConfig& config) = 0;
		/// @brief シーンの初期化に使うコンポーネント定義を SetUp 前に登録する。
		virtual void RegistComponentRegistry(const StaticComponentRegistry& registry) = 0;
		virtual void Finalize() = 0;
		/// @brief ウィンドウの終了を受け付けたら false を返す。
		virtual bool ProcessWindowMessages() = 0;
		virtual void StartFrame() = 0;
		/// @brief 描画命令は PreDraw と PostDraw の間に発行する。
		virtual void PreDraw() = 0;
		virtual void PostDraw() = 0;
		virtual void EndFrame() = 0;

		// * 取得系関数 * //
		/// @brief 1フレームの時間を取得します
		virtual const float GetDeltaTime() const = 0;
		/// @brief 平均のFPSを取得します
		virtual const float GetAverageFps() const = 0;
		// @brief 読み込み済みのアセットを名前で検索し,見つからない場合はInvalid.
		virtual const QFE::GRAPHIC::TextureHandle GetImage(const std::string& imageName) const = 0;
		/// @brief 空の描画に使うキューブマップを取得する.未登録ならInvalid.
		virtual const QFE::GRAPHIC::TextureHandle GetSkyBoxImage(const std::string& imageName) const = 0;
		/// @brief メッシュを取得する.未登録ならInvalid.
		virtual const QFE::GRAPHIC::MeshHandle GetMesh(const std::string& meshName) const = 0;
		/// @brief シーンデータを取得する
		virtual const QFE::SCENE::SceneDataHandle GetSceneData(const std::string& sceneName) const = 0;
		/// @brief GetImage で取得できる通常画像のファイル名を名前順に返す
		virtual std::vector<std::string> GetImageAssetsFileNames() const = 0;
		/// @brief GetMesh で取得できる組み込み形状と分割後のメッシュの登録名を名前順に返す
		virtual std::vector<std::string> GetMeshAssetsFileNames() const = 0;
		/// @brief GetSkyBoxImage で取得できるキューブマップのファイル名を名前順に返す
		virtual std::vector<std::string> GetSkyBoxImageAssetsFileNames() const = 0;

		// * ロード関数 * //
		/// @brief あるディレクトリの下にあるすべてのアセットをキャッシュ更新読み込みします
		virtual void ForceLoadAssets(const std::filesystem::path& rootPath) = 0;

		// * 各インターフェースデバッグ用 * //
		// インターフェースを取得する
		virtual QFE::GRAPHIC::IGraphicEngine* GetGraphicInterface() = 0;
		virtual QFE::GUI::IGuiManager* GetGuiInterface() = 0;
		virtual QFE::INPUT::InputInterface* GetInputInterface() = 0;
		virtual QFE::SCENE::ISceneManager* GetSceneInterface() = 0;
	};
}
