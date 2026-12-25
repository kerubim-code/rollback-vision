param(
    [string]$ObsBinDir = 'C:\Program Files\obs-studio\bin\64bit',
    [string]$OutDir = (Join-Path $PSScriptRoot '..\build\importlibs'),
    [string]$VcVars = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
)

$ErrorActionPreference = 'Stop'

if (-not (Test-Path -LiteralPath $VcVars)) {
    $vsWhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path -LiteralPath $vsWhere) {
        $inst = & $vsWhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1
        if ($inst) { $VcVars = Join-Path $inst 'VC\Auxiliary\Build\vcvars64.bat' }
    }
}
if (-not (Test-Path -LiteralPath $VcVars)) { throw "vcvars64.bat introuvable : $VcVars" }

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

function New-ImportLib {
    param([string]$DllName, [string]$OutDir, [string]$VcVars)

    $dllPath = Join-Path $ObsBinDir $DllName
    if (-not (Test-Path -LiteralPath $dllPath)) { throw "DLL introuvable : $dllPath" }

    $base = [System.IO.Path]::GetFileNameWithoutExtension($DllName)
    $exportsFile = Join-Path $OutDir "$base.exports.txt"
    $defFile = Join-Path $OutDir "$base.def"
    $libFile = Join-Path $OutDir "$base.lib"

    $cmd = "call `"$VcVars`" >nul && dumpbin /EXPORTS `"$dllPath`" > `"$exportsFile`""
    cmd /c $cmd | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "dumpbin a échoué pour $DllName" }

    $names = New-Object System.Collections.Generic.List[string]
    $inExports = $false
    foreach ($line in Get-Content -LiteralPath $exportsFile) {
        if ($line -match 'ordinal\s+hint\s+RVA\s+name') { $inExports = $true; continue }
        if ($inExports -and $line -match '^\s+\d+\s+[0-9A-Fa-f]+\s+[0-9A-Fa-f]+\s+(\S+)') {
            $names.Add($Matches[1])
        }
    }
    if ($names.Count -eq 0) { throw "Aucun export trouvé dans $DllName" }

    $content = New-Object System.Collections.Generic.List[string]
    $content.Add("LIBRARY $DllName")
    $content.Add('EXPORTS')
    foreach ($n in $names) { $content.Add("  $n") }
    Set-Content -LiteralPath $defFile -Value $content -Encoding ASCII

    $cmd = "call `"$VcVars`" >nul && lib /nologo /def:`"$defFile`" /machine:x64 /out:`"$libFile`""
    cmd /c $cmd | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "lib.exe a échoué pour $DllName" }
    Write-Host "  $DllName -> $libFile ($($names.Count) exports)"
}

Write-Host "Génération des bibliothèques d'importation OBS..."
New-ImportLib -DllName 'obs.dll' -OutDir $OutDir -VcVars $VcVars
New-ImportLib -DllName 'obs-frontend-api.dll' -OutDir $OutDir -VcVars $VcVars
Write-Host 'OK.'
