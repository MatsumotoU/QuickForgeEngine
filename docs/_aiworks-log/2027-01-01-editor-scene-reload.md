# シーン操作の分離に伴うエディタの修正

- ブランチ `feat/gameplay`
- 作業開始時 HEAD `501576ed0c330a7ae297e9b25bba8dec624e84b3`
- 依頼　シーンのクリアとリセットと再読み込みの分離にエディタを対応させる
- `project/editor/SceneDataEditor.cpp` で新規作成と履歴復元および読み込み失敗時の復旧に ClearSceneInstance を使い 以前の ID の重複を防止した　ファイルを開く際は ReloadSceneInstance で編集用ハンドルを再利用する
- `project/engine/scene/SceneManager.cpp` で再読み込み失敗時は仕様どおり空にし 旧シーンの ID が一致して成功と誤認する問題を防いだ
- `project/tests/SceneFileDataTests.cpp` に ID の再利用と復元失敗時のクリアと復元元の切り替えを確認するテストを追加した
- VS 2026 x64 RelWithDebInfo で SceneDataEditor のビルド成功　SceneFileDataTests は CTest で合格　GUI の手動操作は未確認
