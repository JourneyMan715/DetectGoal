<#
.SYNOPSIS
    统计 C/C++ 代码量，生成 doc/process/代码量统计.md。
.DESCRIPTION
    - 统计 main.cpp、Lib/、test_funcs/ 下的 .cpp/.hpp/.h 文件
    - 物理行 = 文件总行数；代码行 = 去掉空行和注释（// 与 /* */，简单状态机近似）
    - 每次运行覆盖 doc/process/代码量统计.md，并在控制台打印汇总
#>
param(
    [switch]$NoWrite
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

function Get-Count {
    param([string]$Path)
    $raw = [System.IO.File]::ReadAllLines($Path, [System.Text.Encoding]::UTF8)
    $total = $raw.Count
    $code = 0
    $inBlock = $false
    foreach ($line in $raw) {
        $hasCode = $false
        $inStr = $false
        $quote = [char]0
        $i = 0
        $len = $line.Length
        while ($i -lt $len) {
            $c = $line[$i]
            if ($inBlock) {
                if ($c -eq '*' -and ($i + 1) -lt $len -and $line[$i + 1] -eq '/') { $inBlock = $false; $i += 2; continue }
                $i++; continue
            }
            if ($inStr) {
                if ($c -eq '\') { $i += 2; continue }
                if ($c -eq $quote) { $inStr = $false }
                $i++; continue
            }
            if ($c -eq '/' -and ($i + 1) -lt $len -and $line[$i + 1] -eq '/') { break }
            if ($c -eq '/' -and ($i + 1) -lt $len -and $line[$i + 1] -eq '*') { $inBlock = $true; $i += 2; continue }
            if ($c -eq '"' -or $c -eq "'") { $inStr = $true; $quote = $c; $hasCode = $true; $i++; continue }
            if (-not [char]::IsWhiteSpace($c)) { $hasCode = $true }
            $i++
        }
        if ($hasCode) { $code++ }
    }
    return [pscustomobject]@{ Total = $total; Code = $code }
}

$files = @()
if (Test-Path 'main.cpp') { $files += Get-Item 'main.cpp' }
if (Test-Path 'Lib')       { $files += Get-ChildItem 'Lib' -Recurse -File -ErrorAction SilentlyContinue | Where-Object { $_.Extension -in '.cpp','.hpp','.h' } }
if (Test-Path 'test_funcs'){ $files += Get-ChildItem 'test_funcs' -Recurse -File -ErrorAction SilentlyContinue | Where-Object { $_.Extension -in '.cpp','.hpp','.h' } }
$files = $files | Sort-Object FullName -Unique

$rows = @()
$sumTotal = 0; $sumCode = 0
$groups = @{}
foreach ($f in $files) {
    $rel = $f.FullName.Substring($root.Length + 1).Replace('\','/')
    $c = Get-Count -Path $f.FullName
    $rows += [pscustomobject]@{ Rel = $rel; Total = $c.Total; Code = $c.Code }
    $sumTotal += $c.Total; $sumCode += $c.Code

    $g = '其他'
    if ($rel -like 'Lib/*') { $g = '核心库 Lib/' }
    elseif ($rel -eq 'main.cpp') { $g = '入口 main.cpp' }
    elseif ($rel -like 'test_funcs/*') { $g = '测试 test_funcs/' }
    if (-not $groups.ContainsKey($g)) { $groups[$g] = [pscustomobject]@{ Files = 0; Total = 0; Code = 0 } }
    $groups[$g].Files++; $groups[$g].Total += $c.Total; $groups[$g].Code += $c.Code
}

$commit = ''
try { $commit = (& git rev-parse --short HEAD 2>$null | Select-Object -First 1) } catch { }
if (-not $commit) { $commit = 'unknown' }


$md = New-Object System.Collections.Generic.List[string]
$md.Add('# 代码量统计')
$md.Add('')

$md.Add("- 提交：$commit（工作区当前文件；含未提交改动）")
$md.Add('- 生成脚本：`scripts/count_code.ps1`（每次运行覆盖本文件）')
$md.Add('- 口径：C/C++ 源文件（`.cpp/.hpp/.h`）；物理行 = 文件总行数；代码行 = 去掉空行与 `//`、`/* */` 注释（简单状态机近似，个别含字符串/宏的行可能误判）。')
$md.Add('- 不统计：`out/`、`build/`、`bin/`、`.vs/`、`.git/`、素材、文档、配置与 `scripts/`。')
$md.Add('')
$md.Add('## 1. 逐文件快照')
$md.Add('')
$md.Add('| 文件 | 物理行 | 代码行 |')
$md.Add('|---|---:|---:|')
foreach ($r in $rows) {
    $md.Add("| [$($r.Rel)](../../$($r.Rel)) | $($r.Total) | $($r.Code) |")
}
$md.Add("| **合计** | **$sumTotal** | **$sumCode** |")
$md.Add('')
$md.Add('## 2. 分组统计')
$md.Add('')
$md.Add('| 分组 | 文件数 | 物理行 | 代码行 |')
$md.Add('|---|---:|---:|---:|')
$order = @('核心库 Lib/','入口 main.cpp','测试 test_funcs/','其他')
foreach ($g in $order) {
    if ($groups.ContainsKey($g)) {
        $x = $groups[$g]
        $md.Add("| $g | $($x.Files) | $($x.Total) | $($x.Code) |")
    }
}
$md.Add("| **合计** | **$($rows.Count)** | **$sumTotal** | **$sumCode** |")
$md.Add('')
$md.Add('## 3. 说明')
$md.Add('')
$md.Add('- 本文件由 `scripts/count_code.ps1` 自动生成；代码结构变化后重新运行即可刷新。')
$md.Add('- 报告统计建议在整理并打 tag 后重新运行一次，并注明提交哈希。')
$md.Add('')

if (-not $NoWrite) {
    $out = Join-Path $root 'doc\process\代码量统计.md'
    [System.IO.File]::WriteAllText($out, ($md -join "`r`n"), (New-Object System.Text.UTF8Encoding($false)))
    Write-Output ("wrote: $out")
}
Write-Output ("files=$($rows.Count) physical=$sumTotal code=$sumCode")