. "$PSScriptRoot\..\..\entorno.ps1";$s="$r\switch" -replace '\\','/'
clang++ -O2 -w -std=c++23 -D_CRT_SECURE_NO_WARNINGS "-I$s/pc-dk/compat" "-I$s/motor" "-I$s/fh1sdk/thirdparty/xxHash" "$PSScriptRoot\comprueba.cpp" "$s/motor/fh1_dk_cache_dksh.cpp" -o "$s/out/variantes/comprueba.exe";"salida $LASTEXITCODE"
