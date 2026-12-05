# 当たり判定グループ

Game Config の Collision Groups で、プロジェクトごとにグループを追加・削除できます。Collision Pairs では、グループの組み合わせごとにチェックが付いていれば当たり、外すと通過します。組み合わせは対称で、追加直後はすべて当たります。

各 Sphere / AABB / OBB Collider の Collision Group からグループを選びます。初期値 `All` はすべてのグループと判定します。プレイヤーが発射する反射球は Ricochet Combat Component の Ball Collision Group で設定します。Collision Trigger の Accepted Groups は、どのグループからの接触を処理するかを絞るための設定です。空なら絞り込みません。

古いシーンのビットマスクは、グループを選ぶまで旧設定として維持します。Inspector に `Legacy (choose a group)` と表示された場合、名前付きのグループを選ぶとそのコライダーは新しい設定に移ります。古い Collision Trigger にフィルターが残っている場合は Clear legacy filter で解除できます。グループを削除してもシーン内の参照名は消えないため、対象のコライダーを確認して選び直してください。

Game Config の変更は Save Game Config で保存し、ゲームを再起動すると反映されます。
