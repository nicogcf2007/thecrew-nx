"""Pasos de optimizacion de fh1-nx (deko3d_glsl_opt.py) sobre out/glsl -> out/glsl_opt, tras deko.ps1 y centra.py.
   Uso: optimiza.py [--comprueba] [tareas]. --comprueba compila cada uno con uam y deja sin optimizar el que falle."""
from pathlib import Path; RAIZ = Path(__file__).resolve().parents[3].as_posix()
import sys, os, re, subprocess, tempfile, concurrent.futures as cf, time
S = RAIZ + '/switch/shaders'; sys.path.insert(0, S + '/herramientas/tools')
sys.dont_write_bytecode = True
P2 = 'alpha,tess,bonerow,vszero,vsout,pszero,pred,predmul,sext,bool01,sel,alphamask,earlyhoist,ifmerge,dowhile,selsame,deadcomp,guardsel,lightbranch,txq,earlyz,bonesel'
PASOS = os.environ.get('PASOS') or P2 + ',fetchspec,vsepi,fetchendian,constwords,txqfold,deadbranch,tapsplit,blockfetch,localarr,fltclamp,boundslot'
E, D = S + '/out/glsl', os.environ.get('SALIDA') or S + '/out/glsl_opt'
UAM = S + '/herramientas/build-uam/uam.exe'
ENV = dict(os.environ, UAM_BANJO_FLAGS=str(1471 | 2048 | 8192 | 65536 | 1048576 | 4194304 | 8388608), PATH='C:/devkitPro/msys2/usr/bin;' + os.environ['PATH'])
def lote(a):
    ns, comprueba = a; import deko3d_glsl_opt as o; malos = []; cambiados = 0; antes = despues = 0
    for n in ns:
        e = 'frag' if n[0] == 'p' else 'vert'
        if comprueba:
            with tempfile.TemporaryDirectory() as t:
                r = subprocess.run([UAM, '-s', e, '-o', t + '/a.dksh', f'{D}/{n}'], capture_output=True, text=True, env=ENV, creationflags=0x4000)
            if r.returncode: malos.append((n, (r.stdout + r.stderr)[:200]))
            continue
        t = open(f'{E}/{n}', encoding='utf-8', newline='').read()
        q = o.optimise(t, PASOS, e, n[3:19]) if re.fullmatch(r'(vs|ps)_[0-9A-F]{16}\.glsl', n) else t
        cambiados += q != t; antes += len(t); despues += len(q); open(f'{D}/{n}', 'w', encoding='utf-8', newline='').write(q)
    return malos, cambiados, antes, despues
if __name__ == '__main__':
    c = '--comprueba' in sys.argv; j = int([x for x in sys.argv[1:] if x.isdigit()][0]) if any(x.isdigit() for x in sys.argv[1:]) else 6
    os.makedirs(D, exist_ok=True); t0 = time.time(); N = sorted(x.name for x in os.scandir(D if c else E)); T = 40
    with cf.ProcessPoolExecutor(j) as g: R = list(g.map(lote, [(N[i::len(N) // T + 1], c) for i in range(len(N) // T + 1)]))
    for r in R:
        for n, m in r[0]: print('FALLA', n, m)
    print(len(N), 'shaders;', sum(len(r[0]) for r in R), 'fallos;', sum(r[1] for r in R), 'cambiados;', f'{time.time() - t0:.0f} s')
