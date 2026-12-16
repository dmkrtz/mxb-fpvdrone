# Publish an update for MXB-UI's plugin updater ("Release" channel).
#   ./release.ps1 -Version 0.3.1 -Notes "What changed"
# Builds, packs fpvdrone-update-<v>.zip (paths relative to the plugins folder),
# writes fpvdrone-update.json in the MXB-UI update format and uploads both to the
# GitHub release "updates" of dmkrtz/mxb-fpvdrone. MXB-UI only accepts a signed
# description: fpvdrone-update.json.sig (Ed25519, base64) is made with the MXB-UI
# update key, which is not in this repo (-Signature takes the finished .sig file).
param([Parameter(Mandatory)][string]$Version,[string]$Notes='',[string]$Signature,[int]$MinLoader=2)
$ErrorActionPreference='Stop'
$gh='C:\Program Files\GitHub CLI\gh.exe'
Push-Location $PSScriptRoot
try {
 & ./build.ps1
 if ($LASTEXITCODE) {throw 'build'}
 $out='build/release';Remove-Item -Recurse -Force $out -ErrorAction SilentlyContinue
 New-Item -ItemType Directory -Force "$out/pack/mxb_fpvdrone" | Out-Null
 Copy-Item build/Release/mxb_fpvdrone.dlo "$out/pack/"
 Copy-Item build/Release/core/fpvdrone_core.dll "$out/pack/mxb_fpvdrone/"
 $zip="$out/fpvdrone-update-$Version.zip"
 Compress-Archive -Path "$out/pack/*" -DestinationPath $zip
 $json=[ordered]@{
   version=$Version; file=(Split-Path $zip -Leaf)
   sha256=(Get-FileHash $zip -Algorithm SHA256).Hash.ToLower()
   core_sha256=(Get-FileHash build/Release/core/fpvdrone_core.dll -Algorithm SHA256).Hash.ToLower()
   size=(Get-Item $zip).Length; min_loader=$MinLoader
   date=(Get-Date -Format 'yyyy-MM-dd'); notes=$Notes
 } | ConvertTo-Json -Compress
 [IO.File]::WriteAllText((Join-Path (Resolve-Path $out) 'fpvdrone-update.json'),$json)
 $files=@($zip,"$out/fpvdrone-update.json")
 if ($Signature) {Copy-Item $Signature "$out/fpvdrone-update.json.sig";$files+="$out/fpvdrone-update.json.sig"}
 else {Write-Warning 'No signature: MXB-UI will refuse this update until fpvdrone-update.json.sig is uploaded.'}
 & $gh release view updates *> $null
 if ($LASTEXITCODE) {& $gh release create updates --title 'Updates (MXB-UI)' --notes 'Update channel read by MXB-UI. Install manually: unpack the zip into MX Bikes\plugins.'}
 & $gh release upload updates @files --clobber
 if ($LASTEXITCODE) {throw 'upload'}
 Write-Host $json
} finally {Pop-Location}
