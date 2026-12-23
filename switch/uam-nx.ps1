# Compila uam (GLSL -> DKSH) para la Switch: switch\out\uam-nx\libuamlib.a
param([int]$Tareas=2);. "$PSScriptRoot\entorno.ps1";Remove-Item Env:INCLUDE,Env:LIB;$env:DEVKITPRO='C:/devkitPro';$o="$PSScriptRoot\out\uam-nx"
if(-not (Test-Path "$o\build.ninja")){cmake -S "$PSScriptRoot\..\referencia\fh1-nx\thirdparty\uam" -B $o -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_TOOLCHAIN_FILE=$($PSScriptRoot -replace '\\','/')/app/switch-devkitA64.cmake";if($LASTEXITCODE){"salida cfg $LASTEXITCODE";exit 1}}
cmake --build $o --target uamlib -j $Tareas -- -k 0;"salida $LASTEXITCODE"
