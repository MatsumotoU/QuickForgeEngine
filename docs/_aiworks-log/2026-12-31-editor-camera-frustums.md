# カメラの表示範囲と View メニュー

- ブランチ `feat/gameplay`
- 作業開始時 HEAD `259130b915487a019ea660a00631e35ffba6052a`
- 依頼内容　シーン編集時にカメラの表示範囲を線で描き 補助線の表示設定を View に集約する

## 変更箇所と理由

- SceneDataEditor.h と SceneDataEditor.cpp に View メニューと表示状態を追加　SceneViewer.cpp から既存の表示切り替えを移し スナップなどの操作設定は維持
- SceneLines.h で各カメラの透視投影範囲を橙色の12辺で表示　ゲーム描画と同じ姿勢の優先順位と画面端の比率を使用　箱と辺の描画処理を共用
- SceneLinesTests.cpp で近面と遠面の投影位置と Transform の優先と無効なクリップ範囲を検証

## 確認結果

VS2026 x64 Development で SceneDataEditor と SceneLinesTests のビルド成功　CTest で SceneLinesTests が通過　実画面の操作確認は未実施
