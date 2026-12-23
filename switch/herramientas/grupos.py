"""Agrupa los dibujos de una prueba con CREW_MEDIR=1 por shaders. grupos.py DESDE HASTA [detalle]"""
from pathlib import Path; RAIZ = Path(__file__).resolve().parents[2].as_posix()
import re, sys, collections
B = RAIZ + '/switch/out/fotograma-pc/'; a, b = int(sys.argv[1]), int(sys.argv[2]); D = {}
for l in open(B + 'dibujos.txt'):
    v = list(map(int, re.findall(r'\d+', l))); d = D.setdefault(v[1], [0, 0, 0])
    for i in range(3): d[i] += v[4 + i]
G = collections.OrderedDict()
for l in open(B + 'estado.txt'):
    p = l.split(); n = int(p[0])
    if not a <= n <= b: continue
    d = D.get(n)
    if len(sys.argv) > 3: print(l.strip()[:int(sys.argv[3])], '|', d); continue
    g = G.setdefault((p[4], p[6]), [0, 0, 0, 0, 0, n, n]); g[0] += 1; g[6] = n
    if d:
        g[1] += 1
        for i in range(3): g[2 + i] += d[i]
for k, g in G.items(): print(k[0], k[1], 'dibujos', g[0], 'hechos', g[1], 'entran', g[2], 'salen', g[3], 'px', g[4], 'rango', g[5], g[6])
