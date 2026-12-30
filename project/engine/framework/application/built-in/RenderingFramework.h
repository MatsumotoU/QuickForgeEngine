#pragma once
#include "framework/application/IQuickForgeEngine.h"
#include "core/graphic/data/CameraData.h"

namespace QFE::FRAMEWORK {
	/// @brief 現在の描画先、カメラ、ライトを使ってモデルだけを描画する。
	void DrawModels(IQuickForgeEngine& engine, const EntityManager& entities);
	/// @brief 現在の描画先に表示対象のスプライトを drawOrder の昇順で重ねる。
	void DrawSprites(IQuickForgeEngine& engine, const EntityManager& entities);

	/// @brief メインカメラと最後の平行光を設定し、モデルと空の上にスプライトを重ねる。
	/// @details カメラと平行光は未指定なら維持する。環境反射は最後の SkyBoxComponent を使い、非表示・未指定なら解除する。
	/// @param depth 奥行きを判定する場合は、描画先と同じサイズの深度バッファを渡す。
	void DrawScene(
		QFE::FRAMEWORK::IQuickForgeEngine* engine,
		QFE::SCENE::SceneInstanceHandle targetScene,
		QFE::GRAPHIC::RenderTargetHandle renderTarget = QFE::GRAPHIC::RenderTargetHandle::SwapChain,
		QFE::GRAPHIC::DepthStencilHandle depth = QFE::GRAPHIC::DepthStencilHandle::Invalid);

	/// @brief シーンのメインカメラを変更せず、指定した視点でモデルとスプライトを描画する。
	/// @param camera シーンに登録せずに使用できるカメラの姿勢と投影条件。
	void DrawScene(
		IQuickForgeEngine* engine,
		SCENE::SceneInstanceHandle targetScene,
		const MATH::CameraData& camera,
		GRAPHIC::RenderTargetHandle renderTarget = GRAPHIC::RenderTargetHandle::SwapChain,
		GRAPHIC::DepthStencilHandle depth = GRAPHIC::DepthStencilHandle::Invalid);

	/// @brief 深度値バッファを生成します
	GRAPHIC::DepthStencilHandle CreateDepth(IQuickForgeEngine* engine,uint32_t width,uint32_t height);
}
