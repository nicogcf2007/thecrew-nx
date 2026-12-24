"""El juego reparte la carga de los trozos de carretera en 0,5 o 2,5 ms por cuadro (825805B8): pasa ese limite por
app/src/mapa.cpp, que lo sube mientras el juego espera a que terminen. Uso: carga_celdas.py CARPETA"""
import glob,sys
F='DEFINE_REX_FUNC(sub_825805B8) {'; A='REX_STACK_STORE_U64(ctx.r1.u32 + 96, ctx.r11.u64);'; L='REX_STACK_STORE_U64(ctx.r1.u32 + 96, crew_limite_carga(ctx.r11.u64));'
D='extern "C" uint64_t crew_limite_carga(uint64_t limite);\n'
for f in glob.glob(sys.argv[1]+'/thecrew_recomp.*.cpp'):
    s=open(f,encoding='utf8',newline='').read()
    if F not in s: continue
    a=s.index(F); b=s.index('\n}',a); c=s[a:b]
    if L in c: print('carga_celdas: ya estaba'); break
    assert c.count(A)==2, 'los dos limites no estan donde se esperaba'
    open(f,'w',encoding='utf8',newline='').write(s[:a]+D+c.replace(A,L)+s[b:]); print('carga_celdas:',f); break
else: sys.exit('carga_celdas: no encuentro 825805B8')
