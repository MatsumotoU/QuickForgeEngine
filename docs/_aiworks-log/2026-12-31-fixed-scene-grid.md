# シーンビューの固定グリッドと当たり判定の色統一

- ブランチ `feat/gameplay`
- 作業開始時の HEAD `259130b915487a019ea660a00631e35ffba6052a`
- 依頼内容　当たり判定を緑に統一し Blender のようにグリッドの位置を固定する

## 変更箇所と理由

- `project/editor/window/SceneLines.h` で3形状を共通の緑色に変更し グリッドをワールド原点から各方向100マスの範囲に固定
- 配置面と間隔とレイヤーはスナップと共有し 主軸と10マスごとの線を強調して位置を把握しやすくした
- `SceneDataEditor.h` と `window/SceneViewer.cpp` で形状別の凡例を削除し スナップとは独立した Show Grid を初期状態で有効化
- `project/tests/SceneLinesTests.cpp` で形状ごとに共通色の投影幅を検証し 視点移動後の縦軸の位置を確認

## 確認結果

- VS2026 x64 RelWithDebInfo のエディタとテストのビルドに成功
- CTest 全4件成功　実画面での目視確認は未実施
