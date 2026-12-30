#pragma once
namespace QFE::APPLICATION {
	/// @brief プレイヤーの移動
	struct PlayerMovementComponent {
		float speed;
		float stoppingPower;

		QFE_REFLECT_BEGIN(PlayerMovementComponent)
			QFE_REFLECT_MEMBER(speed)
			QFE_REFLECT_MEMBER(stoppingPower)// 1.0ですぐに完全停止,0.0なら停止しようとしない
		QFE_REFLECT_END()
	};
}
