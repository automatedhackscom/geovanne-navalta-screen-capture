# Reuse an existing local installation; no network downloads, driver changes or
# global PATH edits. The default writes only one small UTF-8 location file.
$ErrorActionPreference = 'Stop'
try {
    $root = $env:GEO_APP_ROOT
    if (!$root) { $root = $PSScriptRoot }
    $tools = Join-Path $root 'tools'
    [void][IO.Directory]::CreateDirectory($tools)
    $locations = New-Object 'System.Collections.Generic.List[string]'
    function Add-Candidate([string]$p) {
        if ([string]::IsNullOrWhiteSpace($p)) { return }
        $p = $p.Trim('"')
        if (Test-Path -LiteralPath $p -PathType Leaf) { $p = Split-Path $p -Parent }
        foreach ($dir in @($p,(Join-Path $p 'bin'),(Join-Path $p 'tools'),(Join-Path $p 'tools\bin'),(Join-Path $p 'GeoInstantScreenCapture\tools'),(Join-Path $p 'GeoInstantScreenCapture\tools\bin'))) {
            if (Test-Path -LiteralPath $dir -PathType Container) {
                $locations.Add((Get-Item -LiteralPath $dir).FullName)
            }
        }
    }
    function Test-Pair([string]$dir) {
        $f = Join-Path $dir 'ffmpeg.exe'
        $p = Join-Path $dir 'ffprobe.exe'
        if (!(Test-Path -LiteralPath $f -PathType Leaf) -or !(Test-Path -LiteralPath $p -PathType Leaf)) { return $false }
        try {
            & $f -version 2>$null | Out-Null
            if ($LASTEXITCODE -ne 0) { return $false }
            & $p -version 2>$null | Out-Null
            return ($LASTEXITCODE -eq 0)
        } catch { return $false }
    }
    $explicit = ![string]::IsNullOrWhiteSpace($env:GEO_REUSE_SOURCE)
    if ($explicit) { Add-Candidate $env:GEO_REUSE_SOURCE }
    else {
        $ref = Join-Path $tools 'ffmpeg-location.txt'
        if (Test-Path -LiteralPath $ref) { Add-Candidate ([IO.File]::ReadAllText($ref).Trim()) }
        Add-Candidate $tools
        Add-Candidate 'D:\Apps\ffmpeg-7.1.1-essentials_build\ffmpeg-7.1.1-essentials_build\bin'
        $ff = Get-Command ffmpeg.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($ff) { Add-Candidate $ff.Source }
        $parent = Split-Path $root.TrimEnd('\') -Parent
        if ($parent -and (Test-Path -LiteralPath $parent)) {
            Get-ChildItem -LiteralPath $parent -Directory | Where-Object {$_.Name -match '(?i)Geo.*(Screen|Capture|Record)'} | Select-Object -First 30 | ForEach-Object { Add-Candidate $_.FullName }
        }
    }
    $selected = $null
    foreach ($dir in @($locations | Select-Object -Unique)) {
        if (Test-Pair $dir) { $selected = $dir; break }
    }
    if (!$selected) {
        $manual = Read-Host 'Enter the old tools folder or ffmpeg.exe full path (Enter to cancel)'
        if (!$manual) { throw 'No usable FFmpeg / FFprobe pair was found.' }
        $locations.Clear(); Add-Candidate $manual
        foreach ($dir in @($locations | Select-Object -Unique)) {
            if (Test-Pair $dir) { $selected = $dir; break }
        }
        if (!$selected) { throw 'The specified folder does not contain a working FFmpeg / FFprobe pair.' }
    }
    Write-Host ("Verified local dependency source: " + $selected)
    if ($env:GEO_REUSE_COPY -eq '1') {
        # Separate destination; never overwrite the old package or delete existing
        # DLLs. Copy the executable pair and adjacent DLLs with a fresh staging name.
        $stage = Join-Path $tools ('ffmpeg-reused-' + (Get-Date -Format 'yyyyMMdd_HHmmss') + '-' + $PID)
        [void][IO.Directory]::CreateDirectory($stage)
        try {
            foreach ($name in @('ffmpeg.exe','ffprobe.exe')) {
                Copy-Item -LiteralPath (Join-Path $selected $name) -Destination (Join-Path $stage $name) -ErrorAction Stop
                if ((Get-FileHash -LiteralPath (Join-Path $selected $name)).Hash -ne (Get-FileHash -LiteralPath (Join-Path $stage $name)).Hash) { throw "Copy verification failed for $name" }
            }
            Get-ChildItem -LiteralPath $selected -File -Filter '*.dll' | ForEach-Object {
                Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $stage $_.Name) -ErrorAction Stop
                if ((Get-FileHash -LiteralPath $_.FullName).Hash -ne (Get-FileHash -LiteralPath (Join-Path $stage $_.Name)).Hash) { throw "Copy verification failed for $($_.Name)" }
            }
            if (!(Test-Pair $stage)) { throw 'Copied FFmpeg pair does not execute.' }
            $selected = $stage
        } catch { Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue; throw }
    }
    [IO.File]::WriteAllText((Join-Path $tools 'ffmpeg-location.txt'),$selected,(New-Object System.Text.UTF8Encoding($false)))
    Write-Host ("READY. Application will use: " + $selected)
    Write-Host 'No global PATH or driver changes. Original dependencies were not modified.'
    exit 0
} catch { Write-Host ("ERROR: " + $_.Exception.Message); exit 1 }
