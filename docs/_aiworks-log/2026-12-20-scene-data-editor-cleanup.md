# シーンデータエディタの機能整理

- ブランチ `feat/gameplay`
- 開始時 HEAD `bdb23d62fd4bb99478690caf72bc9a4f42e06f8a`
- 依頼　ペイントを残して不要機能を削除し Game への依存を ShootingComponents に限定する エンジンは IQuickForgeEngine 経由で操作し 不足する命令を報告する
- `project/editor/main.cpp` と `CMakeLists.txt`　起動時に ShootingComponents を登録し 初期化済みエンジンを参照渡しする 直接リンクは ApplicationFramework と ShootingComponents と ImGui に限定
- `SceneDataEditor.h/.cpp` と `Empty.scene`　編集用インスタンスを1つ再利用する 新規作成と読み込みと保存を提供し 旧コマンド群を最大32操作のスナップショット履歴に置き換えた 大きなシーンでは履歴のメモリ消費に注意
- `window/`　Hierarchy と Inspector と Scene と Game と Assets に限定 編集カメラとゲームカメラを Framework の DrawScene で別々に描画する
- ギズモとスナップとドラッグ配置を維持 ペイントでは .entity と .obj の半透明プレビューとホイール切替と右ドラッグ配置と左ドラッグ範囲削除を提供する カメラとライトと空および子を持つ親はブラシ削除から保護
- アニメーション編集とログと Runtime 通信と起動とゲーム設定とエンジン設定とプロジェクト管理とグループ管理とゲーム固有表示と外部インポートを削除 旧カスタム Inspector の登録ヘッダーは唯一の参照元である project/game/shooting-editor に移し 参照先を修正
- 作業ディレクトリは project アセット探索は resource 配下 GUI 有効構成は Debug と RelWithDebInfo 既存の個別ビルド設定を維持
- CMake の対象12ファイルと実ファイルを照合し 旧実装への参照と差分の空白を確認 依頼に従いビルドと実行確認は未実施

## 公開 API の不足と改善候補

- ISceneManager に空シーン生成とインスタンス破棄および既存インスタンスへの再読込がない 現状はテンプレートを読み込み GetSceneInterface 経由で取得した EntityManager に JSON の内容を復元する
- SaveScene は成否を返さない 現状は一時ファイルの内容を照合してから置換する bool またはエラー情報の返却が望ましい
- IQuickForgeEngine に登録アセットの列挙がない 現状はファイルを走査するため 重複名や登録失敗で一覧と実際の登録に差が出る
- ForceLoadAssets の説明と画像およびモデルのキャッシュ動作が一致しない WindowsQuickForgeEngine.cpp は通常の LoadModel を呼ぶため既存の ForceLoadModel への切替を検討する TextureLoader.cpp は同じパスの画像を再利用するため既存ハンドルを維持する再読み込み処理が必要
- ISceneManager.h の LoadScene の説明は未登録時 Invalid とあるが SceneManager.cpp は ForceLoadScene に進む 実装に説明を合わせる案
- IQuickForgeEngine.h の一部宣言は Doxygen コメントがなく句読点の表記も混在するため形式の統一を推奨 旧 shooting-editor は現行ターゲット外で旧 Framework 参照が残る
