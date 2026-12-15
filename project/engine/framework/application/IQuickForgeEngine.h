#pragma once
#include <string>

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

		/// @brief 渡された設定でエンジンを初期化する。
		virtual void SetUp(const QuickForgeEngineConfig& config) = 0;
		/// @brief シーンの初期化に使うコンポーネント定義を SetUp 前に登録する。
		virtual void RegistComponentRegistry(const StaticComponentRegistry& registry) = 0;
		virtual void Finalize() = 0;

		/// @brief ウィンドウの終了を受け付けたら false を返す。
		virtual bool ProcessWindowMessages() = 0;
		virtual void StartFrame() = 0;
		// 描画命令は PreDraw と PostDraw の間に発行する。
		virtual void PreDraw() = 0;
		virtual void PostDraw() = 0;
		virtual void EndFrame() = 0;

		// インターフェースを取得する
		virtual QFE::GRAPHIC::IGraphicEngine* GetGraphicInterface() = 0;
		virtual QFE::GUI::IGuiManager* GetGuiInterface() = 0;
		virtual QFE::INPUT::InputInterface* GetInputInterface() = 0;
		virtual QFE::SCENE::ISceneManager* GetSceneInterface() = 0;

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
	};
}
