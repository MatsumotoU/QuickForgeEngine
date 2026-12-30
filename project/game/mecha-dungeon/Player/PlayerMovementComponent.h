#pragma once
namespace QFE::APPLICATION {
	/// @brief プレイヤーの移動
	struct PlayerMovementComponent {
		float speed;

		QFE_REFLECT_BEGIN(PlayerMovementComponent)
			QFE_REFLECT_MEMBER(speed)
		QFE_REFLECT_END()
	};
}
