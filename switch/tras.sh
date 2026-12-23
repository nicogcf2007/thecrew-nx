#!/bin/bash
# Pasos tras generar el C++ (de fh1-nx, tools/codegen_post.sh): cargas sin volatile y barreras en los bucles que esperan
cd "$(dirname "$0")"; G=app/generated; H=herramientas
python $H/pch_no_volatile.py $G/thecrew_pch.h && python $H/tail_calls_plain.py $G && python $H/loop_barriers.py $G && python $H/pch_cold_traps.py $G/thecrew_pch.h
python $H/espera_cuadro.py $G
