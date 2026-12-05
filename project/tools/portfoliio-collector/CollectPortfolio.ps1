$ErrorActionPreference = 'Stop'

function Write-CollectionLog([string]$Message) {
    $line = '[{0:yyyy-MM-dd HH:mm:ss}] {1}' -f (Get-Date), $Message
    Write-Host $line
    [IO.File]::AppendAllText($logPath, $line + [Environment]::NewLine, [Text.UTF8Encoding]::new($false))
}

function Show-CollectionStep([string]$Message, [int]$Number, [int]$Total) {
    $status = "工程 $Number / $Total - $Message"
    Write-CollectionLog $status
    # 表示する割合は通信量ではなく、完了した工程数から求める。
    Write-Progress -Id 0 -Activity 'ポートフォリオの収集' -Status $status -PercentComplete ([math]::Floor(100 * ($Number - 1) / $Total))
}

function Save-RemoteFile([string]$Url, [string]$Path, [int]$TimeoutSec, [hashtable]$Headers) {
    # Invoke-WebRequest 独自の表示を抑え、全体のプログレスバーと重ならないようにする。
    $ProgressPreference = 'SilentlyContinue'
    $request = @{ Uri = $Url; OutFile = $Path; TimeoutSec = $TimeoutSec; UseBasicParsing = $true }
    if ($Headers) { $request.Headers = $Headers }
    Invoke-WebRequest @request
}

function Get-SlidesPdfUrl([string]$ShareUrl, [string]$Field) {
    $slidesUri = $null
    if (-not [Uri]::TryCreate($ShareUrl, [UriKind]::Absolute, [ref]$slidesUri) -or
        $slidesUri.Scheme -ne 'https' -or $slidesUri.Host -ne 'docs.google.com' -or
        $slidesUri.AbsolutePath -cnotmatch '^/presentation/d/(?<id>[A-Za-z0-9_-]+)(?:/(?:edit|view|preview|present|copy|export/pdf))?/?$') {
        throw "$Field に Google スライドの共有 URL を指定してください。"
    }

    # 共有リンクの資料 ID を使い、PDF を返す URL に組み替える。
    "https://docs.google.com/presentation/d/$($Matches['id'])/export/pdf$($slidesUri.Query)"
}

function Save-SlidesPdf([string]$Url, [string]$Path) {
    Save-RemoteFile $Url $Path 120

    # ログイン画面などの HTML を PDF として保存しない。
    $header = New-Object byte[] 5
    $stream = [IO.File]::OpenRead($Path)
    try {
        $bytesRead = $stream.Read($header, 0, $header.Length)
    } finally {
        $stream.Dispose()
    }
    if ($bytesRead -ne $header.Length -or [Text.Encoding]::ASCII.GetString($header) -cne '%PDF-') {
        throw 'PDF を受信できませんでした。ログインせずに閲覧とダウンロードができる共有リンクを指定してください。'
    }
}

function Get-DriveVideoDownloadUrl([string]$ShareUrl, [string]$Field) {
    $driveUri = $null
    if (-not [Uri]::TryCreate($ShareUrl, [UriKind]::Absolute, [ref]$driveUri) -or
        $driveUri.Scheme -ne 'https' -or -not $driveUri.IsDefaultPort) {
        throw "$Field に Google Drive のファイル共有 URL を指定してください。"
    }

    # ファイルの閲覧 URL やダウンロード URL から同じファイル ID を取り出す。
    $fileId = if ($driveUri.Host -eq 'drive.google.com' -and
        $driveUri.AbsolutePath -cmatch '^/file/d/([A-Za-z0-9_-]+)(?:/(?:view|preview))?/?$') {
        $Matches[1]
    } elseif ((($driveUri.Host -eq 'drive.google.com' -and $driveUri.AbsolutePath -cin '/open', '/uc') -or
            ($driveUri.Host -eq 'drive.usercontent.google.com' -and $driveUri.AbsolutePath -ceq '/download')) -and
        $driveUri.Query -cmatch '[?&]id=([A-Za-z0-9_-]+)(?:&|$)') {
        $Matches[1]
    }
    if (-not $fileId) { throw "$Field に Google Drive のファイル共有 URL を指定してください。" }

    $downloadUrl = "https://drive.usercontent.google.com/download?id=$fileId&export=download&confirm=t"
    if ($driveUri.Query -cmatch '[?&]resourcekey=([A-Za-z0-9_-]+)(?:&|$)') {
        $downloadUrl += "&resourcekey=$($Matches[1])"
    }
    $downloadUrl
}

