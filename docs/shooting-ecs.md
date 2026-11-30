# シューティングゲームのコンポーネントとシステムの作り方

コンポーネントはエンティティごとの設定や状態を持ちます。システムは必要なコンポーネントを持つエンティティを探し、毎フレーム処理します。シューティングゲームでは、**コンポーネントの型は起動時に `RegisterComponent` で登録し、システムの実行は `UpdateGame()` の呼び出し順で決まります。**

ゲーム固有のコンポーネントは `project/game/shooting/components/`、更新処理は `project/game/shooting/systems/` に置きます。位置や回転にはエンジン共通の `TransformComponent` を使い、シーンへのアクセスには `Frameworks` の関数を使います。

## コンポーネントを定義する

例として、エンティティをローカル座標の Z 方向へ指定時間だけ移動させる `TimedAdvanceComponent` を作ります。`project/game/shooting/components/TimedAdvanceComponent.h` に次のように定義します。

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

`QFE_REFLECT_MEMBER` に列挙したメンバーは、標準の Inspector とシーンの保存・読み込みで使われます。実行中だけ必要な値は、`elapsedSeconds` のように初期値を持たせ、列挙から外します。既存の [TreasureChestComponent](../project/game/shooting/components/TreasureChestComponent.h) でも、開く距離や時間は保存し、開いたかどうかや経過時間は実行中の状態として持っています。

## コンポーネントの型を登録する

1. [AllShootingComponents.h](../project/game/shooting/components/AllShootingComponents.h) に `#include "TimedAdvanceComponent.h"` を追加します。
2. [ShootingComponentRegistration.h](../project/game/shooting/components/ShootingComponentRegistration.h) の `RegisterShootingGameComponents()` で、`&&` でつないだ登録列の最後の項目の前に次を追加します。

   ```cpp
   registry.RegisterComponent<STG::TimedAdvanceComponent>("TimedAdvanceComponent", "Gameplay") &&
   ```

`"TimedAdvanceComponent"` はシーンに保存されるコンポーネントのキーです。型名と同じ文字列を使うと探しやすくなります。既存コンポーネントのキーや反映済みのメンバー名を変更する場合は、保存済みのシーンやエンティティのデータも確認します。`"Gameplay"` は Inspector の `Add Component` に表示されるカテゴリです。

Runtime と GameEditor はどちらも起動時に `RegisterGameComponents()` を渡します。[ShootingGameModule.cpp](../project/game/shooting/ShootingGameModule.cpp) がシューティング用の登録関数を呼び、エンジンが登録を確定してからシーンを初期化します。通常の編集欄は標準 Inspector が生成します。弾のパターン編集のような専用 UI が必要なときは [ShootingInspectorRegistration.cpp](../project/game/shooting-editor/ShootingInspectorRegistration.cpp) が参考になります。

## システムを実装して呼び出す

[ShootingSystem.h](../project/game/shooting/systems/ShootingSystem.h) の `QFE::GAMESYSTEM` に宣言を追加します。

```cpp
// 指定された時間だけ、対象のローカル Z 座標を進める。
void TimedAdvanceSystem(QFE::FRAMEWORK::WindowsQuickForgeEngineSystems& systems,
    float deltaTime);
```

[ShootingSystem.cpp](../project/game/shooting/systems/ShootingSystem.cpp) に処理を追加します。このファイルは `AllShootingComponents.h` と `SceneCoreFramework.h` をすでに読み込んでいます。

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

最後に [ShootingGameModule.cpp](../project/game/shooting/ShootingGameModule.cpp) の `UpdateGame()` に呼び出しを追加します。この例は移動処理なので、通常更新の `AutoScrollSystem(...)` の直後に置きます。

```cpp
QFE::GAMESYSTEM::AutoScrollSystem(systems, resources, deltaTime);
QFE::GAMESYSTEM::TimedAdvanceSystem(systems, deltaTime);
```

Runtime は更新対象のシーンごとに現在のシーンを切り替えて `UpdateGame()` を呼びます。`GetSceneEntities()` が返すのは、そのときのシーンのエンティティです。通常更新はメニュー処理の後にあり、ポーズ中やムービー中はそこで早期終了します。死亡演出にも専用の更新経路があります。新しいシステムを置くときは、移動後の座標や衝突結果など、いつの値を読むかに合わせて順番を決めます。[Runtime の更新ループ](../project/runtime/main.cpp)

## エディターと Runtime で確認する

1. GameEditor と Runtime をビルドします。別の `.cpp` に分けた場合は、[ShootingGame の Premake 設定](../project/game/shooting/premake.lua) が `**.cpp` を取り込むので、Visual Studio のプロジェクトを再生成してからビルドします。
2. エディターで確認用のエンティティに `TransformComponent` と `TimedAdvanceComponent` を付け、シーンを保存します。`Inspector > Add Component > Gameplay` から追加できます。`speed` と `durationSeconds` を変更し、シーンを開き直して値が復元されることを確認します。
3. `Debug > Launch Scene from File...` で保存したシーンを起動します。`speed = 2`、`durationSeconds = 1` なら、開始位置からローカル Z 方向へ 2 単位進んで止まります。この確認では、同じエンティティの座標を変更する自動移動や物理の設定を外しておきます。

追加メニューに型が出ない場合は、`AllShootingComponents.h`、登録関数、GameEditor の再ビルドを確認します。追加できるのに動かない場合は、`UpdateGame()` 内の呼び出し、`Each` が要求する全コンポーネント、シーンの更新状態を確認します。
