"""Los arboles y arbustos que la version de PC tiene junto a las carreteras y la de la 360 no: se anaden a los sectores del mapa (las dos copias, del usuario).
  python -X utf8 herramientas/pc_arboles.py ORIGEN DESTINO [--lejos 60] [--tope 300] [--zonas EXPRESION] [--sectores A,B,C,D;...] [--mira]
ORIGEN: datos de la 360 (con el mapa de Wild Run ya puesto o sin el); en DESTINO quedan los paquetes de zona que cambian (los de ORIGEN no se tocan).
Cada sector (768 m) lleva un grupo por malla con hasta 256 ejemplares de 28 bytes. PC tiene el doble que la 360, con casi las mismas mallas. Solo se anaden ejemplares a los grupos que
el sector ya tiene: ni mallas ni llamadas de dibujo nuevas. Se ponen los que en PC estan a menos de LEJOS metros de la carretera, donde la 360 no tiene ya un arbol, primero los
grandes y los mas cercanos, y no mas de TOPE por sector. Cada uno con su choque, si la 360 tiene esa forma en el sector."""
import sys, os, glob, re, struct, collections
AQUI = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, AQUI)
import numpy as np
import nombres as N, pc_mapa as P, pc_sectores as S, pc_malla as L, pc_graficos as G
from pc_hud import indice
ARBOL = re.compile(rb'IT(?:LeafSprite|Leaf|TrunkPBR|Trunk|Impostor)\b'); UNI = 32767 / 384
SG = lambda v: v - 65536 if v > 32767 else v
LOC = lambda v: SG(v) / UNI + 384      # metros desde la esquina del sector

def caja(d, e):
    """radio de una malla"""
    i = d.find(b'HPSB' if e == '<' else b'BSPH'); return struct.unpack_from(e + '4f', d, i + 20)[3] if i > 0 else 0
