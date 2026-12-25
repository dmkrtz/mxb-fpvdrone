# Publish an update for MXB-UI's plugin updater (channel Stable or Preview).
#   ./release.ps1 -Channel preview -Notes "..."            Preview: fpvdrone-preview-<v>.zip (loader + core, restart), manifest
#                                                          fpvdrone-update-preview.json; Stable users never see it. Also a GitHub
#                                                          pre-release v<v>-preview (not "latest") with the same ZIP for manual install.
#   ./release.ps1 -Notes "Point one|Point two"            core only: hot-reloaded, no restart
#   ./release.ps1 -Loader -Notes "..."                     also the loader (.dlo): game restart
# Runs on a developer PC (key from DPAPI file) or in the GitHub workflow release.yml (key from FPV_UPDATE_KEY).
#   -Full: also a normal GitHub release v<version> ("latest") with the full package mxb_fpvdrone-<version>.zip
#          (loader + core + icons, manual install) - the download the README points to.
# Version: FPV_VERSION in version.h (raise it first). Builds, packs fpvdrone-update-<v>.zip
# (top-level entries = names in "files"), writes fpvdrone-update.json, signs it with the key
# from tools/UpdateKey.ps1 and uploads all three to the GitHub release "updates".
param([string]$Notes='',[switch]$Loader,[switch]$Full,[ValidateSet('stable','preview')][string]$Channel='stable')
$ErrorActionPreference='Stop'
$gh='C:\Program Files\GitHub CLI\gh.exe'
if(!(Test-Path $gh)){$gh='gh'}   # GitHub runner: gh is on the PATH (GH_TOKEN set)
# The public key of the signing key must be the one MXB-UI pins (FPV_UPDATE_INFO in version.h).
$pub=(& powershell -ExecutionPolicy Bypass -File "$PSScriptRoot/tools/UpdateKey.ps1").Trim()
if(!(Select-String -Path "$PSScriptRoot/version.h" -Pattern $pub -SimpleMatch -Quiet)){throw 'The signing key does not match the key in version.h'}
Push-Location $PSScriptRoot
try {
 $Version=[regex]::Match((Get-Content version.h -Raw),'FPV_VERSION "([0-9.]+)"').Groups[1].Value
 if(!$Version){throw 'FPV_VERSION not found'}
 if($Channel -eq 'preview'){$Loader=[switch]$true; $Full=[switch]$false}   # a preview always ships the loader (it carries the preview address)
 & ./build.ps1
 if ($LASTEXITCODE) {throw 'build'}
 $out='build/pkg';Remove-Item -Recurse -Force $out -ErrorAction SilentlyContinue
 New-Item -ItemType Directory -Force "$out/pack/mxb_fpvdrone" | Out-Null
 if($Loader){Copy-Item build/Release/mxb_fpvdrone.dlo "$out/pack/"}
 Copy-Item build/Release/core/fpvdrone_core.dll "$out/pack/mxb_fpvdrone/" ; New-Item -ItemType Directory -Force "$out/pack/mxb_fpvdrone/prompts" | Out-Null; Copy-Item assets/prompts/* "$out/pack/mxb_fpvdrone/prompts/"
 New-Item -ItemType Directory -Force "$out/pack/mxb_fpvdrone/lang" | Out-Null; Copy-Item lang/*.json "$out/pack/mxb_fpvdrone/lang/"
 $zipName=if($Channel -eq 'preview'){"fpvdrone-preview-$Version.zip"}else{"fpvdrone-update-$Version.zip"}
 $zip="$out/$zipName"
 Compress-Archive -Path "$out/pack/*" -DestinationPath $zip
 $desc=[ordered]@{
   version=$Version; file=(Split-Path $zip -Leaf)
   sha256=(Get-FileHash $zip -Algorithm SHA256).Hash.ToLower()
   size=(Get-Item $zip).Length
   notes=($Notes -replace '\|',"`n"); restart=[bool]$Loader
 }
 $jsonPath=Join-Path (Resolve-Path $out) $(if($Channel -eq 'preview'){'fpvdrone-update-preview.json'}else{'fpvdrone-update.json'})
 [IO.File]::WriteAllText($jsonPath,($desc|ConvertTo-Json -Compress),(New-Object Text.UTF8Encoding $false))
 & powershell -ExecutionPolicy Bypass -File tools/UpdateKey.ps1 -Sign $jsonPath
 if ($LASTEXITCODE) {throw 'sign'}
$ErrorActionPreference="Continue"; & $gh release view updates 2>&1 | Out-Null; $ErrorActionPreference="Stop"
 if ($LASTEXITCODE) {& $gh release create updates --prerelease --title 'Updates (MXB-UI)' --notes 'Update channel read by MXB-UI. Manual install: unpack the zip into MX Bikes\plugins.'}
 & $gh release upload updates $zip $jsonPath "$jsonPath.sig" --clobber
 if ($LASTEXITCODE) {throw 'upload'}
 if($Channel -eq 'preview'){
   $tag="v$Version-preview"
   $ErrorActionPreference="Continue"; & $gh release view $tag 2>&1 | Out-Null; $exists=($LASTEXITCODE -eq 0); $ErrorActionPreference="Stop"
   if(!$exists){& $gh release create $tag $zip --prerelease --target master --title "MXB FPV Drone $Version (Preview)" --notes (($Notes -replace '\|',"`n- ").Insert(0,'- ') + "`n`nPreview: unpack the zip into MX Bikes\plugins (game closed), or choose the Preview channel for MXB FPV Drone in MXB-UI (Settings > Interface > Updates > Plugin Updates).")}
   else{& $gh release upload $tag $zip --clobber
        if(!$LASTEXITCODE){$nf="$out/notes.md";[IO.File]::WriteAllText($nf,(($Notes -replace '\|',"`n- ").Insert(0,'- ') + "`n`nPreview: unpack the zip into MX Bikes\plugins (game closed), or choose the Preview channel for MXB FPV Drone in MXB-UI (Settings > Interface > Updates > Plugin Updates)."),(New-Object Text.UTF8Encoding $false)); & $gh release edit $tag --notes-file $nf}}
   if ($LASTEXITCODE) {throw 'preview release'}
 }
 if($Full){
   $fp="$out/fullpack";New-Item -ItemType Directory -Force "$fp/mxb_fpvdrone/prompts" | Out-Null
   Copy-Item build/Release/mxb_fpvdrone.dlo "$fp/"; Copy-Item build/Release/core/fpvdrone_core.dll "$fp/mxb_fpvdrone/"; Copy-Item assets/prompts/* "$fp/mxb_fpvdrone/prompts/"
   New-Item -ItemType Directory -Force "$fp/mxb_fpvdrone/lang" | Out-Null; Copy-Item lang/*.json "$fp/mxb_fpvdrone/lang/"
   $fullZip="$out/mxb_fpvdrone-$Version.zip";Compress-Archive -Path "$fp/*" -DestinationPath $fullZip
   $ErrorActionPreference="Continue"; & $gh release view "v$Version" 2>&1 | Out-Null; $exists=($LASTEXITCODE -eq 0); $ErrorActionPreference="Stop"
   if(!$exists){& $gh release create "v$Version" $fullZip --latest --target master --title "MXB FPV Drone $Version" --notes (($Notes -replace '\|',"`n- ").Insert(0,'- ') + "`n`nInstall: unpack the zip into MX Bikes\plugins (game closed). Updates for installed versions arrive through MXB-UI.")}
   else{& $gh release upload "v$Version" $fullZip --clobber}
   if ($LASTEXITCODE) {throw 'full release'}
 }
 Write-Host "Released $Version ($Channel, loader=$([bool]$Loader))"
} finally {Pop-Location}
