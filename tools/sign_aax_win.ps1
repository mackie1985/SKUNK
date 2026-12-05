# Signs a Windows SKUNK.aaxplugin with PACE wraptool so regular Pro Tools loads it.
#
# Usage (PowerShell):
#   powershell -ExecutionPolicy Bypass -File tools\sign_aax_win.ps1 C:\path\to\SKUNK.aaxplugin [-Password]
#   -Password asks for the PACE account password (needed once: wraptool then keeps it).
#
# Needs, on the signing PC:
#  - the iLok certified for signing (iLok License Manager > Synchronize) plugged in / passed through
#  - PACE Eden SDK Lite for Windows (wraptool.exe), Python 3.8+, Windows SDK (SignTool)
#  - %USERPROFILE%\.skunk_signing (NEVER commit it), with three lines:
#        PACE_ACCOUNT=your iLok / PACE account
#        PACE_WCGUID=the GUID of the SKUNK wrap config (Fusion 5)
#        SIGN_ID=the thumbprint (40 characters) of the code-signing certificate
#
# Output: the signed plug-in in a "signed" folder next to the input, verified, and zipped as
#         SKUNK-AAX-Windows.zip, ready to attach to the GitHub release.
param(
    [Parameter(Mandatory = $true, Position = 0)] [string] $Plugin,
    [switch] $Password
)
$ErrorActionPreference = "Stop"

$Plugin = $Plugin.TrimEnd('\', '/')
if (-not (Test-Path $Plugin)) { throw "Not found: $Plugin" }

$cfgFile = Join-Path $env:USERPROFILE ".skunk_signing"
if (-not (Test-Path $cfgFile)) { throw "Missing $cfgFile (see the comments at the top of this script)." }
$cfg = @{}
foreach ($line in Get-Content $cfgFile) {
    if ($line -match '^\s*([A-Z_]+)\s*=\s*"?([^"]*)"?\s*$') { $cfg[$Matches[1]] = $Matches[2].Trim() }
}
foreach ($k in "PACE_ACCOUNT", "PACE_WCGUID", "SIGN_ID") { if (-not $cfg[$k]) { throw "$k missing in $cfgFile" } }

# wraptool.exe: on the PATH, or wherever the Eden SDK installer put it
$wt = (Get-Command wraptool.exe -ErrorAction SilentlyContinue).Source
if (-not $wt) {
    $wt = Get-ChildItem "C:\Program Files\PACEAntiPiracy", "C:\Program Files (x86)\PACEAntiPiracy" -Recurse -Filter wraptool.exe -ErrorAction SilentlyContinue |
          Select-Object -First 1 -ExpandProperty FullName
}
if (-not $wt) { throw "wraptool.exe not found" }

# the bundle is a folder; the file that gets signed is the DLL inside it
$bundleName = Split-Path $Plugin -Leaf
$inner = Join-Path $Plugin "Contents\x64\$bundleName"
if (-not (Test-Path $inner)) { throw "Not an AAX bundle (missing $inner)" }

$outDir = Join-Path (Split-Path $Plugin -Parent) "signed"
if (Test-Path $outDir) { Remove-Item $outDir -Recurse -Force }
New-Item -ItemType Directory $outDir | Out-Null
$outBundle = Join-Path $outDir $bundleName
Copy-Item $Plugin $outBundle -Recurse
$outInner = Join-Path $outBundle "Contents\x64\$bundleName"

$pw = @()
if ($Password) {
    $sec = Read-Host "PACE account password" -AsSecureString
    $pw = @("--password", [Runtime.InteropServices.Marshal]::PtrToStringAuto([Runtime.InteropServices.Marshal]::SecureStringToBSTR($sec)))
}

Write-Host "== Signing $inner"
& $wt sign --verbose --account $cfg["PACE_ACCOUNT"] @pw --wcguid $cfg["PACE_WCGUID"] `
    --signid $cfg["SIGN_ID"] --extrasigningoptions "digest_sha256" `
    --in $inner --out $outInner
if ($LASTEXITCODE -ne 0) { throw "wraptool sign failed" }

Write-Host "== Verifying"
& $wt verify --verbose --in $outInner
if ($LASTEXITCODE -ne 0) { throw "wraptool verify failed" }

$zip = Join-Path (Split-Path $Plugin -Parent) "SKUNK-AAX-Windows.zip"
if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path $outBundle -DestinationPath $zip
Write-Host "== Done: $zip"
