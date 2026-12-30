<#
.SYNOPSIS
    编译并运行 GoalDetect 的实验，并把本次实验追加归档到 doc/test/。
.DESCRIPTION
    - 每次运行给每个实验分配新的 E 编号（E 后面的数字全局递增）；旧记录、旧日志不覆盖。
    - 完整运行：模式 1 图片、模式 2 跟踪、模式 2 全图搜索、模式 3 预留检查、模式 4 卡尔曼、模式 5（模式 2 的测试版）。
    - 可用 -OnlyMode5 只运行模式 5，并追加一条记录。
    - 不写日期；日志文件名与编号对应（例如 E11_mode5.log）。
.PARAMETER Seconds
    模式 2 和模式 5 的运行秒数，默认 20
.PARAMETER SkipBuild
    跳过编译，使用现有 build\gd_test.exe
.PARAMETER OnlyMode5
    只运行模式 5（模式 2 的测试版）并追加一条归档记录
.PARAMETER Mode5NoBc
    模式 5 关闭 BC 颜色确认（命令行传 --no-bc）；默认开启
.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\run_tests.ps1
    powershell -ExecutionPolicy Bypass -File scripts\run_tests.ps1 -Seconds 20
    powershell -ExecutionPolicy Bypass -File scripts\run_tests.ps1 -OnlyMode5 -Seconds 12
    powershell -ExecutionPolicy Bypass -File scripts\run_tests.ps1 -OnlyMode6 -Seconds 20
    powershell -ExecutionPolicy Bypass -File scripts\run_tests.ps1 -OnlyMode5 -Mode5NoBc -Seconds 20
