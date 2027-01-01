# シーンレンダリングの参照先選択

- ブランチ `feat/gameplay`
- 作業開始時 HEAD `501576ed0c330a7ae297e9b25bba8dec624e84b3`
- 依頼　エディタで SceneRenderingComponent のシーン名をドロップダウンから選択できるようにする
- `project/editor/inspector/ImGuiArchive.cpp` で sceneName の候補を SceneList から自動生成する　既存の選択 UI を使い 未選択への変更と候補外の保存値の保持に対応した
- `project/game/mecha-dungeon/MechaDungeonComponentRegister.cpp` でエディタとゲームの共通登録にコンポーネントを追加し 誤記のコメントを削除した
- VS 2026 x64 RelWithDebInfo で SceneDataEditor と MechaDungeon をビルドした　描画デバイスなしの ImGui 入力テストで GameScene の選択と JSON への保存および別エンティティへの復元を確認した
