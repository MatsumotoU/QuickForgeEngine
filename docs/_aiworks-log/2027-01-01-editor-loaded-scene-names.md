# 読み込み済みシーンの選択

- ブランチ `feat/gameplay`
- 作業開始時 HEAD `501576ed0c330a7ae297e9b25bba8dec624e84b3`
- 依頼　SceneRenderingComponent のシーン名を読み込み済みアセットから選択する
- `project/editor/window/AssetBrowser.cpp` と `project/editor/inspector/InspectorOptions.h` でブラウザ内のシーンをキャッシュと照合し 同名をまとめた候補を既存の相対パス一覧と分けて管理する
- `project/editor/inspector/ImGuiArchive.cpp` で列挙型への依存を外し 拡張子付きのファイル名を保存する　既存値は再選択まで維持する
- VS 2026 x64 RelWithDebInfo の SceneDataEditor ビルド成功　実アセット2件をロードした ImGui 入力テストで MainScene.scene の選択と JSON の保存および復元を確認した
