# Pasos 2-4 (SPIRV-Cross -> GLSL (tools/deko3d_glsl.py) -> uam -> DKSH). Uso: deko.ps1 -Spirv <carpeta .spv> -Out <carpeta salida> [-Jobs 3]
param([string]$Spirv="$PSScriptRoot\..\spirv",[string]$Out="$PSScriptRoot\..\out",[int]$Jobs=3)
$S=(Resolve-Path "$PSScriptRoot\..").Path
(Get-Process -Id $PID).PriorityClass='BelowNormal'
$py=(Get-Command python).Source
$env:FH1NX_SPIRV_CROSS="$S\herramientas\build-spirv-cross\spirv-cross.exe"
$env:FH1NX_UAM="$S\herramientas\build-uam\uam.exe"
$env:PATH="C:\devkitPro\msys2\usr\bin;$env:SystemRoot\System32;$env:SystemRoot"

& $py -I "$S\herramientas\tools\deko3d_shaders.py" --spirv $Spirv --out $Out --jobs $Jobs 2>&1
"deko exit $LASTEXITCODE"
Copy-Item (Join-Path $Out 'report.txt') (Join-Path $Out 'report_deko.txt') -Force

