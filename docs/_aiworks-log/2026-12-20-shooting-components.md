# ShootingComponents の分離

- ブランチ `feat/gameplay`
- 開始時 HEAD `bdb23d62fd4bb99478690caf72bc9a4f42e06f8a`
- 依頼　CMake に `03_GameModules` を新設し `ShootingComponents` だけを切り出す
- `project/game/shooting/components/` に21ヘッダーを移動し ゲームの実行処理に依存せず型定義を共有できるよう EngineCore のみに依存する INTERFACE ターゲットを追加
- `SlimeShotGame` の登録処理を `QFE::STG::RegisterShootingComponents` に分離し 既存の24型の登録順を維持
- ゲームとエディタの include を更新し SceneDataEditor から新ターゲットを参照 既存のゲーム実行処理の分離は対象外
- CMake のヘッダー一覧と登録順を照合し 旧パスへの参照がないことを確認 ビルドは依頼に従い未実施
- 既存コメントの改善候補　HealthComponent.h の説明を体力と最大体力に合わせ RoomComponent.h の関数に Doxygen コメントを追加し句読点を統一する
