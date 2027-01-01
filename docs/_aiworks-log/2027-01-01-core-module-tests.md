# テストプロジェクトの集約

- ブランチ `feat/gameplay`
- 作業開始時 HEAD `501576ed0c330a7ae297e9b25bba8dec624e84b3`
- 依頼　テストをコアとモジュールの2プロジェクトに分け 各 cpp の戻り値で合否を確認する
- ルートと `project/tests/CMakeLists.txt` でテスト登録を集約し 物理テスト専用の CMakeLists.txt を削除した　エディタ起動テストの実行場所と DLL 配置を維持した
- `project/tests/TestMain.cpp.in` から各グループの main を生成する　引数なしでは順に実行し 最初の失敗で停止する　CTest では個別に起動して関数の戻り値を終了コードにする
- 既存6件の main をファイル名と同名の関数に変更し 空だった MyContainerTests.cpp に MoveToTopStack の重複と順序とクリアの検証を追加した
- 新規テストは `Example.cpp` に `int Example()` を定義して該当グループのソース一覧に加える
- VS 2026 x64 RelWithDebInfo で両プロジェクトをビルドし CTest 全7件と引数なしの直接起動を確認した　未登録名の終了コードは 1
