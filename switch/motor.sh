#!/bin/bash
# Compila solo los archivos del motor para la consola. Uso: motor.sh [tareas]
cd "$(dirname "$0")"; O=$(grep -o "CMakeFiles/thecrew.dir/[^ :]*switch/motor/[a-z0-9_]*.cpp.obj" out/nx/build.ninja | sort -u)
export DEVKITPRO=C:/devkitPro; N=$(ls ../compilador/ninja/ninja.exe); $N -C out/nx -j ${1:-3} -k 0 $O > out/nx-motor.out 2>&1; echo "salida $?"
grep -a "error:" out/nx-motor.out | cut -c1-230 | sort | uniq -c | sort -rn | head -${2:-25}
