#pragma once
#include <vector>

namespace QFE { class EntityManager; class StaticComponentRegistry; }
namespace QFE::FRAMEWORK { struct RoomRegion; class WindowsQuickForgeEngineSystems; class WindowsEngineResources; }

namespace QFE::GAME {
	// エディターと実行画面が同じゲームコンポーネントを登録する。
	bool RegisterGameComponents(QFE::StaticComponentRegistry& registry);
	// ゲームの部屋設定から、共通の範囲表示とカメラ切り替えに使う情報を取り出す。
	std::vector<FRAMEWORK::RoomRegion> CollectRoomRegions(const EntityManager& entities);
	// エンジン共通の更新に加えて、シーンごとにシューティングゲーム固有の処理を呼び出す。
	void UpdateGame(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		QFE::FRAMEWORK::WindowsEngineResources& resources, float deltaTime);
	// 描画前に、落下中の球に対応する目印をシーンへ追加・削除する。
	void UpdateRicochetLandingMarkers(FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
		const FRAMEWORK::WindowsEngineResources& resources);
}
