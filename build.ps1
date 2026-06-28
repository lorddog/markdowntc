# MarkdownTC — Total Commander WLX plugin for rendering Markdown files.
#
# Copyright (c) 2026 LordDog
# Open source — feel free to use, modify, and distribute.
# Credits are appreciated but not required.

param([string]$Config = "Release")

$root  = $PSScriptRoot
$dist  = "$root\dist"

New-Item -ItemType Directory -Force -Path $dist | Out-Null

Write-Host "=== x64 ===" -ForegroundColor Cyan
cmake -B "$root\build64" -A x64 "$root" -DCMAKE_BUILD_TYPE=$Config
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --build "$root\build64" --config $Config
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host ""
Write-Host "=== x86 ===" -ForegroundColor Cyan
cmake -B "$root\build32" -A Win32 "$root" -DCMAKE_BUILD_TYPE=$Config
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --build "$root\build32" --config $Config
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host ""
Write-Host "=== Ausgabe in $dist ===" -ForegroundColor Green
Get-ChildItem $dist -Filter "markdowntc.*" | Select-Object Name, Length, LastWriteTime
