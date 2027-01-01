#pragma once
#include "core/EngineDefines.h"
#include <string>

namespace QFE::SCENE {
	/// @brief 自身を原点として共有シーンの3Dモデルを親の描画環境に配置する
	struct SubSceneComponent {
		/// @brief 配置ごとにインスタンスを所有せず共通の参照名だけを保存する
		std::string sceneName;
		/// @brief 非表示のときは入れ子の描画も省略する
		bool visible = true;

		QFE_REFLECT_BEGIN(SubSceneComponent)
			QFE_REFLECT_MEMBER(sceneName)
			QFE_REFLECT_MEMBER(visible)
		QFE_REFLECT_END()
	};
}
