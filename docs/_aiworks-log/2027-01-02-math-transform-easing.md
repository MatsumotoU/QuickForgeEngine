# ベクトルと姿勢のイージング

- ブランチ `feat/gameplay`
- 開始時 HEAD `59b8c2686113a492e86f0b3786def1429e1555cf`
- 依頼は Vector3 や Transform などの数学型にイージングを追加すること

## 変更と理由

- Easing.h の全30関数に始点と終点と進行度を指定する形式を追加 補間率を一度だけ計算して各成分で共有
- float と Vector2 / Vector3 / Vector4 に加え EulerTransform は指定された回転数を維持し Quaternion と QuaternionTransform は最短経路を使用
- Quaternion.cpp / .h の Slerp が内積に w を含めていなかったため修正 同じ姿勢と未設定のゼロ四元数にも対応 既存の直接呼び出しはプロジェクト内になし
- EasingTests.cpp で各型の代表値と反動と端点と回転経路を検証

## 結果

VS 2026 で EngineCore と CoreTests のビルド成功 CoreTests 全3件成功

## 既存箇所の注意

Quaternion.h の Multiply などに文字化けと XML 形式のコメントが残っているため Doxygen 形式で演算内容の明記を推奨
