# ECDSA P-256 update key for MXB-UI's plugin updater.
# The private key stays on this machine, DPAPI-protected (current user):
#   %LOCALAPPDATA%\mxb-fpvdrone\update-key.bin
#   ./tools/UpdateKey.ps1 -New          create it once, prints the public key (128 hex: x then y)
#   ./tools/UpdateKey.ps1               print the public key
#   ./tools/UpdateKey.ps1 -Sign <file>  write <file>.sig (base64 of r|s over the exact bytes)
#   ./tools/UpdateKey.ps1 -Export       print the private key as base64 (for the GitHub secret FPV_UPDATE_KEY) - keep it secret
# Without the file, the key is read from the environment variable FPV_UPDATE_KEY (base64, as -Export prints it): used by
# the GitHub release workflow (.github/workflows/release.yml); no DPAPI, no user profile needed.
param([switch]$New,[string]$Sign,[switch]$Export)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Security
$dir=Join-Path $env:LOCALAPPDATA 'mxb-fpvdrone';$path=Join-Path $dir 'update-key.bin'
# The Claude app (MSIX) redirects AppData writes of the sessions it starts into its package folder: look there too.
if(!(Test-Path $path)){$alt=Get-ChildItem (Join-Path $env:LOCALAPPDATA 'Packages') -Directory -Filter 'Claude_*' -ErrorAction SilentlyContinue|ForEach-Object{Join-Path $_.FullName 'LocalCache\Local\mxb-fpvdrone\update-key.bin'}|Where-Object{Test-Path $_}|Select-Object -First 1;if($alt){$path=$alt}}
function RawBlob {
  if($env:FPV_UPDATE_KEY){$b64=$env:FPV_UPDATE_KEY -replace '[^A-Za-z0-9+/=]',''
    try{return [Convert]::FromBase64String($b64)}catch{throw "FPV_UPDATE_KEY is not valid base64 (length $($env:FPV_UPDATE_KEY.Length), $($b64.Length) base64 characters)"}}
  if(!(Test-Path $path)){throw "No key: run ./tools/UpdateKey.ps1 -New"}
  [Security.Cryptography.ProtectedData]::Unprotect([IO.File]::ReadAllBytes($path),$null,'CurrentUser')
}
function Load {
  $blob=RawBlob
  $key=[Security.Cryptography.CngKey]::Import($blob,[Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)
  New-Object Security.Cryptography.ECDsaCng $key
}
function PublicHex($ec){
  $b=$ec.Key.Export([Security.Cryptography.CngKeyBlobFormat]::EccPublicBlob)   # magic,len,x,y
  (($b[8..71])|ForEach-Object{$_.ToString('x2')}) -join ''
}
if($New){
  if(Test-Path $path){throw "Key exists: $path"}
  $p=New-Object Security.Cryptography.CngKeyCreationParameters
  $p.ExportPolicy=[Security.Cryptography.CngExportPolicies]::AllowPlaintextExport
  $key=[Security.Cryptography.CngKey]::Create([Security.Cryptography.CngAlgorithm]::ECDsaP256,$null,$p)
  $blob=$key.Export([Security.Cryptography.CngKeyBlobFormat]::EccPrivateBlob)
  New-Item -ItemType Directory -Force $dir|Out-Null
  [IO.File]::WriteAllBytes($path,[Security.Cryptography.ProtectedData]::Protect($blob,$null,'CurrentUser'))
}
if($Export){[Convert]::ToBase64String((RawBlob));exit 0}
$ec=Load
if($Sign){
  $ec.HashAlgorithm=[Security.Cryptography.CngAlgorithm]::Sha256
  $sig=$ec.SignData([IO.File]::ReadAllBytes((Resolve-Path $Sign)))
  if($sig.Length -ne 64){throw "unexpected signature length $($sig.Length)"}
  [IO.File]::WriteAllText("$((Resolve-Path $Sign).Path).sig",[Convert]::ToBase64String($sig))
  if(-not $ec.VerifyData([IO.File]::ReadAllBytes((Resolve-Path $Sign)),$sig)){throw 'verify failed'}
}else{PublicHex $ec}
