param(
    [Parameter(Mandatory=$true)][string]$LogPath,
    [int]$Mode = 0,
    [double]$RunSeconds = 0
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$testDir = Join-Path $root 'doc\test'
$logDir = Join-Path $testDir 'logs'
New-Item -ItemType Directory -Force -Path $logDir | Out-Null
$recordPath = Join-Path $testDir '测试记录.md'

if (-not [System.IO.Path]::IsPathRooted($LogPath)) {
    $LogPath = Join-Path $root $LogPath
}
if (-not (Test-Path -LiteralPath $LogPath)) {
    throw "找不到当前运行日志: $LogPath"
}
$lines = @(Get-Content -LiteralPath $LogPath -Encoding UTF8 -ErrorAction SilentlyContinue)

function Get-Avg {
    param($Values)
    if ($null -eq $Values) { return '-' }
    $a = @($Values)
    if ($a.Count -eq 0) { return '-' }
    return [math]::Round(($a | Measure-Object -Average).Average, 1)
}

function Get-NextExperimentNumber {
    $max = 0
    if (Test-Path $recordPath) {
        foreach ($line in Get-Content -Path $recordPath -Encoding UTF8) {
            if ($line -match '^\|\s*E(\d+)\s*\|') {
                $n = [int]$Matches[1]
                if ($n -gt $max) { $max = $n }
            }
        }
    }
    foreach ($f in Get-ChildItem -Path $logDir -File -ErrorAction SilentlyContinue) {
        if ($f.Name -match '^E(\d+)_') {
            $n = [int]$Matches[1]
            if ($n -gt $max) { $max = $n }
        }
    }
    return $max + 1
}

function Get-ImageStats {
    param([string]$Log)
    $ls = @(Get-Content -Path $Log -Encoding UTF8 -ErrorAction SilentlyContinue)
    $line = $ls | Where-Object { $_ -match 'NCC 分数:' } | Select-Object -First 1
    $res = '?'; $ncc = '?'; $bc = '?'
    if ($line) {
        if ($line -match '结果:\s*(\S+)') { $res = $Matches[1] }
        if ($line -match 'NCC 分数:\s*([0-9.]+)') { $ncc = $Matches[1] }
        if ($line -match '直方图 BC:\s*([0-9.]+)') { $bc = $Matches[1] }
    }
    $tline = $ls | Where-Object { $_ -match '\[耗时\] 图片:' } | Select-Object -First 1
    $msNcc = '-'; $msBc = '-'
    if ($tline -and $tline -match 'NCC=([0-9.]+) ms, BC=([0-9.]+) ms') {
        $msNcc = [math]::Round([double]$Matches[1], 1)
        $msBc  = [math]::Round([double]$Matches[2], 1)
    }
    return [pscustomobject]@{ Result = "结果=$res，NCC=$ncc，BC=$bc"; MsNcc = $msNcc; MsBc = $msBc }
}

function Get-VideoStats {
    param([string]$Log)
    $ls = @(Get-Content -Path $Log -Encoding UTF8 -ErrorAction SilentlyContinue)
    $frames = @($ls | Where-Object { $_ -match '^帧 \d+:' })
    $track = @($frames | Where-Object { $_ -match '\{TRACK\}' })
    $search = @($frames | Where-Object { $_ -match '\{SEARCH\}' })
    $skip = @($frames | Where-Object { $_ -match '跳过搜索' })
    $predict = @($frames | Where-Object { $_ -match '\[预测\]' })
    $firstTrack = '-'
    $ft = $frames | Where-Object { $_ -match '\{TRACK\}' } | Select-Object -First 1
    if ($ft -and $ft -match '^帧 (\d+)') { $firstTrack = $Matches[1] }

    $tplLine = $ls | Where-Object { $_ -match '\[耗时\] 模板准备=' } | Select-Object -First 1
    $tplMs = '-'
    if ($tplLine -and $tplLine -match '模板准备=([0-9.]+) ms') { $tplMs = [math]::Round([double]$Matches[1], 1) }

    $coarse = @($ls | ForEach-Object {
        if ($_ -match '\[耗时\] 全图粗搜=([0-9.]+) ms') { [double]$Matches[1] }
        elseif ($_ -match '\[后台粗搜\].*粗搜=([0-9.]+) ms') { [double]$Matches[1] }
    })
    $roiTrack = @($ls | ForEach-Object { if ($_ -match '\[耗时\] ROI跟踪=([0-9.]+) ms') { [double]$Matches[1] } })
    $roiRefine = @($ls | ForEach-Object { if ($_ -match '\[耗时\] ROI精搜=([0-9.]+) ms') { [double]$Matches[1] } })

    return [pscustomobject]@{
        Frames = $frames.Count
        Tracks = $track.Count
        Searches = $search.Count
        Skipped = $skip.Count
        Predicts = $predict.Count
        FirstTrack = $firstTrack
        TplPrepMs = $tplMs
        CoarseCount = $coarse.Count
        CoarseAvg = (Get-Avg $coarse)
        RoiTrackCount = $roiTrack.Count
        RoiTrackAvg = (Get-Avg $roiTrack)
        RoiRefineCount = $roiRefine.Count
        RoiRefineAvg = (Get-Avg $roiRefine)
    }
}

function Format-VideoTiming {
    param($St)
    return ("模板准备={0} ms；全图粗搜={1}次，平均={2} ms；ROI跟踪={3}次，平均={4} ms；ROI精搜={5}次，平均={6} ms" -f $St.TplPrepMs, $St.CoarseCount, $St.CoarseAvg, $St.RoiTrackCount, $St.RoiTrackAvg, $St.RoiRefineCount, $St.RoiRefineAvg)
}

function Add-Record {
    param([string]$Id,[string]$Exp,[string]$ModeText,[string]$Config,[string]$RunSec,[string]$Frames,[string]$MsPerFrame,[string]$Timing,[string]$Summary,[string]$LogFile)
    if (-not (Test-Path $recordPath)) {
        $header = @(
            '# 测试记录（按编号归档）',
            '',
            '- 编号规则：每次运行给每个实验分配新的 E 编号（E 后面的数字全局递增）；旧记录、旧日志不覆盖。',
            '- 不写日期；日志文件名与编号对应（例如 E11_mode5.log）。',
            '- 实验按 E 编号追加归档。',
            '',
            '| 编号 | 实验 | 模式 | 配置 | 运行(s) | 帧数 | 平均 ms/帧 | 耗时明细 | 结果摘要 | 日志 |',
            '|---|---|---:|---|---:|---:|---:|---|---|---|'
        )
        Set-Content -Path $recordPath -Value $header -Encoding UTF8
    }
    $row = "| $Id | $Exp | $ModeText | $Config | $RunSec | $Frames | $MsPerFrame | $Timing | $Summary | [logs/$LogFile](logs/$LogFile) |"
    Add-Content -Path $recordPath -Value $row -Encoding UTF8
}

function Get-FirstMatch {
    param([string[]]$Lines, [string]$Pattern)
    $line = $Lines | Where-Object { $_ -match $Pattern } | Select-Object -First 1
    if ($line -and $line -match $Pattern) { return $Matches[1].Trim() }
    return ''
}

$video = Get-FirstMatch -Lines $lines -Pattern '^视频:\s*(.+)$'
$refs = @($lines | Where-Object { $_ -match '^\s+\[\d+\]\s+' } | ForEach-Object { ($_ -replace '^\s*\[\d+\]\s+', '') -replace '\s*\([0-9]+x[0-9]+\)\s*$', '' })
$groupRefs = @($lines | Where-Object { $_ -match '^\s+\[\d+:\d+\]\s+' } | ForEach-Object { ($_ -replace '^\s*\[\d+:\d+\]\s+', '') -replace '\s*\([0-9]+x[0-9]+\)\s*$', '' })

switch ($Mode) {
    1 {
        $target = Get-FirstMatch -Lines $lines -Pattern '^原图:\s*(.+)$'
        $tmpl = Get-FirstMatch -Lines $lines -Pattern '^模板:\s*(.+)$'
        $config = "目标=$target；参考=$tmpl"
    }
    2 {
        $tmpl = Get-FirstMatch -Lines $lines -Pattern '^参考模板:\s*([^\(]+)'
        $config = "参考=$tmpl；视频=$video"
    }
    4 {
        $bc = Get-FirstMatch -Lines $lines -Pattern 'BC 颜色确认:\s*(开|关)'
        $config = "卡尔曼；参考=$($refs -join ' + ')；BC=$bc；视频=$video"
    }
    5 {
        $bc = Get-FirstMatch -Lines $lines -Pattern 'BC 颜色确认:\s*(开|关)'
        $config = "参考=$($refs -join ' + ')；BC=$bc；视频=$video"
    }
    6 {
        $groupCount = Get-FirstMatch -Lines $lines -Pattern '^目标组数:\s*(\d+)'
        $config = "目标组=$groupCount；参考=$($groupRefs -join ' + ')；视频=$video"
    }
    default { $config = "模式=$Mode" }
}

$next = Get-NextExperimentNumber
$id = 'E' + $next
$destName = $id + "_mode$Mode.log"
$destPath = Join-Path $logDir $destName
Move-Item -LiteralPath $LogPath -Destination $destPath -Force

if ($Mode -eq 1) {
    $im = Get-ImageStats -Log $destPath
    $frames = '-'; $ms = '-'
    $timing = "NCC=$($im.MsNcc) ms；BC=$($im.MsBc) ms"
    $summary = $im.Result
    $exp = '图片找参考（当前运行）'
}
else {
    $v = Get-VideoStats -Log $destPath
    $frames = $v.Frames
    $ms = '-'
    if ($v.Frames -gt 0) { $ms = [math]::Round($RunSeconds * 1000 / $v.Frames, 1) }
    if ($Mode -eq 6) {
        $maxTarget = 0
        foreach ($line in $lines) {
            if ($line -match '目标数=(\d+)') {
                $n = [int]$Matches[1]
                if ($n -gt $maxTarget) { $maxTarget = $n }
            }
        }
        $summary = "目标数最大=$maxTarget；日志为 DETECT/PREDICT 格式"
        $timing = "模板准备=$($v.TplPrepMs) ms；其余发现/ROI 耗时见日志"
        $exp = '模式 6 多目标（当前运行）'
    }
    else {
        $summary = "TRACK=$($v.Tracks)，SEARCH=$($v.Searches)，跳过=$($v.Skipped)，预测=$($v.Predicts)，首次TRACK=帧$($v.FirstTrack)"
        $timing = Format-VideoTiming $v
        if ($Mode -eq 2) { $exp = '视频跟踪（当前运行）' }
        elseif ($Mode -eq 4) { $exp = '模式 4 卡尔曼（当前运行）' }
        elseif ($Mode -eq 5) { $exp = '模式 5 测试版（当前运行）' }
        else { $exp = "模式 $Mode（当前运行）" }
    }
}

Add-Record -Id $id -Exp $exp -ModeText $Mode -Config $config -RunSec ([math]::Round($RunSeconds, 1)) `
    -Frames $frames -MsPerFrame $ms -Timing $timing -Summary $summary -LogFile $destName
Write-Output ("$id 已记录: $config")
