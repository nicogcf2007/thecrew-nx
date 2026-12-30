"""Las texturas del mundo que la version de PC rehizo (calles, aceras, cruces, troncos), para ponerlas en lugar de las de la 360 (las dos copias, del usuario).
  python -X utf8 herramientas/pc_calles.py SALIDA [--pc DATA_WIN32] [--x360 DATOS] [--asfalto 0.55] [--mira CARPETA] [--solo EXPRESION]
SALIDA es texturas_calles.bin, que va junto al programa, con texturas_pc.bin (herramientas/pc_graficos.py): mismo formato, pero cada una trae todos sus niveles.
Se buscan por el contenido del nivel 0 de la 360, asi que ni los archivos del juego ni su memoria cambian.
En PC el asfalto es casi negro porque lo que se ve es sobre todo el reflejo del cielo, que la 360 no calcula igual: aqui se aclara hasta una parte del de la 360
(medido con fotos del mismo sitio), gris y no azul, sumando esa luz con las vetas de su mapa de brillo; lo claro (aceras, bordillos, nieve) queda como en PC. El alfa y el azul del relieve (brillo) siguen siendo los de la 360."""
import sys, os, glob, re, struct, io
AQUI = os.path.dirname(os.path.abspath(__file__)); R = os.path.dirname(AQUI); sys.path.insert(0, AQUI)
import numpy as np, xxhash, zstandard
from PIL import Image
import pc_graficos as G, pc_texturas as T, nombres as N
C = 'graphics\\landscape\\_world\\_textures\\road\\'; K = 'graphics\\landscape\\rockies\\_textures\\road\\'; SF = 'graphics\\landscape\\southpacific\\_textures\\road\\'
# (la de la 360, la de PC, clase, lado maximo). calle: asfalto con acera; relieve: normales; linea: rayas pintadas; igual: la imagen de PC tal cual, con el alfa de la 360
LISTA = [(C + 'road_city_standard_c', 0, 'calle', 2048), (C + 'road_city_standard_damaged_c', C + 'road_city_standard_c', 'calle', 2048),      # en PC los barrios de acera rota llevan la misma calle
         (C + 'road_usr_01_c', 0, 'calle', 2048), (C + 'road_highway_01_c', 0, 'calle', 1024), (C + 'road_race_c', 0, 'calle', 1024),
         (C + 'road_tunnel_c', 0, 'calle', 2048), (C + 'gabarit_carrefour', 0, 'calle', 2048), (C + 'gabarit_coincarrefour', 0, 'calle', 1024), (C + 'road_asphalt_offroad_c', 0, 'calle', 1024),
         (K + 'road_city_standard_rockies_c', 0, 'calle', 1024), (K + 'road_usr_rockies_c', 0, 'calle', 1024), (SF + 'road_city_tram_sf_c', 0, 'calle', 1024),
         (K + 'gabarit_carrefour_rockies', 0, 'calle', 1024), (K + 'gabarit_coincarrefour_rockies', 0, 'calle', 1024), (C + 'road_line_hd', 0, 'linea', 1024), (C + 'arrows_front_c', 0, 'linea', 512), (C + 'road_muret_c', 0, 'igual', 512), (C + 'road_wall_c', 0, 'igual', 512),
         (C + 'road_city_standard_nm', C + 'road_city_standard_n', 'relieve', 1024), (C + 'road_city_standard_damaged_nm', C + 'road_city_standard_n', 'relieve', 1024), (C + 'road_highway_01_nm', 0, 'relieve', 1024), (C + 'road_usr_01_nmp', 0, 'relieve', 1024),
         (C + 'road_race_nm', 0, 'relieve', 1024), (C + 'gabarit_carrefour_nmp', 0, 'relieve', 1024), (C + 'gabarit_coincarrefour_nm', 0, 'relieve', 1024), (C + 'road_tunnel_nm', 0, 'relieve', 1024),
         (K + 'road_city_standard_rockies_nm', 0, 'relieve', 1024), (K + 'road_usr_rockies_nmp', 0, 'relieve', 1024)]
LIN = lambda a: (np.clip(a, 0, 255) / 255) ** 2.2
GAM = lambda a: np.clip(a, 0, 1) ** (1 / 2.2) * 255
LUM = lambda a: a @ np.array([.2126, .7152, .0722])

