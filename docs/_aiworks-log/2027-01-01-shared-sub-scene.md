# 共有サブシーンの配置と描画

- ブランチ `feat/gameplay`
- 作業開始時 HEAD `6bb9049a79f4dfa2219269da4feeb190a8c12327`
- 依頼　Shared 専用の SubSceneComponent を実装し エディタでシーン名を選択できるようにする
- Components の標準登録と CMake に SubSceneComponent を追加した　保存対象は sceneName と visible のみ
- RenderingFramework と GameSceneManager で既存の名前登録を優先し 未登録の参照先は初期化時に名前ごとに一度だけ生成する　描画時は親のカメラと深度を共有し 3D モデルだけを配置ごとに展開する　循環は現在の経路で止め 内部の SceneRenderingComponent は事前描画の探索対象に含めた
- IGraphicEngine と D3D12GraphicEngine および RenderCommandExecuter に合成後の行列を渡し 回転と非一様スケールの再分解を避けた
- ImGuiArchive で読み込み済みアセットの選択欄を共有した　SceneDataEditor と AssetBrowser でプレビュー用の参照を再利用し Scene と Game の両ビューで同じ配置を描画する
- VS 2026 x64 RelWithDebInfo の既定ターゲットと SceneDataEditor をビルドし CTest 全7件に合格した　一時テストで Player.scene の複数配置と入れ子と循環と非表示とテクスチャ参照を描画 API への入力で確認した　ImGui の選択と JSON 復元も確認した　実画面は未確認
