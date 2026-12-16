# CMake ターゲット定義の分割

- ブランチ `feat/gameplay`
- 開始時 HEAD `f3bb12cf807075fecfeeb4b1eff0f088da2ae00e`
- 依頼　Visual Studio で各ターゲットの実フォルダーにファイルを追加しやすくする

## 変更

- ルートの CMakeLists.txt に共通設定と SDK 検出を残し add_subdirectory で各ターゲットを登録
- project 配下のエンジンと外部ライブラリと Sandbox とテストの計20か所に CMakeLists.txt を配置し ソースを各フォルダー基準で明示
- PCH と Sandbox の作業ディレクトリはルートを基準にして分割前の参照先を維持
- .gitignore で project 配下の CMakeLists.txt を除外対象から外し Git で管理可能にした

## 確認

別の生成先で VS2022 と VS2026 の x64 プロジェクトを生成し 20ターゲットのソース一覧とプロジェクト参照を既存の生成結果と照合して一致を確認
VS2026 は自動検出できなかったため確認時のみインストール先とバージョンを指定
ビルドとテストの実行および IDE の新規項目ダイアログの確認は未実施
