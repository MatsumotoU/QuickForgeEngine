#pragma once
#include "framework/application/IQuickForgeEngine.h"

namespace QFE::FRAMEWORK {
	/// @brief シーンのメインカメラと走査順で最後の平行光を使ってモデルを描画する。
	/// @details 各設定がない場合は呼び出し前の設定を維持する。描画先のクリアや画面への提示は行わない。
	/// @param depth 奥行きを判定する場合は、描画先と同じサイズの深度バッファを渡す。
	void DrawScene(
		QFE::FRAMEWORK::IQuickForgeEngine* engine,
		QFE::SCENE::SceneHandle targetScene,
		QFE::GRAPHIC::RenderTargetHandle renderTarget = QFE::GRAPHIC::RenderTargetHandle::SwapChain,
		QFE::GRAPHIC::DepthStencilHandle depth = QFE::GRAPHIC::DepthStencilHandle::Invalid);
}
