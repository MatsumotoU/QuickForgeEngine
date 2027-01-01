# シーン描画順の共通化

- ブランチ `feat/gameplay`
- 作業開始時 HEAD `501576ed0c330a7ae297e9b25bba8dec624e84b3`
- 依頼　SceneRenderingComponent を Components に移し BuildSceneDrawOrder を RenderingFramework に移す
- `project/engine/components` に型を移して QFE::SCENE に統一し 一括ヘッダーとエンジン標準登録に追加した　既存のシーンデータの型名と sceneName は維持した
- `RenderingFramework.h` と `windows/RenderingFramework.cpp` に描画順の構築を移した　シーン管理が未設定なら空を返し 無効な参照を探索経路に残さないようにした
- 両側の CMake と MechaDungeon の登録処理および GameSceneManager の呼び出しを更新し 旧 SceneComponentSystems の宣言と実装を削除した
- VS 2026 x64 RelWithDebInfo の全体ビルドと CTest 全7件に成功　追加の一時テストでエンジン単独登録とゲーム登録の併用および共有参照と循環と未解決参照を含む描画順を確認した
