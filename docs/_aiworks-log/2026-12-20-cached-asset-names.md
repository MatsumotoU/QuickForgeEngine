# キャッシュ済みアセットの名前一覧

- ブランチ `feat/gameplay`
- 開始時 HEAD `bdb23d62fd4bb99478690caf72bc9a4f42e06f8a`
- 依頼　実装途中のアセット名取得 API を引き継ぎ 各登録先から名前の配列を返す
- `graphics/dx12/TextureLoader`　Find と同じ条件でファイル由来の通常画像とキューブマップを分離し 名前順で返す
- `graphics/dx12/MeshRegister` と `RenderCommandExecuter.cpp`　組み込み形状と分割メッシュの検索名を取得するため登録中の名前を列挙 描画専用メッシュは登録時に区別して除外
- `IGraphicEngine` と `D3D12GraphicEngine`　未実装の宣言の Registed を Registered に修正し テクスチャ種別を指定できるよう変更
- `IQuickForgeEngine` と `WindowsQuickForgeEngine`　3つの取得関数を実装し const の不一致と説明を修正 戻り値は移動可能な std::vector<std::string>
- `project/editor`　候補更新時に一覧を取得して Inspector と Hierarchy と OBJ 配置で共有 GLB は既存の設定編集用にファイルから候補を補完 シーンや .entity の選択は引き続きファイルを使用
- 参照先と差分の空白を確認 ビルドと実行確認は未実施
