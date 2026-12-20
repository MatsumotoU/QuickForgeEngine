# Hierarchy と Inspector の旧操作を復元

- ブランチ `feat/gameplay`
- 開始時 HEAD `bdb23d62fd4bb99478690caf72bc9a4f42e06f8a`
- 依頼　旧 Hierarchy と Inspector の操作を現行エディタに移植する
- `window/Hierarchy.cpp`　右クリックでの作成とコピーと削除 Ctrl 複数選択 グループ化とドラッグ移動 ダブルクリックでのフォーカス 選択範囲の .entity 保存と置換を復元
- `window/Inspector.cpp` と `inspector/ImGuiArchive.*`　旧版の型別編集と下部の追加削除ボタンを復元 イベントや衝突処理および弾の発射設定も編集可能にした
- `SceneDataEditor.*` と `window/SceneViewer.cpp`　選択を同期し 複数選択時は先頭 ID を表示してギズモを無効にする
- `window/AssetBrowser.cpp` と `inspector/InspectorOptions.h`　プロジェクト設定から候補だけを読み込む GLB は JSON 部分からクリップ候補を取得し モデルローダーを直接生成しない 置換時は元の ID と UUID と姿勢とグループを維持する
- エンティティ保存は ImGui のファイル名入力を使用し 現在のアセットルート下の entities に保存 旧 OS ダイアログは復活させていない
- `CMakeLists.txt`　Inspector のファイルを再登録 Game 側の依存は ShootingComponents のみ
- 差分と CMake の対象14ファイルを確認 ビルドと動作確認は未実施
- 確認時点で `WindowsQuickForgeEngine.h` の GetSkyBoxImageAssetsFileNames に const がなく IQuickForgeEngine と不一致 一覧取得3関数の実装も作業途中のため今回は触れていない 宣言の const を揃えて各関数で一覧を返す必要がある
