#pragma once

#include "EngineDefines.h"
#include <cstdint>
#include <string>

namespace QFE::STG {
	/// @brief 遭遇部屋で使う球と、プレイヤーの自動打ち返しを設定する。
	struct RicochetCombatComponent {
		bool enabled = true;
		float ballSpeed = 8.0f; ///< 球の移動速度。
		float ballRadius = 0.3f; ///< 球の見た目と当たり判定の半径。
		std::string ballCollisionGroup = "All"; ///< 生成する球の当たり判定グループ。
		float deformationDistance = 3.0f; ///< 打ち返した瞬間に向きと幅を更新できる距離。
		float deformationDuration = 0.2f; ///< 幅を広げる・戻す時間。0 以下なら即座に変形する。
		float returnDistance = 1.5f; ///< 着地時・着地後に球を打ち出せる水平距離。
		float landingDuration = 1.0f; ///< 命中から着地までの秒数。前半で上がり、後半で落ちる。
		float landingArcHeight = 2.5f; ///< 打ち上がりの始点と着地点のうち高い方から、最高点までの高さ。
		float hitSpeedMultiplier = 1.5f; ///< 打ち返し後の球の速度倍率。1 以下なら加速しない。
		float hitSpeedDuration = 1.0f; ///< 打ち返し後に加速する秒数。
		float returnSpeed = 10.0f; ///< 戦闘終了後に戻ってくる球の速度。
		float spinDuration = 0.4f; ///< 幅を広げて一回転する秒数。
		float knockbackSpeed = 8.0f; ///< 敵に触れたときの吹き飛び速度。
		float contactCooldown = 0.75f; ///< 同じ接触でダメージが連続しないための秒数。

		// 実行中だけ使用し、シーンには保存しない。
		float cooldownRemaining = 0.0f;
		float spinElapsed = 0.0f;
		float deformationProgress = 0.0f;
		float originalScaleX = 1.0f;
		float originalColliderX = 0.0f;
		float spinStartRotation = 0.0f;
		float spinDirection = 1.0f;
		// 初弾の変形中は、同じ遭遇の発射を待つ。
		uint32_t initialShotRoomId = UINT32_MAX;
		bool spinning = false;
		bool initialShotSpinning = false; ///< 初弾の回転が終わるまで体幅を保つ。
		bool preparing = false;
		bool deformed = false;
		bool hasBoxCollider = false;

		QFE_REFLECT_BEGIN(RicochetCombatComponent)
			// 旧シーンの球は、明示的なグループを選ぶまで旧マスクの動作を維持する。
			if (ar.IsLoading() && !ar.HasField("ballCollisionGroup")) ballCollisionGroup.clear();
			QFE_REFLECT_MEMBER(enabled)
			QFE_REFLECT_MEMBER(ballSpeed)
			QFE_REFLECT_MEMBER(ballRadius)
			QFE_REFLECT_MEMBER(ballCollisionGroup)
			QFE_REFLECT_MEMBER(deformationDistance)
			QFE_REFLECT_MEMBER(deformationDuration)
			QFE_REFLECT_MEMBER(returnDistance)
			QFE_REFLECT_MEMBER(landingDuration)
			QFE_REFLECT_MEMBER(landingArcHeight)
			QFE_REFLECT_MEMBER(hitSpeedMultiplier)
			QFE_REFLECT_MEMBER(hitSpeedDuration)
			QFE_REFLECT_MEMBER(returnSpeed)
			QFE_REFLECT_MEMBER(spinDuration)
			QFE_REFLECT_MEMBER(knockbackSpeed)
			QFE_REFLECT_MEMBER(contactCooldown)
		QFE_REFLECT_END()
	};

	enum class RicochetBallPhase { Flying, Landing, Grounded };

	/// @brief 実行時に生成される球の状態。移動・寿命は専用処理が管理する。
	struct RicochetBallComponent {
		uint32_t ownerId = UINT32_MAX;
		uint32_t roomId = UINT32_MAX;
		QFE::MATH::Vector3 direction{ 0.0f, 0.0f, 1.0f };
		RicochetBallPhase phase = RicochetBallPhase::Flying;
		// 敵に当たった瞬間の位置と、確定した着地点を保存する。
		QFE::MATH::Vector3 landingStart{};
		QFE::MATH::Vector3 landingPosition{};
		float landingElapsed = 0.0f;
		bool empowered = false; ///< 着地で打ち返した球の、次の敵への命中を強化する。
		uint32_t landingSequence = 0; ///< 同じ球の次の落下と目印を区別する。
		float hitSpeedRemaining = 0.0f; ///< 加速中の残り時間。シーンには保存しない。
		QFE_REFLECT_BEGIN(RicochetBallComponent)
			(void)ar; // 球の状態は実行時だけ使う。
		QFE_REFLECT_END()
	};

	/// @brief 目印を表示している球と落下を記録し、球が消えた場合も目印を片付ける。
	struct RicochetLandingMarkerComponent {
		uint32_t ballId = UINT32_MAX;
		uint32_t landingSequence = 0;

		QFE_REFLECT_BEGIN(RicochetLandingMarkerComponent)
			(void)ar; // ランタイムで生成する目印の所有関係は保存しない。
		QFE_REFLECT_END()
	};
}
