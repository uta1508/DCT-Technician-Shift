param(
    [Parameter(Mandatory = $true)] [string]$ModKitPath,
    [string]$OutputDirectory = (Join-Path $PSScriptRoot 'dist')
)

$ErrorActionPreference = 'Stop'
$header = Join-Path (Resolve-Path -LiteralPath $ModKitPath).Path 'native/dctmk_hooks.h'
if (!(Test-Path -LiteralPath $header -PathType Leaf)) {
    throw 'DCT ModKit 0.8.4 native/dctmk_hooks.h was not found.'
}
$manifest = Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot 'mod/mod.json') | ConvertFrom-Json
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio C++ x64 build tools are required.' }

$work = Join-Path $PSScriptRoot ('.locals/release-' + [guid]::NewGuid().ToString('N'))
$mod = Join-Path $work $manifest.id
New-Item -ItemType Directory -Force -Path $work, "$mod/dll", "$mod/tweaks", $OutputDirectory | Out-Null
$work = (Resolve-Path -LiteralPath $work).Path
$mod = Join-Path $work $manifest.id
$output = Join-Path (Resolve-Path -LiteralPath $OutputDirectory).Path ("{0}-v{1}.zip" -f $manifest.id, $manifest.version)
if (Test-Path -LiteralPath $output) { throw "Release already exists: $output" }

Copy-Item -LiteralPath $header, (Join-Path $PSScriptRoot 'native/technicians.cpp') -Destination $work
$batch = Join-Path $work 'build.cmd'
@"
@echo off
call "$vs\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
cl /nologo /std:c++17 /W4 /EHsc /MT /LD /O2 technicians.cpp /link /OUT:TechnicianShift.dll
"@ | Set-Content -LiteralPath $batch -Encoding ascii
& $batch
if ($LASTEXITCODE -ne 0) { throw 'TechnicianShift.dll failed to compile.' }

Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'mod/mod.json'), (Join-Path $PSScriptRoot 'mod/main.lua') -Destination $mod
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'mod/tweaks/spares.json') -Destination "$mod/tweaks"
Copy-Item -LiteralPath (Join-Path $work 'TechnicianShift.dll') -Destination "$mod/dll"
Compress-Archive -LiteralPath $mod -DestinationPath $output
Write-Output $output
