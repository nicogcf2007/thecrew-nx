# Compila la aplicacion. Uso: compila.ps1 pc|nx|vk|perfil|lto [-Tareas 6]   (salida en switch\out\<destino>)
# perfil: la version medidora de la consola; lto: la rapida, optimizada al enlazar y, si switch\perfil tiene .gcda, con ese perfil.
# Las dos solo compilan las funciones que se usan al jugar, el motor, la app y el SDK: el resto sale de out\nx, que va antes.
param([string]$Destino='pc',[int]$Tareas=6,[string]$Objetivo='thecrew');. "$PSScriptRoot\entorno.ps1";$o="$PSScriptRoot\out\$Destino";$t=Get-Date
$py=(Get-Command python).Source;$env:DEVKITPRO='C:/devkitPro'
if(-not (Test-Path "$o\build.ninja")){
 if($Destino -eq 'pc'){cmake -S "$PSScriptRoot\app" -B $o -G Ninja @comp -DREXGLUE_ENABLE_PERF_COUNTERS=ON "-DPython3_EXECUTABLE=$py"}
 elseif($Destino -eq 'vk'){ # el juego ya compilado en out\pc, con el motor Vulkan del SDK: para volcar y ver fotogramas en el PC
  cmake -S "$PSScriptRoot\app" -B $o -G Ninja @comp "-DPython3_EXECUTABLE=$py" -DREXGLUE_USE_D3D12=OFF -DREXGLUE_USE_VULKAN=ON -DREXGLUE_ENABLE_FIDELITYFX=OFF "-DREXGLUE_OUTPUT_DIRECTORY=$o/sdk" "-DCREW_OBJETOS=$PSScriptRoot/out/pc/CMakeFiles/thecrew_recomp.dir/generated-opt"}
 elseif($Destino -in 'perfil','lto'){Remove-Item Env:INCLUDE,Env:LIB
  $x=@(if($Destino -eq 'perfil'){'-DCREW_PERFIL=apunta'}else{'-DCREW_LTO=ON';if(Test-Path "$PSScriptRoot\perfil\*.gcda"){'-DCREW_PERFIL=usa'}})
  cmake -S "$PSScriptRoot\app" -B $o -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_TOOLCHAIN_FILE=$($PSScriptRoot -replace '\\','/')/app/switch-devkitA64.cmake" "-DPython3_EXECUTABLE=$py" "-DREXGLUE_OUTPUT_DIRECTORY=$o/sdk" "-DCREW_OBJETOS=$PSScriptRoot/out/nx/CMakeFiles/thecrew_recomp.dir/generated-opt" @x}
 else{Remove-Item Env:INCLUDE,Env:LIB;cmake -S "$PSScriptRoot\app" -B $o -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_TOOLCHAIN_FILE=$($PSScriptRoot -replace '\\','/')/app/switch-devkitA64.cmake" "-DPython3_EXECUTABLE=$py"}
 if($LASTEXITCODE){"salida cfg $LASTEXITCODE";exit 1}}
if($Destino -eq 'lto'){New-Item -ItemType Directory -Force "$PSScriptRoot\out\tmp"|Out-Null;$env:TMP=$env:TEMP="$PSScriptRoot\out\tmp";$env:PATH+=';C:\devkitPro\msys2\usr\bin'} # make, para enlazar por trozos a la vez
cmake --build $o --target $Objetivo -j $Tareas -- -k 0;$s=$LASTEXITCODE;"salida $s en $([int]((Get-Date)-$t).TotalMinutes) min"
# Funciones que en el PC van y en la Switch no existen: std::thread::detach() lanza una excepcion y el juego se cierra al abrir (paso con la 20c)
if(-not $s -and $Destino -in 'nx','perfil','lto' -and (& 'C:\devkitPro\devkitA64\bin\aarch64-none-elf-nm.exe' "$o\thecrew" | Select-String -Quiet ' pthread_detach$')){"MAL: el programa usa pthread_detach: quita el detach()";$s=1}
exit $s
