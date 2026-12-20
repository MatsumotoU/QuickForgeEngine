# シーンデータエディタの CMake 登録

- ブランチ `feat/gameplay`
- 開始時 HEAD `bdb23d62fd4bb99478690caf72bc9a4f42e06f8a`
- 依頼　ゲームエディタをシーンデータエディタに改名し エディタ内のプログラムを CMake に含める
- ルートと `project/editor/CMakeLists.txt` に `SceneDataEditor` を追加し 編集画面とコマンドの全ソースおよび起動時に必要なゲーム実装を登録
- クラス名とファイル名を変更し 起動処理とウィンドウ名およびプロジェクト選択時の EXE パスを統一
- `SelectProject.ps1` は設定ファイルがない初回でも選択結果を保存できるよう変更
- 旧 `WindowsEngineFramework.h` などが現行ツリーに存在しないため 既定ビルドからは除外した 起動には現行 Framework への移行が必要
- 依頼に従いビルド確認は未実施
