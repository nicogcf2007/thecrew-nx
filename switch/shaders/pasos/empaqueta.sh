#!/bin/bash
# GLSL -> deko3d_glsl.bin (tras deko.ps1 y centra.py), enlazado en la carpeta de prueba del PC
cd "$(dirname "$0")/.."; PY=$(command -v python); export PATH="/c/devkitPro/msys2/usr/bin:$PATH"
"$PY" herramientas/tools/deko3d_shader_package.py --glsl out/glsl --out out/paquete --cache out/xenos.cpp --level 12 &&
ln -f out/paquete/deko3d_glsl.bin ../out/fotograma-pc/deko3d_glsl.bin; ls -la out/paquete
