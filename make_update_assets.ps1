# Genera los assets del actualizador para un release de AnyLink 360.
# Uso:
#   powershell -ExecutionPolicy Bypass -File .\make_update_assets.ps1
#   powershell -ExecutionPolicy Bypass -File .\make_update_assets.ps1 -Version 4.2.0
#
# Requiere haber compilado antes:
#   build\AnyLink360_RGH.xex
#   build\AnyLink360_XeUnshackle.xex
#   build\AnyLink360_PeerPressure.xex
#   build\AnyLink360Manager\default.xex
param(
    [string]$Version = "",
    [string]$FirmwareVersion = "5.1.0",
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
        throw "No se pudo leer ANYLINK_RELEASE_VERSION_STR de src\anylink_ipc.h"
    }
}

$rghSrc = Join-Path $root "build\AnyLink360_RGH.xex"
$xeSrc  = Join-Path $root "build\AnyLink360_XeUnshackle.xex"
$ppSrc  = Join-Path $root "build\AnyLink360_PeerPressure.xex"
$mgrSrc = Join-Path $root "build\AnyLink360Manager\default.xex"
foreach ($p in @($rghSrc, $xeSrc, $ppSrc, $mgrSrc)) {
    if (-not (Test-Path -LiteralPath $p)) {
        throw "Falta $p. Compila el plugin y el Manager antes de generar los assets."
    }
}

if (-not $BuildId) {
    $bidPath = Join-Path $root "src\build_id.h"
    if (Test-Path -LiteralPath $bidPath) {
        $bidRaw = Get-Content -LiteralPath $bidPath -Raw
        if ($bidRaw -match 'ANYLINK_BUILD_ID\s+"([^"]+)"') {
            $BuildId = $Matches[1]
        }
    }
}
if (-not $BuildId) {
    $stamp = Get-Date -Format "yyyyMMdd-HHmm"
    $BuildId = "$stamp+" + ((Get-FileHash -LiteralPath $rghSrc -Algorithm SHA256).Hash.ToLowerInvariant().Substring(0, 8))
}

$rghName = "AnyLink360_RGH.xex"
$xeName  = "AnyLink360_XeUnshackle.xex"
$ppName  = "AnyLink360_PeerPressure.xex"
$mgrName = "AnyLink360_Manager.xex"

$rghDst = Join-Path $root $rghName
$xeDst  = Join-Path $root $xeName
$ppDst  = Join-Path $root $ppName
$mgrDst = Join-Path $root $mgrName

Copy-Item -LiteralPath $rghSrc -Destination $rghDst -Force
Copy-Item -LiteralPath $xeSrc  -Destination $xeDst  -Force
Copy-Item -LiteralPath $ppSrc  -Destination $ppDst  -Force
Copy-Item -LiteralPath $mgrSrc -Destination $mgrDst -Force

$shaRgh = (Get-FileHash -LiteralPath $rghDst -Algorithm SHA256).Hash.ToLowerInvariant()
$shaXe  = (Get-FileHash -LiteralPath $xeDst  -Algorithm SHA256).Hash.ToLowerInvariant()
$shaPp  = (Get-FileHash -LiteralPath $ppDst  -Algorithm SHA256).Hash.ToLowerInvariant()
$shaMgr = (Get-FileHash -LiteralPath $mgrDst -Algorithm SHA256).Hash.ToLowerInvariant()

# Generar pack ligero de assets graficos + presets (formato ALFWPACK v1)
# para que el asistente del Manager pueda descargar carátulas, nxeart y xw.presets
# automáticamente incluso si el usuario descargó solo AnyLink360_Manager.xex.
$assetsPackName = "AnyLink360_assets.pack"
$assetsPackPath = Join-Path $root $assetsPackName
$assetSources = @(
    @{ Name = "GCFFFF3601.asset"; Path = (Join-Path $root "aurora_assets\GCFFFF3601.asset") },
    @{ Name = "BKFFFF3601.asset"; Path = (Join-Path $root "aurora_assets\BKFFFF3601.asset") },
    @{ Name = "GLFFFF3601.asset"; Path = (Join-Path $root "aurora_assets\GLFFFF3601.asset") },
    @{ Name = "nxeart";           Path = (Join-Path $root "aurora_assets\nxeart") },
    @{ Name = "xw.presets";       Path = (Join-Path $root "xw.presets") }
) | Where-Object { Test-Path -LiteralPath $_.Path }

