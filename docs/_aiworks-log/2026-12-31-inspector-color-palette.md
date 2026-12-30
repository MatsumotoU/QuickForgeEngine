# インスペクタのカラーパレット

- ブランチ `feat/gameplay`
- 作業開始時 HEAD `905048c7860ed5a6305ae9ede51193c6f7893fd6`
- 依頼内容　エディタで色を選択する際にカラーパレットを使えるようにする

## 変更箇所と理由

- project/editor/inspector/ColorPalette.h に32色の見本と ImGui 標準の ColorPicker4 を組み合わせたポップアップを追加　色見本からの変更では透明度を維持
- ImGuiArchive.cpp と ImGuiArchive.h で既存の色フィールドを対象に Palette ボタンとプレビューから開けるように変更　数値入力も維持
- project/editor と project/tests の CMakeLists.txt にファイルとテストを登録　ColorPaletteTests.cpp で色の選択と透明度の保持とポップアップ開閉を確認

## 検証結果

VS2026 x64 Development で SceneDataEditor のビルド成功　ColorPaletteTests と SceneLinesTests が通過　実画面の目視確認は未実施
