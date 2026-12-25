param(
    [string]$ObsBinDir = 'C:\Program Files\obs-studio\bin\64bit',
    [ValidateSet('Release', 'Debug')]
    [string]$Configuration = 'Release',
    [switch]$Clean,
    [switch]$SkipImportLibs,
    [string]$CMake = ''
)

$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $root 'build'
$importDir = Join-Path $buildDir 'importlibs'
$cmakeBuild = Join-Path $buildDir 'cmake'

if ($Clean -and (Test-Path -LiteralPath $cmakeBuild)) {
    Remove-Item -LiteralPath $cmakeBuild -Recurse -Force
}

if (-not $SkipImportLibs) {
    $obsLib = Join-Path $importDir 'obs.lib'
    $frontendLib = Join-Path $importDir 'obs-frontend-api.lib'
    if (-not (Test-Path -LiteralPath $obsLib) -or -not (Test-Path -LiteralPath $frontendLib)) {
        & (Join-Path $PSScriptRoot 'gen_import_libs.ps1') -ObsBinDir $ObsBinDir -OutDir $importDir
        if ($LASTEXITCODE -ne 0) { throw 'Génération des bibliothèques d''importation échouée.' }
    }
}

if (-not $CMake) {
    $cmd = Get-Command cmake -ErrorAction SilentlyContinue
    if ($cmd) {
        $CMake = $cmd.Source
    } elseif (Test-Path -LiteralPath 'C:\Program Files\CMake\bin\cmake.exe') {
        $CMake = 'C:\Program Files\CMake\bin\cmake.exe'
    } else {
        throw 'cmake.exe introuvable. Installez CMake ou passez -CMake <chemin>.'
    }
}

Write-Host 'Configuration CMake...'
$importDirCmake = $importDir -replace '\\', '/'
& $CMake -S $root -B $cmakeBuild -G 'Visual Studio 17 2022' -A x64 "-DOBS_IMPORT_LIB_DIR=$importDirCmake"
if ($LASTEXITCODE -ne 0) { throw 'Configuration CMake échouée.' }

Write-Host "Compilation ($Configuration)..."
& $CMake --build $cmakeBuild --config $Configuration --parallel
if ($LASTEXITCODE -ne 0) { throw 'Compilation échouée.' }

$dll = Join-Path $cmakeBuild "$Configuration\rollback-vision.dll"
if (-not (Test-Path -LiteralPath $dll)) { throw "DLL introuvable après compilation : $dll" }

$pkg = Join-Path $root 'package\rollback-vision'
if (Test-Path -LiteralPath $pkg) { Remove-Item -LiteralPath $pkg -Recurse -Force }
New-Item -ItemType Directory -Force -Path (Join-Path $pkg 'bin\64bit'), (Join-Path $pkg 'data\locale') | Out-Null
Copy-Item -LiteralPath $dll -Destination (Join-Path $pkg 'bin\64bit\rollback-vision.dll')
Copy-Item -Path (Join-Path $root 'data\locale\*.ini') -Destination (Join-Path $pkg 'data\locale\')

Write-Host ''
Write-Host "DLL      : $dll"
Write-Host "Package  : $pkg"
Write-Host 'Installateur : powershell -ExecutionPolicy Bypass -File scripts\build-installer.ps1'
