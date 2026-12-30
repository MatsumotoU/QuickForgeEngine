# エディタ起動時の作業ディレクトリと致命的なエラーの処理

- ブランチ `feat/gameplay`
- 作業開始時の HEAD `259130b915487a019ea660a00631e35ffba6052a`
- 依頼内容　CMake で作業ディレクトリを指定し 最適化構成でも致命的なエラーを有効にする

## 変更箇所と理由

- ルートと各アプリの CMake 設定で Sandbox と SceneDataEditor と MechaDungeon のデバッガー作業ディレクトリを共通の project に指定
- `project/editor/EditorWorkingDirectory.h` と `main.cpp` で起動元にシェーダーディレクトリがない場合だけ CMake 指定先を使用　F5 が exe の配置先で起動する場合にも対応
- `EngineDefines.h` と `ErrorList.h/.cpp` で致命的なシステムエラーを全構成で記録し例外を送出　デバッグブレークと回復可能なエラーの条件は維持
- `ShaderCompiler.cpp` でファイル読み込み失敗時に絶対パスと HRESULT を報告し 後続のリフレクション処理への進行を防止
- `project/tests` に exe の出力先から最初の CS をコンパイルしてリフレクションし 最適化構成ではファイル欠落時の例外も検証する EditorStartupTests を追加

## 確認結果

- VS2026 x64 RelWithDebInfo の3アプリの生成済みプロジェクトで作業ディレクトリが project であることを確認
- SceneDataEditor と各テストのビルドに成功　CTest は全5件成功
- F5 時のログと同じ exe の配置先からエディタ本体を起動し ウィンドウへの終了要求後に終了コード 0 を確認　Visual Studio の F5 操作自体は未確認

## 関連する既存の問題

- `RootParameter.cpp` の Debug 用 CheckIntegrityData はポインタが非 null の場合に未検出と報告している　判定を == nullptr に変更する案　今回の起動経路外のため未変更
- `ShaderCompiler.cpp` と `ShaderReflection.h` の既存コメントは和文句読点の整理を推奨