#>
param(
    [int]$Seconds = 20,
    [switch]$SkipBuild,
    [switch]$OnlyMode5,
    [switch]$Mode5NoBc,
    [switch]$OnlyMode6
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$vcvars        = 'D:\Codes\VS2026\VC\Auxiliary\Build\vcvars64.bat'
$opencvInclude = 'D:\opencv\build\include'
$opencvLibDir  = 'D:\opencv\build\x64\vc16\lib'
$opencvBin     = 'D:\opencv\build\x64\vc16\bin'
$exeRel        = 'build\gd_test.exe'
$exePath       = Join-Path $root $exeRel

$testDir    = Join-Path $root 'doc\test'
$logDir     = Join-Path $testDir 'logs'
New-Item -ItemType Directory -Force -Path $logDir | Out-Null
$recordPath = Join-Path $testDir '测试记录.md'

if (-not $SkipBuild) {
    New-Item -ItemType Directory -Force -Path (Join-Path $root 'build') | Out-Null
    $buildCmd = 'call "' + $vcvars + '" >nul && cl.exe /nologo /O2 /std:c++17 /EHsc /MD /Zi /W3 /utf-8 /I Lib /I "' + $opencvInclude + '" main.cpp /Fe:' + $exeRel + ' /link /LIBPATH:"' + $opencvLibDir + '" opencv_world4140.lib'
    & cmd.exe /d /c $buildCmd
    if ($LASTEXITCODE -ne 0) { throw "编译失败（exit=$LASTEXITCODE）" }
}

$env:PATH = "$opencvBin;$env:PATH"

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

$nextExperimentNumber = Get-NextExperimentNumber
Write-Output ("下一个实验编号: E$nextExperimentNumber")

function Invoke-Case {
    param([string]$Name, [string[]]$Arguments, [int]$RunSeconds, [switch]$KillAfterTimeout)
    $log = Join-Path $logDir ($Name + '.log')
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    $proc = Start-Process -FilePath $exePath -ArgumentList $Arguments -WorkingDirectory $root -PassThru -RedirectStandardOutput $log
    if ($KillAfterTimeout) {
        $deadline = $RunSeconds * 1000
        while (-not $proc.HasExited -and $sw.ElapsedMilliseconds -lt $deadline) { Start-Sleep -Milliseconds 100 }
        if (-not $proc.HasExited) { Stop-Process -Id $proc.Id -Force }
        $proc.WaitForExit(3000) | Out-Null
    } else {
        if (-not $proc.WaitForExit($RunSeconds * 1000)) { Stop-Process -Id $proc.Id -Force }
    }
    $sw.Stop()
    return [pscustomobject]@{ Log = $log; Seconds = [math]::Round($sw.Elapsed.TotalSeconds, 1) }
}

function Get-Avg {
    param($Values)
    if ($null -eq $Values) { return '-' }
    $a = @($Values)
    if ($a.Count -eq 0) { return '-' }
    return [math]::Round(($a | Measure-Object -Average).Average, 1)
}

function Get-ImageStats {
    param([string]$Log)
    $lines = @(Get-Content -Path $Log -Encoding UTF8 -ErrorAction SilentlyContinue)
    $line = $lines | Where-Object { $_ -match 'NCC 分数:' } | Select-Object -First 1
    $res = '?'; $ncc = '?'; $bc = '?'
    if ($line) {
        if ($line -match '结果:\s*(\S+)') { $res = $Matches[1] }
        if ($line -match 'NCC 分数:\s*([0-9.]+)') { $ncc = $Matches[1] }
        if ($line -match '直方图 BC:\s*([0-9.]+)') { $bc = $Matches[1] }
    }
    $tline = $lines | Where-Object { $_ -match '\[耗时\] 图片:' } | Select-Object -First 1
    $msNcc = '-'; $msBc = '-'
    if ($tline -and $tline -match 'NCC=([0-9.]+) ms, BC=([0-9.]+) ms') {
        $msNcc = [math]::Round([double]$Matches[1], 1)
        $msBc  = [math]::Round([double]$Matches[2], 1)
    }
    return [pscustomobject]@{ Result = "结果=$res，NCC=$ncc，BC=$bc"; MsNcc = $msNcc; MsBc = $msBc }
}

function Get-VideoStats {
    param([string]$Log)
    $lines  = @(Get-Content -Path $Log -Encoding UTF8 -ErrorAction SilentlyContinue)
    $frames = @($lines | Where-Object { $_ -match '^帧 \d+:' })
    $track  = @($frames | Where-Object { $_ -match '\{TRACK\}' })
    $search = @($frames | Where-Object { $_ -match '\{SEARCH\}' })
    $skip   = @($frames | Where-Object { $_ -match '跳过搜索' })
    $predict = @($frames | Where-Object { $_ -match '\[预测\]' })
    $firstTrack = '-'
    $ft = $frames | Where-Object { $_ -match '\{TRACK\}' } | Select-Object -First 1
    if ($ft -and $ft -match '^帧 (\d+)') { $firstTrack = $Matches[1] }

    $tplLine = $lines | Where-Object { $_ -match '\[耗时\] 模板准备=' } | Select-Object -First 1
    $tplMs = '-'
    if ($tplLine -and $tplLine -match '模板准备=([0-9.]+) ms') { $tplMs = [math]::Round([double]$Matches[1], 1) }

    $coarse = @($lines | ForEach-Object {
        if ($_ -match '\[耗时\] 全图粗搜=([0-9.]+) ms') { [double]$Matches[1] }
        elseif ($_ -match '\[后台粗搜\].*粗搜=([0-9.]+) ms') { [double]$Matches[1] }
    })
    $roiTrack = @($lines | ForEach-Object { if ($_ -match '\[耗时\] ROI跟踪=([0-9.]+) ms') { [double]$Matches[1] } })
    $roiRefine = @($lines | ForEach-Object { if ($_ -match '\[耗时\] ROI精搜=([0-9.]+) ms') { [double]$Matches[1] } })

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

function Add-Record {
    param([string]$Id,[string]$Exp,[string]$Mode,[string]$Config,[string]$RunSec,[string]$Frames,[string]$MsPerFrame,[string]$Timing,[string]$Summary,[string]$LogFile)
    if (-not (Test-Path $recordPath)) {
        $header = @(
            '# 测试记录（按编号归档）',
            '',
            '- 编号规则：每次运行给每个实验分配新的 E 编号（E 后面的数字全局递增）；旧记录、旧日志不覆盖。',
            '- 不写日期；日志文件名与编号对应（例如 E11_mode5.log）。',
            '- 完整运行：模式 1 图片、模式 2 跟踪、模式 2 全图搜索、模式 3 预留检查、模式 4 卡尔曼、模式 5（模式 2 的测试版）；-OnlyMode5 只运行模式 5。',
            '- 模式 5 是模式 2 的测试版（多参考 + 固定线程池 + 积分图复用 + TRACK 只搜当前参考/最近 3 尺度 + ROI 0.5×粗找→原图精找 + 颜色准入 + 后台粗搜 + 隔帧预测 + 帧率封顶），只用于对照。',
            '- 耗时来自程序输出：模板准备（一次）、全图粗搜（模式 5 为后台粗搜）、ROI 跟踪、ROI 精搜；平均为当次运行的均值。',
            '- 阈值和配置以当次运行的代码版本为准。',
            '',
            '| 编号 | 实验 | 模式 | 配置 | 运行(s) | 帧数 | 平均 ms/帧 | 耗时明细 | 结果摘要 | 日志 |',
            '|---|---|---:|---|---:|---:|---:|---|---|---|'
        )
        Set-Content -Path $recordPath -Value $header -Encoding UTF8
    }
    $row = "| $Id | $Exp | $Mode | $Config | $RunSec | $Frames | $MsPerFrame | $Timing | $Summary | [logs/$LogFile](logs/$LogFile) |"
    Add-Content -Path $recordPath -Value $row -Encoding UTF8
}

function Format-VideoTiming {
    param($St)
    return ("模板准备={0} ms；全图粗搜={1}次，平均={2} ms；ROI跟踪={3}次，平均={4} ms；ROI精搜={5}次，平均={6} ms" -f $St.TplPrepMs, $St.CoarseCount, $St.CoarseAvg, $St.RoiTrackCount, $St.RoiTrackAvg, $St.RoiRefineCount, $St.RoiRefineAvg)
}

if (-not $OnlyMode5 -and -not $OnlyMode6) {
    # 图片找参考
    $id1 = 'E' + $nextExperimentNumber; $nextExperimentNumber++
    $r1 = Invoke-Case -Name ($id1 + '_mode1') -Arguments @('1','case_test/jpg/reference_car.png','case_test/jpg/cars.jpg') -RunSeconds 30
    $im = Get-ImageStats -Log $r1.Log
    Add-Record -Id $id1 -Exp '图片找参考' -Mode '1' -Config 'cars.jpg + reference_car.png' -RunSec $r1.Seconds `
        -Frames '-' -MsPerFrame '-' -Timing "NCC=$($im.MsNcc) ms；BC=$($im.MsBc) ms" -Summary $im.Result -LogFile (Split-Path $r1.Log -Leaf)
    Write-Output ("$id1 done: " + $im.Result)

    # 模式 2 跟踪耗时
    $id2 = 'E' + $nextExperimentNumber; $nextExperimentNumber++
    $r2 = Invoke-Case -Name ($id2 + '_mode2_track') -Arguments @('2','cases/img/redcar_reference_01_02.png','cases/video/huanqiu_video01.mp4') -RunSeconds $Seconds -KillAfterTimeout
    $v2 = Get-VideoStats -Log $r2.Log
    $ms2 = '-'
    if ($v2.Frames -gt 0) { $ms2 = [math]::Round($r2.Seconds * 1000 / $v2.Frames, 1) }
    $sum2 = "TRACK=$($v2.Tracks)，SEARCH=$($v2.Searches)，跳过=$($v2.Skipped)，预测=$($v2.Predicts)，首次TRACK=帧$($v2.FirstTrack)"
    Add-Record -Id $id2 -Exp '视频跟踪耗时' -Mode '2' -Config '红车参考（72x75） + huanqiu_video01.mp4' -RunSec $r2.Seconds `
        -Frames $v2.Frames -MsPerFrame $ms2 -Timing (Format-VideoTiming $v2) -Summary $sum2 -LogFile (Split-Path $r2.Log -Leaf)
    Write-Output ("$id2 done: frames=$($v2.Frames), $ms2 ms/frame, $sum2")

    # 模式 2 全图搜索耗时（大参考，找不到目标）
    $id3 = 'E' + $nextExperimentNumber; $nextExperimentNumber++
    $r3 = Invoke-Case -Name ($id3 + '_mode2_search') -Arguments @('2','case_test/jpg/01.jpg','cases/video/huanqiu_video01.mp4') -RunSeconds $Seconds -KillAfterTimeout
    $v3 = Get-VideoStats -Log $r3.Log
    $ms3 = '-'
    if ($v3.Frames -gt 0) { $ms3 = [math]::Round($r3.Seconds * 1000 / $v3.Frames, 1) }
    $sum3 = "TRACK=$($v3.Tracks)，SEARCH=$($v3.Searches)，跳过=$($v3.Skipped)，预测=$($v3.Predicts)，首次TRACK=帧$($v3.FirstTrack)"
    Add-Record -Id $id3 -Exp '全图搜索耗时' -Mode '2' -Config '大参考 01.jpg（1700x1280） + huanqiu_video01.mp4' -RunSec $r3.Seconds `
        -Frames $v3.Frames -MsPerFrame $ms3 -Timing (Format-VideoTiming $v3) -Summary $sum3 -LogFile (Split-Path $r3.Log -Leaf)
    Write-Output ("$id3 done: frames=$($v3.Frames), $ms3 ms/frame, $sum3")

    # 预留检查（模式 3 / 4）
    $id4 = 'E' + $nextExperimentNumber; $nextExperimentNumber++
    $r4 = Invoke-Case -Name ($id4 + '_mode3_reserved') -Arguments @('3') -RunSeconds 10
    Add-Record -Id $id4 -Exp '预留检查' -Mode '3' -Config '—' -RunSec $r4.Seconds -Frames '-' -MsPerFrame '-' -Timing '-' -Summary '视频找多参考（预留）' -LogFile (Split-Path $r4.Log -Leaf)
    $id5 = 'E' + $nextExperimentNumber; $nextExperimentNumber++
    $r5 = Invoke-Case -Name ($id5 + '_mode4') -Arguments @('4','cases/img/redcar_reference_01_01.png','cases/img/redcar_reference_01_02.png','cases/video/huanqiu_video01.mp4') -RunSeconds $Seconds -KillAfterTimeout
    $v5 = Get-VideoStats -Log $r5.Log
    $ms5 = '-'
    if ($v5.Frames -gt 0) { $ms5 = [math]::Round($r5.Seconds * 1000 / $v5.Frames, 1) }
    $sum5 = "TRACK=$($v5.Tracks)，SEARCH=$($v5.Searches)，跳过=$($v5.Skipped)，预测=$($v5.Predicts)，首次TRACK=帧$($v5.FirstTrack)"
    Add-Record -Id $id5 -Exp '模式 4 卡尔曼' -Mode '4' -Config '红车参考 01_01 + 01_02 + huanqiu_video01.mp4' -RunSec $r5.Seconds `
        -Frames $v5.Frames -MsPerFrame $ms5 -Timing (Format-VideoTiming $v5) -Summary $sum5 -LogFile (Split-Path $r5.Log -Leaf)
    Write-Output "$id4 checked / $id5 mode4 done"
}

if (-not $OnlyMode6) {
# 模式 5（模式 2 的测试版）
$idMode5 = 'E' + $nextExperimentNumber; $nextExperimentNumber++
$mode5Args = @('5')
if ($Mode5NoBc) { $mode5Args += '--no-bc' }
$mode5Args += @('cases/img/redcar_reference_01_01.png','cases/img/redcar_reference_01_02.png','cases/video/huanqiu_video01.mp4')
$mode5Config = '红车参考 01_01 + 01_02（多参考） + huanqiu_video01.mp4'
if ($Mode5NoBc) { $mode5Config += '（BC关）' }
$rMode5 = Invoke-Case -Name ($idMode5 + '_mode5') -Arguments $mode5Args -RunSeconds $Seconds -KillAfterTimeout
$vMode5 = Get-VideoStats -Log $rMode5.Log
$msMode5 = '-'
if ($vMode5.Frames -gt 0) { $msMode5 = [math]::Round($rMode5.Seconds * 1000 / $vMode5.Frames, 1) }
$sumMode5 = "TRACK=$($vMode5.Tracks)，SEARCH=$($vMode5.Searches)，预测=$($vMode5.Predicts)，首次TRACK=帧$($vMode5.FirstTrack)"
Add-Record -Id $idMode5 -Exp '模式 5 测试版' -Mode '5' -Config $mode5Config -RunSec $rMode5.Seconds `
    -Frames $vMode5.Frames -MsPerFrame $msMode5 -Timing (Format-VideoTiming $vMode5) -Summary $sumMode5 -LogFile (Split-Path $rMode5.Log -Leaf)
Write-Output ("$idMode5 done: frames=$($vMode5.Frames), $msMode5 ms/frame, $sumMode5")
}

if ($OnlyMode6) {
    $idMode6 = 'E' + $nextExperimentNumber; $nextExperimentNumber++
    $mode6Args = @('6','cases/img/redcar_reference_01_01.png','cases/img/redcar_reference_01_02.png','--','cases/img/green_ref_01_01.png','cases/video/huanqiu_video01.mp4')
    $rMode6 = Invoke-Case -Name ($idMode6 + '_mode6') -Arguments $mode6Args -RunSeconds $Seconds -KillAfterTimeout
    $vMode6 = Get-VideoStats -Log $rMode6.Log
    $msMode6 = '-'
    if ($vMode6.Frames -gt 0) { $msMode6 = [math]::Round($rMode6.Seconds * 1000 / $vMode6.Frames, 1) }
    $sumMode6 = "TRACK=$($vMode6.Tracks)，SEARCH=$($vMode6.Searches)，预测=$($vMode6.Predicts)，首次TRACK=帧$($vMode6.FirstTrack)"
    Add-Record -Id $idMode6 -Exp '模式 6 多目标' -Mode '6' -Config '目标1 红车 01_01+01_02；目标2 绿车 green_ref_01_01 + huanqiu_video01.mp4' -RunSec $rMode6.Seconds `
        -Frames $vMode6.Frames -MsPerFrame $msMode6 -Timing (Format-VideoTiming $vMode6) -Summary $sumMode6 -LogFile (Split-Path $rMode6.Log -Leaf)
    Write-Output ("$idMode6 done: frames=$($vMode6.Frames), $msMode6 ms/frame, $sumMode6")
}

Write-Output ("记录已追加: " + $recordPath)
