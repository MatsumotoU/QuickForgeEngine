#pragma once
#include "EngineDefines.h"
#include "ecs/component/EntityReference.h"
#include "math/vector/Vector3.h"
#include <string>

namespace QFE::STG {
	/// 宝箱の開閉とアイテム排出を設定する。位置・速度は宝箱のローカル座標。
	struct TreasureChestComponent {
		bool enabled = true;
		QFE::EntityReference lid;
		float openDistance = 2.0f;
		float openDuration = 0.5f;
		float lidOpenAngle = 1.57f; // X 軸まわりの増分（ラジアン）。
		std::string itemAsset = "entities/HealthItem.entity";
		// 操作案内が必要な宝箱だけ、開ききったときに表示する画像を指定する。
		std::string openHintImage;
		float hintSecondsLeft = 0.0f; // 実行中のみ保持する。
		QFE::MATH::Vector3 spawnOffset{ 0.0f, 0.8f, 0.0f };
		QFE::MATH::Vector3 launchVelocity{ 0.0f, 3.5f, -1.5f };
		float gravity = 9.8f;
		float floorOffset = -0.5f; // 宝箱の中心から見た床の高さ。
		// 保存しない実行中の状態。
		bool opening = false;
		bool opened = false;
		bool lidCaptured = false;
		float elapsed = 0.0f;
		float closedLidAngle = 0.0f;
		QFE_REFLECT_BEGIN(TreasureChestComponent)
			QFE_REFLECT_MEMBER(enabled)
			QFE_REFLECT_MEMBER(lid)
			QFE_REFLECT_MEMBER(openDistance)
			QFE_REFLECT_MEMBER(openDuration)
			QFE_REFLECT_MEMBER(lidOpenAngle)
			QFE_REFLECT_MEMBER(itemAsset)
			QFE_REFLECT_MEMBER(openHintImage)
			QFE_REFLECT_MEMBER(spawnOffset)
			QFE_REFLECT_MEMBER(launchVelocity)
			QFE_REFLECT_MEMBER(gravity)
			QFE_REFLECT_MEMBER(floorOffset)
		QFE_REFLECT_END()
	};
}
