"""Pone en unos datos de The Crew (360) la luz de la version de PC (Wild Run): color del sol y de la luz del cielo a cada hora, el reparto entre sol y sombra,
y el tono del cielo. Son solo numeros de la biblioteca de ambientes (global_db) y las fotos del cielo (global): no cuesta nada a la GPU.
Cada zona del mapa recibe el ambiente que usa esa zona en PC.
  python -X utf8 herramientas/pc_graficos_ambiente.py ORIGEN DESTINO [--sin luz,cielo] [--con brillo] [--parte 1.0] [--reposo SEG] [--cielos CARPETA]
     ORIGEN: la carpeta 555308CB/00000002 con los paquetes del juego (solo se lee). En DESTINO deja 555308CB00000000/data_xenon/global_db y global (.fat y .dat): los dos
     que se copian encima de los del juego (47 MB). Para quitarlo se vuelven a poner los de ORIGEN.
     --sin     partes que no se cambian        --con brillo   tambien los numeros del resplandor de PC (en la 360 queman los blancos)
     --parte   0 = como la 360, 1 = como PC    --reposo  segundos hasta la camara de reposo (pruebas)
     --cielos  donde buscar las fotos del cielo si ORIGEN no trae todos los paquetes (estan repartidas entre global, common y startchunk: son 44 archivos)
Las unidades de luz de las dos versiones no son las mismas (la de PC va dividida entre pi y con exposicion automatica): a cada hora se escala lo de PC para que el
conjunto de sol y sombra de la misma claridad que en la 360, y asi solo cambian el color y el contraste."""
import glob, os, struct, sys
import numpy as np
AQUI = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, AQUI); os.chdir(os.path.dirname(AQUI))
from fcb import Fcb, fichas, h32
from r2up import Biblio
from pc_fichas import dec
from fat_cambia import cambia, indice
from lzo1x import comprime
R2 = 'E26D62BE1730A8AA'; PC = 'pc-origen/ext/global_db_patch_1/734E9B272C67528F.bin'
DESPEJADO, LLUVIA = 0x021a51b8, 0x07845299
# ambiente de la 360 -> el que tiene en PC la misma zona (weatherID); los demas de la 360 usan el normal, como en PC
NORMAL = 0x0793326b
ZONAS = {DESPEJADO: 0x079285c2, 0x07851277: 0x079285c2, LLUVIA: 0x0792c775, 0x078482fb: 0x0793326c, 0x066cd151: 0x079363cb, 0x0785249f: 0x079363cb,
         0x078649c9: 0x079363cb, 0x07871233: 0x079363cb, 0x078525d7: 0x0793cc52, 0x078470c8: 0x0793cc54,
         **{k: NORMAL for k in (0x022772d2, 0x02511ce1, 0x0252cec4, 0x04ede139, 0x064e82e3, 0x0650df0f, 0x078424b8, 0x0785256e, 0x07852693, 0x07858e62,
                                0x0786499e, 0x07864f9e, 0x07864f9f, 0x078753ef, 0x078753f1, 0x07875e6f, 0x078765d5, 0x07876668)}}
AMB = ('Sky', 'North', 'South', 'Ground', 'Spec', 'GroundSpec')
PADRE_X, PADRE_P = DESPEJADO, 0x079285c2


# ---- curvas: [(hora 0-1, valor o (r, g, b))]
def num(t, v):
    """valor de un campo r2UP"""
    if v is None: return {5: 0., 6: 1., 7: -1.}.get(t, 0.)
    n = t >> 4; k = t & 15
    if k == 15: r = struct.unpack('>%df' % n, v)
    else: m = {10: 1, 11: 2, 12: 4}[k]; r = tuple(float(int.from_bytes(v[i:i + m], 'big', signed=True)) for i in range(0, len(v), m))
    return r[0] if n == 1 else r


