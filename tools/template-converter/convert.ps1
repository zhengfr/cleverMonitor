param(
    [Parameter(Mandatory = $true)][string]$InputPath,
    [Parameter(Mandatory = $true)][string]$OutputPath,
    [string]$OriginalClasses = ""
)

$ErrorActionPreference = "Stop"
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
if ([string]::IsNullOrWhiteSpace($OriginalClasses)) {
    $workspace = Split-Path -Parent $projectRoot
    $OriginalClasses = Join-Path $workspace "clever-monitor-open-source-master\target\classes"
}
if (-not (Test-Path $OriginalClasses)) {
    throw "原 Java 组件类目录不存在：$OriginalClasses"
}

$buildDir = Join-Path ([System.IO.Path]::GetTempPath()) "clever-monitor-template-converter\classes"
[System.IO.Directory]::CreateDirectory($buildDir) | Out-Null
$sources = @(
    (Join-Path $PSScriptRoot "TemplateConverter.java"),
    (Join-Path $PSScriptRoot "com\shsoft\util\FileUtil.java")
)
& javac -encoding UTF-8 -cp $OriginalClasses -d $buildDir $sources
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$classPath = "$buildDir;$OriginalClasses"
& java -cp $classPath TemplateConverter $InputPath $OutputPath
exit $LASTEXITCODE
