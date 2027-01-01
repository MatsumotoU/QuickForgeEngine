# エディタのシーンテクスチャプレビュー

- ブランチ `feat/gameplay`
- 作業開始時の HEAD `6bb9049a79f4dfa2219269da4feeb190a8c12327`
- 依頼内容は SceneRenderingComponent のプレビューと表示切り替えの追加

## 変更箇所と理由

- RenderingFramework.h / windows/RenderingFramework.cpp で参照先だけを描画する処理を分離し ゲームとエディタで描画順を共通化
- SceneDataEditor.h / SceneDataEditor.cpp で参照先の描画バッファをクリア前に確保し Scene と Game の両ビューで毎フレーム同じテクスチャを使用
- View メニューに Preview Scene Textures を追加し 初期値をオンに設定 オフ時は通常の画像を使用
- window/AssetBrowser.cpp でアセット更新後にサブシーンとテクスチャの参照を再解決

## 検証

- VS 2026 の SceneDataEditor / MechaDungeon / ModuleTests のビルド成功
- CTest 全7件成功
- 実シーンと描画モックで参照先の描画回数と両ビューのテクスチャ切り替えを確認 サブシーンの共有配置も再検証
- GPU での表示とメニュー操作の目視確認は未実施
