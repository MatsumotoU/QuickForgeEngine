#include "MechaDungeon.h"

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int)
{
	try {
		// ゲームエンジンを生成,メインループを回し,終了する
		QFE::APPLICATION::MechaDungeon mechaDungeonGame(instance);
		mechaDungeonGame.SetUpGameEngine();
		mechaDungeonGame.GameLoop();
		mechaDungeonGame.Finalize();
		return 0;
	}
	catch (const std::runtime_error& e) {
		// ランタイムで落ちたとき用のログ出力
		QFE_LOG(e.what());
		return 1;
	}
}
