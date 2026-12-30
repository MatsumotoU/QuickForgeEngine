# Mecha Dungeon のプロジェクト追加

- ブランチ `feat/gameplay`
- 作業開始時の HEAD `4cd5fad3ee6f812d03e249f921f0c4450d29804b`
- 依頼内容　game 配下にメカダンジョンの英語名のディレクトリを作成し ApplicationFramework をリンクする

## 変更箇所と理由

- `project/game/mecha-dungeon/CMakeLists.txt` で MechaDungeon に ApplicationFramework をリンクし 単体ビルドでもシェーダー用 DLL を配置
- `project/game/mecha-dungeon/main.cpp` に実行ファイルの入口としてエンジンの初期化とフレーム処理と終了処理を追加
- ルートの `CMakeLists.txt` にディレクトリを登録し Visual Studio の 04_Applications に配置
