# シューティングゲームのコンポーネントとシステムの作り方

コンポーネントはエンティティごとの設定や状態を持ちます。システムは必要なコンポーネントを持つエンティティを探し、毎フレーム処理します。シューティングゲームでは、**コンポーネントの型は起動時に `RegisterComponent` で登録し、システムの実行順は `SlimeShotGame::UpdateGame()` で決まります。**

ゲーム固有のコンポーネントと更新処理は `project/game/shooting/` の機能別フォルダーにまとめます。たとえばタイトルとポーズは `menu/`、敵の攻撃と生成は `enemy/`、入室演出と範囲は `room/` に置きます。位置や回転にはエンジン共通の `TransformComponent` を使い、シーンへのアクセスには `Frameworks` の関数を使います。

## コンポーネントを定義する

### 宝箱のアイテムでコンポーネントを追加する

宝箱の `TreasureChestComponent.itemAsset` が指す `.entity` の `ItemComponent` で、取得時に追加する型を `Pickup Component` から選びます。`Pickup Component Target` には同じシーン内のエンティティを指定できます。アイテムアセット単体の編集では、対象の UUID を直接入力できます。`Collector` を選ぶと取得者が対象になります。

コンポーネントは初期値で追加されます。対象がすでに同じ型を持っている場合は既存の値を保持します。コンポーネント追加だけを行うアイテムを作る場合は、`Health Operation` と `Attack Operation` をどちらも `None` にします。

### 移動用のコンポーネントを作る

例として、エンティティをローカル座標の Z 方向へ指定時間だけ移動させる `TimedAdvanceComponent` を作ります。`project/game/shooting/movement/TimedAdvanceComponent.h` に次のように定義します。

```cpp
#pragma once
#include "EngineDefines.h"

namespace QFE::STG {
    struct TimedAdvanceComponent {
        float speed = 2.0f;
        float durationSeconds = 1.0f;

        // シーンを読み直したら移動を最初から始めるため、経過時間は保存しない。
        float elapsedSeconds = 0.0f;

        QFE_REFLECT_BEGIN(TimedAdvanceComponent)
            QFE_REFLECT_MEMBER(speed)
            QFE_REFLECT_MEMBER(durationSeconds)
        QFE_REFLECT_END()
    };
}
```

`QFE_REFLECT_MEMBER` に列挙したメンバーは、標準の Inspector とシーンの保存・読み込みで使われます。実行中だけ必要な値は、`elapsedSeconds` のように初期値を持たせ、列挙から外します。既存の [TreasureChestComponent](../project/game/shooting/treasure/TreasureChestComponent.h) でも、開く距離や時間は保存し、開いたかどうかや経過時間は実行中の状態として持っています。

## コンポーネントの型を登録する

1. [SlimeShotGame.cpp](../project/game/shooting/SlimeShotGame.cpp) に `#include "game/shooting/movement/TimedAdvanceComponent.h"` を追加します。
2. `SlimeShotGame::RegisterGameComponents()` で、`&&` でつないだ登録列の最後の項目の前に次を追加します。

   ```cpp
   registry.RegisterComponent<STG::TimedAdvanceComponent>("TimedAdvanceComponent", "Gameplay") &&
   ```

`"TimedAdvanceComponent"` はシーンに保存されるコンポーネントのキーです。型名と同じ文字列を使うと探しやすくなります。既存コンポーネントのキーや反映済みのメンバー名を変更する場合は、保存済みのシーンやエンティティのデータも確認します。`"Gameplay"` は Inspector の `Add Component` に表示されるカテゴリです。

Runtime と GameEditor はどちらも起動時に `SlimeShotGame` を渡します。エンジンは [IGameSystem](../project/engine/core/interface/IGameSystem.h) の `RegisterGameComponents()` を呼び、型の登録を確定してからシーンを初期化します。通常の編集欄は標準 Inspector が生成します。弾のパターン編集のような専用 UI が必要なときは [ShootingInspectorRegistration.cpp](../project/game/shooting-editor/ShootingInspectorRegistration.cpp) が参考になります。

