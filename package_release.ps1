# Empaqueta los artefactos ya compilados de AnyLink 360:
#   - actualiza Apps\AnyLink 360 Manager\default.xex
#   - actualiza el Manager ZIP y el payload del instalador
#   - reconstruye el instalador de PC
#   - genera update.txt y el Manager XEX plano con make_update_assets.ps1
#
# Uso (despues de compilar plugins y Manager):
#   powershell -ExecutionPolicy Bypass -File .\package_release.ps1
param(
    [string]$Version = ""
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $root

if (-not $Version) {
    $header = Get-Content (Join-Path $root "src\anylink_ipc.h") -Raw
    if ($header -match 'ANYLINK_RELEASE_VERSION_STR\[\]\s*=\s*"([^"]+)"') {
        $Version = $Matches[1]
    } else {
        throw "No se pudo leer ANYLINK_RELEASE_VERSION_STR"
    }
}
$shortVersion = $Version
if ($Version -match '^(\d+\.\d+)') { $shortVersion = $Matches[1] }

$mgrSrc = Join-Path $root "build\AnyLink360Manager\default.xex"
if (-not (Test-Path -LiteralPath $mgrSrc)) {
    throw "Falta $mgrSrc. Ejecuta manual_build_manager.bat y manager_xex.bat."
}

$appsMgr = Join-Path $root "Apps\AnyLink 360 Manager\default.xex"
New-Item -ItemType Directory -Path (Split-Path -Parent $appsMgr) -Force | Out-Null
Copy-Item -LiteralPath $mgrSrc -Destination $appsMgr -Force

Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
function Replace-ZipEntry([string]$zipPath,[string]$entryName,[string]$filePath) {
    $zip = [System.IO.Compression.ZipFile]::Open($zipPath, [System.IO.Compression.ZipArchiveMode]::Update)
    try {
        $entry = $zip.GetEntry($entryName)
        if ($entry) { $entry.Delete() }
        $newEntry = $zip.CreateEntry($entryName, [System.IO.Compression.CompressionLevel]::Optimal)
        $in = [System.IO.File]::OpenRead($filePath)
        $out = $newEntry.Open()
        try { $in.CopyTo($out) } finally { $out.Close(); $in.Close() }
    } finally {
        $zip.Dispose()
    }
}

$managerZipCandidates = @(
    (Join-Path $root "AnyLink360_Manager_v$Version.zip"),
    (Join-Path $root "AnyLink360_Manager_v$shortVersion.zip")
)
$managerZip = $null
foreach ($candidate in $managerZipCandidates) {
    if (Test-Path -LiteralPath $candidate) { $managerZip = $candidate; break }
}
if (-not $managerZip) {
    throw "Falta el Manager ZIP (AnyLink360_Manager_v$shortVersion.zip)."
}
Replace-ZipEntry $managerZip "Apps\AnyLink 360 Manager\default.xex" $mgrSrc

$payload = Join-Path $root "installer\payload.zip"
if (-not (Test-Path -LiteralPath $payload)) {
    throw "Falta $payload"
}
Replace-ZipEntry $payload "Apps\AnyLink 360 Manager\default.xex" $mgrSrc
$rghBuild = Join-Path $root "build\AnyLink360_RGH.xex"
$xeBuild  = Join-Path $root "build\AnyLink360_XeUnshackle.xex"
$ppBuild  = Join-Path $root "build\AnyLink360_PeerPressure.xex"
if (Test-Path -LiteralPath $rghBuild) {
    Replace-ZipEntry $payload "AnyLink360_RGH.xex" $rghBuild
}
if (Test-Path -LiteralPath $xeBuild) {
    Replace-ZipEntry $payload "AnyLink360_XeUnshackle.xex" $xeBuild
}
if (Test-Path -LiteralPath $ppBuild) {
    Replace-ZipEntry $payload "AnyLink360_PeerPressure.xex" $ppBuild
}

Push-Location (Join-Path $root "installer")
try {
    & dotnet publish -c Release -p:PublishSingleFile=true --self-contained false -o publish
    if ($LASTEXITCODE -ne 0) { throw "dotnet publish fallo" }
} finally {
    Pop-Location
}

$publishedInstaller = Join-Path $root "installer\publish\AnyLink360_Installer.exe"
$rootInstaller = Join-Path $root "AnyLink360_Installer.exe"
try {
    Copy-Item -LiteralPath $publishedInstaller -Destination $rootInstaller -Force -ErrorAction Stop
} catch {
    $stamp = Get-Date -Format "yyyyMMdd_HHmmss"
    $backup = Join-Path $root ("AnyLink360_Installer.exe.bak_" + $stamp)
    Move-Item -LiteralPath $rootInstaller -Destination $backup -Force
    Copy-Item -LiteralPath $publishedInstaller -Destination $rootInstaller -Force
}

& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $root "make_update_assets.ps1") -Version $Version
if ($LASTEXITCODE -ne 0) { throw "make_update_assets.ps1 fallo" }

Write-Host "Release v$Version empaquetado en $root\dist\v$Version"