$shaAssets = ""
if ($assetSources.Count -gt 0) {
    $ams = New-Object System.IO.MemoryStream
    $abw = New-Object System.IO.BinaryWriter($ams)
    try {
        $abw.Write([byte[]][System.Text.Encoding]::ASCII.GetBytes("ALFWPACK"))
        $abw.Write([uint32]1)
        $abw.Write([uint32]$assetSources.Count)
        foreach ($as in $assetSources) {
            $nb = [System.Text.Encoding]::ASCII.GetBytes($as.Name)
            $db = [System.IO.File]::ReadAllBytes($as.Path)
            $abw.Write([uint16]$nb.Length)
            $abw.Write($nb)
            $abw.Write([uint32]$db.Length)
            $abw.Write($db)
        }
        $abw.Flush()
        [System.IO.File]::WriteAllBytes($assetsPackPath, $ams.ToArray())
    } finally {
        $abw.Dispose()
        $ams.Dispose()
    }
    $shaAssets = (Get-FileHash -LiteralPath $assetsPackPath -Algorithm SHA256).Hash.ToLowerInvariant()
}

$manifestLines = @(
    "manifest=1"
    "version=$Version"
    "build=$BuildId"
    "rgh=$rghName"
    "xe=$xeName"
    "pp=$ppName"
    "manager=$mgrName"
    "sha256_rgh=$shaRgh"
    "sha256_xe=$shaXe"
    "sha256_pp=$shaPp"
    "sha256_manager=$shaMgr"
)
if ($shaAssets) {
    $manifestLines += "assets=$assetsPackName"
    $manifestLines += "sha256_assets=$shaAssets"
}
$manifest = ($manifestLines -join "`r`n") + "`r`n"

$manifestRoot = Join-Path $root "update.txt"
[System.IO.File]::WriteAllText($manifestRoot, $manifest, [System.Text.Encoding]::ASCII)

$dist = if ($TestPackage) {
    Join-Path $root ("dist\v" + $Version + "-" + $BuildId)
} else {
    Join-Path $root ("dist\v" + $Version)
}
New-Item -ItemType Directory -Path $dist -Force | Out-Null
$firmwareInfo = & (Join-Path $root "make_firmware_pack.ps1") -FirmwareVersion $FirmwareVersion
if (-not $firmwareInfo -or -not (Test-Path -LiteralPath $firmwareInfo.PackPath)) {
    throw "No se pudo generar el firmware pack"
}
foreach ($f in @($rghDst, $xeDst, $ppDst, $mgrDst, $manifestRoot,
                 $firmwareInfo.ManifestPath, $firmwareInfo.PackPath)) {
    Copy-Item -LiteralPath $f -Destination $dist -Force
}
if ($shaAssets -and (Test-Path -LiteralPath $assetsPackPath)) {
    Copy-Item -LiteralPath $assetsPackPath -Destination $dist -Force
}

# Copias adicionales que acompañan al release, sin ser referenciadas por update.txt.
$jtag = Join-Path $root "AnyLink360_RGH_JTAG.xex"
$jtagBuild = Join-Path $root "build\AnyLink360_RGH_JTAG.xex"
if (Test-Path -LiteralPath $jtagBuild) {
    Copy-Item -LiteralPath $jtagBuild -Destination $jtag -Force
}
if (Test-Path -LiteralPath $jtag) {
    Copy-Item -LiteralPath $jtag -Destination $dist -Force
}
$shortVersion = $Version
if ($Version -match '^(\d+\.\d+)') { $shortVersion = $Matches[1] }
$managerZipCandidates = @(
    (Join-Path $root "AnyLink360_Manager_v$Version.zip"),
    (Join-Path $root "AnyLink360_Manager_v$shortVersion.zip")
)
foreach ($managerZip in $managerZipCandidates) {
    if (Test-Path -LiteralPath $managerZip) {
        Copy-Item -LiteralPath $managerZip -Destination $dist -Force
        break
    }
}
$installer = Join-Path $root "AnyLink360_Installer.exe"
$installerPublished = Join-Path $root "installer\publish\AnyLink360_Installer.exe"
if (Test-Path -LiteralPath $installerPublished) {
    $installer = $installerPublished
}
if (Test-Path -LiteralPath $installer) {
    Copy-Item -LiteralPath $installer -Destination $dist -Force
}

$sumFile = Join-Path $dist "SHA256SUMS.txt"
$distFiles = Get-ChildItem -LiteralPath $dist -File | Where-Object { $_.Name -ne "SHA256SUMS.txt" } | Sort-Object Name
$sumLines = foreach ($df in $distFiles) {
    $dh = (Get-FileHash -LiteralPath $df.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
    "$dh  $($df.Name)"
}
[System.IO.File]::WriteAllLines($sumFile, $sumLines, (New-Object System.Text.UTF8Encoding($false)))

Write-Host "Update assets generados para v$Version (build=$BuildId)"
Write-Host "  update.txt          $manifestRoot"
Write-Host "  $rghName  $shaRgh"
Write-Host "  $xeName   $shaXe"
Write-Host "  $ppName   $shaPp"
Write-Host "  $mgrName  $shaMgr"
Write-Host "  firmware.txt + $($firmwareInfo.PackName) ($($firmwareInfo.Files) archivos, $($firmwareInfo.Size) bytes)"
Write-Host "  sha256_pack: $($firmwareInfo.Sha256)"
Write-Host "  dist:               $dist"
