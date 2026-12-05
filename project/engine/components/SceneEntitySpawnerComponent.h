#pragma once
#include "EngineDefines.h"
#include <string>

namespace QFE::SCENE {
	/// シーン読み込み時に保存済みエンティティを配置する。
	struct SceneEntitySpawnerComponent {
		bool enabled = true;
		// assets からの相対パス。エディターとランタイムで同じ指定を使う。
		std::string entityAsset;
		bool attempted = false; // 実行時のみ。失敗時も毎フレーム繰り返さない。
		QFE_REFLECT_BEGIN(SceneEntitySpawnerComponent)
			QFE_REFLECT_MEMBER(enabled)
			QFE_REFLECT_MEMBER(entityAsset)
		QFE_REFLECT_END()
	};
}
