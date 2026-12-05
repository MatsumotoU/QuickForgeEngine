# モデル・画像・テキストの描画設計

シーンに置くモデル、画像、テキストは、エンティティのコンポーネントで設定します。ゲームの状態に応じてそのフレームだけ出す目印や HUD は、アプリのコードから描画を要求できます。どちらもゲーム画面を合成するエンジン共通の描画処理に渡ります。

## シーンに配置する表示

| 表示 | 使うコンポーネント | 描画に使う情報 |
| --- | --- | --- |
| 3D モデル | `TransformComponent`、`ModelRenderComponent`、`MaterialComponent` | ワールド上の位置・回転・スケール、モデル名、材質。任意の `ShaderComponent` で影を落とすか、受けるかを指定できます |
| 画像 | `TransformComponent`、`SpriteRenderComponent`、`MaterialComponent` | 画面上の位置と大きさ、テクスチャ名、色。タイトルやポーズ画面の画像はこの経路で描きます |
| 2D・3D テキスト | `TransformComponent` と `Text2DComponent` または `Text3DComponent` | 文字列、フォント名、サイズ、色。2D は画面座標、3D はワールド空間の XY 平面に配置します |

フレームワークは表示中のシーンから対象のコンポーネントを毎フレーム列挙します。シーンに保存して Inspector から調整する表示には、この経路を使います。

## コードから毎フレーム出す表示

Runtime では、ゲーム側の `PreDraw()` がエンジンの共通描画より前に実行されます。`DrawModel`、`DrawImage`、`DrawText2D` は、その時点の引数を描画要求として保持します。`EnginePostDraw()` が要求を描画に使い、同じフレーム内で破棄します。

```cpp
// ゲームの PreDraw() で、表示したいフレームごとに呼ぶ。
const QFE::MATH::Vector4 white{ 1.0f, 1.0f, 1.0f, 1.0f };
resources.modelDrawQueue.DrawModel(
    { 0.0f, 1.0f, 5.0f }, white, "Primitive/Sphere");
resources.screenDrawQueue.DrawImage(
    { 24.0f, 24.0f }, { 200.0f, 50.0f }, white, "images/title-start.png");
resources.screenDrawQueue.DrawText2D(
    { 24.0f, 90.0f }, 32.0f, white, "START", "TitleTest");
```

- モデルの位置はワールド座標です。落下地点のリングのように回転やスケールが必要な場合は、`EulerTransform` と影の設定を渡すオーバーロードを使います。
- 画像と 2D テキストは画面左上を原点とするピクセル座標です。画像は左上と幅・高さを渡します。画像名にはアセットフォルダーからの相対パスを使えます。フォント名は `assets/fonts` にある同名の PNG と JSON を拡張子なしで指定します。
- アプリの画像と 2D テキストはシーンの 2D 表示の上に描きます。画像を先に描き、その上にテキストを重ねます。黒帯や全画面フェードはその後に描きます。死亡演出で HUD を隠すフレームでも、要求はそのフレーム内で破棄します。

Slime Shot の落下地点リングは、以前は表示用のエンティティを作って着地時に片付けていました。現在は落下中の球から位置と大きさを求め、`PreDraw()` から `Primitive/Ring` を要求します。着地した後は要求が出なくなるため、リングも消えます。[Runtime のフレーム処理](../project/runtime/main.cpp) · [落下地点リングの実装](../project/game/shooting/combat/RicochetCombatSystem.cpp)

## モデル用のシェーダーペアと PSO

`ShaderPairHandle` は頂点・ピクセルシェーダーの組を指します。`PSOHandle` は、その組に面の描き方や深度、ブレンドなどの設定を組み合わせた PSO を指します。モデル描画では `DrawModel` の最後の引数で PSO を指定します。省略時は通常描画を使います。

```cpp
// EngineInitialize() の後に取得し、描画時は同じ ID を再利用する。
const auto wireframe = QFE::FRAMEWORK::CreateModelPSO(
    systems, resources, resources.modelShaderPair,
    QFE::FRAMEWORK::ModelRasterizer::Wireframe);

resources.modelDrawQueue.DrawModel(
    { 0.0f, 1.0f, 5.0f }, white, "Primitive/Sphere", wireframe);
```

`CreateModelPSO` は初期化済みのモデル用シェーダーペアに対して `Solid`、`Wireframe`、`CullNone` の PSO を取得し、同じ設定を再利用します。モデル用の PSO として登録されていない ID が描画要求に渡された場合は、通常描画を使います。同じ PSO が連続するモデルをまとめて描き、描画順を維持します。

現在のモデル用シェーダーは位置、法線、色、材質に対応する 4 枚の G-buffer を出力し、後段で照明を適用します。影は別の描画パスで処理します。アプリ側のシェーダー読み込みとシェーダーグラフは今後の設計対象です。シェーダーグラフをモデル描画につなぐ際は、生成するシェーダーが既存の G-buffer とモデルデータの入出力に適合するかを確認します。[PSO の取得と描画順](../project/engine/framework/application/windows/WindowsEngineFramework.cpp) · [G-buffer のピクセルシェーダー](../project/engine/resources/shaders/ps/Object3d.GBuffer.PS.hlsl)

## フレームワークと Graphics の境界

`GraphicFramework` は描画要求の型を公開し、`ApplicationFramework` はシーンとアプリの要求を集めて描画順を管理します。アプリに公開する `ShaderPairHandle`、`PSOHandle`、`TextureHandle`、`RenderTargetHandle` は `QFE::FRAMEWORK` の型です。対応する Graphics の整数 ID を保持し、Graphics を呼び出す実装で `static_cast` します。ハンドルは取得したエンジンの実行中に使い、シーンの保存データにはモデル名、画像名、フォント名などを使います。

Runtime の描画とアセットの実装ライブラリは、Visual Studio ではそれぞれ `GraphicFramework` と `AssetsFramework` 経由でリンクします。[描画 API とハンドル型](../project/engine/framework/graphic/GraphicEngineCoreFramework.h) · [アプリケーションの描画 API](../project/engine/framework/application/WindowsEngineFramework.h) · [Runtime の依存定義](../project/runtime/premake.lua)
