"""Envuelve en contenedores los shaders de vertices propios de Direct3D (IM_LOAD_IMMEDIATE), que no estan en shadersobj.
Uso: envuelve.py copia.bin CARPETA_SALIDA. Usa wrap() de fh1-nx (tools/fh1_wrap_d3d_shaders.py, GPL-3.0).
Vistos en The Crew: 15, 24 y 27 palabras; los demas inmediatos son del juego (003E42D9791F53F1) con una marca encima."""
import importlib.util,struct,sys,pathlib
R=pathlib.Path(__file__).resolve().parents[2]
s=importlib.util.spec_from_file_location('w',R/'referencia/fh1-nx/tools/fh1_wrap_d3d_shaders.py'); w=importlib.util.module_from_spec(s); s.loader.exec_module(w)
import xxhash
b=pathlib.Path(sys.argv[1]).read_bytes(); out=pathlib.Path(sys.argv[2]); out.mkdir(parents=True,exist_ok=True)
for a,n in ((0x1f842e04,15),(0x1fc46008,24),(0x1f84a2dc,27)):
    h,t,z=struct.unpack_from('>3I',b,a); assert h>>8&0x7F==0x2B and t==0 and z==n,hex(a)
    m=struct.unpack_from('>%dI'%n,b,a+12); d=xxhash.xxh3_64_intdigest(struct.pack('>%dI'%n,*m))
    f=out/('d3d_vs_%016X.bin'%d); f.write_bytes(w.wrap(m,0)); print(f.name,n,'palabras',f.stat().st_size,'bytes')
