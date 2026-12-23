# Entorno de compilacion (Clang, Windows SDK, CMake, Ninja, Python). Uso: . entorno.ps1
# Con la carpeta compilador\ (herramientas portatiles) usa esas; sin ella, lo que haya en el PATH: abrir antes la
# "x64 Native Tools Command Prompt" de Visual Studio, con LLVM, CMake, Ninja y Python instalados.
$r=(Resolve-Path "$PSScriptRoot\..").Path;$c="$r\compilador"
if(Test-Path "$c\llvm"){
 $m=(Get-ChildItem 'C:\Program Files\Microsoft Visual Studio\*\*\VC\Tools\MSVC\*' -Directory|Sort-Object Name)[-1].FullName
 $k="$c\winsdk\cpp\c";$l="$c\winsdk\x64\c";$v=(Get-ChildItem "$k\Include" -Directory)[-1].Name
 $env:PATH="$c\llvm\bin;$((Get-ChildItem "$c\cmake" -Directory)[0].FullName)\bin;$c\ninja;$k\bin\$v\x64;$(Split-Path (Get-Command python).Source);$env:SystemRoot\System32;$env:SystemRoot;$env:SystemRoot\System32\WindowsPowerShell\v1.0"
 $env:INCLUDE="$m\include;$k\Include\$v\ucrt;$k\Include\$v\shared;$k\Include\$v\um;$k\Include\$v\winrt"
 $env:LIB="$m\lib\x64;$l\ucrt\x64;$l\um\x64";$env:VCToolsInstallDir="$m\"
}
$comp=@('-DCMAKE_BUILD_TYPE=Release','-DCMAKE_C_COMPILER=clang','-DCMAKE_CXX_COMPILER=clang++','-DCMAKE_C_FLAGS=-march=x86-64-v2','-DCMAKE_CXX_FLAGS=-march=x86-64-v2','-DREXGLUE_ENABLE_TRACY=OFF')
