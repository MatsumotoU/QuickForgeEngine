#pragma once

#include "EngineDefines.h"
#include <cstdint>
#include <string>

namespace QFE::STG {
	/// @brief 戦闘中の敵が指定した弾を一定間隔で発射する。
	struct EnemyAttackComponent {
		bool enabled = true;
		float shotInterval = 2.0f; ///< 発射間隔（秒）。
		std::string bulletAsset = "entities/EnemyBullet.entity";
		float shotTimer = 0.0f; ///< 実行時状態。シーンには保存しない。
		QFE_REFLECT_BEGIN(EnemyAttackComponent)
			QFE_REFLECT_MEMBER(enabled)
			QFE_REFLECT_MEMBER(shotInterval)
			QFE_REFLECT_MEMBER(bulletAsset)
		QFE_REFLECT_END()
	};

	/// @brief 敵弾自体に速度・寿命・攻撃力を持たせる。
	struct EnemyBulletComponent {
		float speed = 5.0f;
		float lifetime = 8.0f;
		uint32_t attackPower = 1;
		// 発射した敵と飛行方向は生成時に設定し、アセットには保存しない。
		uint32_t ownerId = UINT32_MAX;
		QFE::MATH::Vector3 direction{ 0.0f, 0.0f, 1.0f };
		float elapsed = 0.0f;
		// 発射元が先に倒れた場合も、最後に見えていた姿を死亡画面で示せるようにする。
		bool hasAttackerSnapshot = false;
		QFE::MATH::EulerTransform attackerTransform;
		std::string attackerModel;
		std::string attackerTexture;
		QFE_REFLECT_BEGIN(EnemyBulletComponent)
			QFE_REFLECT_MEMBER(speed)
			QFE_REFLECT_MEMBER(lifetime)
			QFE_REFLECT_MEMBER(attackPower)
		QFE_REFLECT_END()
	};
}
