#pragma once
#include "framework/application/IQuickForgeEngine.h"
#include "core/graphic/data/CameraData.h"
#include "core/memory/FramePool.h"
#include "core/memory/MoveToTopStack.h"
#include <string>
#include <unordered_map>

namespace QFE::FRAMEWORK {
	/// @brief 参照先から順に取り出せる描画順を構築する
	/// @details 有効な最終シーンは最後に取り出す 未解決の参照と循環する経路はスキップする
	MoveToTopStack<SCENE::SceneInstanceHandle> BuildSceneDrawOrder(
		IQuickForgeEngine& engine, SCENE::SceneInstanceHandle finalDrawSceneHandle,
		const std::unordered_map<std::string, SCENE::SceneInstanceHandle>& sceneInstanceMap);

	/// @brief シーン間で共有する描画結果と描画用リソースを管理する
	class SceneDrawContext final {
	public:
		std::unordered_map<std::string, SCENE::SceneInstanceHandle> sceneInstanceMap;
		FramePool<GRAPHIC::RenderTargetHandle> offscreenPool;
		FramePool<GRAPHIC::DepthStencilHandle> depthPool;
		std::unordered_map<SCENE::SceneInstanceHandle, GRAPHIC::TextureHandle> renderedTextures;

		/// @brief 未登録の共有シーンを名前ごとに一度生成する
		/// @param includeTextures エディタでテクスチャ用シーンも参照先から解決する
		void RegisterSubScenes(SCENE::ISceneManager& scenes, SCENE::SceneInstanceHandle root, bool includeTextures = false);

		/// @brief シーン登録と確保済みバッファを維持して前フレームの参照を破棄する
		void ResetFrame() {
			renderedTextures.clear();
			offscreenPool.ResetFrame();
			depthPool.ResetFrame();
		}
	};

	/// @brief 最終シーンを除く参照先を描画し 複数のビューから利用できるようにする
	/// @param drawOrder BuildSceneDrawOrder で取得した最終シーンを含む描画順
	/// @param finalTarget 読み書きの競合を避けるために除外する描画先
	void DrawSceneTextures(IQuickForgeEngine& engine, SceneDrawContext& context,
		MoveToTopStack<SCENE::SceneInstanceHandle> drawOrder,
		GRAPHIC::RenderTargetHandle finalTarget = GRAPHIC::RenderTargetHandle::Invalid);

	/// @brief 現在の描画先とカメラおよびライトを使ってモデルを描画する
	void DrawModels(IQuickForgeEngine& engine, const EntityManager& entities, const SceneDrawContext* context = nullptr);
	/// @brief 表示対象のスプライトを drawOrder の昇順で重ねる
	void DrawSprites(IQuickForgeEngine& engine, const EntityManager& entities, const SceneDrawContext* context = nullptr);

	/// @brief メインカメラと最後の平行光を設定し モデルと空の上にスプライトを重ねる
	/// @param context 既存の描画先と深度を維持したまま共有モデルを展開するための参照表
	/// @details カメラと平行光は未指定なら維持する。環境反射は最後の SkyBoxComponent を使い、非表示・未指定なら解除する。
	/// @param depth 奥行きを判定する場合は、描画先と同じサイズの深度バッファを渡す。
	void DrawScene(
		QFE::FRAMEWORK::IQuickForgeEngine* engine,
		QFE::SCENE::SceneInstanceHandle targetScene,
		QFE::GRAPHIC::RenderTargetHandle renderTarget = QFE::GRAPHIC::RenderTargetHandle::SwapChain,
		QFE::GRAPHIC::DepthStencilHandle depth = QFE::GRAPHIC::DepthStencilHandle::Invalid,
		const SceneDrawContext* context = nullptr);

	/// @brief シーンのメインカメラを変更せず 指定した視点で共有モデルも描画する
	/// @param camera シーンに登録せずに使用できるカメラの姿勢と投影条件。
	void DrawScene(
		IQuickForgeEngine* engine,
		SCENE::SceneInstanceHandle targetScene,
		const MATH::CameraData& camera,
		GRAPHIC::RenderTargetHandle renderTarget = GRAPHIC::RenderTargetHandle::SwapChain,
		GRAPHIC::DepthStencilHandle depth = GRAPHIC::DepthStencilHandle::Invalid,
		const SceneDrawContext* context = nullptr);

	/// @brief 依存するシーンを含めて描画する
	/// @param context フレーム開始時に ResetFrame を呼んだ描画用リソース
	void DrawScene(
		IQuickForgeEngine* engine,
		SCENE::SceneInstanceHandle targetScene,
		SceneDrawContext& context,
		GRAPHIC::RenderTargetHandle renderTarget = GRAPHIC::RenderTargetHandle::SwapChain);

	/// @brief シーンの描画結果を保持するオフスクリーンを生成する
	GRAPHIC::RenderTargetHandle CreateOffscreen(IQuickForgeEngine* engine, uint32_t width, uint32_t height);
	/// @brief 深度値バッファを生成します
	GRAPHIC::DepthStencilHandle CreateDepth(IQuickForgeEngine* engine,uint32_t width,uint32_t height);
}
