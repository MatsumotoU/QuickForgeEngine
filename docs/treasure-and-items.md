# 宝箱とアイテム

`assets/entities/TreasureChest.entity` は、本体・フタの回転軸・フタをまとめた宝箱です。本編シーンには、このアセットを生成する `TreasureChestSpawner` を一つ配置しています。プレイヤーが近づくとフタが自動で開き、設定したアイテムを一つ排出します。開いた宝箱は再入室しても同じシーン内では再び排出しません。

宝箱を増やすときは `TreasureChestSpawner` を複製するか、空のエンティティに `SceneEntitySpawnerComponent` を追加して `Entity Asset` に `entities/TreasureChest.entity` を指定します。スポナーの Transform で出現位置を決め、Scene ビューの `Game Debug` で出現予定を確認できます。

宝箱の `TreasureChestComponent` では次を設定できます。

- `lid`：フタを回すオブジェクト。サンプルではフタの後ろにある `ChestLidPivot` を指定しています。回転はそのオブジェクトのローカル X 軸です。
- `openDistance`：プレイヤーに反応する距離。`openDuration` と `lidOpenAngle` は開く秒数と回転角（ラジアン）です。
- `itemAsset`：排出する `.entity` アセット。`ItemComponent` と `TransformComponent` が必要です。
- `spawnOffset` と `launchVelocity`：宝箱のローカル座標での出現位置と初速度。`gravity` は落下の加速度です。
- `floorOffset`：宝箱の中心から床までの高さ。現在の床にはコライダーがないため、床の検出はせずこの高さに着地します。初期値は `-0.5` です。

アイテムは着地後にプレイヤーと接触すると取得され、`ItemComponent` の設定をプレイヤーの `StatusComponent` に適用して消えます。直接シーンに配置したアイテムは、最初から取得可能です。

- `healthOperation` / `healthValue`：HP への操作と値。
- `attackOperation` / `attackValue`：攻撃力への操作と値。
- 操作は `None`、`Add`（増加）、`Subtract`（減少）、`Set`（指定値）から選べます。両方のステータスを同時に変更できます。HP と攻撃力は 0 未満にならず、整数の上限を超えません。現在、HP の最大値は設定されていません。
- `pickupRadius`：取得判定に使う球の半径。相手は Player タグと StatusComponent を持つ生存中のプレイヤーです。
- `floorClearance`：着地時の床からアイテム中心までの高さ。見た目の大きさに合わせて設定します。

宝箱の設定やアイテムの種類を変える場合は、宝箱のエンティティアセットを編集するか、複製して別の `itemAsset` を指定し、そのアセットをスポナーに設定してください。アイテムが排出されない場合は、実行ログにアセットのパスや必要なコンポーネントのエラーを表示します。
