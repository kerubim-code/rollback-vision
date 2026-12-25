param(
    [ValidateSet('Release', 'Debug')]
    [string]$Configuration = 'Release',
    [string]$Version = '',
    [string]$InnoCompiler = '',
    [switch]$SkipPluginBuild
)

$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$package = Join-Path $root 'package\rollback-vision'
$dist = Join-Path $root 'dist'
$releaseDir = Join-Path $dist 'release'

if (-not $Version) {
    $cmakeText = Get-Content -LiteralPath (Join-Path $root 'CMakeLists.txt') -Raw
    if ($cmakeText -match 'project\s*\(\s*rollback-vision\s+VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)') {
        $Version = $Matches[1]
    } else {
        throw 'Version introuvable dans CMakeLists.txt. Passez -Version x.y.z.'
    }
}

if (-not $SkipPluginBuild) {
    & (Join-Path $PSScriptRoot 'build.ps1') -Configuration $Configuration
    if ($LASTEXITCODE -ne 0 -and $null -ne $LASTEXITCODE) {
        throw 'Compilation du plugin echouee.'
    }
}

if (-not (Test-Path -LiteralPath (Join-Path $package 'bin\64bit\rollback-vision.dll'))) {
    throw "Plugin introuvable dans $package. Compilez d'abord le plugin."
}

if (-not $InnoCompiler) {
    $cmd = Get-Command iscc -ErrorAction SilentlyContinue
    if ($cmd) {
        $InnoCompiler = $cmd.Source
    } else {
        $candidates = @(
            'C:\Program Files\Inno Setup 7\ISCC.exe',
            'C:\Program Files (x86)\Inno Setup 7\ISCC.exe',
            'C:\Program Files\Inno Setup 6\ISCC.exe',
            'C:\Program Files (x86)\Inno Setup 6\ISCC.exe'
        )
        foreach ($candidate in $candidates) {
            if (Test-Path -LiteralPath $candidate) {
                $InnoCompiler = $candidate
                break
            }
        }
    }
}
if (-not $InnoCompiler -or -not (Test-Path -LiteralPath $InnoCompiler)) {
    throw 'ISCC.exe introuvable. Installez Inno Setup 7 ou passez -InnoCompiler <chemin>.'
}

New-Item -ItemType Directory -Force -Path $dist | Out-Null
if (Test-Path -LiteralPath $releaseDir) {
    Remove-Item -LiteralPath $releaseDir -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $releaseDir | Out-Null

Copy-Item -LiteralPath (Join-Path $package 'bin\64bit\rollback-vision.dll') -Destination (Join-Path $releaseDir 'rollback-vision.dll')
Copy-Item -LiteralPath (Join-Path $package 'data\locale\en-US.ini') -Destination (Join-Path $releaseDir 'en-US.ini')
Copy-Item -LiteralPath (Join-Path $package 'data\locale\fr-FR.ini') -Destination (Join-Path $releaseDir 'fr-FR.ini')
Set-Content -LiteralPath (Join-Path $releaseDir 'rollback-vision-version.txt') -Value $Version -Encoding ASCII

$iss = Join-Path $PSScriptRoot 'rollback-vision.iss'
& $InnoCompiler "/DMyAppVersion=$Version" $iss
if ($LASTEXITCODE -ne 0) {
    throw 'Compilation de l''installateur echouee.'
}

Write-Host ''
Write-Host "Version  : $Version"
Write-Host "Installateur : $(Join-Path $dist 'RollbackVision-Setup.exe')"
Write-Host "Fichiers de release : $releaseDir"
