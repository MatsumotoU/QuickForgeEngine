# 数学ライブラリへのイージング追加

- ブランチ `feat/gameplay`
- 作業開始時の HEAD `59b8c2686113a492e86f0b3786def1429e1555cf`
- 依頼はイージング関数チートシートの関数を math に追加すること

## 変更と理由

- math/Easing.h と Easing.cpp に https://easings.net/ja の10系統と各3方向を実装
- 既存の Lerp と組み合わせるため補間率を返す形式を採用 入力は 0 から 1 に制限し Back と Elastic の反動は出力に残す
- MathInclude.h と EngineCore の CMakeLists.txt に登録して CoreInclude.h 経由で利用可能にした
- tests/EasingTests.cpp を CoreTests に登録し 端点と代表値と対称性と反動を確認

## 検証

VS 2026 の EngineCore と CoreTests ビルド成功 CoreTests 全3件成功

## 既存箇所の注意

MyMath.h の EaseIn / EaseOut / EaseInOut には Doxygen コメントがないため 2次補間で始点と終点を受け取る旨の追記を推奨
