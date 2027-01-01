# 参照先シーンの描画結果をモデルとスプライトへ適用

- ブランチ `feat/gameplay`
- 作業開始時 HEAD `501576ed0c330a7ae297e9b25bba8dec624e84b3`
- 依頼　SceneDrawContext を使った依存シーンの描画とゲーム側の接続を完成させる
- `RenderingFramework.h` と `windows/RenderingFramework.cpp` で単一シーンの描画処理を共通化した　モデルとスプライトは同じエンティティが参照する描画済みテクスチャを優先し 未解決なら通常画像を使う
- 最終シーンの深度を先に確保し バッファ不足時も警告を出して最終描画を続ける
- `GameSceneManager.h` と `GameSceneManager.cpp` でシーン名の対応表とプールをコンテキストに集約した　生成失敗を除外し フレームごとに使用位置と描画結果だけをリセットする
- VS 2026 x64 RelWithDebInfo 全体ビルドと CTest 全7件に成功　描画 API を記録する一時テストで参照先の共有と描画順およびプール不足時と旧 API の通常画像への復帰を確認した　実機画面は未確認
