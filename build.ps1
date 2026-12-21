# ./build.ps1           build only
# ./build.ps1 -Publish  build and publish the core: the running game reloads it within a second
# ./build.ps1 -Install  also install the loader (mxb_fpvdrone.dlo); needs the game closed once
param([switch]$Install,[switch]$Publish)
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
 & ./build/Release/parametric_test.exe @(Get-ChildItem fixtures/parametric/*.json,fixtures/primitives/*.json,fixtures/legacy/*.json | ForEach-Object {$_.FullName})
 if ($LASTEXITCODE) {throw 'Parametric model regression'}
 & ./build/Release/parametric_draw_test.exe @(Get-ChildItem fixtures/parametric/*.json | ForEach-Object {$_.FullName})
 if ($LASTEXITCODE) {throw 'Parametric renderer regression'}
 & ./build/Release/windows_smoke.exe (Resolve-Path build/Release/core/fpvdrone_core.dll).Path (Resolve-Path build/Release/mxb_fpvdrone.dlo).Path
 if ($LASTEXITCODE) {throw 'Windows DLL smoke test'}
 $data='../../mxb_fpvdrone'
 if ($Install) {
   if (Get-Process mxbikes -ErrorAction SilentlyContinue) {throw 'Close MX Bikes once to install the loader. For drone changes use -Publish.'}
   Copy-Item build/Release/mxb_fpvdrone.dlo ../../mxb_fpvdrone.dlo -Force
   Write-Host "Installed $(Resolve-Path ../../mxb_fpvdrone.dlo)"
 }
 if ($Install -or $Publish) {
   New-Item -ItemType Directory -Force $data | Out-Null
   $target=Join-Path (Resolve-Path $data).Path 'fpvdrone_core.dll'
   $tmp=$target+'.stage'
   Copy-Item build/Release/core/fpvdrone_core.dll $tmp -Force
   Move-Item -LiteralPath $tmp -Destination $target -Force
   Write-Host "Published $target"
 }
} finally {Pop-Location}
