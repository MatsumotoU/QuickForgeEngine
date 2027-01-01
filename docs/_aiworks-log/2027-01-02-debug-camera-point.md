# デバッグカメラからの制御点登録

- ブランチ `feat/gameplay`
- 作業開始時 HEAD `59b8c2686113a492e86f0b3786def1429e1555cf`
- 依頼はエディタでポイント登録時にデバッグカメラの位置を取り込めるようにすること

## 変更と理由

- Inspector.cpp と ImGuiArchive.h で Scene ビューのカメラ姿勢を読み取り専用で共有
- ImGuiArchive.cpp の共通制御点欄に Add from Debug Camera と Use Debug Camera を追加 視点を再現するため位置と回転を反映
- 既存点の拡縮と移動時間を維持 新規追加時は Add Point と同様に末尾の設定を継承

## 検証

SceneDataEditor のビルド成功 ImGui のマウス入力テストで空の配列への追加と既存点の更新と末尾設定の継承を確認
