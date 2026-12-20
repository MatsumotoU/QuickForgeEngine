# ResetSceneInstance のエディタ接続

- ブランチ `feat/gameplay`
- 開始時 HEAD `bdb23d62fd4bb99478690caf72bc9a4f42e06f8a`
- 依頼　追加された ResetSceneInstance をシーンデータエディタに接続する
- `project/editor/SceneDataEditor.cpp`　起動時に CreateEmptySceneData から1つだけ生成し 新規作成と履歴復元では引数1つのリセットを使用する ファイルを開く際は ForceLoadScene で得たデータを引数2つのリセットに渡す
- 読み込み失敗で編集内容を失わないよう 成否を返さない API を補うため事前検証と復元後の ID 照合を実施する そのためファイルは検証とエンジンでの読み込みの2回開く
- `project/editor/CMakeLists.txt` と `Empty.scene`　不要になった空テンプレートと参照を削除
- `project/engine/scene/SceneManager.cpp`　CreateEmptySceneData の戻り値欠落と空データの形式を修正 ResetSceneInstance は復元失敗時に途中まで追加したエンティティも消去し 宣言どおりの空状態に戻す
- 参照箇所と差分を確認 ビルドと実行確認は未実施
