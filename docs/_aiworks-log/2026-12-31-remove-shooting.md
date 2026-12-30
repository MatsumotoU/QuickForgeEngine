# Shooting 関連プロジェクトの削除

- ブランチ `feat/gameplay`
- 作業開始時 HEAD `259130b915487a019ea660a00631e35ffba6052a`
- 依頼内容　使わなくなった shooting と shooting-editor の削除

## 変更箇所と理由

- `project/game/shooting` と `project/game/shooting-editor` を削除
- ルートとゲームとエディタの CMake 設定で ShootingComponents を外し MechaDungeonComponents を共有する構成に変更　既存のファイル配置を保ちゲームの更新処理をエディタから分離
- `project/editor/main.cpp` で MechaDungeon の登録関数を使用　`ImGuiArchive.cpp` から射撃や部屋など削除した型専用の編集処理を除去
- 旧プロジェクト生成設定から両プロジェクトと依存リンクを削除　EngineConfig.json のウィンドウ名から旧ゲーム名を除去

## 確認結果

- VS2026 x64 Development で CMake 生成と SceneDataEditor のビルドに成功
- MechaDungeon は scene/GameSceneManager.cpp 24行目の未使用引数 engine で C4100 がエラー扱いとなるため 検証時のみ /wd4100 を指定しリンク成功　該当ソースと警告設定は変更なし
- 生成したソリューションに Shooting の参照がないことを確認　実行確認は未実施