## システムを実装して呼び出す

[MovementSystem.h](../project/game/shooting/movement/MovementSystem.h) の `QFE::GAMESYSTEM` に宣言を追加します。

```cpp
// 指定された時間だけ、対象のローカル Z 座標を進める。
void TimedAdvanceSystem(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
    float deltaTime);
```

[MovementSystem.cpp](../project/game/shooting/movement/MovementSystem.cpp) に処理を追加します。このファイルに `TimedAdvanceComponent.h` のインクルードを追加します。

```cpp
void QFE::GAMESYSTEM::TimedAdvanceSystem(
    QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems, float deltaTime) {
    auto& entities = QFE::FRAMEWORK::GetSceneEntities(*systems.sceneManager);
    entities.Each<QFE::STG::TimedAdvanceComponent, QFE::SCENE::TransformComponent>(
        [&](uint32_t, QFE::STG::TimedAdvanceComponent& advance,
            QFE::SCENE::TransformComponent& transform) {
            const float remaining = advance.durationSeconds - advance.elapsedSeconds;
            if (remaining <= 0.0f) return;

            // 最後のフレームは残り時間だけ進め、フレーム間隔で移動距離が変わるのを防ぐ。
            const float step = std::clamp(deltaTime, 0.0f, remaining);
            transform.transform.translate.z += advance.speed * step;
            advance.elapsedSeconds += step;
        });
}
```

`Each<A, B>` は両方のコンポーネントを持つエンティティに対して実行されます。あれば使うコンポーネントは、エンティティ ID から `GetComponentPtr<T>(id)` で取得し、`nullptr` を確認します。

最後に [SlimeShotGame.cpp](../project/game/shooting/SlimeShotGame.cpp) の `SlimeShotGame::UpdateGame()` に呼び出しを追加します。この例は移動処理なので、通常更新の `AutoScrollSystem(...)` の直後に置きます。

```cpp
QFE::GAMESYSTEM::AutoScrollSystem(systems, resources, deltaTime);
QFE::GAMESYSTEM::TimedAdvanceSystem(systems, deltaTime);
```

Runtime は更新対象のシーンごとに現在のシーンを切り替えて `UpdateGame()` を呼びます。`GetSceneEntities()` が返すのは、そのときのシーンのエンティティです。通常更新はメニュー処理の後にあり、ポーズ中やムービー中はそこで早期終了します。死亡演出にも専用の更新経路があります。新しいシステムを置くときは、移動後の座標や衝突結果など、いつの値を読むかに合わせて順番を決めます。[Runtime の更新ループ](../project/runtime/main.cpp)

## エディターと Runtime で確認する

1. GameEditor と Runtime をビルドします。別の `.cpp` に分けた場合は、[ShootingGame の Premake 設定](../project/game/shooting/premake.lua) が `**.cpp` を取り込むので、Visual Studio のプロジェクトを再生成してからビルドします。
2. エディターで確認用のエンティティに `TransformComponent` と `TimedAdvanceComponent` を付け、シーンを保存します。`Inspector > Add Component > Gameplay` から追加できます。`speed` と `durationSeconds` を変更し、シーンを開き直して値が復元されることを確認します。
3. `Debug > Launch Scene from File...` で保存したシーンを起動します。`speed = 2`、`durationSeconds = 1` なら、開始位置からローカル Z 方向へ 2 単位進んで止まります。この確認では、同じエンティティの座標を変更する自動移動や物理の設定を外しておきます。

追加メニューに型が出ない場合は、コンポーネントのインクルード、`SlimeShotGame::RegisterGameComponents()`、GameEditor の再ビルドを確認します。追加できるのに動かない場合は、`UpdateGame()` 内の呼び出し、`Each` が要求する全コンポーネント、シーンの更新状態を確認します。