function Save-DriveVideo([string]$Url, [string]$Path) {
    # 応答のヘッダーで形式を確認し、大きな動画もメモリに読み込まずファイルへ書き出す。
    Add-Type -AssemblyName System.Net.Http
    $client = [Net.Http.HttpClient]::new()
    $timeout = [Threading.CancellationTokenSource]::new([TimeSpan]::FromMinutes(30))
    try {
        $response = $client.GetAsync($Url, [Net.Http.HttpCompletionOption]::ResponseHeadersRead, $timeout.Token).GetAwaiter().GetResult()
        try {
            [void]$response.EnsureSuccessStatusCode()
            $headers = $response.Content.Headers
            $mediaType = $headers.ContentType.MediaType
            if ($mediaType -notlike 'video/*' -and $mediaType -notin 'application/octet-stream', 'binary/octet-stream') {
                throw '動画をダウンロードできませんでした。ログインせずダウンロードできる共有リンクか確認してください。'
            }

            # 元ファイルの拡張子を優先し、ファイル名が返らない場合は動画のメディア型を使う。
            $fileName = $headers.ContentDisposition.FileNameStar
            if (-not $fileName) { $fileName = ([string]$headers.ContentDisposition.FileName).Trim('"') }
            $extension = [IO.Path]::GetExtension($fileName)
            if ($extension -notin '.mp4', '.m4v', '.mov', '.webm', '.mkv', '.avi', '.wmv', '.mpeg', '.mpg', '.ogv', '.3gp', '.3g2') {
                $extensions = @{
                    'video/mp4' = '.mp4'; 'video/x-m4v' = '.m4v'; 'video/quicktime' = '.mov'
                    'video/webm' = '.webm'; 'video/x-matroska' = '.mkv'; 'video/x-msvideo' = '.avi'
                    'video/x-ms-wmv' = '.wmv'; 'video/mpeg' = '.mpeg'; 'video/ogg' = '.ogv'
                    'video/3gpp' = '.3gp'; 'video/3gpp2' = '.3g2'
                }
                $extension = $extensions[$mediaType]
                if (-not $extension) { throw '動画ファイルの形式を確認できませんでした。MP4 などの動画ファイルを指定してください。' }
            }

            $outputStream = [IO.File]::Create($Path)
            try {
                $videoStream = $response.Content.ReadAsStreamAsync().GetAwaiter().GetResult()
                try {
                    [void]$videoStream.CopyToAsync($outputStream, 81920, $timeout.Token).GetAwaiter().GetResult()
                } finally {
                    $videoStream.Dispose()
                }
                if ($outputStream.Length -eq 0) { throw '取得した動画ファイルが空です。' }
            } finally {
                $outputStream.Dispose()
            }
            "IntroductionVideo$($extension.ToLowerInvariant())"
        } finally {
            $response.Dispose()
        }
    } finally {
        $client.Dispose()
        $timeout.Dispose()
    }
}

function Get-ExclusionNames($Entries, [string]$Field) {
    # 配列を省略した作品では除外を行わず、指定された名前は大文字と小文字を区別しない。
    if ($null -ne $Entries -and $Entries -isnot [array]) {
        throw "$Field は配列で指定してください。"
    }
    $names = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach ($entry in $Entries) {
        if ($entry -isnot [string] -or [string]::IsNullOrWhiteSpace($entry) -or
            $entry -in '.', '..' -or $entry.IndexOfAny([IO.Path]::GetInvalidFileNameChars()) -ge 0) {
            throw "$Field にはパスやワイルドカードを含まない名前を指定してください。"
        }
        if ($Field -eq 'excludeExtensions' -and -not $entry.StartsWith('.')) {
            $entry = ".$entry"
        }
        [void]$names.Add($entry)
    }
    # PowerShell が空の集合を出力時に展開すると、呼び出し元で null になる。
    return ,$names
}

