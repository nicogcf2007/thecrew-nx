# Convierte a GLSL los .spv de spirv_falta (sin uam)
$S=(Resolve-Path "$PSScriptRoot\..").Path;$py=(Get-Command python).Source
$env:FH1NX_SPIRV_CROSS="$S\herramientas\build-spirv-cross\spirv-cross.exe"
$env:FH1NX_UAM="$S\herramientas\build-uam\uam.exe"
$env:PATH="C:\devkitPro\msys2\usr\bin;$env:SystemRoot\System32;$env:SystemRoot"

& $py -I "$S\herramientas\tools\deko3d_shaders.py" --spirv "$S\spirv_falta" --out "$S\out" --jobs 6 --no-uam
