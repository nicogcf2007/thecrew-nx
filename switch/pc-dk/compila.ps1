# Compila en el PC el motor grafico de la Switch sobre OpenGL. Uso: compila.ps1 [-Tareas 6]  -> switch\out\pc-dk\fotograma.exe
param([int]$Tareas=6);. "$PSScriptRoot\..\entorno.ps1";$s="$r\switch" -replace '\\','/';$o="$s/out/pc-dk";[void](New-Item -ItemType Directory -Force $o)
$z="$s/shaders/herramientas/reblue-XenosRecomp/thirdparty/zstd/lib"
$i="$s/pc-dk/compat","$s/pc-dk","$s/fotograma/source","$s/fotograma/compat","$s/motor","$s/fh1sdk/thirdparty/xxHash","$s/fh1sdk/include","$s/fh1sdk/thirdparty/fmt/include","$s/motor/lsfg-deko3d/include","$z"
$f="-g1 -O2 -march=x86-64-v2 -DWIN32_LEAN_AND_MEAN -DNOMINMAX -D_CRT_SECURE_NO_WARNINGS -DFH1_REPLAY -DFMT_HEADER_ONLY -DZSTD_DISABLE_ASM -Wno-everything "+(($i|%{"-I$_"}) -join ' ')
$f=$f -replace 'C:','C$:'
$x=@(Get-ChildItem "$s\motor\*.cpp" | ? Name -notmatch 'fh1_ajustes_graficos|presentador|texturas_pool|dk_graphics|dk_apoyo|dk_compilador|dk_libc|dk_lsfg')+@(Get-ChildItem "$s\pc-dk\*.cpp" | ? Name -ne vivo.cpp)+@('anillo.cpp','volcado.cpp','xxhash.cpp'|%{Get-Item "$s\fotograma\source\$_"})+@(Get-ChildItem "$z\common\*.c","$z\decompress\*.c")
$n="rule cpp`n  command = clang++ $f -std=c++23 -MD -MF `$out.d -c `$in -o `$out`n  depfile = `$out.d`n  deps = gcc`nrule c`n  command = clang $f -c `$in -o `$out`nrule ld`n  command = clang++ -g1 `$in -o `$out -lopengl32 -lgdi32 -luser32`n"
$j=@();foreach($y in $x){$b="$($y.Name).obj";$j+=$b;$n+="build ${b}: $($y.Extension.Substring(1)) $($y.FullName -replace '\\','/' -replace ':','$:')`n"}
$n+="build fotograma.exe: ld $($j -join ' ')`n";[IO.File]::WriteAllText("$o\build.ninja",$n)
ninja -C $o -j $Tareas -k 0;"salida $LASTEXITCODE"
