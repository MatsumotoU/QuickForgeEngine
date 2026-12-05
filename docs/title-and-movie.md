# タイトル画面とムービー

ゲーム起動時は `TitleScene.scene` を表示します。「ゲーム開始」「設定」「ゲームをやめる」を選べます。初期設定では W / S が項目選択、D が決定、A が戻るです。設定画面では W / S で全体音量を 10% ずつ変更し、A または D で戻ります。変更した音量はプロジェクト直下の `user-settings.json` に保存されます。

操作キーは Game Config の `MenuUp`、`MenuDown`、`MenuConfirm`、`MenuCancel` アクションで変更できます。タイトル画面の `TitleMenuComponent` から別のアクション名を選ぶこともできます。ゲーム本編の移動などとは別のアクションです。

タイトル画面のロゴ、メニュー、設定、操作ガイドは `Text2DComponent` で描画します。サンプルフォント `TitleTest` は、[Noto Sans JP](https://github.com/google/fonts/tree/main/ofl/notosansjp) の太さ 700 から ASCII の表示用文字を生成したものです。PNG、JSON、SIL Open Font License は `game-projects/slime-shot/assets/fonts` に置いてあります。再生成には [msdf-atlas-gen 1.4](https://github.com/Chlumsky/msdf-atlas-gen/releases/tag/v1.4) の `-varfont "NotoSansJP.ttf?Weight=700" -type msdf -size 48 -pxrange 4` を使います。

ゲーム中は Escape、またはコントローラーの左スティック押し込みでメニューを開きます。「ゲームに戻る」「設定」「タイトルに戻る」を選べます。表示中は戦闘・アニメーションなどのゲーム時間を止め、音声は再生を続けます。コントローラーでは十字キー上下で選択・音量変更、A で決定、B で戻ります。Game Config の `Menu` アクションでメニューを開く操作も変更できます。ムービーや死亡演出の間はメニューを開けません。

## ムービーの作り方

1. 操作したいオブジェクトが存在するシーンに、ムービー用のオブジェクトを作ります。
2. 同じオブジェクトへ `MovieComponent` と `EventComponent` を付けます。本編シーンの `OpeningMovie` には、プレイヤーが上から降りて開始位置に着地するムービーを設定しています。時間は `MovieComponent` の `duration` で確認できます。
3. `EventComponent` の Tracks で、対象のオブジェクト・コンポーネント・項目と時刻ごとの値を設定します。例えば `TransformComponent` の `transform.translate.x` に 0 秒と 2 秒の値を入れると、その間を補間して移動します。複数オブジェクトや複数項目にトラックを追加できます。
4. `MovieComponent` の `duration` に全体の秒数を設定します。Movie Commands から生成・削除を追加し、それぞれの時刻、対象、生成するアセットと位置を指定できます。生成コマンドを追加すると、その生成物を Event の対象として選べます。生成後の位置・回転・拡縮を操作できます。
5. `nextScene` を選ぶと終了後にそのシーンへ遷移します。空なら現在のシーンに残ります。`playOnStart` をオフにした場合、`request` をイベントやトリガーで true にすると再生できます。

再生中はスキップ以外のゲーム操作を受け付けず、通常の戦闘処理も止めます。`skipActionName` に割り当てたアクション（初期値 `MovieSkip`、D）でスキップできます。途中の生成・削除を時刻順に実行し、トラックの最終状態を適用してから終了します。

位置は対象のローカル座標です。生成されたオブジェクトのトラックに開始値を設定しない場合、生成時点より前の最初のキーが適用されます。生成されたオブジェクトに対するエディター上の項目選択は現在 Transform に対応しています。
