# Offline check of the acro physics (acro.h).
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath
$out = Join-Path $PSScriptRoot '..\build\acro_test'
New-Item -ItemType Directory -Force $out | Out-Null
cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && cl /nologo /O2 /EHsc /std:c++17 /DNOMINMAX /DWIN32_LEAN_AND_MEAN /Fe:`"$out\acro_test.exe`" /Fo:`"$out\\`" `"$PSScriptRoot\acro_test.cpp`" ole32.lib"
if ($LASTEXITCODE) {throw 'compile'}
& "$out\acro_test.exe"
