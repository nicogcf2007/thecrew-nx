# Compila rexglue.exe del SDK de fh1-nx (switch\fh1sdk). Uso: generador-fh1.ps1 [-Tareas 8]
param([int]$Tareas=8);. "$PSScriptRoot\entorno.ps1";$s="$PSScriptRoot\fh1sdk";$o="$PSScriptRoot\out\host"
if($true){cmake -S $s -B $o -G Ninja @comp -DREXGLUE_ENABLE_PERF_COUNTERS=ON;if($LASTEXITCODE){"salida cfg $LASTEXITCODE";exit 1}}
cmake --build $o --target rexglue -j $Tareas -- -k 0;"salida $LASTEXITCODE"
