#pragma once

#include <cstdint>
#include <vector>

namespace QFE { class EntityManager; class StaticComponentRegistry; }
namespace QFE::SCENE { class SceneManager; }
namespace QFE::FRAMEWORK {
	class WindowsQuickForgeEngineSystems;
	class WindowsEngineResources;
	struct RoomRegion;
}

namespace QFE::GAMESYSTEM {
	/// @brief 入室時や既存プレイヤー設定による操作禁止を調べる。
	bool HasGameSpecificInputLock(QFE::EntityManager& entityManager);

	/// @brief ゲーム固有の操作禁止を各シーンの黒帯コンポーネントへ反映する。
	void UpdateCinematicInputLocks(QFE::SCENE::SceneManager& sceneManager);

	/// @brief 部屋への入室と敵の消滅に応じて扉を開閉する。
	bool EncounterRoomSystem(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);

	// 入室演出中のプレイヤーへの操作を抑止する。
	bool IsEncounterPlayerInputLocked(EntityManager& entities, uint32_t id);

	// 入室演出が終わるまで、この部屋の敵の移動や攻撃を止める。
	bool IsEncounterEnemyWaiting(EntityManager& entities, uint32_t id);
}

namespace QFE::GAME {
	// 旧シーンのカメラ部屋・戦闘部屋の設定も共通の部屋へ移行する。
	bool RegisterRoomComponent(StaticComponentRegistry& registry);
	// 共通の範囲表示とカメラ切り替えに使う情報を取り出す。
	std::vector<FRAMEWORK::RoomRegion> CollectRoomRegions(const EntityManager& entities);
}
