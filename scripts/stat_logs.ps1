param(
    [string]$OutFile = 'doc\test\日志统计.md',
    [string]$CsvFile = 'doc\test\日志统计.csv'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
$logDir = Join-Path $root 'doc\test\logs'
$recordPath = Join-Path $root 'doc\test\测试记录.md'

function Resolve-OutputPath {
    param([string]$PathValue)
    if ([System.IO.Path]::IsPathRooted($PathValue)) { return $PathValue }
    return (Join-Path $root $PathValue)
}

function To-Num {
    param([string]$Text)
    if ($Text -and $Text -match '^[+-]?[0-9]+(\.[0-9]+)?$') { return [double]$Text }
    return $null
}

function Get-Avg {
    param($Values)
    $a = @($Values | Where-Object { $null -ne $_ })
    if ($a.Count -eq 0) { return '-' }
    return [math]::Round(($a | Measure-Object -Average).Average, 1)
}

function Get-RecordMap {
    $map = @{}
    if (-not (Test-Path -LiteralPath $recordPath)) { return $map }
    foreach ($line in Get-Content -LiteralPath $recordPath -Encoding UTF8 -ErrorAction SilentlyContinue) {
        if ($line -notmatch '^\|\s*E(\d+)\s*\|') { continue }
        $parts = @($line.Trim().Trim('|').Split('|') | ForEach-Object { $_.Trim() })
        if ($parts.Count -lt 10) { continue }
        $map[$parts[0]] = [pscustomobject]@{
            RunSec = $parts[4]
            Config = $parts[3]
            RecordFrames = $parts[5]
            RecordMs = $parts[6]
        }
    }
    return $map
}

$recordMap = Get-RecordMap
$files = @(Get-ChildItem -Path $logDir -File -Filter 'E*_mode*.log' -ErrorAction SilentlyContinue |
    Sort-Object { [int](($_.BaseName -split '_')[0] -replace '^E','') })
$rows = @()

foreach ($file in $files) {
    if ($file.Name -notmatch '^E(\d+)_mode(\d+)') { continue }
    $eid = 'E' + $Matches[1]
    $mode = [int]$Matches[2]
    $lines = @(Get-Content -LiteralPath $file.FullName -Encoding UTF8 -ErrorAction SilentlyContinue)
    $frameLines = @($lines | Where-Object { $_ -match '^帧 \d+:' })
    $frames = $frameLines.Count
    $track = @($frameLines | Where-Object { $_ -match '\{TRACK\}' }).Count
    $search = @($frameLines | Where-Object { $_ -match '\{SEARCH\}' }).Count
    $predict = @($frameLines | Where-Object { $_ -match '\[预测\]' }).Count
    $found = @($frameLines | Where-Object { $_ -match '找到' -and $_ -notmatch '未找到' }).Count
    $firstTrack = '-'
    $ft = $frameLines | Where-Object { $_ -match '\{TRACK\}' } | Select-Object -First 1
    if ($ft -and $ft -match '^帧 (\d+)') { $firstTrack = $Matches[1] }
    $maxTarget = 0
    foreach ($line in $lines) {
        if ($line -match '目标数=(\d+)') {
            $n = [int]$Matches[1]
            if ($n -gt $maxTarget) { $maxTarget = $n }
        }
    }
    $tplMs = '-'
    $tplLine = $lines | Where-Object { $_ -match '\[耗时\] 模板准备=([0-9.]+) ms' } | Select-Object -First 1
    if ($tplLine -and $tplLine -match '模板准备=([0-9.]+) ms') { $tplMs = [math]::Round([double]$Matches[1], 1) }

    $result = ''
    if ($mode -eq 1) {
        $rline = $lines | Where-Object { $_ -match '结果:\s*(\S+)' } | Select-Object -First 1
        if ($rline -and $rline -match '结果:\s*(\S+)') { $result = $Matches[1] }
        $framesDisplay = '-'; $trackDisplay = '-'; $searchDisplay = '-'; $predictDisplay = '-'
        $firstTrackDisplay = '-'; $foundDisplay = '-'; $maxTargetDisplay = '-'
    }
    elseif ($mode -eq 3) {
        $result = '预留'
        $framesDisplay = '-'; $trackDisplay = '-'; $searchDisplay = '-'; $predictDisplay = '-'
        $firstTrackDisplay = '-'; $foundDisplay = '-'; $maxTargetDisplay = '-'
    }
    else {
        $framesDisplay = $frames
        $foundDisplay = $found
        if ($mode -eq 6) {
            $trackDisplay = '-'; $searchDisplay = '-'; $firstTrackDisplay = '-'
            $maxTargetDisplay = $maxTarget
        }
        else {
            $trackDisplay = $track; $searchDisplay = $search; $firstTrackDisplay = $firstTrack
            $maxTargetDisplay = '-'
        }
        $predictDisplay = $predict
        $result = "找到=$found/$frames"
    }

    $rec = $recordMap[$eid]
    $runSec = '-'; $msFrame = '-'; $config = ''
    if ($rec) {
        $runSec = $rec.RunSec
        $config = $rec.Config
        $runNum = To-Num $runSec
        if ($frames -gt 0 -and $null -ne $runNum) {
            $msFrame = [math]::Round($runNum * 1000.0 / $frames, 1)
        }
    }

    $rows += [pscustomobject]@{
        Id = $eid
        Mode = $mode
        Frames = $framesDisplay
        FramesValue = if ($frames -gt 0) { $frames } else { $null }
        Track = $trackDisplay
        TrackValue = if ($trackDisplay -eq '-') { $null } else { $track }
        Search = $searchDisplay
        SearchValue = if ($searchDisplay -eq '-') { $null } else { $search }
        Predict = $predictDisplay
        PredictValue = if ($predictDisplay -eq '-') { $null } else { $predict }
        FirstTrack = $firstTrackDisplay
        Found = $foundDisplay
        FoundValue = if ($foundDisplay -eq '-') { $null } else { $found }
        MaxTarget = $maxTargetDisplay
        TplMs = $tplMs
        RunSec = $runSec
        MsFrame = $msFrame
        MsFrameValue = if ($msFrame -eq '-') { $null } else { [double]$msFrame }
        Result = $result
        Log = $file.Name
        Config = $config
    }
}

$rows = @($rows | Sort-Object { [int]($_.Id -replace '^E','') })
$md = @()
$md += '# 日志统计'
$md += ''
$md += '- 数据来源：`doc/test/logs/E*_mode*.log`'
$md += '- 运行时间和配置从 `doc/test/测试记录.md` 同编号记录中读取；没有对应记录的字段显示 `-`。'
$md += '- 模式 6 没有 `{TRACK}`/`{SEARCH}` 日志状态，因此该两列显示 `-`，另统计最大目标数。'
$md += '- 统计脚本：`scripts/stat_logs.ps1`。'
$md += ''
$md += '## 按实验统计'
$md += ''
$md += '| 编号 | 模式 | 帧数 | TRACK | SEARCH | 预测 | 首次TRACK | 找到帧 | 最大目标数 | 模板准备ms | 运行s | ms/帧 | 结果 | 日志 |'
$md += '|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---|'
foreach ($r in $rows) {
    $md += ("| {0} | {1} | {2} | {3} | {4} | {5} | {6} | {7} | {8} | {9} | {10} | {11} | {12} | {13} |" -f `
        $r.Id, $r.Mode, $r.Frames, $r.Track, $r.Search, $r.Predict, $r.FirstTrack, $r.Found, $r.MaxTarget, $r.TplMs, $r.RunSec, $r.MsFrame, $r.Result, $r.Log)
}

$md += ''
$md += '## 按模式汇总'
$md += ''
$md += '| 模式 | 日志数 | 总帧数 | 平均帧数 | 平均ms/帧 | TRACK合计 | SEARCH合计 | 预测合计 |'
$md += '|---:|---:|---:|---:|---:|---:|---:|---:|'
foreach ($g in ($rows | Group-Object Mode | Sort-Object { [int]$_.Name })) {
    $frames = @($g.Group | ForEach-Object { $_.FramesValue } | Where-Object { $null -ne $_ })
    $msValues = @($g.Group | ForEach-Object { $_.MsFrameValue } | Where-Object { $null -ne $_ })
    $trackValues = @($g.Group | ForEach-Object { $_.TrackValue } | Where-Object { $null -ne $_ })
    $searchValues = @($g.Group | ForEach-Object { $_.SearchValue } | Where-Object { $null -ne $_ })
    $predictValues = @($g.Group | ForEach-Object { $_.PredictValue } | Where-Object { $null -ne $_ })
    $track = if ($trackValues.Count -gt 0) { ($trackValues | Measure-Object -Sum).Sum } else { '-' }
    $search = if ($searchValues.Count -gt 0) { ($searchValues | Measure-Object -Sum).Sum } else { '-' }
    $predict = if ($predictValues.Count -gt 0) { ($predictValues | Measure-Object -Sum).Sum } else { '-' }
    $avgFrames = if ($frames.Count -gt 0) { [math]::Round(($frames | Measure-Object -Average).Average, 1) } else { '-' }
    $totalFrames = if ($frames.Count -gt 0) { ($frames | Measure-Object -Sum).Sum } else { '-' }
    $avgMs = Get-Avg $msValues
    if ($frames.Count -eq 0) { $avgMs = '-' }
    $md += ("| {0} | {1} | {2} | {3} | {4} | {5} | {6} | {7} |" -f `
        $g.Name, $g.Count, $totalFrames, $avgFrames, $avgMs, $track, $search, $predict)
}

$mdOutPath = Resolve-OutputPath $OutFile
Set-Content -LiteralPath $mdOutPath -Value $md -Encoding UTF8
$csvPath = Resolve-OutputPath $CsvFile
$rows | Select-Object Id, Mode, Frames, Track, Search, Predict, FirstTrack, Found, MaxTarget, TplMs, RunSec, MsFrame, Result, Log, Config |
    Export-Csv -LiteralPath $csvPath -Encoding UTF8 -NoTypeInformation
Write-Output ("日志统计已生成: " + $mdOutPath)
Write-Output ("CSV 已生成: " + $csvPath)
Write-Output ("统计日志数: " + $rows.Count)
