#pragma once

#include "EngineDefines.h"
#include <cstdint>
#include <string>

namespace QFE::SCENE {
	/// @brief 死亡時に色を変える対象をゲームと描画の間で共有する。
	struct DeathScreenComponent {
		bool enabled = true;
		// 実時間で演出を進めるため、ゲームの時間倍率を下げても必ず終了する。
		float duration = 2.5f;
		// 短い被弾モーションも最初からスローで見えるようにする。
		float initialTimeScale = 0.25f;
		float minimumTimeScale = 0.1f;
		// 視野角はエディターで分かりやすい度数で指定し、復帰時間は実秒とする。
		float hitFovDegrees = 30.0f;
		float fovRecoveryDuration = 1.0f;
		std::string titleScene = "TitleScene.scene";
		// 実行中のエンティティ ID はシーンへ保存せず、シーン読み込み時に初期化する。
		bool active = false;
		float elapsed = 0.0f;
		bool transitionFailed = false;
		uint32_t playerId = UINT32_MAX;
		uint32_t causeId = UINT32_MAX;
		uint32_t attackerId = UINT32_MAX;
		QFE_REFLECT_BEGIN(DeathScreenComponent)
			QFE_REFLECT_MEMBER(enabled)
			QFE_REFLECT_MEMBER(duration)
			QFE_REFLECT_MEMBER(initialTimeScale)
			QFE_REFLECT_MEMBER(minimumTimeScale)
			QFE_REFLECT_MEMBER(hitFovDegrees)
			QFE_REFLECT_MEMBER(fovRecoveryDuration)
			QFE_REFLECT_MEMBER(titleScene)
		QFE_REFLECT_END()
	};
}
