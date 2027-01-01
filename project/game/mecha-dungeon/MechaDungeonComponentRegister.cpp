#include "MechaDungeonComponentRegister.h"
#include "Player/PlayerMovementComponent.h"
#include "physics/RigitBodyComponent.h"
#include "camera/BlurryComponent.h"
#include "camera/CameraLocaterComponent.h"
#include "camera/CameraMovementComponent.h"

const std::function<bool(QFE::StaticComponentRegistry&)> QFE::APPLICATION::CreateRegistFunction() {
	std::function<bool(QFE::StaticComponentRegistry&)> result;
	// 登録開始地点
	result = [](QFE::StaticComponentRegistry& regist) {
		// エディタとゲームで同じ型を復元できるように登録を共有する
		return
			regist.Regist<PlayerMovementComponent>() &&
			regist.Regist<RigitBodyComponent>() &&
			regist.Regist<BlurryComponent>() &&
			regist.Regist<CameraLocaterComponent>() &&
			regist.Regist<CameraMovementComponent>();
		};
	return result;
}
