#pragma once

#include "components/CollisionGroupSettings.h"
#include <cstdint>

namespace QFE { class EntityManager; }
namespace QFE::FRAMEWORK {
	class WindowsQuickForgeEngineSystems;
	class WindowsEngineResources;
}

namespace QFE::GAMESYSTEM {
	/// @brief ダメージを適用し、死亡した場合は原因と攻撃元を記録する。
	bool ApplyPlayerDamage(QFE::EntityManager& entities, uint32_t playerId, uint32_t damage,
		uint32_t causeId, uint32_t attackerId);

	/// @brief HP が 0 になったプレイヤーの死亡画面と最後の原因を記録する。
	void RecordPlayerDeath(QFE::EntityManager& entities, uint32_t playerId, uint32_t causeId, uint32_t attackerId);

	/// @brief 被弾演出を開始し、既に演出中なら元の見た目を保持して延長する。
	void TriggerDamageMotion(QFE::EntityManager& entities, uint32_t entityId);

	/// @brief 被弾演出を進め、終了後に元の見た目へ戻す。
	void UpdateDamageMotions(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems, float deltaTime);

	/// @brief 打ち返せそうな落下中の球へ向き、入力による向きの更新前に構える。
	void PrepareRicochetPlayers(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems, float deltaTime);

	/// @brief 遭遇時の球の発射・反射・打ち返しと、戦闘終了後の回収を更新する。
	void RicochetCombatSystem(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems, float deltaTime,
		const QFE::SCENE::CollisionGroupSettings& groups = {});

	/// @brief プレイヤーと敵の接触時にダメージと吹き飛ばしを適用する。
	void ApplyRicochetPlayerContact(QFE::EntityManager& entities, uint32_t playerId, uint32_t otherId);

	// 描画前に落下中の球に対応する目印をシーンへ反映する。
	void UpdateRicochetLandingMarkers(FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		const FRAMEWORK::WindowsEngineResources& resources);
}
