# Core 共通ヘッダーの公開

- ブランチ `feat/gameplay`
- 作業開始時 HEAD `501576ed0c330a7ae297e9b25bba8dec624e84b3`
- 依頼　数学ライブラリと汎用コンテナを個別の include なしで利用できるようにする
- `project/engine/core/CoreInclude.h` に EngineDefines.h と MathInclude.h および memory 配下の7ヘッダーを集約し Core の CMakeLists.txt で C++ 用の公開 PCH に指定した
- `FramePool.h` と `MoveToTopStack.h` に必要な標準ヘッダーを追加し インクルード順への依存を減らした
- `project/tests/MyBitTests.cpp` と `MyContainerTests.cpp` の個別 include を外して利用側への伝播を検証した
- VS 2026 x64 RelWithDebInfo の全体ビルドと CTest 全7件に成功　PCH なしで CoreInclude.h だけを読み込む数学型とコンテナ7種類の構文検証にも成功した
