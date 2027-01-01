# ゲームデバッグ画面でのカメラ移動

- ブランチ `feat/gameplay`
- 作業開始時 HEAD `59b8c2686113a492e86f0b3786def1429e1555cf`
- 依頼は現在のシーンのカメラロケータを指定インデックスへ移動する折り畳み UI の追加

## 変更と理由

- MechaDungeon.cpp の GameDebugWindow に Camera Locator を追加 FinalRenderingScene を操作対象とし 非アクティブ時は有効化ボタンを表示
- エンティティごとに登録済みの添字とエディタの Point 番号を併記し 選択したロケータだけを移動
- CameraSystems.h / .cpp と CameraLocaterComponent.h で現在の基準姿勢から移動を開始 再指定時の飛びを防ぎ 0秒移動と到着時の添字更新に対応

## 検証

MechaDungeon と SceneDataEditor のビルド成功 MainScene の実データと ImGui 入力と固定時間の模擬エンジンで添字選択と再指定と到着と範囲外と0秒移動を確認

## 既存箇所の注意

CameraMovementComponent.h の isInitalized と CameraMoveReqest は isInitialized と CameraMoveRequest への修正を推奨 CameraSystems.cpp のカメラ処理のログにも PlayerMoveUpdate が残っているため実際の関数名への変更を推奨