def curva_x(e):
    r = []
    for h in next(h for h in e[2] if h[0] == 'Keys')[2]:
        d = {a: num(t, v) for a, t, v in h[2][0][1]}
        r.append((d['Position'], d['Color'][:3] if isinstance(d['Color'], tuple) and len(d['Color']) > 2 else (0., 0., 0.)) if 'Color' in d else (d.get('Time', 0.), d['Value']))
    return sorted(r)


def curva_p(o):
    r = []; K, V, P, C, T = (h32(x) for x in ('Keys', 'Value', 'Position', 'Color', 'Time')); f = lambda b: struct.unpack('<%df' % (len(b) // 4), b)
    for k in o[2]:
        if k[0] != K: continue
        for h in k[2]:
            d = dict(h[2][0][1]); r.append((f(d[P])[0], f(d[C])[:3]) if C in d else (f(d[T])[0], f(d[V])[0]))
    return sorted(r)


def en(c, t):
    """valor de la curva a esa hora, en linea recta entre puntos"""
    if t <= c[0][0]: return c[0][1]
    for (a, x), (b, y) in zip(c, c[1:]):
        if t <= b:
            s = (t - a) / (b - a) if b > a else 1.
            return tuple(p + (q - p) * s for p, q in zip(x, y)) if isinstance(x, tuple) else x + (y - x) * s
    return c[-1][1]


def simplifica(c, n=14):
    """los n puntos que mejor siguen la curva"""
    d = lambda x, y: max(abs(p - q) for p, q in zip(x, y)) if isinstance(x, tuple) else abs(x - y)
    s = {0, len(c) - 1}
    while len(s) < n:
        q = [c[i] for i in sorted(s)]; e, k = max((d(en(q, t), v), i) for i, (t, v) in enumerate(c)); m = max(d(v, tuple([0.] * 3) if isinstance(v, tuple) else 0.) for _, v in c)
        if e <= .004 * m: break
        s.add(k)
    return [c[i] for i in sorted(s)]


def claves(c):
    r = []
    for t, v in c:
        f = lambda *x: dec(struct.pack('<%df' % len(x), *x), len(x))
        if isinstance(v, tuple): a = [('Position',) + f(t), ('Color',) + f(*v, 1.)]
        else: a = [('Time',) + f(t), ('IntrpMode', 6, None), ('Coeff', 6, None), ('T', 6, None), ('C', 6, None), ('B', 5, None), ('Value',) + f(round(v, 4))]
        r.append(('KeysElement', [], [('KeysValue', a, [])]))
    return ('Keys', [], r)


# ---- fichas
def nodo_x(e, *ruta):
    for n in ruta: e = next((h for h in e[2] if h[0] == n), None) if e else None
    return e


def nodo_p(o, *ruta):
    for n in ruta: n = h32(n); o = next((h for h in o[2] if h[0] == n), None) if o else None
    return o


def pon(e, ruta, claves_):
    """la ficha con esa curva en su sitio (la crea si solo la tenia el padre)"""
    n, A, H = e; H = list(H); q = ruta[0]; i = next((k for k, h in enumerate(H) if h[0] == q), None)
    x = H[i] if i is not None else (q, [], [])
    x = (x[0], x[1], [h for h in x[2] if h[0] != 'Keys'] + [claves_]) if len(ruta) == 1 else pon(x, ruta[1:], claves_)
    if i is None: H.append(x)
    else: H[i] = x
    return n, A, H


Y = lambda c: .2126 * c[0] + .7152 * c[1] + .0722 * c[2]
HORAS = sorted({i / 96 for i in range(97)} | {.24, .245, .255, .265, .275, .725, .735, .745, .755, .765})
# Tono que la tabla de color (LUT) de PC da a cada hora, medido en sus cuatro LUT: por canal no cabe en los programas de tono de la 360, asi que va en las luces
NOCHE, TARDE = (1.03, .926, .921), (1.16, .929, .857)
DIA = (1., 1.006, .972)      # la luz de mediodia de PC es mas azul; con mas contraste la arena salia rosa
TONO = [(0., NOCHE), (.20, NOCHE), (.27, (1., 1., 1.)), (.36, DIA), (.60, DIA), (.66, (1., 1., 1.)), (.72, TARDE), (.775, TARDE), (.83, NOCHE), (1., NOCHE)]
SOL_TARDE = (1.06, 1.20, .93)      # lo que ademas le falta al sol de la tarde (la pared con sol de la foto de PC)
CLARO = [(0., 1.), (.27, 1.), (.34, .62), (.63, .62), (.70, 1.1), (.78, 1.1), (.83, 1.), (1., 1.)]      # claridad del cielo: de dia el de la 360 se quema con el tono de PC
SOMBRA = [(0., 1.25), (.27, 1.25), (.36, .8), (.62, .8), (.70, 1.25), (1., 1.25)]      # las sombras de PC son mas claras: la exposicion automatica y la luz que rebota
SOL = [(0., 1.), (.27, 1.), (.36, .82), (.62, .82), (.68, 1.25), (.76, 1.25), (.80, 1.), (1., 1.)]      # con el tono de PC (mas contraste) el sol alto de la 360 deja el suelo en blanco


# El mal tiempo: el motor de la 360 no cambia el panorama de nubes, solo la luz, y oscurece el cielo azul. Se le quita el color y se aclara: gris de lluvia
GRIS = .08
NUBE = [(0., .35), (.22, .35), (.24, .8), (.30, 2.), (.42, 3.), (.62, 3.2), (.70, 1.9), (.78, .8), (.82, .35), (1., .35)]
SOL_TAPADO = [(0., 1.), (.27, .5), (.36, .75), (.62, .75), (.68, .3), (.76, .3), (.82, 1.), (1., 1.)]      # con lluvia el sol bajo no llega a las paredes
NOCHE_LLUVIA = [(0., .4), (.22, .4), (.30, 1.), (.74, 1.), (.82, .4), (1., .4)]      # la noche de lluvia de la 360 es gris claro: bruma y luna mas bajas
CIELO_LLUVIA = [(0., .4), (.15, .4), (.18, .04), (.25, .04), (.29, .5), (.34, 1.), (.68, 1.), (.75, .3), (.78, .04), (.83, .04), (.86, .4), (1., .4)]      # el cielo que calcula el motor se pone naranja con el sol en el horizonte
SIN_SOL = [(0., .05), (1., .05)]      # el disco del sol, su halo y sus destellos: tapados
AMBIENTE_LLUVIA = [(0., .65), (.22, .65), (.27, 1.5), (.36, 1.65), (.62, 1.65), (.70, 1.6), (.78, 1.), (.83, .65), (1., .65)]


def ambiente(ex, padre_x, op, padre_p, parte, sin):
    """ficha nueva de la 360 a partir de la suya y de la de PC"""
    cx = lambda *r: curva_x(nodo_x(ex, 'Graphics', *r) or nodo_x(padre_x, 'Graphics', *r))
    cp = lambda *r: curva_p(nodo_p(op, 'Graphics', *r) or nodo_p(padre_p, 'Graphics', *r))
    mezcla = lambda a, b, k: tuple(x + (y - x) * k for x, y in zip(a, b)) if isinstance(a, tuple) else a + (b - a) * k
    N = {}
    if 'luz' not in sin:
        lx, sx, ax = cx('HdrLighting', 'Light'), cx('Sun', 'Color'), cx('HdrLighting', 'Ambient'); lp, sp, ap = cp('HdrLighting', 'Light'), cp('Sun', 'Color'), cp('HdrLighting', 'Ambient')
        bx, bp = {k: cx('Ambient', k) for k in AMB if nodo_x(padre_x, 'Graphics', 'Ambient', k)}, {k: cp('Ambient', k) for k in AMB}
        S = []; A = []; B = {k: [] for k in bx}
        for t in HORAS:
            dia = max(0., min(1., (t - .255) / .02, (.745 - t) / .02)) * parte      # de noche la luz es la de la luna: se queda la de la 360
            l3, s3, a3 = en(lx, t), en(sx, t), en(ax, t); lP, sP, aP = en(lp, t) / 3.14159, en(sp, t), en(ap, t); tono = en(TONO, t); u = max(0., min(1., (t - .66) / .06, (.83 - t) / .06)); solo = [x * (1 + (y - 1) * u) for x, y in zip(tono, SOL_TARDE)]
            medio = lambda b: (Y(en(b['Sky'], t)) + Y(en(b['North'], t)) + Y(en(b['South'], t)) + Y(en(b['Ground'], t))) / 4
            sol3, sola, luz3, luza = l3 * Y(s3), a3 * medio(bx), lP * Y(sP), aP * medio(bp)
            f = (sol3 * .6 + sola) / max(luz3 * .6 + luza, 1e-6); fn = sola / max(luza, 1e-6); fa = fn + (f - fn) * dia / max(parte, 1e-6)
            sol = mezcla(tuple(l3 * x for x in s3), tuple(lP * f * en(SOL, t) * x * q for x, q in zip(sP, solo)), dia); S.append((t, tuple(min(x / max(l3, 1e-6), 1.) for x in sol))); A.append((t, a3))
            for k in B: B[k].append((t, mezcla(en(bx[k], t), tuple(aP * fa * en(SOMBRA, t) * x * q ** .4 / max(a3, 1e-6) for x, q in zip(en(bp[k], t), tono)), parte)))
        m = max(max(v) for k in B for _, v in B[k])
        if m > 1: A = [(t, v * m) for t, v in A]; B = {k: [(t, tuple(x / m for x in v)) for t, v in c] for k, c in B.items()}
        N.update({('Sun', 'Color'): S, ('HdrLighting', 'Ambient'): A, **{('Ambient', k): c for k, c in B.items()}})
    # las zonas de cielo mas claro (desierto, Miami, California...) se quemaban por la tarde
    if 'cielo' not in sin: x = cx('HdrLighting', 'Cloud'); z = .78 if 4.9 < en(x, .70) < 5.1 else 1.; N['HdrLighting', 'Cloud'] = [(t, en(x, t) * en([(.62, 1.), (.68, z), (.76, z), (.82, 1.)], t) * (1 + (en(CLARO, t) - 1) * parte)) for t in HORAS]
    if 'brillo' not in sin:
        for k in ('IntensityV2', 'LuminanceThresholdV2', 'Sharpness'):
            x, p = cx('Bloom', k), cp('Bloom', k); N['Bloom', k] = [(t, mezcla(en(x, t), en(p, t), parte)) for t in HORAS]
    if 'luz' not in sin and parte > .5:      # la fecha: decide de donde viene el sol a cada hora
        d = {}
        for o in (padre_p, op):
            q = nodo_p(o, 'Graphics', 'DateAndPosition')
            if q: d.update({k: struct.unpack('<i', v)[0] for k, v in q[1] if k in (h32('Day'), h32('Month'))})
        F = tuple((k,) + dec(struct.pack('<f', d[h32(k)]), 1) for k in ('Day', 'Month')); g = nodo_x(ex, 'Graphics'); q = nodo_x(g, 'DateAndPosition') or ('DateAndPosition', [], [])
        q = (q[0], list(F) + [a for a in q[1] if a[0] not in ('Day', 'Month')], q[2]); g = (g[0], g[1], [q] + [h for h in g[2] if h[0] != q[0]]); ex = (ex[0], ex[1], [g if h[0] == 'Graphics' else h for h in ex[2]])
    for r, c in N.items(): ex = pon(ex, ('Graphics',) + r, claves(simplifica(c)))
    return ex, N


def biblioteca(b, parte=1., sin=(), reposo=0, cielos_pc=()):
    B = Biblio(b); F = B.fichas(); P = fichas(Fcb(open(PC, 'rb').read())); X = B.elem(F[PADRE_X])[0]; r = {}
    for k, p in ZONAS.items():
        if k not in F: print('no esta %08x' % k); continue
        r[k], _ = ambiente(B.elem(F[k])[0], X, P[p], P[PADRE_P], parte, sin)
        if k == LLUVIA and 'cielo' not in sin:
            for q, por in ((('HdrLighting', 'Cloud'), NUBE), (('HdrLighting', 'AerialSky'), NUBE), (('Sun', 'Color'), SOL_TAPADO), (('HdrLighting', 'Ambient'), AMBIENTE_LLUVIA), *((('HdrLighting', q), NOCHE_LLUVIA) for q in ('AerialTerrain', 'Fog', 'Moon')), (('HdrLighting', 'Sky'), CIELO_LLUVIA), *((('HdrLighting', q), SIN_SOL) for q in ('Sun', 'SunHalo', 'SunLensFlare'))):
                c = curva_x(nodo_x(r[k], 'Graphics', *q)); m = lambda t: 1 + (en(por, t) - 1) * parte
                r[k] = pon(r[k], ('Graphics',) + q, claves(simplifica([(t, tuple(x * m(t) for x in v) if isinstance(v, tuple) else v * m(t)) for t in HORAS for v in [en(c, t)]])))
            for q, por in ((('Scattering', 'Color'), .6), (('Sun', 'ColorInFog'), .5), (('Sun', 'Color'), 1.), (('Sun', 'LensFlareColor'), .5)):      # el resplandor amarillo del sol bajo: con lluvia, gris
                c = curva_x(nodo_x(r[k], 'Graphics', *q)); m = lambda v: tuple(x + (Y(v) * por - x) * .9 * parte for x in v)
                r[k] = pon(r[k], ('Graphics',) + q, claves(simplifica([(t, m(v)) for t, v in c])))
            g = nodo_x(r[k], 'Graphics'); s = nodo_x(g, 'Sky'); s = (s[0], [(a,) + dec(struct.pack('<f', 1 + (GRIS - 1) * parte), 1) if a == 'SaturationV2' else (a, t, v) for a, t, v in s[1]], s[2])
            g = (g[0], g[1], [s if h[0] == 'Sky' else h for h in g[2]]); r[k] = (r[k][0], r[k][1], [g if h[0] == 'Graphics' else h for h in r[k][2]])
    for k in NUBES if cielos_pc else ():
        e = B.elem(F[k])[0]; r[k] = (e[0], [(a, t, v.replace(v.split('\\')[-1], 'pc_' + v.split('\\')[-1])) if isinstance(v, str) and v in cielos_pc else (a, t, v) for a, t, v in e[1]], e[2])
    if reposo:
        e = B.elem(F[0x7b2a1])[0]; r[0x7b2a1] = (e[0], [(a, *dec(struct.pack('<f', reposo), 1)) if a == 'CameraDemoModeTimer' else (a, t, v) for a, t, v in e[1]], e[2])
    return B.cambia(r), len(r)


# ---- cielo: panoramas de 1024 x 256 en YCoCg-R (Y en 8 bits; Cg en el alfa y Co en el rojo de un DXT5 de 512 x 128). a: manana, b: mediodia, c: tarde (la noche se queda)
CIELOS = [(c, h) for c in ('0-mission\\medium', '1_cirrus\\cirrus', '2_low\\low', '3_medium\\medium', '4_high\\high', '5_cover\\cover') for h in 'abcd']      # la noche (d) va igual, pero tiene que ir: si no, el juego deja puesta la foto de la manana
NUBES = (0x0785f28a, 0x0785f2dc, 0x07861956, 0x0785f2a7, 0x07863ac4, 0x0786dc2a, 0x07875034, 0x0785f8ba)      # ProtoCloudSet: que panoramas lleva cada ambiente
GRADO = {'a': (.75, (1.10, 1., .87), 1.05), 'b': (1.30, (1., 1., 1.02), 1.), 'c': (.30, (1.16, 1., .80), 1.10), 'd': (1., (1., 1., 1.), 1.)}      # cuanto color, tono y claridad
TAPADO = {'a': (.15, (1., 1., 1.02), 1.), 'b': (.8, (1., 1., 1.02), 1.), 'c': (.35, (1.04, 1., .95), 1.25), 'd': (.6, (1., 1., 1.), 1.)}      # el cielo cubierto de la lluvia: gris


def dxt5(a, b):
    """dos canales (alfa y rojo) de 0 a 255 -> bloques DXT5"""
    H, W = a.shape; q = lambda v: v.reshape(H // 4, 4, W // 4, 4).swapaxes(1, 2).reshape(H // 4, W // 4, 16); I = lambda v: np.rint(v).astype(np.int64)
    a, b = q(a), q(b); o = np.zeros((H // 4, W // 4, 16), np.uint8)
    n = np.clip(I(a.min(-1)), 0, 254); x = np.maximum(np.clip(I(a.max(-1)), 1, 255), n + 1); o[..., 0], o[..., 1] = x, n
    k = np.clip(I((x[..., None] - a) / (x - n)[..., None] * 7), 0, 7); v = (np.array([0, 2, 3, 4, 5, 6, 7, 1])[k] << (3 * np.arange(16))).sum(-1)
    for i in range(6): o[..., 2 + i] = v >> 8 * i & 255
    n = np.clip(np.floor(b.min(-1) * 31 / 255).astype(np.int64), 0, 30); x = np.maximum(np.clip(np.ceil(b.max(-1) * 31 / 255).astype(np.int64), 1, 31), n + 1); g = lambda r: r << 11 | r * 63 // 31 << 5 | r
    for i, r in ((8, x), (10, n)): o[..., i], o[..., i + 1] = g(r) & 255, g(r) >> 8
    k = np.clip(I((x[..., None] * 255 / 31 - b) / ((x - n) * 255 / 31)[..., None] * 3), 0, 3); v = (np.array([0, 2, 3, 1])[k] << (2 * np.arange(16))).sum(-1)
    for i in range(4): o[..., 12 + i] = v >> 8 * i & 255
    return o


def undxt5(m):
    H, W = m.shape[:2]; m = m.astype(np.int64); a, b = m[..., 0:1], m[..., 1:2]; i = np.arange(16); w = sum(m[..., 2 + k] << 8 * k for k in range(6))[..., None] >> 3 * i & 7
    A = np.where(w == 0, a, np.where(w == 1, b, np.where(a > b, ((8 - w) * a + (w - 1) * b) / 7, np.where(w < 6, ((6 - w) * a + (w - 1) * b) / 5, np.where(w == 6, 0, 255)))))
    r = lambda k: (m[..., k + 1:k + 2] >> 3) * 255 / 31; x, y = r(8), r(10); w = sum(m[..., 12 + k] << 8 * k for k in range(4))[..., None] >> 2 * i & 3
    R = np.where(w == 0, x, np.where(w == 1, y, np.where(w == 2, (2 * x + y) / 3, (x + 2 * y) / 3))); q = lambda v: v.reshape(H, W, 4, 4).swapaxes(1, 2).reshape(H * 4, W * 4)
    return q(A), q(R)


def panorama(by, bc):
    """(r, g, b, donde va cada punto) de los dos archivos de un panorama"""
    import pc_texturas as T
    g = struct.unpack_from('>6I', by, 68); w, h = (g[2] & 0x1fff) + 1, (g[2] >> 13 & 0x1fff) + 1; y, x = np.mgrid[0:h, 0:w]; sitio = T.desp(x, y, w, 0); d = np.frombuffer(by, np.uint8, offset=92)
    W, H, f, m = T.lee360(bc); assert f == 20 and g[1] & 63 == 2 and sitio.max() < len(d); sube = lambda v: v.repeat(h // H, 0).repeat(w // W, 1) - 128.
    cg, co = map(sube, undxt5(m[0])); t = d[sitio] - cg / 2; G = cg + t; B = t - co / 2; return B + co, G, B, sitio, W, H


def cielo(by, bc, sat, tono, claro):
    """los dos archivos de un panorama con otro tono"""
    import pc_texturas as T
    R, G, B, sitio, W, H = panorama(by, bc); h, w = R.shape; l = .3 * R + .59 * G + .11 * B
    R, G, B = ((l + (c - l) * sat) * k * claro for c, k in zip((R, G, B), tono)); lim = 255 / np.maximum(np.maximum(np.maximum(R, G), B), 255); R, G, B = R * lim, G * lim, B * lim
    co = R - B; t = B + co / 2; cg = G - t; d = np.frombuffer(by, np.uint8).copy(); d[92 + sitio] = np.clip(np.rint(t + cg / 2), 0, 255); baja = lambda v: np.clip(v.reshape(H, h // H, W, w // W).mean((1, 3)) + 128, 0, 255)
    n = np.frombuffer(T.mosaico([dxt5(baja(cg), baja(co))], W, H, 16), np.uint8); c = np.frombuffer(bc, np.uint8).copy(); c[92:92 + len(n)] = n[:len(c) - 92]
    return d.tobytes(), c.tobytes()


def cielos(raiz, parte=1.):
    """{ruta: archivo} de los panoramas con el tono de PC; llevan otro nombre (pc_...) para no tocar los paquetes grandes donde estan los del juego"""
    from nombres import clave
    F = [(f, indice(f)[1]) for f in sorted(glob.glob(raiz + '/*/data_xenon/*.fat'))]; r = {}
    def saca(q):
        k = '%016X' % clave(q); f = next((f for f, i in F if k in i), None); return f and lee(f, k)
    for c, h in CIELOS:
        q = ['graphics\\sky\\%s_%s_%s.xbt' % (c, h, x) for x in ('luminance', 'chrominance')]; a, b = map(saca, q)
        if not a or not b: continue      # 0-mission solo tiene la tarde
        s, t, g = (TAPADO if c[0] == '5' else GRADO)[h]; m = lambda v: 1 + (v - 1) * parte
        if c[0] == '4': s, t = 1 + (s - 1) / 2, tuple((x + 1) / 2 for x in t)      # nublado: la mitad
        r.update(zip(q, cielo(a, b, m(s), tuple(map(m, t)), m(g))))
    return r


def lee(fat, h):
    from pc_hud import descomprime
    _, i = indice(fat); _, e, tam, n, pos = i[h]
    with open(fat[:-4] + '.dat', 'rb') as f: f.seek(pos); d = f.read(n)
    return bytes(descomprime()(d, tam)) if e else d


def main():
    a = sys.argv[1:]; op = {}
    for k in ('--sin', '--con', '--parte', '--reposo', '--cielos'):
        if k in a: i = a.index(k); op[k] = a[i + 1]; del a[i:i + 2]
    o, d = a; sin = (set(op.get('--sin', '').split(',')) | {'brillo'}) - set(op.get('--con', '').split(',')); parte = float(op.get('--parte', 1)); q = '/555308CB00000000/data_xenon/'
    os.makedirs(d + q, exist_ok=True); r = {} if 'cielo' in sin else cielos(op.get('--cielos', o), parte)
    b = lee(o + q + 'global_db.fat', R2); n, k = biblioteca(b, parte, sin, float(op.get('--reposo', 0)), r)
    cambia(o + q + 'global_db.fat', d + q + 'global_db.fat', {R2: n}, comprime=comprime); assert lee(d + q + 'global_db.fat', R2) == n
    print(k, 'fichas cambiadas;', len(b), '->', len(n), 'bytes')
    if r:
        from nombres import clave
        r = {'%016X' % clave(v.replace(v.split('\\')[-1], 'pc_' + v.split('\\')[-1])): x for v, x in r.items()}
        cambia(o + q + 'global.fat', d + q + 'global.fat', r, anade=True, comprime=comprime, comprime_mas=True); assert all(lee(d + q + 'global.fat', k) == v for k, v in r.items()); print(len(r), 'archivos de cielo')


if __name__ == '__main__': main()
