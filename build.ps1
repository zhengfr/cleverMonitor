#Requires -Version 5.1
<#
.SYNOPSIS
    构建 CleverMonitor（C++/Qt）主程序，可选构建并运行全部单元测试。

.DESCRIPTION
    1. 自动创建 ASCII 目录联接（junction），规避 MinGW 在中文路径下的构建问题。
    2. 使用 Qt 5.15.2 mingw81_64 + MinGW 8.1 执行 qmake 与 mingw32-make。
    3. 附加 -Tests 时会逐个构建 tests 下的 QtTest 并汇总结果。

.PARAMETER Tests
    构建并运行 core/protocol/transport/sensors/runtime/firmware/web 测试。

.PARAMETER Clean
    构建前对目标目录执行 distclean。

.PARAMETER Config
    release（默认）或 debug。

.EXAMPLE
    .\build.ps1
    .\build.ps1 -Tests
    .\build.ps1 -Clean -Config debug

.NOTES
    Qt / MinGW / 构建输出目录可通过参数覆盖。
#>
param(
    [switch]$Tests,
    [switch]$Clean,
    [ValidateSet('release', 'debug')]
    [string]$Config = 'release',
    [string]$QtDir = 'E:\pcb\.tools\Qt\5.15.2\mingw81_64',
    [string]$MingwDir = 'E:\pcb\.tools\Qt\Tools\mingw810_64',
    [string]$BuildRoot = '',
    [string]$LinkDir = 'E:\pcb\.tools\clever-monitor-src'
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$ProjectRoot = $PSScriptRoot
$QMake = Join-Path $QtDir 'bin\qmake.exe'
$Make = Join-Path $MingwDir 'bin\mingw32-make.exe'

function Write-Step([string]$Text) {
    Write-Host "==> $Text" -ForegroundColor Cyan
}

function Write-Result([string]$Text, [bool]$Success) {
    if ($Success) { Write-Host $Text -ForegroundColor Green }
    else { Write-Host $Text -ForegroundColor Red }
}

function Assert-Exists([string]$Path, [string]$Description) {
    if (-not (Test-Path -LiteralPath $Path)) {
        throw "找不到$Description：$Path"
    }
}

# 校验工具链
Assert-Exists $QMake 'qmake'
Assert-Exists $Make 'mingw32-make'
Assert-Exists (Join-Path $ProjectRoot 'CleverMonitor.pro') '主工程文件 CleverMonitor.pro'

# 中文路径无法被 MinGW 稳定处理，统一通过 ASCII 联接路径构建
if (-not (Test-Path -LiteralPath $LinkDir)) {
    Write-Step "创建目录联接 $LinkDir"
    $null = cmd /c "mklink /J `"$LinkDir`" `"$ProjectRoot`" 2>&1"
    if (-not (Test-Path -LiteralPath $LinkDir)) {
        throw "无法创建目录联接 $LinkDir，请以当前用户手动执行：mklink /J `"$LinkDir`" `"$ProjectRoot`""
    }
}
else {
    $linkItem = Get-Item -LiteralPath $LinkDir -Force
    if ($linkItem.LinkType -ne 'Junction') {
        throw "$LinkDir 已存在但不是目录联接，请先移除或改用 -LinkDir 指定其它路径"
    }
}

# 默认输出到本项目下的 clever-monitor-core；经联接路径访问以保持 ASCII 路径
if ([string]::IsNullOrEmpty($BuildRoot)) {
    $BuildRoot = Join-Path $LinkDir 'clever-monitor-core'
}

# 编译器与 Qt 运行库优先
$env:PATH = (Join-Path $MingwDir 'bin') + ';' + (Join-Path $QtDir 'bin') + ';' + $env:PATH
$env:CLEVER_MONITOR_TEMPLATE_ROOT = Join-Path $LinkDir 'data\templates'

function Invoke-Build([string]$Name, [string]$ProFile) {
    $buildDir = Join-Path $BuildRoot $Name
    if (-not (Test-Path -LiteralPath $buildDir)) {
        $null = New-Item -ItemType Directory -Path $buildDir -Force
    }

    $makeFile = 'Makefile.Release'
    if ($Config -eq 'debug') { $makeFile = 'Makefile.Debug' }

    if ($Clean -and (Test-Path -LiteralPath (Join-Path $buildDir $makeFile))) {
        Write-Step "清理 $Name"
        Push-Location $buildDir
        try { & $Make -f $makeFile distclean | Out-Null } finally { Pop-Location }
    }

    Write-Step "构建 $Name（$Config）"
    Push-Location $buildDir
    try {
        $qmakeOutput = & $QMake $ProFile 2>&1
        if ($LASTEXITCODE -ne 0) {
            $qmakeOutput | Write-Host
            throw "qmake 失败：$ProFile"
        }
        $makeOutput = & $Make -j4 -f $makeFile 2>&1
        if ($LASTEXITCODE -ne 0) {
            $makeOutput | Write-Host
            throw "编译失败：$Name"
        }
    }
    finally {
        Pop-Location
    }
    return $buildDir
}

# 主程序
try {
    $appPro = Join-Path $LinkDir 'CleverMonitor.pro'
    $appDir = Invoke-Build 'clever-monitor-app' $appPro
    $appExe = Join-Path $appDir (Join-Path $Config 'CleverMonitor.exe')
    if (Test-Path -LiteralPath $appExe) {
        Write-Result "主程序构建成功：$appExe" $true
    }
    else {
        Write-Result "主程序构建完成，但未找到 $appExe" $false
        exit 1
    }
}
catch {
    Write-Result $_.Exception.Message $false
    exit 1
}

if (-not $Tests) {
    exit 0
}

# 测试工程：目录名 -> 可执行文件名
$testTargets = [ordered]@{
    'core'      = 'tst_template'
    'protocol'  = 'tst_protocol'
    'transport' = 'tst_sendqueue'
    'sensors'   = 'tst_sensors'
    'runtime'   = 'tst_runtime'
    'firmware'  = 'tst_firmware'
    'web'       = 'tst_web'
    'zip'       = 'tst_zip'
}

$failures = @()
foreach ($testName in $testTargets.Keys) {
    $proFile = Join-Path $LinkDir "tests\$testName\$testName.pro"
    if (-not (Test-Path -LiteralPath $proFile)) {
        Write-Host "跳过 $testName（缺少 $proFile）" -ForegroundColor Yellow
        continue
    }
    try {
        $testDir = Invoke-Build "clever-monitor-$testName" $proFile
        $exe = Join-Path $testDir (Join-Path $Config ($testTargets[$testName] + '.exe'))
        Write-Step "运行 $($testTargets[$testName])"
        $testLog = Join-Path $testDir "test-$testName.log"
        & $exe -o "$testLog,txt" 2>&1 | Out-Null
        $code = $LASTEXITCODE
        $output = @()
        if (Test-Path -LiteralPath $testLog) { $output = Get-Content -LiteralPath $testLog }
        $totals = $output | Where-Object { $_ -match '^Totals:' } | Select-Object -First 1
        if ($code -eq 0) {
            if ($totals) { Write-Result "$testName 通过：$totals" $true }
            else { Write-Result "$testName 通过" $true }
        }
        else {
            $output | Write-Host
            Write-Result "$testName 失败（退出码 $code）" $false
            $failures += $testName
        }
    }
    catch {
        Write-Result "$testName 失败：$($_.Exception.Message)" $false
        $failures += $testName
    }
}

if ($failures.Count -gt 0) {
    Write-Result ("测试未通过：" + ($failures -join ', ')) $false
    exit 1
}

Write-Result '全部测试通过' $true
exit 0
