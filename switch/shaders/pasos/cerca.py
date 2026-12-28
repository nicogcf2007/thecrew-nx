"""Las peliculas en 3D (tableros digitales, letreros sobre los coches): su sombreador resta la camara, a kilometros del origen, antes de sumar el sitio
del objeto, y a 83 km eso redondea a 8 mm: los numeros de un tablero salian rotos. Se cambia el orden: primero sitio - camara, que es exacto.
  python -X utf8 cerca.py [CARPETA...]     por defecto out/glsl y out/glsl_opt; escribe solo los que cambian y saca su lista en out/cerca.txt"""
import re, sys, os, glob
os.chdir(os.path.dirname(os.path.abspath(__file__)) + '/..')
U = r'g_UboVertex\.v\[%du\]\.w'; v = lambda k: f'g_UboVertex.v[{k}u].w'; X = r'([\w.]+)'
def arregla(t):
    if not all(f'g_UboVertex.v[{k}u]' in t for k in (4, 5, 6, 68, 69, 70, 72, 73, 74, 84)): return t, 0
    n = 0
    for c, o in ((4, 72), (5, 73), (6, 74)):
        C, O = U % c, U % o; d = f'({v(o)} - {v(c)})'
        for a in (rf'\({X} - {C}\) \+ {O}', rf'{O} \+ \({X} - {C}\)'): t, k = re.subn(a, rf'(\1 + {d})', t); n += k
        for m in re.findall(rf'float (_\d+) = [\w.]+ - {C};', t):      # en dos lineas
            if len(re.findall(rf'\b{m}\b', t)) == 2 and re.search(rf'{O} \+ {m}\b|\b{m} \+ {O}', t):
                t = re.sub(rf'float {m} = {X} - {C};', rf'float {m} = \1 + {d};', t); t = re.sub(rf'{O} \+ {m}\b|\b{m} \+ {O}', m, t); n += 1
    return t, n
if __name__ == '__main__':
    r = {}
    for c in sys.argv[1:] or ['out/glsl', 'out/glsl_opt']:
        for f in sorted(glob.glob(c + '/vs_*.glsl')):
            s = open(f, encoding='utf-8', newline='').read(); t, n = arregla(s)
            if n: r.setdefault(os.path.basename(f), []).append(n); open(f + '.n', 'w', encoding='utf-8', newline='').write(t); os.replace(f + '.n', f)
    for f, n in r.items(): print(f, n)
    if r: open('out/cerca.txt', 'w').write('\n'.join(f[3:-5] for f in r) + '\n')