def imagen(b, w, h, dxt1):
    """los bloques (alto/4, ancho/4, bytes) -> pixeles RGBA 0-255"""
    b = b.reshape(max(h, 4) // 4, max(w, 4) // 4, -1); c = T.color(b if dxt1 else b[..., 8:], dxt1); a = np.full(c.shape[:-1] + (1,), 255.) if dxt1 else T.bc4(b[..., :8])[..., None]
    q = np.concatenate([c, a], -1); n, m = q.shape[:2]; return q.reshape(n, m, 4, 4, 4).swapaxes(1, 2).reshape(n * 4, m * 4, 4)[:h, :w].astype('f4')
def talla(a, w, h):
    """a otro tamano, canal a canal y sin perder decimales"""
    if a.shape[:2] == (h, w): return a
    f = Image.BOX if w <= a.shape[1] and h <= a.shape[0] else Image.BICUBIC
    return np.stack([np.asarray(Image.fromarray(a[..., i].astype('f4')).resize((w, h), f)) for i in range(a.shape[-1])], -1)
def difumina(a, n):
    """media en un cuadro de n pixeles, dando la vuelta por los bordes (las texturas se repiten)"""
    for e in (0, 1):
        k = min(n, a.shape[e] // 2) | 1; m = k // 2; q = np.concatenate([a.take(range(-m - 1, 0), e), a, a.take(range(m), e)], e); s = q.cumsum(e, dtype='f8'); L = a.shape[e]
        a = (s.take(range(k, k + L), e) - s.take(range(L), e)) / k
    return a
def rampa(x, a, b): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)

def grises(q):
    """los bloques de color (n, 8 bytes) de lo que es gris (asfalto): extremos en gris, y el oscuro un paso menos azul: el tono calido del asfalto de PC. En 565 el verde tiene mas pasos que el rojo y el azul, y un gris liso sale a manchas verdes y moradas"""
    h, w = q.shape[0] // 4, q.shape[1] // 4; p = q[..., :3].reshape(h, 4, w, 4, 3).swapaxes(1, 2).reshape(h * w, 16, 3).astype('f4'); m = p.mean(1)
    si = (m.max(1) - m.min(1) < 14) & (m.max(1) < 135) & (np.abs(p - p[..., 1:2]).max((1, 2)) < 26); y = p @ np.array([.3, .59, .11], 'f4'); e = np.arange(32); e = e << 3 | e >> 2
    lo = np.clip(np.searchsorted(e, y.min(1), 'right') - 1, 0, 30); hi = np.maximum(np.clip(np.searchsorted(e, y.max(1), 'left'), 1, 31), lo + 1); a, z = e[hi][:, None], e[lo][:, None]
    k = np.array([1, 3, 2, 0])[np.clip(np.rint((y - z) / (a - z) * 3), 0, 3).astype(int)]; g = lambda v, m=0: v << 11 | (v << 1 | v >> 4) << 5 | np.maximum(v - m, 0)
    o = np.zeros((h * w, 8), 'u1'); o[:, 0], o[:, 1], o[:, 2], o[:, 3] = g(hi) & 255, g(hi) >> 8, g(lo, 1) & 255, g(lo, 1) >> 8; v = (k << 2 * np.arange(16)).sum(1)
    for i in range(4): o[:, 4 + i] = v >> 8 * i & 255
    return si, o
def bloques(a, dxt1, color=False):
    """RGBA 0-255 -> bytes DXT1 o DXT5"""
    q = np.clip(a + .5, 0, 255).astype('u1'); h, w = q.shape[:2]; h2, w2 = max(h, 4), max(w, 4)
    if (h, w) != (h2, w2): q = np.tile(q, (h2 // h, w2 // w, 1))
    f = io.BytesIO(); Image.fromarray(q if not dxt1 else np.dstack([q[..., :3], np.full(q.shape[:2], 255, 'u1')])).save(f, 'DDS', pixel_format='DXT1' if dxt1 else 'DXT5')
    b = f.getvalue(); n = w2 * h2 // (2 if dxt1 else 1); b = b[-n:]
    if not color: return b
    si, o = grises(q); r = np.frombuffer(b, 'u1').reshape(len(si), -1).copy(); r[si, -8:] = o[si]; return r.tobytes()
def cadena(a, dxt1, color):
    """todos los niveles, hasta 1x1; los colores se promedian en lineal"""
    h, w = a.shape[:2]; z = np.concatenate([LIN(a[..., :3]), a[..., 3:]], -1) if color else a; r = []
    while 1:
        r.append(bloques(np.concatenate([GAM(z[..., :3]), z[..., 3:]], -1) if color else z, dxt1, color))
        if w == h == 1: return b''.join(r)
        w, h = max(w // 2, 1), max(h // 2, 1); z = talla(z, w, h)

GRIS = np.array([1.02, 1., .94])      # el tono del asfalto: con la luz azul del cielo queda como en PC
def calle(x, p, asfalto):
    """x: la de la 360; p: la de PC, ya al tamano final"""
    h, w = p.shape[:2]; g = talla(x, w, h); lp, lx = LIN(p[..., :3]), LIN(g[..., :3]); d = max(w // 128, 3); sp, sx = difumina(LUM(lp), d), difumina(LUM(lx), d)
    oscuro = (1 - rampa(sp, .1, .25)) * rampa(sx / (sp + 1e-4), 1, 1.5); m = oscuro > .5; r = lp
    if m.mean() > .02:
        c, y = np.median(lp[m], 0), np.median(LUM(lx[m])) * asfalto * GRIS; k = 1 + np.maximum(y / c - 1, 0).min() * .45      # la mitad por contraste y la otra mitad como luz que se suma
        v = p[..., 3]; v = v - difumina(v, w // 4); v = np.clip(v / (v[m].std() * 2 + 1e-3), -1, 1)      # las vetas de su mapa de brillo
        r = lp * (1 + (k - 1) * oscuro[..., None]) + np.maximum(y - c * k, 0) * (oscuro * (1 + .12 * v))[..., None]
    a = g[..., 3:]; return np.concatenate([GAM(r), a], -1)
def relieve(x, p):
    h, w = p.shape[:2]; g = talla(x, w, h); return np.stack([p[..., 3], p[..., 1], g[..., 2], g[..., 3]], -1)      # de PC: x en el alfa e y en el verde (pc_texturas.nm)

def linea(x, p):
    """rayas y flechas: el dibujo de PC, mas fino y gastado, con la claridad de la 360 (su material la multiplica)"""
    m = x[..., 3] > 200; g = np.median(x[m][:, :3].mean(1)); q = p[..., 3] > 150; k = g / np.percentile(p[q][:, :3].mean(1), 80); return np.concatenate([p[..., :3] * k * 1.05, np.clip(p[..., 3:] * 1.1, 0, 255)], -1)

def main():
    a = sys.argv[1:]; o = {'--pc': '', '--x360': '', '--asfalto': '0.55', '--mira': '', '--solo': ''}
    for k in o:
        if k in a: i = a.index(k); o[k] = a[i + 1]; del a[i:i + 2]
    pc = o['--pc'] or next(d for d in (R + '/pc-juego/The Crew (Worldwide)/data_win32', R + '/pc-origen/The Crew (Worldwide)/data_win32') if os.path.isdir(d))
    x3 = o['--x360'] or next(d for d in (R + '/pruebas/92-misiones/datos', R + '/switch/consola/thecrew/datos') if os.path.isdir(d))
    x = G.Copia([w for w in glob.glob(x3 + '/**/*.fat', recursive=True) if not re.search(G.FUERA + '|vehicles', os.path.basename(w))])
    p = G.Copia(sorted((w for w in glob.glob(pc + '/*.fat') if not re.search(G.FUERA, os.path.basename(w))), key=lambda w: (2 if '_patch_1' in w else 1 if '_patch' in w else 0, w)))
    if o['--solo']: LISTA[:] = [q for q in LISTA if re.search(o['--solo'], q[0])]
    L = {}; z = zstandard.ZstdCompressor(level=15)
    for n, m, clase, tope in LISTA:
        k, q = N.clave(n + '.xbt'), N.clave((m or n) + '.xbt'); c = n.rsplit('\\', 1)[1]
        if k not in x.d or q not in p.d: print('  falta', c, 'en', '360' if k not in x.d else 'PC'); continue
        b = x.lee(k); W, H, _, f = G.cabecera360(b); n0 = np.ascontiguousarray(T.lee360(b)[3][0]); I = imagen(n0, W, H, f == 18); w, h, cc, s = T.leepc(p.lee(q)); e = 0
        while max(W, H) << e < min(tope, max(w, h)) and e < 3: e += 1
        i = next(i for i in range(len(s)) if w >> i <= W << e); J = talla(imagen(T.nm(s[i]) if cc == 'ATI2' else s[i], w >> i, h >> i, cc == 'DXT1'), W << e, H << e)
        r = calle(I, J, float(o['--asfalto'])) if clase == 'calle' else relieve(I, J) if clase == 'relieve' else linea(I, J) if clase == 'linea' else np.concatenate([J[..., :3], talla(I, W << e, H << e)[..., 3:]], -1)
        d = cadena(r, f == 18, clase != 'relieve'); clave = xxhash.xxh3_64_intdigest(n0.tobytes(), seed=W << 40 | H << 16 | f)
        L[clave] = (len(d), z.compress(G.separa(np.frombuffer(d, 'u1'), 8 if f == 18 else 16)), f, e)
        print('  %-32s %4dx%-4d -> %4dx%-4d %s' % (c, W, H, W << e, H << e, clase), 'media', I.mean((0, 1)).round().astype(int), '->', r.mean((0, 1)).round().astype(int))
        if o['--mira']: os.makedirs(o['--mira'], exist_ok=True); v = np.concatenate([talla(I, 512, 512 * H // W), talla(J, 512, 512 * H // W), talla(r, 512, 512 * H // W)], 1); Image.fromarray(np.clip(v[..., :3], 0, 255).astype('u1')).save(o['--mira'] + '/' + c + '.jpg', quality=88)
    guarda(a[0], L)
def guarda(s, L):
    """L: {clave: (bytes sin comprimir, datos, formato, niveles anadidos)}"""
    pos = 16 + 24 * len(L); pos += -pos % 16; ix = b''; tr = []
    for k in sorted(L): nb, d, f, e = L[k]; ix += struct.pack('<Q3I4B', k, pos // 16, len(d), nb, e, f, 1, 0); d += bytes(-len(d) % 16); tr.append(d); pos += len(d)
    c = struct.pack('<4s3I', b'CTPC', 1, len(L), 0) + ix
    with open(s + '.tmp', 'wb') as f: f.write(c + bytes(-len(c) % 16)); [f.write(d) for d in tr]
    os.replace(s + '.tmp', s); print(s, len(L), 'texturas', '%.1f MB' % (os.path.getsize(s) / 1e6))
if __name__ == '__main__': main()
