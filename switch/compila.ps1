# Compila la aplicacion. Uso: compila.ps1 pc|nx|vk [-Tareas 6]   (salida en switch\out\pc o switch\out\nx)
param([string]$Destino='pc',[int]$Tareas=6,[string]$Objetivo='thecrew');. "$PSScriptRoot\entorno.ps1";$o="$PSScriptRoot\out\$Destino";$t=Get-Date
$py=(Get-Command python).Source;$env:DEVKITPRO='C:/devkitPro'
if(-not (Test-Path "$o\build.ninja")){
 if($Destino -eq 'pc'){cmake -S "$PSScriptRoot\app" -B $o -G Ninja @comp -DREXGLUE_ENABLE_PERF_COUNTERS=ON "-DPython3_EXECUTABLE=$py"}
 elseif($Destino -eq 'vk'){ # el juego ya compilado en out\pc, con el motor Vulkan del SDK: para volcar y ver fotogramas en el PC
  cmake -S "$PSScriptRoot\app" -B $o -G Ninja @comp "-DPython3_EXECUTABLE=$py" -DREXGLUE_USE_D3D12=OFF -DREXGLUE_USE_VULKAN=ON -DREXGLUE_ENABLE_FIDELITYFX=OFF "-DREXGLUE_OUTPUT_DIRECTORY=$o/sdk" "-DCREW_OBJETOS=$PSScriptRoot/out/pc/CMakeFiles/thecrew_recomp.dir/generated-opt"}
 else{Remove-Item Env:INCLUDE,Env:LIB;cmake -S "$PSScriptRoot\app" -B $o -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_TOOLCHAIN_FILE=$($PSScriptRoot -replace '\\','/')/app/switch-devkitA64.cmake" "-DPython3_EXECUTABLE=$py"}
 if($LASTEXITCODE){"salida cfg $LASTEXITCODE";exit 1}}
cmake --build $o --target $Objetivo -j $Tareas -- -k 0;"salida $LASTEXITCODE en $([int]((Get-Date)-$t).TotalMinutes) min"
