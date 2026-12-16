param([switch]$Install)
$ErrorActionPreference='Stop'
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
Push-Location $PSScriptRoot
try {
 & $cmake -S . -B build -A x64
 if ($LASTEXITCODE) {throw 'configure'}
 & $cmake --build build --config Release
 if ($LASTEXITCODE) {throw 'compile'}
 & ./build/Release/route_test.exe
 if ($LASTEXITCODE) {throw "Controller routing test $LASTEXITCODE"}
 if ($Install) {
   if (Get-Process mxbikes -ErrorAction SilentlyContinue) {throw 'Close MX Bikes before installing.'}
   Copy-Item build/Release/mxb_fpvdrone.dlo ../../mxb_fpvdrone.dlo -Force
   Write-Host "Installed $(Resolve-Path ../../mxb_fpvdrone.dlo)"
 }
} finally {Pop-Location}
