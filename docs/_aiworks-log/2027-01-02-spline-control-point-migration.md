# スプライン制御点の移行漏れ修正

- ブランチ `feat/gameplay`
- 作業開始時 HEAD `59b8c2686113a492e86f0b3786def1429e1555cf`
- 依頼は SplineControlPoint を数学型へ移す際の移行漏れだけを修正すること

## 変更と理由

- SplineMovementComponent.h と ImGuiArchive.h / .cpp を MATH::SplineControlPoint に統一して Archive の専用処理と型を一致させた
- SplineControlPoint.h の重複定義を別名に変更し math/Spline.h で従来の区間初期値1秒を維持
- JsonArchive.cpp で nextMoveTime がない場合に旧形式の secondsToNextPoint と speed を順に参照して区間秒数の消失を防止

## 検証

既定値と新旧の区間秒数と旧 speed を確認 保存後の再読み込みで座標と秒数が維持されることを確認
SceneDataEditor はビルド成功 MechaDungeon は CameraSystems.cpp 98行目の未使用変数 delaTime による C4189 で停止 移行範囲外のため未変更
