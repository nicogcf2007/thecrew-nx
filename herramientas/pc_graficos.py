"""Las texturas del mundo y de los coches de la copia de PC, para verlas encima de las de la 360 (las dos copias, del usuario).
  python -X utf8 herramientas/pc_graficos.py SALIDA [--pc DATA_WIN32] [--x360 DATOS] [--mb 1400] [--hilos 4] [--lista]
SALIDA es el archivo texturas_pc.bin, que va junto al programa (en la tarjeta, al lado del .nro). El motor lo lee en switch/motor/fh1_texturas_pc.h.
La 360 trae casi todas sus texturas a 1/4 del ancho y del alto de las de PC: su nivel 0 es el nivel 2 de PC, recomprimido.
Aqui se guardan los niveles que faltan (el doble, o el doble y el cuadruple), buscables por el contenido del nivel 0 de la 360,
asi que ni los archivos del juego ni su memoria cambian. Sin el archivo, todo queda como estaba.
Lo mas grande que cabe: con --mb se recorta primero el cuadruple y luego lo que menos se usa."""
import sys, os, glob, struct, re, collections, ctypes, subprocess, threading, time
from concurrent.futures import ThreadPoolExecutor
AQUI = os.path.dirname(os.path.abspath(__file__)); R = os.path.dirname(AQUI); sys.path.insert(0, AQUI)
import numpy as np, xxhash, zstandard
import pc_texturas as T, nombres as N
FUERA = 'sounds|voices|videos|tutorial|localization|gui'      # el HUD y los menus van por su lado (pc_hud.py)

# ---- LZO en C (con el compilador del proyecto); sin el, el de Python, que tarda horas
def _lzo():
    c, d = AQUI + '/pc_graficos_lzo.c', AQUI + '/pc_graficos_lzo.dll'
    if not os.path.exists(d) or os.path.getmtime(d) < os.path.getmtime(c):
        subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-Command',
                        f". '{R}/switch/entorno.ps1'; clang -O2 -shared -o '{d}' '{c}'"], capture_output=True)
    try: f = ctypes.CDLL(d).lzo
    except OSError:
        from pc_coches import lzo; print('sin compilador: LZO en Python, va muy lento'); return lzo
    f.restype = ctypes.c_long; f.argtypes = [ctypes.c_char_p, ctypes.c_long, ctypes.c_char_p, ctypes.c_long]
    def g(a, n):
        o = ctypes.create_string_buffer(n)
        if f(a, len(a), o, n) != n: raise ValueError('LZO roto')
        return o.raw
    return g
LZO = _lzo()

class Copia:
    """los archivos de una copia por su clave; manda el ultimo .fat de la lista"""
    def __init__(s, fats):
        s.d = {}; s.f = threading.local()
        for w in fats:
            b = open(w, 'rb').read(); assert b[:4] == b'2TAF', w
            for e in struct.iter_unpack('<6I', b[16:16 + 24 * struct.unpack_from('<I', b, 12)[0]]): s.d[e[3] << 32 | e[2]] = (w[:-3] + 'dat', (e[5] << 2) | (e[4] >> 30), e[4] & 0x3FFFFFFF, e[0] & 3, e[0] >> 2)
    def lee(s, c, n=None):
        w, p, t, z, q = s.d[c]; h = s.f.__dict__
        if w not in h: h[w] = open(w, 'rb')
        h[w].seek(p); a = h[w].read(t if not n else min(t, n)); return a if n or not z else LZO(a, q)

def cabecera360(h): g = struct.unpack_from('>6I', h, 68); return (g[2] & 0x1fff) + 1, (g[2] >> 13 & 0x1fff) + 1, (g[4] >> 6 & 15) + 1, g[1] & 63

def colores(b, f):
    """color medio de cada bloque, para comparar las dos versiones"""
    c = b if f == 18 else b[..., 8:]; r = T.color(c, f == 18).mean(-2)
    return r if f == 18 else np.concatenate([r, T.bc4(b[..., :8]).mean(-1)[..., None]], -1)

