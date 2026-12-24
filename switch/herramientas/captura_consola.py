"""Lee logs/rex/capturaN.bin (thecrew_captura_s): que hacen el hilo principal, RenderThread y GPU Commands, y a quien esperan.
Uso: captura_consola.py CAPTURA ELF [MAX]   Arbol por hilo: tiempo dentro de cada funcion con todo lo que llama."""
import sys, struct, bisect, collections, os, subprocess
b = open(sys.argv[1], 'rb').read(); elf = sys.argv[2]; N = int(sys.argv[3]) if len(sys.argv) > 3 else 45
mg, tam, n, tur = struct.unpack_from('<4I', b); assert mg == 0x50414343 and tam == 112
g = elf + '.nmc'
if not os.path.exists(g) or os.path.getmtime(g) < os.path.getmtime(elf):
    with open(g, 'w') as o: subprocess.run(['C:/devkitPro/devkitA64/bin/aarch64-none-elf-nm', '-C', '--defined-only', elf], stdout=o)
S = []
for l in open(g, errors='replace'):
    p = l.rstrip('\n').split(' ', 2)
    if len(p) == 3 and p[1] in 'tTwW': S.append((int(p[0], 16), p[2].split('(')[0][:70]))
S.sort(); A = [x[0] for x in S]
def nom(a):
    i = bisect.bisect_right(A, a) - 1; return S[i][1] if i >= 0 else hex(a)
H = {tur & 255: 'Main XThread', tur >> 8 & 255: 'RenderThread', tur >> 16 & 255: 'GPU Commands'}
T = collections.defaultdict(list)
for i in range(n):
    x = struct.unpack_from('<28I', b, 16 + i * 112); T[x[1]].append(x)
for h, v in T.items():
    yo = collections.Counter(); dentro = collections.Counter(); esp = collections.Counter(); ne = 0
    for x in v:
        f = nom(x[2]); q = [f] + [nom(a - 4) for a in (x[3],) + x[4:] if a]; svc = f.startswith('svc') or f.startswith('__real_svc')
        yo[f] += 1; dentro.update(set(q))
        if svc:
            ne += 1; esp[' < '.join([y for k, y in enumerate(q) if k == 0 or y != q[k - 1]][:9])] += 1
    t = len(v); print(f'\n#### {H.get(h, h)}: {t} muestras en {(v[-1][0] - v[0][0]) / 1e6:.1f} s, parado {100 * ne / t:.0f} %')
    print('-- a quien espera'); [print(f'  {100 * c / t:5.1f}%  {x}') for x, c in esp.most_common(10)]
    print('-- en la propia funcion'); [print(f'  {100 * c / t:5.1f}%  {x}') for x, c in yo.most_common(25)]
    print('-- con lo que llama'); [print(f'  {100 * c / t:5.1f}%  {x}') for x, c in dentro.most_common(N)]
