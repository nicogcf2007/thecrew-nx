"""Mete la pausa de app/src/espera.cpp delante del bucle que limita los fotogramas (822CDB90). Uso: espera_cuadro.py CARPETA"""
import glob,sys
A='loc_822CDB90:\n'; F='DEFINE_REX_FUNC(sub_822CD8B0) {'; L='\tcrew_espera_cuadro(ctx.r30.u64);\n'; D='extern "C" void crew_espera_cuadro(uint64_t limite);\n'
for f in glob.glob(sys.argv[1]+'/thecrew_recomp.*.cpp'):
    s=open(f,encoding='utf8',newline='').read()
    if F not in s: continue
    if L in s: print('espera_cuadro: ya estaba'); break
    assert s.count(A)==1, 'el bucle no esta donde se esperaba'
    open(f,'w',encoding='utf8',newline='').write(s.replace(A,L+A).replace(F,D+F)); print('espera_cuadro:',f); break
else: sys.exit('espera_cuadro: no encuentro 822CD8B0')
