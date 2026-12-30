#include "MechaDungeonComponentRegister.h"
#include "Player/PlayerMovementComponent.h"

const std::function<bool(QFE::StaticComponentRegistry&)> QFE::APPLICATION::CreateRegistFunction() {
	std::function<bool(QFE::StaticComponentRegistry&)> result;
	// 登録開始地点
	result = [](QFE::StaticComponentRegistry& regist) {
		// 成功判定を一気に取るためAND演算で登録
		return
			regist.Regist<PlayerMovementComponent>();
		};
	// 返品
	return result;
}