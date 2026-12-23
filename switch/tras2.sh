#!/bin/bash
# Segunda tanda tras generar el C++ (fh1-nx, tools/codegen_post.sh): registros en variables, constantes, NEON. Uso: tras2.sh CARPETA
# Va despues de tras.sh. Se trabaja sobre una copia (generated-opt); cada paso se puede repetir; DESDE=paso salta los anteriores.
cd "$(dirname "$0")"; G=${1:-app/generated-opt}; T=herramientas/pasadas; I=out/thecrew_image.bin; X=${XEX:-app/assets/default.xex}; PY="python -X utf8"
V=$DESDE; p(){ local n=$1; shift; [ -n "$V" ] && { [ "$V" = $n ] && V= || return 0; }; local t=$SECONDS; $PY $T/$n.py "$@" || { echo "FALLA $n"; exit 1; }; echo "== $n $((SECONDS-t)) s"; }
p flush_mode_flow --gen $G --image $I --sources app/src --tomls app/config
p vec_byteswap --gen $G
p pch_neon_shuffles $G/thecrew_pch.h
p ro_constants --gen $G --image $I --xex $X
p float_loads --gen $G
p loop_locals --gen $G
p leaf_locals --gen $G
p fp_sign_ops --gen $G
p leaf_dead_stores --gen $G --image $I
p single_floats --gen $G
p vperm_one_source --gen $G
p inline_memcalls --gen $G
p vec_unaligned_stores --gen $G
p vec_lane_index --gen $G
p vec_cvt_fixed --gen $G
p vec_prefetch_line --gen $G
p vec_lvlx_splat --gen $G
p vec_shift_whole --gen $G
p ro_constants_cfg --gen $G --image $I --xex $X
p dead_ctx_defs --gen $G --image $I
p flush_hoist --gen $G
p vupkd3d_neon --gen $G
p vmx_float_macros --gen $G
p fma_single --gen $G
p single_floats --gen $G
p float_loads --gen $G --doubles
p vsel_neon --gen $G
p loop_barriers $G
echo HECHO
