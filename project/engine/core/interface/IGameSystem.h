#pragma once

namespace QFE {
	class StaticComponentRegistry;

	// ゲーム固有の処理をエンジンや実行アプリから呼び出すための共通インターフェース。
	class IGameSystem {
	public:
		virtual ~IGameSystem() = default;

		// エンジン標準の型を登録した後、シーンを読み込む前に固有の型を登録する。
		virtual bool RegisterGameComponents(StaticComponentRegistry& registry) = 0;
		// 実行側が選んだ更新対象に対し、ゲーム固有のシステムを進める。
		virtual void UpdateGame(float deltaTime) = 0;
		// 共通の描画処理が参照するゲーム固有の表示を準備する。
		virtual void PreDraw() = 0;
	};
}
