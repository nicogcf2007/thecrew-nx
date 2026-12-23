"""Compila con uam (el mismo y con las mismas opciones que la consola) todos los shaders que la capa del PC dejo en
   out/fotograma-pc/cache/fh1_dksh.bin (clave = huella del GLSL) y escribe shadercache_dksh.bin, que la consola lee junto al NRO.
   Uso: precompila.py ENTRADA SALIDA [tareas]. Reaprovecha lo ya compilado (out/dksh/CLAVE.dksh)."""
from pathlib import Path; RAIZ = Path(__file__).resolve().parents[2].as_posix()
import sys, os, struct, subprocess, concurrent.futures as cf, time
S = RAIZ + '/switch'; UAM = S + '/shaders/herramientas/build-uam/uam.exe'; D = S + '/out/dksh'; os.makedirs(D, exist_ok=True)
FLAGS = 1471 | 2048 | 8192 | 65536 | 1048576 | 4194304 | 8388608  # kUamBanjoFlags, fh1_dk_compilador.cpp
import xxhash
def h(d, n): return xxhash.xxh3_64_intdigest(d)
ent = open(sys.argv[1], 'rb').read(); assert ent[:4] == b'NFDK' and h(ent[32:], len(ent) - 32) == struct.unpack_from('<Q', ent, 24)[0]
def fnv(d):
    x = 0xcbf29ce484222325
    for b in d: x = (x ^ b) * 0x100000001b3 & (1 << 64) - 1
    return x
n, = struct.unpack_from('<I', ent, 16); p = 32 + 24 * n; T = []
for i in range(n):
    k, e, v, b, _ = struct.unpack_from('<QIIII', ent, 32 + 24 * i); w = ent[p:p + b]; p = (p + b + 3) & ~3
    c = struct.unpack_from('<23I', w); t = w[128:128 + c[22]]; T.append((k, e, v, c[6], t))
assert fnv(T[0][4]) == T[0][0], 'la clave no es la huella del texto'
env = dict(os.environ, UAM_BANJO_FLAGS=str(FLAGS), PATH='C:/devkitPro/msys2/usr/bin;' + os.environ['PATH'])
def una(x):
    k, e, v, etapa, t = x; o = f'{D}/{k:016X}.dksh'
    if os.path.exists(o): return k, 0, ''
    f = f'{D}/{k:016X}.glsl'; open(f, 'wb').write(t); t0 = time.time()
    r = subprocess.run([UAM, '-s', ('vert', 'frag', 'geom')[etapa], '-o', o + '.tmp', f], capture_output=True, text=True, env=env, creationflags=0x4000)
    if r.returncode or not os.path.exists(o + '.tmp'): return k, time.time() - t0, (r.stdout + r.stderr)[:300] or f'codigo {r.returncode}'
    os.replace(o + '.tmp', o); return k, time.time() - t0, ''
with cf.ThreadPoolExecutor(int(sys.argv[3]) if len(sys.argv) > 3 else 6) as g: R = list(g.map(una, T))
for k, s, m in R:
    if m: print(f'FALLA {k:016X}: {m}')
print(f'{n} shaders; fallos {sum(bool(r[2]) for r in R)}; mas lento {max(r[1] for r in R):.1f} s; suma {sum(r[1] for r in R):.0f} s')
ok = [(x, open(f'{D}/{x[0]:016X}.dksh', 'rb').read()) for x, r in zip(T, R) if not r[2]]
idx = b''.join(struct.pack('<QIIII', x[0], x[1], x[2], len(d), 0) for x, d in ok); dat = b''.join(d + b'\0' * (-len(d) % 4) for _, d in ok); q = idx + dat
open(sys.argv[2], 'wb').write(ent[:16] + struct.pack('<II', len(ok), 0) + struct.pack('<Q', h(q, len(q))) + q); print('escrito', sys.argv[2], len(q) + 32)
