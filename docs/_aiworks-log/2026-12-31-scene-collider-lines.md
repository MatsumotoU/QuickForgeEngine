# シーンビューの当たり判定表示

- ブランチ `feat/gameplay`
- 作業開始時の HEAD `259130b915487a019ea660a00631e35ffba6052a`
- 依頼内容　ImGui で各形状の当たり判定をシーンビューに線で表示する

## 変更箇所と理由

- `project/editor/window/SceneLines.h` にグリッドの投影とクリッピングを移し 球の大円と AABB および OBB の辺にも使用
- 判定処理に合わせて Transform の位置と OBB の回転を使用し スケールは適用しない
- `SceneViewer.cpp` と `SceneDataEditor.h` に全件表示と選択限定の切り替えを追加し 編集ビューだけに重ねる
- エディタとテストの CMake 設定に追加ファイルを登録し `project/tests/SceneLinesTests.cpp` で ImGui の描画頂点を検証

## 確認結果

- VS2026 x64 RelWithDebInfo で SceneDataEditor と SceneLinesTests のビルドに成功
- CTest 全4件成功　投影幅と選択限定と近面クリッピングを確認　実画面での目視確認は未実施

## 関連する既存コメント

- `AABBColliderComponent.h` と `OBBColliderComponent.h` の英語の通常コメントは日本語の Doxygen 形式への統一を推奨
- `TransformComponent.h` と `SphereColliderComponent.h` のコメントは和文句読点の整理を推奨
