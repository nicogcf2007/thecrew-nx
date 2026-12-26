"""Que hacia el hilo principal en un rato de logs/rex/capturaN.bin. captura_rato.py CAPTURA ELF FIN INI-FIN [INI-FIN...] [arbol=N]
FIN: hora del registro a la que acabo la captura (HH:MM:SS.mmm); los ratos, igual. Da tambien los cuadros largos sin saber la hora: FIN=0 y rato en s."""
import sys, struct, bisect, collections, re
b = open(sys.argv[1], 'rb').read(); n, tur = struct.unpack_from('<2I', b, 8)
S = []
for l in open(sys.argv[2] + '.nmc', errors='replace'):
    p = l.rstrip('\n').split(' ', 2)
    if len(p) == 3 and p[1] in 'tTwW': S.append((int(p[0], 16), re.sub(r'^(__imp__)?sub_', '', p[2].split('(')[0])[:60]))
S.sort(); A = [x[0] for x in S]
nom = lambda a: S[max(0, bisect.bisect_right(A, a) - 1)][1]
hora = lambda t: sum(float(x) * y for x, y in zip(t.split(':'), (3600, 60, 1)))
X = [struct.unpack_from('<28I', b, 16 + i * 112) for i in range(n)]; ult = X[-1][0] / 1e6
for r in sys.argv[4:]:
    if '=' in r: continue
    i, f = [hora(q) - hora(sys.argv[3]) + ult for q in r.split('-')]
    for h, t in ((tur & 255, 'principal'), (tur >> 8 & 255, 'RenderThread')):
        v = [x for x in X if x[1] == h and i <= x[0] / 1e6 <= f]; dentro = collections.Counter(); yo = collections.Counter(); cad = collections.Counter()
        for x in v:
            q = [nom(x[2])] + [nom(a - 4) for a in (x[3],) + x[4:] if a]; yo[q[0]] += 1; dentro.update(set(q)); q = [y for k, y in enumerate(q) if k == 0 or y != q[k - 1]]; cad[' < '.join(q[:24])] += 1
        if not v: continue
        k = 100 / len(v); print(f'\n== {r} {t}: {len(v)} muestras\n propio:', ', '.join(f'{x} {c * k:.0f}' for x, c in yo.most_common(14)))
        print(' dentro:', ', '.join(f'{x} {c * k:.0f}' for x, c in dentro.most_common(60 if t == 'principal' else 12)))
        if t == 'principal': [print(f'  {c * k:4.1f} {x}') for x, c in cad.most_common(6)]
