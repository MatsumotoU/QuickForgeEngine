# Asset Browser の種類別表示

- ブランチ `feat/gameplay`
- 開始時 HEAD `bdb23d62fd4bb99478690caf72bc9a4f42e06f8a`
- 依頼は旧版のアセット表示を復元し 種類ごとに分けること
- `project/editor/window/AssetBrowser.cpp` でフォルダ構成に依存しない6種類の折りたたみ一覧を実装し 件数表示と再探索とシーンのダブルクリックを復元
- `project/editor/SceneDataEditor.h` と `project/editor/SceneDataEditor.cpp` で一覧の選択とブラシを分離し シーンを開く際は既存の未保存確認を共有
- `project/editor/window/SceneViewer.cpp` でホイールによるブラシ変更を一覧に反映
- ビルドと実機確認は未実施
