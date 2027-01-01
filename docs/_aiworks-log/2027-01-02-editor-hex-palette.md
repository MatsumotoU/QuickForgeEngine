# エディタの HEX パレット取り込み

- ブランチ `feat/gameplay`
- 開始時 HEAD `6bb9049a79f4dfa2219269da4feeb190a8c12327`
- 依頼は Hangar16-Dust.hex 形式の色見本をアセット登録せずエディタで保持すること

## 変更と理由

- ColorPalette.h / .cpp に RGB の全行検証とファイル選択と色見本の表示を追加 不正な行があれば既存色を維持
- SceneDataEditor がパレットを保持し Inspector と ImGuiArchive を通して色欄で共有 アセット再走査の影響を避ける
- 最後に読み込んだ色をユーザー別の LocalAppData に保存して起動時に復元 Clear はエディタ側のコピーだけを削除
- エディタとテストの CMakeLists.txt に実装と Windows 依存を追加 ColorPaletteTests.cpp で入力検証と色選択時の透明度維持を確認

## 検証

VS 2026 で SceneDataEditor と ModuleTests のビルド成功 CTest 全7件成功
添付の全16色と並び順を照合し テスト用保存先で保存と復元と削除を確認
Windows のファイル選択ダイアログは手動操作未確認
