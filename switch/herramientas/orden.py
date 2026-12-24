"""Escribe el orden de las funciones para el enlazador (ld --section-ordering-file): juntas las que se usan al conducir.
El programa mide 93 MB y el trabajo esta muy repartido: sueltas por todo el codigo, cada una cuesta fallos de cache y de TLB.
Uso: orden.py SALIDA.ld ELF MAPA_PC MUESTRA_PC... [--consola REGISTRO:ELF ...]
 MUESTRA_PC: lo que escribe thecrew.exe con thecrew_muestra_en (hilo, direccion, veces). --consola: rex_profile.log y su ELF."""
import sys, re, os, bisect, collections, subprocess
a = sys.argv[1:]; k = a.index('--consola') if '--consola' in a else len(a); sal, elf, mapa, *mus = a[:k]; con = a[k + 1:]
NM = 'C:/devkitPro/devkitA64/bin/aarch64-none-elf-nm'
def simbolos(e):
    r = []; g = e + '.nm'  # nm tarda: se guarda al lado
    if not os.path.exists(g) or os.path.getmtime(g) < os.path.getmtime(e):
        with open(g, 'w') as o: subprocess.run([NM, '-S', '--defined-only', e], stdout=o)
    for l in open(g, errors='replace'):
        p = l.split()
        if len(p) == 4 and p[2] in 'tTwW': r.append((int(p[0], 16), int(p[1], 16), p[3]))
    return sorted(r)
nx = simbolos(elf); tam = {n: s for _, s, n in nx}; print(len(nx), 'funciones en el ELF')
def seccion(x): return '__imp__' + x if '__imp__' + x in tam else x  # el cuerpo se llama __imp__X y X es un alias
GR = [('main', r'Main XThread'), ('render', r'^RenderThread'), ('gpu', r'GPU Commands'), ('trabajos', r'CJobScheduler|Havok|Hardware'), ('sonido', r'XMA|Audio|83243AE8')]
def grupo(h): return next((g for g, r in GR if re.search(r, h)), 'otros')
F = collections.defaultdict(collections.Counter)  # funcion -> grupo -> peso
# PC: solo valen las funciones del juego (el resto del programa es otro codigo)
M = collections.defaultdict(list)
for l in open(mapa, encoding='latin1'):
    g = re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{16})\s', l)
    if g: M[int(g[2], 16) - 0x140000000].append(g[1])
A = sorted(M); tot = collections.Counter(); den = collections.Counter()
for m in mus:
    for l in open(m, encoding='utf8'):
        c = l.rstrip('\n').split('\t')
        if len(c) != 3: continue
        h, d, n = c; g = grupo(h); n = int(n); tot[g] += n
        for x in M[A[bisect.bisect_right(A, int(d, 16)) - 1]]:
            x = seccion(x)
            if x in tam and x.startswith(('__imp__sub_', '__imp____')): F[x][g] += n; den[g] += n; break
print('PC:', {g: f'{den[g]}/{t}' for g, t in tot.most_common()})
for c in con:
    r, e = c.rsplit('=', 1); s = simbolos(e); D = [x[0] for x in s]; q = collections.Counter()
    h = ''
    for l in open(r, encoding='utf8', errors='replace'):
        m = re.match(r'-- thread \d+ "([^"]*)', l)
        if m: h = m[1]
        for d, n in re.findall(r'pc image\+0x([0-9a-f]+) x(\d+)', l):
            i = bisect.bisect_right(D, int(d, 16)) - 1; x = s[i][2]
            x = seccion(x)
            if x in tam: F[x][grupo(h)] += 30 * int(n); q[x] += int(n)  # una muestra de la consola vale por 30 del PC
    print('consola:', r, sum(q.values()), 'muestras,', len(q), 'funciones')
G = collections.defaultdict(list)
for x, c in F.items(): G[c.most_common(1)[0][0]].append((sum(c.values()) / max(16, tam[x]), x))
L = []
for g in ['main', 'render', 'gpu', 'trabajos', 'sonido', 'otros']:
    v = [x for _, x in sorted(G[g], reverse=True)]; L += v; print(f'{g}: {len(v)} funciones, {sum(tam[x] for x in v) / 1024:.0f} KB')
# el nombre de la seccion es el de la funcion; las que comparten seccion con otro nombre las coloca el enlazador donde caigan
with open(sal, 'w', encoding='utf8', newline='\n') as f:
    f.write('.text : {\n  *(.crt0)\n' + ''.join(f'  *(.text.{x})\n' for x in L) + '}\n')
print(len(L), 'funciones en', sal)
