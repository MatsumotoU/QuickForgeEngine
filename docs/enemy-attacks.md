# 敵の攻撃と死亡演出

遭遇部屋に登録した `Enemy` タグ付きの敵に `EnemyAttackComponent` を付けると、戦闘開始後、最も近い `Player` タグ付きプレイヤーに向かって弾を一定間隔で発射します。現在のメインシーンの敵と、敵エンティティのアセットには設定済みです。

- `shotInterval`：発射間隔（秒）。0 以下なら発射しません。
- `bulletAsset`：発射するエンティティのアセット。初期値は `entities/EnemyBullet.entity`。

弾のアセットには `EnemyBulletComponent`、`TransformComponent`、`SphereColliderComponent` が必要です。`EnemyBulletComponent` の `speed`、`lifetime`、`attackPower` で弾の速さ・寿命・攻撃力を設定します。`lifetime` が 0 以下なら寿命による削除は行いません。プレイヤーに当たったときは弾自身の `attackPower` 分の HP を減らし、弾は消えます。最後の一撃になった弾は死亡画面に残します。壁に当たった弾も消えます。

味方の反射球は `FriendlyProjectile`、標準の敵弾は `EnemyProjectile` グループです。Game Config の Collision Pairs でこの組み合わせを通過に設定しています。別の敵弾アセットを使う場合は、Sphere Collider の Collision Group に `EnemyProjectile` を選んでください。

被弾したプレイヤーや敵に `DamageMotionComponent` があると、赤く点滅して少しのけぞります。`duration` は演出の秒数、`flashFrequency` は点滅の回数／秒、`recoilAngle` は最大角度（ラジアン）です。連続で被弾した場合も元の色と角度を保って演出をやり直します。

プレイヤーの HP が 0 になると、`DeathScreenComponent` に記録したプレイヤー・最後に当たったもの・攻撃した敵を赤く、その他の 3D 映像と背景を黒で表示します。操作や新たなダメージを止め、動きとアニメーションを徐々に遅くしながら画面全体を黒へフェードし、タイトルシーンへ移動します。敵との直接接触で倒れた場合は、プレイヤーと接触した敵を赤くします。敵弾の発射元が先に倒れていた場合は、その敵が最後にいた位置の姿を表示します。表示処理はフレームワーク経由の DirectX で行います。

`DeathScreenComponent` の `duration` は演出時間（秒）、`initialTimeScale` は死亡直後の時間倍率（初期値 0.25）、`minimumTimeScale` は最後の時間倍率、`titleScene` は `assets/scenes` からの遷移先です。演出は実時間で進むため、時間倍率を 0 にしてもフェードは終了します。遷移先が存在しない場合はエラーを記録し、黒い画面で待機します。

最後の一撃の直後、メインカメラの視野角は `hitFovDegrees`（初期値 30 度）に切り替わり、`fovRecoveryDuration`（初期値 1 秒）かけて通常の視野角に戻ります。復帰時間はスローモーションの影響を受けない実時間です。

接触トリガーによる HP 変更も最後の接触相手を記録します。接触情報がないイベントなどで HP が 0 になった場合は、原因を特定できないためプレイヤーのみを赤く表示します。ほかの物体に隠れている部分は表示されません。

現在の当たり判定はコライダーのローカル位置を使うため、敵・弾・プレイヤーは親なしで配置してください。死亡画面の色分け対象は 3D モデルです。死亡時はスプライトとパーティクルを非表示にします。
