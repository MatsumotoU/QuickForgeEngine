# Windows PowerShell 5.1 でゲームプロジェクトの選択先を保存する。
Add-Type -AssemblyName System.Windows.Forms
[System.Windows.Forms.Application]::EnableVisualStyles()

$workingDirectory = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$configPath = Join-Path $workingDirectory 'EditorConfig.json'
try {
    # ビルド後は実際の出力先を使い、手動起動では標準の Debug 出力先を基準にする。
    $editorExecutable = $env:QFE_EDITOR_EXECUTABLE
    if (-not $editorExecutable) {
        $editorExecutable = Join-Path $workingDirectory '..\generated\outputs\Debug\GameEditor.exe'
    }
    $executableDirectory = [IO.Path]::GetDirectoryName([IO.Path]::GetFullPath($editorExecutable))

    if (-not (Test-Path -LiteralPath $configPath -PathType Leaf)) {
        throw "EditorConfig.json が見つかりません: $configPath"
    }
    $config = Get-Content -LiteralPath $configPath -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($null -eq $config -or $config -is [array] -or $config -isnot [PSCustomObject]) {
        throw 'EditorConfig.json は JSON オブジェクトである必要があります。'
    }
    $dialog = New-Object System.Windows.Forms.FolderBrowserDialog
    $dialog.Description = 'ゲームプロジェクトのルートを選択してください。新しいフォルダーも作成できます。'
    $dialog.ShowNewFolderButton = $true
    if ($config.project_root) {
        $initial = [string]$config.project_root
        if (-not [IO.Path]::IsPathRooted($initial)) {
            # 旧設定の相対パスからも、選択済みのフォルダーを復元する。
            $baseDirectory = if ($config.project_root_base -ceq 'executable') { $executableDirectory } else { $workingDirectory }
            $initial = [IO.Path]::GetFullPath([IO.Path]::Combine($baseDirectory, $initial))
        }
        if (Test-Path -LiteralPath $initial -PathType Container) { $dialog.SelectedPath = [IO.Path]::GetFullPath($initial) }
    }
    if ($dialog.ShowDialog() -ne [System.Windows.Forms.DialogResult]::OK) { return }
    $selectedPath = [IO.Path]::GetFullPath($dialog.SelectedPath)
    $savedPath = $selectedPath
    # ドライブや共有名が異なる場合は相対パスにできないため、絶対パスを使う。
    if ([IO.Path]::GetPathRoot($executableDirectory) -eq [IO.Path]::GetPathRoot($selectedPath)) {
        # PowerShell 5.1 では Path.GetRelativePath が使えないため、ディレクトリを表す URI 同士で求める。
        $baseUri = [Uri]($executableDirectory.TrimEnd('\') + '\')
        $selectedUri = [Uri]($selectedPath.TrimEnd('\') + '\')
        $savedPath = [Uri]::UnescapeDataString($baseUri.MakeRelativeUri($selectedUri).OriginalString).TrimEnd('/')
        if (-not $savedPath) { $savedPath = '.' }
    }
    $config | Add-Member -NotePropertyName project_root -NotePropertyValue $savedPath -Force
    $config | Add-Member -NotePropertyName project_root_base -NotePropertyValue 'executable' -Force
    $json = $config | ConvertTo-Json -Depth 100
    # 保存に失敗しても、途中まで書かれた JSON がエディターから読み込まれないようにする。
    $temporaryConfig = Join-Path $workingDirectory ([IO.Path]::GetRandomFileName())
    try {
        [IO.File]::WriteAllText($temporaryConfig, $json + [Environment]::NewLine, (New-Object System.Text.UTF8Encoding($false)))
        [IO.File]::Replace($temporaryConfig, $configPath, [NullString]::Value)
    } finally {
        [IO.File]::Delete($temporaryConfig)
    }
    [System.Windows.Forms.MessageBox]::Show("プロジェクトを設定しました。エディタを project フォルダーから起動してください。`n$($dialog.SelectedPath)", 'QuickForge', 'OK', 'Information') | Out-Null
} catch {
    [System.Windows.Forms.MessageBox]::Show($_.Exception.Message, 'QuickForge', 'OK', 'Error') | Out-Null
    exit 1
} finally {
    if ($dialog) { $dialog.Dispose() }
}