def separa(b, bb):
    """los bloques, por partes que se parecen (extremos y luego indices): comprime mejor. El motor lo deshace (JuntarBloques)"""
    m = b.reshape(-1, bb); k = [(0, 2), (2, 8), (8, 12), (12, 16)] if bb == 16 else [(0, 4), (4, 8)]
    return b''.join(m[:, i:j].tobytes() for i, j in k)

def usos(x):
    """{clave: (nombre, materiales que la citan)}, de los materiales de la 360"""
    c = collections.Counter()
    for k, (w, p, t, z, q) in list(x.d.items()):
        if not 60 < t < 30000 or q > 60000 or z and q < 60: continue
        if b'MAT' not in x.lee(k, 12): continue
        try: a = x.lee(k)
        except ValueError: continue
        for m in set(re.findall(rb'(?i)graphics\\[^\x00-\x1f]+?[.]xbt', a)): c[m.decode('latin1').lower()] += 1
    return {N.clave(n): (n, v) for n, v in c.items()}

def main():
    a = sys.argv[1:]; o = {'--pc': '', '--x360': '', '--mb': '1400', '--hilos': '4'}
    for k in o:
        if k in a: i = a.index(k); o[k] = a[i + 1]; del a[i:i + 2]
    lista = '--lista' in a; a = [q for q in a if q != '--lista']
    pc = o['--pc'] or next(d for d in (R + '/pc-juego/The Crew (Worldwide)/data_win32', R + '/pc-origen/The Crew (Worldwide)/data_win32') if os.path.isdir(d))
    x3 = o['--x360'] or next(d for d in (R + '/pruebas/92-misiones/datos', R + '/switch/consola/thecrew/datos') if os.path.isdir(d))
    fx = [w for w in glob.glob(x3 + '/**/*.fat', recursive=True) if not re.search(FUERA, os.path.basename(w))]
    fp = sorted((w for w in glob.glob(pc + '/*.fat') if not re.search(FUERA, os.path.basename(w))), key=lambda w: (2 if '_patch_1' in w else 1 if '_patch' in w else 0, w))
    x, p = Copia(fx), Copia(fp); t0 = time.time(); u = usos(x); print(len(x.d), 'archivos en la 360,', len(p.d), 'en PC,', len(u), 'texturas citadas,', round(time.time() - t0), 's', flush=True)
    cuenta = collections.Counter(); cerrojo = threading.Lock(); hechas = {}
    def una(k):
        """[(prioridad, clave del contenido, formato, extra, bytes, datos comprimidos)]: el doble y, si procede, el doble y el cuadruple"""
        try:
            w, _, t, z, _ = x.d[k]
            if t < 150 or b'XBT' not in x.lee(k, 16): return None
            b = x.lee(k); W, H, n, f = cabecera360(b)
            if f not in (18, 20) or n < 2 or W < 16 or H < 16 or (W | H) & 3: return 'sin niveles o de otra clase'
            c = p.lee(k)
            if c[:4] != b'TBX\0': return 'en PC no es textura'
            w2, h2, cc, s = T.leepc(c)
            if s is None: return 'en PC de otra clase'
            if (w2, h2) != (W * 4, H * 4) or len(s) < 3: return 'mismo tamano en las dos' if w2 == W else 'otro tamano'
            if (cc == 'DXT1') != (f == 18): return 'otra compresion'
            if cc == 'ATI2': s = [T.nm(q) for q in s[:3]]
            n0 = T.lee360(b)[3][0]; e = np.abs(colores(n0, f) - colores(s[2], f)).mean()
            if e > 9: return 'otra imagen'
        except (ValueError, IndexError, struct.error) as q: return 'error ' + type(q).__name__
        n0 = np.ascontiguousarray(n0); clave = xxhash.xxh3_64_intdigest(n0.tobytes(), seed=W << 40 | H << 16 | f); nom, v = u.get(k, ('', 0)); b0 = os.path.basename(w); coche = 'vehicles' in b0
        if coche and not nom and W >= 256: return 'pegatinas'
        # el terreno (sin nombre: una por sector) solo al doble; lo demas, al cuadruple si no pasa de 512, y las del mundo que mas se repiten hasta 1024
        nivel = 2 if nom and (max(W, H) <= 128 or 'landscape' in nom and v >= 40 and max(W, H) <= 256) and cc != 'ATI2' else 1
        with cerrojo:
            if clave in hechas: return 'repetida'
            hechas[clave] = 1
        z = zstandard.ZstdCompressor(level=15); r = []
        for q in range(1, nivel + 1):
            d = b''.join(separa(np.ascontiguousarray(s[i]), 8 if f == 18 else 16) for i in range(2 - q, 2)); r.append((q, len(d), z.compress(d)))
        return ((0 if nom and not coche else 1 if not nom and not coche else 2), v, clave, f, r, nom or '%016X' % k, W, H)
    L = []; t0 = time.time(); cl = sorted((k for k in x.d if k in p.d), key=lambda k: x.d[k][:2])
    with ThreadPoolExecutor(int(o['--hilos'])) as ex:
        for i, r in enumerate(ex.map(una, cl, chunksize=1)):
            if isinstance(r, tuple): L.append(r)
            elif r: cuenta[r] += 1
            if i % 5000 == 4999: print(i + 1, 'de', len(cl), len(L), 'texturas', round(time.time() - t0), 's', flush=True)
    print(len(L), 'texturas;', dict(cuenta))
    tope = int(o['--mb']) * 10**6; usa = {q[2]: len(q[4]) for q in L}; tam = lambda: sum(len(q[4][usa[q[2]] - 1][2]) + 40 for q in L if usa[q[2]])
    for q in sorted(L, key=lambda q: (q[0] != 2, q[1])):       # sobra: fuera el cuadruple, primero en los coches y en lo que menos se repite
        if tam() <= tope: break
        if usa[q[2]] == 2: usa[q[2]] = 1
    for q in sorted(L, key=lambda q: (-q[0], q[1])):
        if tam() <= tope: break
        usa[q[2]] = 0
    L = sorted((q for q in L if usa[q[2]]), key=lambda q: q[2]); pos = 16 + 24 * len(L); pos += -pos % 16; ix = b''; tr = []
    for q in L:
        e, nb, d = q[4][usa[q[2]] - 1]; ix += struct.pack('<Q3I2BH', q[2], pos // 16, len(d), nb, e, q[3], 0); d += bytes(-len(d) % 16); tr.append(d); pos += len(d)
    s = a[0]; os.makedirs(os.path.dirname(os.path.abspath(s)), exist_ok=True)
    with open(s + '.tmp', 'wb') as f:
        c = struct.pack('<4s3I', b'CTPC', 1, len(L), 0) + ix; f.write(c + bytes(-len(c) % 16))
        for d in tr: f.write(d)
    os.replace(s + '.tmp', s); z = collections.defaultdict(lambda: [0, 0, 0])
    for q in L:
        g = z[('mundo', 'terreno', 'coches')[q[0]], usa[q[2]]]; e = q[4][usa[q[2]] - 1]; g[0] += 1; g[1] += e[1] / 1e6; g[2] += len(e[2]) / 1e6
    for k, g in sorted(z.items()): print('  %-8s x%d  %5d texturas  %6.0f MB sin comprimir  %6.0f MB' % (k[0], 2**k[1], *g))
    print(s, '%.0f MB' % (os.path.getsize(s) / 1e6), round(time.time() - t0), 's')
    if lista:
        with open(s + '.txt', 'w', encoding='utf8') as f:
            for q in L: f.write('%016X x%d %dx%d %d usos %s\n' % (q[2], 2**usa[q[2]], q[6], q[7], q[1], q[5]))

if __name__ == '__main__': main()
