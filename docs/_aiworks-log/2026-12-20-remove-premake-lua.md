# Premake 用 Lua ファイルの削除

- ブランチ `feat/gameplay`
- 開始時 HEAD `bdb23d62fd4bb99478690caf72bc9a4f42e06f8a`
- 依頼　Premake 用の Lua ファイルを削除
- CMake への移行に伴い `project/` 配下に残っていた QuickForgeEngine ProjectGenerator 生成の `premake.lua` 27件を削除
- `project/premake5.lua` と `project/editor/premake.lua` は作業開始時点で削除済み
- ビルド確認は未実施
