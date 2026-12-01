#pragma once

#include "EngineDefines.h"
#include "ecs/component/EntityReference.h"

#include <cstdint>
#include <string>
#include <vector>

namespace QFE::STG {
	/// 部屋の扉は閉じた位置に配置し、開くときだけ指定量を加算する。
	struct EncounterRoomDoor {
		QFE::EntityReference entity;
		QFE::MATH::Vector3 openOffset{ 0.0f, 4.0f, 0.0f };
		static std::string GetTypeName() { return "EncounterRoomDoor"; }
		void Reflect(QFE::Archive& ar) { ar.Process("entity", entity); ar.Process("openOffset", openOffset); }
	};

	struct EncounterRoomEnemy {
		QFE::EntityReference entity;
		static std::string GetTypeName() { return "EncounterRoomEnemy"; }
		void Reflect(QFE::Archive& ar) { ar.Process("entity", entity); }
	};

	/// 生成位置は部屋の中心からのワールド座標上の差分。
	struct EncounterRoomSpawn {
		std::string entityPath;
		QFE::MATH::Vector3 offset{ 0.0f, 0.0f, 0.0f };
		static std::string GetTypeName() { return "EncounterRoomSpawn"; }
		void Reflect(QFE::Archive& ar) { ar.Process("entityPath", entityPath); ar.Process("offset", offset); }
	};

	/// シューティングゲームの部屋ごとに、カメラの切り替えと戦闘を設定する。
	struct RoomComponent {
		std::string roomType = "Empty";
		// 部屋の中心からの半分の大きさ。カメラ切り替えと戦闘開始はこの境界を共有する。
		QFE::MATH::Vector3 halfExtents{ 10.0f, 100.0f, 10.0f };
		bool cameraEnabled = true;
		QFE::MATH::Vector3 cameraOffset{ 0.0f, 16.8f, -11.7f };
		bool encounterEnabled = true;
		QFE::EntityReference player;
		QFE::EntityReference clearMovie; ///< ボス部屋の全滅時に再生を要求する同一シーンのムービー。
		// 落下範囲の中心は部屋からのワールド軸上の差分。Y は床の高さを指定する。
		QFE::MATH::Vector3 ballLandingOffset{ 0.0f, 0.0f, 0.0f };
		QFE::MATH::Vector2 ballLandingHalfExtents{ 3.0f, 3.0f }; ///< 落下範囲の X・Z 方向の半分の大きさ。
		float doorCloseDelay = 0.0f; ///< 入室してから扉が閉じ始めるまでの秒数。0 以下なら待たない。
		float doorCloseDuration = 0.5f; ///< 閉じるまでの秒数。0 以下なら即座に閉じる。
		float doorOpenDuration = 0.5f; ///< クリア後に開くまでの秒数。0 以下なら即座に開く。
		bool movePlayerOnEntry = false; ///< 入室後、戦闘開始前にプレイヤーを指定位置へ移動する。
		QFE::MATH::Vector3 playerEntryTargetOffset{ 0.0f, 0.0f, 0.0f }; ///< 部屋の中心からのワールド座標上の差分。
		float playerEntryMoveDuration = 1.0f; ///< 到着までの秒数。0 以下なら到着可能な位置まで即座に移動する。
		std::vector<EncounterRoomDoor> doors;
		std::vector<EncounterRoomEnemy> enemies;
		std::vector<EncounterRoomSpawn> spawns;

		// 実行時状態は保存しない。扉の閉位置は初期配置から取得する。
		bool initialized = false;
		bool started = false;
		bool cleared = false;
		bool spawnFailed = false;
		bool combatStarted = false;
		bool spawnAttempted = false;
		bool entryInputLocked = false;
		bool releaseEntryInputNextFrame = false;
		float doorCloseElapsed = 0.0f;
		float doorOpenElapsed = 0.0f;
		bool doorOpeningFinished = false;
		bool combatBallLaunched = false; ///< 遭遇ごとに球を一度だけ発射する。
		// 入室時の位置を基準に補間することで、移動距離が変わっても指定秒数で到着する。
		QFE::MATH::Vector3 playerEntryStartPosition{ 0.0f, 0.0f, 0.0f };
		QFE::MATH::Vector3 playerEntryTargetPosition{ 0.0f, 0.0f, 0.0f };
		float playerEntryElapsed = 0.0f;
		std::vector<uint32_t> doorIds;
		std::vector<QFE::MATH::Vector3> closedDoorPositions;
		std::vector<QFE::MATH::Vector3> openingDoorPositions; ///< 閉鎖途中でクリアしても現在位置から開く。
		std::vector<uint32_t> enemyIds;

		[[nodiscard]] bool IsEncounterEnabled() const {
			return encounterEnabled && (roomType == "Enemy" || roomType == "Boss");
		}

		QFE_REFLECT_BEGIN(RoomComponent)
			QFE_REFLECT_MEMBER(roomType)
			QFE_REFLECT_MEMBER(cameraEnabled)
			// 統合直後の保存データは、実際にカメラで使っていた範囲を部屋の範囲にする。
			if (ar.IsLoading() && !ar.HasField("halfExtents")) {
				if (cameraEnabled && ar.HasField("cameraHalfExtents")) {
					ar.Process("cameraHalfExtents", halfExtents);
				} else if (ar.HasField("encounterHalfExtents")) {
					ar.Process("encounterHalfExtents", halfExtents);
				}
			} else {
				QFE_REFLECT_MEMBER(halfExtents)
			}
			QFE_REFLECT_MEMBER(cameraOffset)
			QFE_REFLECT_MEMBER(encounterEnabled)
			QFE_REFLECT_MEMBER(player)
			QFE_REFLECT_MEMBER(clearMovie)
			QFE_REFLECT_MEMBER(ballLandingOffset)
			QFE_REFLECT_MEMBER(ballLandingHalfExtents)
			QFE_REFLECT_MEMBER(doorCloseDelay)
			QFE_REFLECT_MEMBER(doorCloseDuration)
			QFE_REFLECT_MEMBER(doorOpenDuration)
			QFE_REFLECT_MEMBER(movePlayerOnEntry)
			QFE_REFLECT_MEMBER(playerEntryTargetOffset)
			QFE_REFLECT_MEMBER(playerEntryMoveDuration)
			QFE_REFLECT_MEMBER(doors)
			QFE_REFLECT_MEMBER(enemies)
			QFE_REFLECT_MEMBER(spawns)
		QFE_REFLECT_END()
	};
}
