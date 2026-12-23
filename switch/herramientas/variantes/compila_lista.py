"""Compila con uam (el de la consola, mismas opciones) lo que falte de LISTA (variantes.exe). Uso: compila_lista.py LISTA [tareas] [grupos, p. ej. 0,1,2] [maximo] [segundos]
   Deja CLAVE.dksh en out/dksh y borra su .glsl; lo que falla queda en LISTA.fallos. Se puede cortar y seguir."""
from pathlib import Path; RAIZ = Path(__file__).resolve().parents[3].as_posix()
import sys, os, subprocess, concurrent.futures as cf, time
S = RAIZ + '/switch'; UAM = S + '/shaders/herramientas/build-uam/uam.exe'; D = S + '/out/dksh/'
FLAGS = 1471 | 2048 | 8192 | 65536 | 1048576 | 4194304 | 8388608
N = int(sys.argv[2]) if len(sys.argv) > 2 else 8; G = set((sys.argv[3] if len(sys.argv) > 3 else '0,1,2').split(',')); M = int(sys.argv[4]) if len(sys.argv) > 4 else 1 << 30; FIN = time.time() + (float(sys.argv[5]) if len(sys.argv) > 5 else 1e9)
env = dict(os.environ, UAM_BANJO_FLAGS=str(FLAGS), PATH='C:/devkitPro/msys2/usr/bin;' + os.environ['PATH'])
hay = set(os.listdir(D)); T = [l.split() for l in open(sys.argv[1])]; T = [t for t in T if t[2] in G and t[0] + '.dksh' not in hay][:M]
def una(t):
    if time.time() > FIN: return None
    o, f, t0 = D + t[0] + '.dksh', D + t[0] + '.glsl', time.time()
    r = subprocess.run([UAM, '-s', ('vert', 'frag')[int(t[1])], '-o', o + '.tmp', f], capture_output=True, text=True, env=env, creationflags=0x4000)
    if r.returncode or not os.path.exists(o + '.tmp'): return t[0], time.time() - t0, 0, (r.stdout + r.stderr)[:300].replace('\n', ' ') or f'codigo {r.returncode}'
    os.replace(o + '.tmp', o); os.remove(f); return t[0], time.time() - t0, os.path.getsize(o), ''
t0 = time.time(); print(len(T), 'por compilar', flush=True)
with cf.ThreadPoolExecutor(N) as g: R = [r for r in g.map(una, T) if r]
F = [r for r in R if r[3]]; open(sys.argv[1] + '.fallos', 'a').writelines(f'{r[0]} {r[3]}\n' for r in F); n = max(1, len(R))
print(f'{len(R)} hechos en {time.time()-t0:.0f} s, {len(F)} fallos, media {sum(r[1] for r in R)/n:.2f} s, mas lento {max((r[1] for r in R), default=0):.1f} s, {sum(r[2] for r in R)/n/1024:.1f} KB de media')
