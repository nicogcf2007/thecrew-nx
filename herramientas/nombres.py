"""Nombres de archivo del juego: la clave de los .fat es el CRC64 (polinomio Jones, reflejado, inicio 0) de la ruta en minusculas.
  python -X utf8 herramientas/nombres.py RUTA...          clave de cada ruta y en que .fat esta
  python -X utf8 herramientas/nombres.py --coches         modelos que nombra la base de datos y cuantos archivos hay en los discos
Cada modelo aparece dos veces en la base (.xml de origen y .xbg/.xbt final): un coche completo da algo mas de la mitad."""
import collections, glob, os, re, struct, sys
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
T = []
for i in range(256):
    c = i
    for _ in range(8): c = (c >> 1) ^ (0x95AC9329AC4BC9B5 if c & 1 else 0)
    T.append(c)
def clave(s):
    c = 0
    for b in s.lower().encode('latin1'): c = (c >> 8) ^ T[(c ^ b) & 255]
    return c
assert clave('graphics\\characters\\animals\\bigfoot\\bigfoot.xbg')
DATOS = next((d for d in (R + '/pruebas/70-wiki/datos', R + '/switch/consola/thecrew/datos') if os.path.isdir(d)), '.')
def indices(datos=DATOS + '/0000000000000000/555308CB/00000002'):
    g = {}
    for f in glob.glob(datos + '/*/data_xenon/**/*.fat', recursive=True):
        b = open(f, 'rb').read()
        for k in range(struct.unpack_from('<I', b, 12)[0]):
            e = struct.unpack_from('<6I', b, 16 + 24 * k); g[e[3] << 32 | e[2]] = os.path.basename(f)[:-4], e[4] & 0x3FFFFFFF
    return g
def nombres(d=R + '/juego/ext/global_db'):
    n = set()
    for f in os.listdir(d):
        for m in re.finditer(rb'(?i)(graphics|ui|sounds?)\\[a-z0-9_\\.\- ]{5,150}\.[a-z]{3}(?![a-z])', open(f'{d}/{f}', 'rb').read()): n.add(m.group().decode().lower())
    return n
if __name__ == '__main__':
    g = indices()
    if sys.argv[1:] != ['--coches']:
        for s in sys.argv[1:]: print(f'{clave(s):016X}', *g.get(clave(s), ('no esta',)), s)
    else:
        r = collections.defaultdict(lambda: [0, 0])
        for n in nombres():
            p = n.split('\\')
            if len(p) > 4 and p[1] == 'vehicles' and p[2] not in ('common_maps', 'common_meca'): r[p[2], p[3]][0] += 1; r[p[2], p[3]][1] += clave(n) in g
        for k in sorted(r): print(f'{r[k][1]:4} de {r[k][0]:<4}', *k)