def carretera(d, e='>'):
    """los vertices de la malla de carretera de un sector (x, y desde su esquina)"""
    q = L.lods(d, e)[0][-1]; o, n = q['v']
    s = q['vb'][0][1]; V = np.frombuffer(d, 'u1', n // s * s, o).reshape(-1, s)[:, :12].copy().view(e + 'f4')[:, :2]
    return V[np.isfinite(V).all(1) & (np.abs(np.nan_to_num(V, nan=1e9, posinf=1e9, neginf=-1e9)) < 1600).all(1)]
class Cerca:
    """distancia de unos puntos a otros, por casillas"""
    def __init__(s, p, lado): s.l = lado; s.m = collections.defaultdict(list); [s.pon(q) for q in np.asarray(p, float).reshape(-1, 2)]
    def pon(s, q): s.m[int(q[0] // s.l), int(q[1] // s.l)].append((q[0], q[1]))
    def __call__(s, x, y):
        i, j = int(x // s.l), int(y // s.l); return min((((x - a) ** 2 + (y - b) ** 2) ** .5 for u in (-1, 0, 1) for v in (-1, 0, 1) for a, b in s.m.get((i + u, j + v), ())), default=1e9)
class Rejilla:
    """casillas de 4 m a menos de LEJOS de la carretera"""
    def __init__(s, p, lejos):
        n = 193; g = np.full((n, n), 1e9); c = np.arange(n) * 4.; p = np.unique(np.round(p / 4), axis=0) * 4
        for i in range(0, len(p), 256): q = p[i:i + 256]; g = np.minimum(g, np.sqrt((c[:, None, None] - q[:, 0]) ** 2 + (c[None, :, None] - q[:, 1]) ** 2).min(-1))
        s.g = g
    def __call__(s, x, y): return s.g[min(max(round(x / 4), 0), 192), min(max(round(y / 4), 0), 192)]

class Arboles:
    def __init__(s, p, x, lejos, tope):
        s.p, s.x, s.lejos, s.tope = p, x, lejos, tope; k = N.clave(P.BWO); s.qx, s.qw = P.paquetes(x.lee(k))[1], P.paquetes(p.lee(k))[1]; s.c = {}; s.mat = {}
    def radio(s, k):
        """0 si no es un arbol o arbusto"""
        if k not in s.c:
            r = 0; q = s.qx.get(k)
            if q and q[1] in s.x.d:
                d = s.x.lee(q[1])
                if d[:4] == b'HSEM':
                    try: M = P.materiales(d, '>')
                    except KeyError: M = ()      # sin materiales
                    for m in M:
                        a = N.clave(m)
                        if a not in s.mat: s.mat[a] = bool(a in s.x.d and ARBOL.search(s.x.lee(a)))
                        if s.mat[a]: r = caja(d, '>') or 1; break
            s.c[k] = r
        return s.c[k]
    def sector(s, c):
        """(bytes nuevos o None, cuentas)"""
        n = collections.Counter(); y, w = S.Sector(s.x.lee(c)), S.Sector(s.p.lee(c)); ro = next((d for t, _, d, _ in y.trozos if t == b'ROAD'), None)
        if ro is None or y.max < y.min: return None, n
        m = struct.unpack('>Q', ro[:8])[0]
        if m not in s.x.d: n['sin malla de carretera'] += 1; return None, n
        cam = Rejilla(carretera(s.x.lee(m)), s.lejos); hay = Cerca([(LOC(q[0]), LOC(q[1])) for k in y.g if k[0] == b'MIGM' and s.radio(k[-2:]) for q in S._todos(y, k)], 6.); C = []
        n['habia'] = sum(map(len, hay.m.values()))
        for k in w.g:
            if k[0] != b'MIGM' or not s.radio(k[-2:]): continue
            r = s.radio(k[-2:]); n['PC'] += len(S._todos(w, k))
            for q in S._todos(w, k):
                a, b = LOC(q[0]), LOC(q[1]); d = cam(a, b)
                if d > s.lejos: continue
                n['cerca'] += 1
                if k not in y.g: n['malla que no esta'] += 1; continue
                if q[2] < y.min - 60 or q[2] > y.max + 60: continue
                C.append((d - min(r, 12) * 4, a, b, r, k, q))
        P0 = collections.Counter(); nuevos = collections.defaultdict(list); sitio = {k: sum(max(0, 256 - len(l)) for _, _, l in y.g[k]) for k in y.g if k[0] == b'MIGM'}; puestos = []
        for v, a, b, r, k, q in sorted(C, key=lambda z: z[0]):
            if len(puestos) >= s.tope: n['pasa del tope'] += 1; continue
            if len(nuevos[k]) >= sitio[k]: n['grupo lleno'] += 1; continue
            if hay(a, b) < min(max(r * .45, 1.2), 5.): n['ya hay uno'] += 1; continue
            nuevos[k].append(q); hay.pon((a, b)); puestos.append((a, b, q[2]))
        if not puestos: return None, n
        for k, l in nuevos.items():
            g = y.g[k]
            for i, (e, c_, z) in enumerate(g):
                h = 256 - len(z)
                if h <= 0 or not l: continue
                z = z + l[:h]; l = l[h:]; A = np.array([(LOC(q[0]), LOC(q[1]), q[2]) for q in z]); o = (A.max(0) + A.min(0)) / 2; R = np.linalg.norm(A - o, axis=1).max() + s.radio(k[-2:])
                f = lambda v: round((v - 384) * UNI) & 0xffff; g[i] = ((f(o[0]), f(o[1]), o[2], min(65535, round(R * UNI / 2))), c_, z)
        n['puestos'] = len(puestos)
        # sus choques: las formas que el sector ya tiene, en el mismo sitio
        cer = Cerca([q[:2] for q in puestos], 2.); ya = {k: S._busca(S._todos(y, k)) for k in y.g if k[0] == b'MIPH'}
        for k, g in w.g.items():
            if k[0] != b'MIPH' or k not in y.g: continue
            for e, ex, l in g:
                l = [q for q in l if cer(LOC(q[0]), LOC(q[1])) < .4 and not ya[k](q)]
                if l: y.g[k].append((e, ex, [q[:7] + (int.from_bytes(struct.pack(w.e + 'H', q[7]), 'big'),) for q in l])); n['choques'] += len(l)
        return y.escribe(), n

def empieza(*a):
    global A; sys.argv = sys.argv[:1]; A = Arboles(P.pc(), P.x360(a[0]), *a[1:])
def uno(c):
    try: return (c,) + A.sector(c)
    except Exception as e: return c, None, collections.Counter({'error ' + repr(e)[:60]: 1})
def main():
    a = sys.argv[1:]; o = {'--lejos': '60', '--tope': '300', '--zonas': '', '--sectores': ''}; mira = '--mira' in a; a = [z for z in a if z != '--mira']
    for k in o:
        if k in a: i = a.index(k); o[k] = a[i + 1]; del a[i:i + 2]
    sys.argv = sys.argv[:1]; from fat_cambia import cambia; import lzo1x
    import multiprocessing as mp; arg = (a[0], float(o['--lejos']), int(o['--tope'])); empieza(*arg); si = {c: v[1:] for c, v in P.sitios().items() if v[0] == 'sector'}
    solo = {tuple(map(int, z.split(','))) for z in o['--sectores'].split(';') if z}; tot = collections.Counter()
    for f in sorted(glob.glob(a[0] + '/**/*.fat', recursive=True)):
        if not re.search(r'zone_|startchunk', os.path.basename(f)) or not re.search(o['--zonas'], os.path.basename(f)): continue
        I = [int(h, 16) for h in indice(f)[1]]; J = [c for c in I if c in si and (not solo or si[c] in solo) and c in A.p.d]; sale = {}; n = collections.Counter()
        if not J: continue
        with mp.Pool(min(6, len(J)), empieza, arg) as piscina:
            for c, b, m in piscina.imap_unordered(uno, J, chunksize=8):
                n += m
                if b: sale['%016X' % c] = b; n['sectores'] += 1; n['bytes'] += len(b) - len(A.x.lee(c))
                if mira: print(si[c], dict(m))
        print(os.path.basename(f), len(J), dict(n), flush=True); tot += n
        if sale and not mira: d = os.path.join(a[1], os.path.relpath(f, a[0])); os.makedirs(os.path.dirname(d), exist_ok=True); cambia(f, d, sale, comprime=lzo1x.comprime)
    print('TOTAL', dict(tot))
if __name__ == '__main__': main()
