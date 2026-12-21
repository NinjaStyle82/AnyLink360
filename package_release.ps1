# Empaqueta los artefactos ya compilados de AnyLink 360:
#   - actualiza Apps\AnyLink 360 Manager\default.xex
#   - actualiza el Manager ZIP y el payload del instalador
#   - reconstruye el instalador de PC
#   - genera update.txt y el Manager XEX plano con make_update_assets.ps1
#
# Uso (despues de compilar plugins y Manager):
#   powershell -ExecutionPolicy Bypass -File .\package_release.ps1
param(
    [string]$Version = "",
    [string]$BuildId = "",
    [switch]$TestPackage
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

# Sincronizar los 60 firmwares vigentes en el payload (excluye xone_dongle/FW_ACC)
$fwDir = Join-Path $root "firmware"
if (Test-Path -LiteralPath $fwDir) {
    $fwFiles = @(Get-ChildItem -LiteralPath $fwDir -File | Where-Object {
        ($_.Extension -ieq ".bin" -or $_.Extension -ieq ".hcd" -or
         $_.Extension -ieq ".sfi" -or $_.Extension -ieq ".ddc" -or
         $_.Extension -ieq ".bseq") -and
        $_.Name -notmatch '^(xone_dongle|FW_ACC)' -and
        $_.Name -notmatch '\.(bak|tmp)$'
    })
    foreach ($f in $fwFiles) {
        Replace-ZipEntry $payload ("firmware\" + $f.Name) $f.FullName
    }
    # Quitar del payload cualquier firmware obsoleto que ya no este en firmware\
    $want = @{}
    foreach ($f in $fwFiles) { $want[$f.Name.ToLowerInvariant()] = $true }
    $zip = [System.IO.Compression.ZipFile]::Open($payload, [System.IO.Compression.ZipArchiveMode]::Update)
    try {
        $stale = @($zip.Entries | Where-Object {
            $_.FullName -like 'firmware\*' -and
            $want.ContainsKey([System.IO.Path]::GetFileName($_.FullName).ToLowerInvariant()) -eq $false
        })
        foreach ($e in $stale) { $e.Delete() }
    } finally {
        $zip.Dispose()
    }
}

# Assets HD v5.0 (Aurora + nxeart) tambien dentro del payload y del ZIP del Manager
$assetNames = @("GCFFFF3601.asset", "BKFFFF3601.asset", "GLFFFF3601.asset")
foreach ($fn in $assetNames) {
    $assetPath = Join-Path $root "aurora_assets\$fn"
    if (Test-Path -LiteralPath $assetPath) {
        $entry = "Apps\AnyLink 360 Manager\aurora_assets\$fn"
        Replace-ZipEntry $payload $entry $assetPath
        Replace-ZipEntry $managerZip $entry $assetPath
    }
}
$nxeartPath = Join-Path $root "aurora_assets\nxeart"
if (Test-Path -LiteralPath $nxeartPath) {
    Replace-ZipEntry $payload "Apps\AnyLink 360 Manager\nxeart" $nxeartPath
    Replace-ZipEntry $managerZip "Apps\AnyLink 360 Manager\nxeart" $nxeartPath
}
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
    if (Test-Path -LiteralPath "publish") { Remove-Item -LiteralPath "publish" -Recurse -Force }
    & dotnet publish -c Release -r win-x64 --self-contained true `
        -p:PublishSingleFile=true `
        -p:EnableCompressionInSingleFile=true `
        -p:IncludeNativeLibrariesForSelfExtract=true `
        -p:IncludeAllContentForSelfExtract=true `
        -o publish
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

$updArgs = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", (Join-Path $root "make_update_assets.ps1"), "-Version", $Version)
if ($BuildId) { $updArgs += @("-BuildId", $BuildId) }
if ($TestPackage) { $updArgs += "-TestPackage" }
& powershell @updArgs
if ($LASTEXITCODE -ne 0) { throw "make_update_assets.ps1 fallo" }

if ($TestPackage) {
    $effBid = $BuildId
    if (-not $effBid) {
        $bidRaw = Get-Content -LiteralPath (Join-Path $root "src\build_id.h") -Raw
        if ($bidRaw -match 'ANYLINK_BUILD_ID\s+"([^"]+)"') { $effBid = $Matches[1] }
    }
    Write-Host "Paquete de prueba v$Version-$effBid empaquetado en $root\dist\v$Version-$effBid (dist\v$Version intacto)"
} else {
    Write-Host "Release v$Version empaquetado en $root\dist\v$Version"
}
