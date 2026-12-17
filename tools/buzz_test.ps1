# Renders tools/buzz_test.wav from the drone sound synth (buzz.h) and prints peak / cost.
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath
$out = Join-Path $PSScriptRoot '..\build\buzz_test'
New-Item -ItemType Directory -Force $out | Out-Null
cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && cl /nologo /O2 /EHsc /std:c++17 /DNOMINMAX /DWIN32_LEAN_AND_MEAN /Fe:`"$out\buzz_test.exe`" /Fo:`"$out\\`" `"$PSScriptRoot\buzz_test.cpp`" ole32.lib"
if ($LASTEXITCODE) {throw 'compile'}
& "$out\buzz_test.exe" (Join-Path $out 'buzz_test.wav')
