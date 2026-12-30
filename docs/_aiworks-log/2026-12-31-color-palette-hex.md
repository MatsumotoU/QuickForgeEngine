# カラーパレットの HEX 入力

- ブランチ `feat/gameplay`
- 作業開始時 HEAD `905048c7860ed5a6305ae9ede51193c6f7893fd6`
- 依頼内容　エディタのパレットで HEX コードを読み込めるようにする

## 変更箇所と理由

- `project/editor/inspector/ColorPalette.h` に現在色を表示する HEX 欄を追加　入力中の色変更を防ぐため確定時に全桁を検証　6桁は透明度を保ち8桁は末尾の透明度も反映　標準ピッカーの重複する HEX 欄を非表示に変更
- `project/tests/ColorPaletteTests.cpp` で ImGui の文字入力と Enter 確定および大小文字混在と透明度と不正入力を検証

## 確認結果

VS2026 x64 Development で SceneDataEditor と ColorPaletteTests のビルド成功　CTest で ColorPaletteTests が通過　実画面の目視確認は未実施
