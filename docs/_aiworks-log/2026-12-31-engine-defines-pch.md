# EngineDefines.h の自動インクルード

- ブランチ `feat/gameplay`
- 作業開始時の HEAD `4cd5fad3ee6f812d03e249f921f0c4450d29804b`
- 依頼内容　EngineCore のリンク先で共通定義を自動的に読み込み 各ファイルの明示的な include を削除する

## 変更箇所と理由

- `project/engine/core/CMakeLists.txt` で EngineDefines.h を C++ 用の PUBLIC プリコンパイルヘッダーに追加し EngineCore 自身と利用側へ適用
- `project/engine` と `project/game/shooting` の計94か所から重複する include を削除
- `MyDebugLog.h` から `MyDebugLog.cpp` へ Windows.h の読み込みを移し Winsock2 との競合を防止

## 確認

- VS2026 x64 の CMake 再生成に成功し MechaDungeon を含む17ターゲットの生成済み PCH で EngineDefines.h を確認
- PCH を無効にした構成では自動インクルードも無効になる
- RelWithDebInfo で古い PCH の再利用を確認したため 生成済みの cmake_pch.hxx の更新日時を更新して再コンパイル
- 全体ビルドは MechaDungeonComponentRegister.cpp の未使用引数 regist で C4100 がエラー扱いになり失敗
- MechaDungeon の検証時のみ /wd4100 を指定してリンク成功を確認し ソースと警告設定は変更せず維持
- CTest は MyBitTests と PhysicsEngineSmokeTest の2件とも成功