function Get-IncludedPaths($Entries) {
    if ($null -ne $Entries -and $Entries -isnot [array]) { throw 'includeSourcePaths は配列で指定してください。' }
    $paths = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    foreach ($path in $Entries) {
        if ($path -isnot [string] -or [string]::IsNullOrWhiteSpace($path) -or
            $path.Contains('\') -or $path.Contains(':') -or $path.StartsWith('/') -or $path.EndsWith('/') -or
            @($path.Split('/') | Where-Object { $_ -in '', '.', '..' }).Count -gt 0) {
            throw 'includeSourcePaths にはリポジトリからの相対ファイルパスを / 区切りで指定してください。'
        }
        if (-not $paths.Add($path)) { throw "includeSourcePaths に重複があります: $path" }
    }
    return ,$paths
}

function Add-WorkSource($Archive, [string]$SourceZipPath, $Work) {
    $sourceArchive = [IO.Compression.ZipFile]::OpenRead($SourceZipPath)
    $activity = "$($Work.Name) のソースコードを ZIP に格納"
    try {
        $sourceFileCount = 0
        $remainingPaths = [Collections.Generic.HashSet[string]]::new($Work.IncludedPaths, [StringComparer]::Ordinal)
        $totalEntries = $sourceArchive.Entries.Count
        $checkedEntries = 0
        $updateInterval = [math]::Max(1, [math]::Ceiling($totalEntries / 100))
        Write-Progress -Id 1 -ParentId 0 -Activity $activity -Status "確認済み 0 / $totalEntries 項目" -PercentComplete 0
        foreach ($entry in $sourceArchive.Entries) {
            # 除外した項目も確認済みとして数え、およそ 1% ごとに表示を更新する。
            if ($checkedEntries -gt 0 -and $checkedEntries % $updateInterval -eq 0) {
                Write-Progress -Id 1 -ParentId 0 -Activity $activity -Status "確認済み $checkedEntries / $totalEntries 項目" -PercentComplete ([math]::Floor(100 * $checkedEntries / $totalEntries))
            }
            $checkedEntries++
            # GitHub が付ける最上位フォルダーを外し、作品の Source フォルダーに格納する。
            $parts = $entry.FullName.TrimEnd('/').Split('/')
            if ($entry.FullName.Contains('\') -or $entry.FullName.Contains(':') -or
                $parts -contains '' -or $parts -contains '.' -or $parts -contains '..') {
                throw 'ソース ZIP に無効なパスが含まれています。'
            }
            if ($parts.Length -lt 2) { continue }

            $isDirectory = $entry.FullName.EndsWith('/')
            $name = $parts[-1]
            if (-not $isDirectory -and ($Work.Files.Contains($name) -or $Work.Extensions.Contains([IO.Path]::GetExtension($name)))) {
                continue
            }

            # ファイル名と同名のディレクトリもあり得るため、フォルダーの部分だけを判定する。
            $lastDirectory = $parts.Length - 1 - [int](-not $isDirectory)
            $skip = $false
            for ($index = 1; $index -le $lastDirectory; $index++) {
                if ($Work.Directories.Contains($parts[$index])) {
                    $skip = $true
                    break
                }
            }
            if ($skip) { continue }

            $relativePath = $entry.FullName.Substring($entry.FullName.IndexOf('/') + 1)
            if ($Work.IncludedPaths.Count -gt 0) {
                if ($isDirectory -or -not $Work.IncludedPaths.Contains($relativePath)) { continue }
                [void]$remainingPaths.Remove($relativePath)
            }
            $destinationEntry = $Archive.CreateEntry("$($Work.Name)/Source/$relativePath")
            if ($isDirectory) { continue }

            # ソースをディスクへ展開せず、対象ファイルの内容だけを ZIP へ直接コピーする。
            $sourceStream = $entry.Open()
            try {
                $destinationStream = $destinationEntry.Open()
                try {
                    $sourceStream.CopyTo($destinationStream)
                } finally {
                    $destinationStream.Dispose()
                }
            } finally {
                $sourceStream.Dispose()
            }
            $sourceFileCount++
        }
        if ($remainingPaths.Count -gt 0) { throw ('指定したソースが見つからないか除外されています: ' + ($remainingPaths -join ', ')) }
        if ($sourceFileCount -eq 0) {
            throw 'ZIP に含めるソースファイルがありません。除外設定を確認してください。'
        }
    } finally {
        Write-Progress -Id 1 -ParentId 0 -Activity $activity -Completed
        $sourceArchive.Dispose()
    }
    $sourceFileCount
}

# 起動した場所に関係なく、BAT と同じフォルダーから設定と出力先を決める。
$settingsPath = Join-Path $PSScriptRoot 'CollectPortfolio.json'
$outputDirectory = Join-Path $PSScriptRoot 'generate'
$stagingDirectory = Join-Path $PSScriptRoot ('.work-' + [Guid]::NewGuid().ToString('N'))
$logPath = Join-Path $PSScriptRoot 'CollectPortfolio.log'
$runTime = [Diagnostics.Stopwatch]::StartNew()

try {
    [void][IO.Directory]::CreateDirectory($outputDirectory)
    Write-CollectionLog '収集を開始しました。CollectPortfolio.json を確認しています。'
} catch {
    Write-Host "ログを開始できませんでした。 $($_.Exception.Message)"
    exit 1
}

try {
    $settings = Get-Content -LiteralPath $settingsPath -Raw -Encoding UTF8 | ConvertFrom-Json
    $portfolioPdfUrl = Get-SlidesPdfUrl $settings.slidesUrl 'slidesUrl'
    $zipName = [string]$settings.zipName
    $reservedName = '^(CON|PRN|AUX|NUL|COM[1-9¹²³]|LPT[1-9¹²³]) *(?:\.|$)'
    if ($zipName -notmatch '^.+\.zip$' -or $zipName.IndexOfAny([IO.Path]::GetInvalidFileNameChars()) -ge 0 -or
        $zipName -match $reservedName) {
        throw 'zipName に .zip で終わるファイル名を指定してください。'
    }
    if ($settings.works -isnot [array] -or $settings.works.Count -eq 0) {
        throw 'works に作品を1件以上、配列で指定してください。'
    }

    # ZIP を展開したときの名前衝突を避けるため、作品名と直下の資料名を確認する。
    $workNames = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    [void]$workNames.Add('Portfolio.pdf')
    [void]$workNames.Add('ReadMe.md')
    $works = foreach ($item in $settings.works) {
        $name = [string]$item.name
        if ($item.name -isnot [string] -or [string]::IsNullOrWhiteSpace($name) -or $name -ne $name.Trim() -or
            $name.EndsWith('.') -or $name.IndexOfAny([IO.Path]::GetInvalidFileNameChars()) -ge 0 -or $name -match $reservedName) {
            throw 'works の name にフォルダー名として使える作品名を指定してください。'
        }
        if (-not $workNames.Add($name)) {
            throw "作品名 $name は ZIP 内の別の名前と重複しています。"
        }

        # 制作情報が分からない作品は null のまま登録できるようにする。
        foreach ($field in @('teamSize', 'productionDays')) {
            $value = $item.$field
            if ($null -ne $value -and (($value -isnot [int] -and $value -isnot [long]) -or $value -lt 1)) {
                throw "$name の $field は正の整数または null で指定してください。"
            }
        }

        $commitUri = $null
        if (-not [Uri]::TryCreate([string]$item.sourceUrl, [UriKind]::Absolute, [ref]$commitUri) -or
            $commitUri.Scheme -ne 'https' -or $commitUri.Host -ne 'github.com' -or
            -not $commitUri.IsDefaultPort -or
            $commitUri.AbsolutePath -notmatch '^/(?<owner>[A-Za-z0-9-]+)/(?<repo>[A-Za-z0-9_.-]+)/commit/(?<sha>[a-f0-9]{7,40})/?$') {
            throw "$name の sourceUrl に GitHub のコミット URL を指定してください（https://github.com/OWNER/REPO/commit/SHA）。"
        }

        # ソース取得用の API URL と、ReadMe から開くコミット詳細ページの URL を用意する。
        $sourceUrl = "https://api.github.com/repos/$($Matches['owner'])/$($Matches['repo'])/zipball/$($Matches['sha'])"
        $commitUrl = "https://github.com$($commitUri.AbsolutePath)"
        $programPdfUrl = if (-not [string]::IsNullOrWhiteSpace([string]$item.programSlidesUrl)) {
            Get-SlidesPdfUrl $item.programSlidesUrl "$name の programSlidesUrl"
        }
        $videoDownloadUrl = if (-not [string]::IsNullOrWhiteSpace([string]$item.videoUrl)) {
            Get-DriveVideoDownloadUrl $item.videoUrl "$name の videoUrl"
        }

        @{
            Name = $name
            TeamSize = $item.teamSize
            ProductionDays = $item.productionDays
            SourceUrl = $sourceUrl
            CommitUrl = $commitUrl
            ProgramPdfUrl = $programPdfUrl
            VideoDownloadUrl = $videoDownloadUrl
            IncludedPaths = (Get-IncludedPaths $item.includeSourcePaths)
            Directories = (Get-ExclusionNames $item.excludeDirectories 'excludeDirectories')
            Files = (Get-ExclusionNames $item.excludeFiles 'excludeFiles')
            Extensions = (Get-ExclusionNames $item.excludeExtensions 'excludeExtensions')
        }
    }
} catch {
    Write-CollectionLog "失敗 - CollectPortfolio.json を確認してください。 $($_.Exception.Message)"
    exit 1
}

# 作品ごとにソースの取得と格納があり、設定された説明資料と動画の取得も数える。
$workCount = @($works).Count
$programPdfCount = @($works | Where-Object { $_.ProgramPdfUrl }).Count
$videoCount = @($works | Where-Object { $_.VideoDownloadUrl }).Count
$totalSteps = 5 + (2 * $workCount) + $programPdfCount + $videoCount
$stepNumber = 0
Write-CollectionLog "設定を確認しました。作品 $workCount 件、プログラム説明資料 $programPdfCount 件、紹介動画 $videoCount 件。"

# 作品ごとに一時ファイルを使い回し、全部の取得が成功してから前回の ZIP を置き換える。
$sourceZipPath = Join-Path $stagingDirectory 'source.zip'
$portfolioPdfPath = Join-Path $stagingDirectory 'Portfolio.pdf'
$readmePath = Join-Path $stagingDirectory 'ReadMe.md'
$programPdfPath = Join-Path $stagingDirectory 'ProgramDescription.pdf'
$videoPath = Join-Path $stagingDirectory 'video.download'
$zipTempPath = Join-Path $stagingDirectory 'bundle.zip'
$zipPath = Join-Path $outputDirectory $zipName

$step = '作業フォルダーの作成'
try {
    [void][IO.Directory]::CreateDirectory($stagingDirectory)

    $sourceHeaders = @{ Accept = 'application/vnd.github+json' }
    # GitHub の認証情報は環境変数から受け取り、Google のリクエストには渡さない。
    if ($env:GITHUB_TOKEN) {
        $sourceHeaders['Authorization'] = "Bearer $env:GITHUB_TOKEN"
    }

    $step = 'ポートフォリオ PDF の取得'
    Show-CollectionStep $step (++$stepNumber) $totalSteps
    Save-SlidesPdf $portfolioPdfUrl $portfolioPdfPath

    $step = 'ZIP の作成'
    Show-CollectionStep $step (++$stepNumber) $totalSteps
    Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
    $archive = [IO.Compression.ZipFile]::Open($zipTempPath, [IO.Compression.ZipArchiveMode]::Create)
    try {
        [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $portfolioPdfPath, 'Portfolio.pdf')
        foreach ($work in $works) {
            $step = "$($work.Name) のソースコードの取得"
            Show-CollectionStep $step (++$stepNumber) $totalSteps
            Save-RemoteFile $work.SourceUrl $sourceZipPath 600 $sourceHeaders

            $step = "$($work.Name) のソースコードの格納"
            Show-CollectionStep $step (++$stepNumber) $totalSteps
            $writtenFileCount = Add-WorkSource $archive $sourceZipPath $work
            Write-CollectionLog "$($work.Name) のソースファイル $writtenFileCount 件を格納しました。"
            Remove-Item -LiteralPath $sourceZipPath

            if ($work.ProgramPdfUrl) {
                $step = "$($work.Name) のプログラム説明資料の取得"
                Show-CollectionStep $step (++$stepNumber) $totalSteps
                Save-SlidesPdf $work.ProgramPdfUrl $programPdfPath
                [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $programPdfPath, "$($work.Name)/ProgramDescription.pdf")
                Remove-Item -LiteralPath $programPdfPath
            }
            if ($work.VideoDownloadUrl) {
                $step = "$($work.Name) の紹介動画の取得と格納"
                Show-CollectionStep $step (++$stepNumber) $totalSteps
                $work.VideoFileName = Save-DriveVideo $work.VideoDownloadUrl $videoPath
                # 動画は既に圧縮されているため、ZIP では再圧縮せず格納する。
                [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $videoPath, "$($work.Name)/$($work.VideoFileName)", [IO.Compression.CompressionLevel]::NoCompression)
                Remove-Item -LiteralPath $videoPath
            }
        }

        # 動画の拡張子は取得時に決まるため、リンクを含む ReadMe は全作品の格納後に作る。
        $step = 'ReadMe.md の作成'
        Show-CollectionStep $step (++$stepNumber) $totalSteps
        $readme = @(
            '# 作品ポートフォリオ'
            ''
            '[ポートフォリオ PDF](./Portfolio.pdf)'
            foreach ($work in $works) {
                # 表示名とリンク先を別々に変換し、日本語や空白のある作品名でもリンクできるようにする。
                $heading = $work.Name -replace '([\\\x60*_\[\]{}()#!&~])', '\$1'
                $workLink = [Uri]::EscapeDataString($work.Name)
                $teamSize = if ($null -eq $work.TeamSize) { '未設定' } else { "$($work.TeamSize) 人" }
                $productionDays = if ($null -eq $work.ProductionDays) { '未設定' } else { "$($work.ProductionDays) 日" }
                ''
                "## $heading"
                ''
                "- 制作人数 $teamSize"
                "- 制作日数 $productionDays"
                "- [ソースコード](./$workLink/Source/)"
                "- [GitHub のコミット]($($work.CommitUrl))"
                if ($work.ProgramPdfUrl) {
                    "- [プログラム説明資料 PDF](./$workLink/ProgramDescription.pdf)"
                }
                if ($work.VideoFileName) {
                    "- [紹介動画](./$workLink/$($work.VideoFileName))"
                }
            }
        )
        [IO.File]::WriteAllLines($readmePath, [string[]]$readme, [Text.UTF8Encoding]::new($false))
        [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $readmePath, 'ReadMe.md')

        $step = 'ZIP の確定'
        Show-CollectionStep $step (++$stepNumber) $totalSteps
    } finally {
        $archive.Dispose()
    }

    $step = 'ZIP の保存'
    Show-CollectionStep $step (++$stepNumber) $totalSteps
    # ZIP が既にある場合は、完成した ZIP と入れ替える。
    if ([IO.File]::Exists($zipPath)) {
        [IO.File]::Replace($zipTempPath, $zipPath, [NullString]::Value)
    } else {
        [IO.File]::Move($zipTempPath, $zipPath)
    }
    Write-Progress -Id 0 -Activity 'ポートフォリオの収集' -Status '完了' -PercentComplete 100
    $seconds = '{0:0.0}' -f $runTime.Elapsed.TotalSeconds
    Write-CollectionLog "完了（$seconds 秒）- ポートフォリオ PDF、ReadMe.md、作品 $workCount 件を保存しました。 $zipPath"
} catch {
    Write-CollectionLog "失敗 - ${step}に失敗しました。 $($_.Exception.Message)"
    exit 1
} finally {
    Write-Progress -Id 0 -Activity 'ポートフォリオの収集' -Completed
    # 実行ごとの一時ファイルだけを片付ける。
    Remove-Item -LiteralPath @($sourceZipPath, $portfolioPdfPath, $readmePath, $programPdfPath, $videoPath, $zipTempPath) -ErrorAction SilentlyContinue
    if (Test-Path -LiteralPath $stagingDirectory -PathType Container) {
        [IO.Directory]::Delete($stagingDirectory)
    }
}

exit 0
