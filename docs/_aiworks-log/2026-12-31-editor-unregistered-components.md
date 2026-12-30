# シーンデータエディタで未登録のコンポーネントを含むシーンを開く

- ブランチ `feat/gameplay`
- 作業開始時の HEAD `4cd5fad3ee6f812d03e249f921f0c4450d29804b`
- 依頼内容　シーン読み込み時に未登録のコンポーネントを警告ログに記録し 復元できる範囲で編集を続けられるようにする

## 変更箇所と理由

- `project/editor/SceneFileData.h` にシーンの構造と ID の検証を分離し 未登録の型はエンティティごとに退避する
- `SceneDataEditor.cpp` と `SceneDataEditor.h` で読み込み後にパスと ID と型名を警告ログに出力し 未登録の JSON は保存時に戻す
- `window/Hierarchy.cpp` と編集履歴で削除や置換や取り消しに退避データを追従させる
- アセットの配置と置換の検証およびゲーム実行時の読み込みは変更しない
- エディタとテストの CMake 設定にファイルを追加し `project/tests/SceneFileDataTests.cpp` で新旧形式の混在と再保存と不正データの拒否を検証する

## 確認結果

- VS2026 x64 RelWithDebInfo で SceneDataEditor と SceneFileDataTests のビルドに成功
- CTest は全3件成功　画面操作によるログ出力と履歴操作は未確認
