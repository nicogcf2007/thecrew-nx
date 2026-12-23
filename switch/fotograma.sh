#!/bin/bash
# Prueba del motor en la consola con un fotograma guardado (reproductor de fh1-nx, GPL-3.0). Uso: fotograma.sh [tareas]
# Sale out/fotograma/fotograma.nro; en la tarjeta: switch/thecrew/fotograma/{frame.fh1frame,fh1_shaders.nfsspv,deko3d_glsl.bin,flags.txt}
cd "$(dirname "$0")"; export DEVKITPRO=C:/devkitPro; B=$DEVKITPRO/devkitA64/bin; O=out/fotograma; mkdir -p $O; S=fh1sdk
A="-march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE"
export CF="-g1 -O2 -ffunction-sections $A -std=gnu++23 -mearly-ra=none -fno-threadsafe-statics -D__SWITCH__ -DFH1_REPLAY -DFMT_HEADER_ONLY -Ifotograma/source -Ifotograma/compat -Imotor -I../referencia/fh1-nx/thirdparty/uam -I$S/thirdparty/xxHash -I$S/include -I$S/thirdparty/fmt/include -Imotor/lsfg-deko3d/include -I$DEVKITPRO/libnx/include -I$DEVKITPRO/portlibs/switch/include"
export B O
F=$(ls fotograma/source/*.cpp motor/*.cpp | grep -v "fh1_ajustes_graficos\|fh1_dk_presentador\|fh1_nativo_texturas_pool\|fh1_dk_graphics\|fh1_dk_apoyo")
una(){ o=$O/$(basename $1 .cpp).o; [ $o -nt $1 ] && [ -z "$TODO" ] && exit 0; $B/aarch64-none-elf-g++ $CF -c $1 -o $o 2> $o.txt || { rm -f $o; echo "MAL $1"; }; }; export -f una
echo "$F" | xargs -P${1:-2} -I{} bash -c 'una {}' 2>/dev/null
R=; for f in $F; do R="$R $O/$(basename $f .cpp).o"; done
$B/aarch64-none-elf-g++ -specs=$DEVKITPRO/libnx/switch.specs -g1 $A -Wl,--gc-sections $R $(ls out/nx/lib*lsfg*.a 2>/dev/null) out/uam-nx/libuamlib.a -L$DEVKITPRO/libnx/lib -L$DEVKITPRO/portlibs/switch/lib -ldeko3d -lzstd -lnx -o $O/fotograma.elf 2> $O/enlace.txt; r=$?; echo "enlace $r"
[ $r = 0 ] && $DEVKITPRO/tools/bin/nacptool --create "The Crew - fotograma" "the-crew-nx" "0.0.1" $O/f.nacp && $DEVKITPRO/tools/bin/elf2nro $O/fotograma.elf $O/fotograma.nro --icon=$DEVKITPRO/libnx/default_icon.jpg --nacp=$O/f.nacp && ls -la $O/fotograma.nro
grep -h "error" $O/*.txt | cut -c1-220 | sort | uniq -c | sort -rn | head -${2:-20}
