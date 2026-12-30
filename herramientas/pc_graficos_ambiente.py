"""Pone en unos datos de The Crew (360) la luz de la version de PC (Wild Run): color del sol y de la luz del cielo a cada hora, el reparto entre sol y sombra,
y el tono del cielo. Son solo numeros de la biblioteca de ambientes (global_db) y las fotos del cielo (global): no cuesta nada a la GPU.
Cada zona del mapa recibe el ambiente que usa esa zona en PC.
  python -X utf8 herramientas/pc_graficos_ambiente.py ORIGEN DESTINO [--sin luz,cielo,panorama,bruma] [--con brillo] [--parte 1.0] [--reposo SEG] [--cielos CARPETA]
     ORIGEN: la carpeta 555308CB/00000002 con los paquetes del juego (solo se lee). En DESTINO deja 555308CB00000000/data_xenon/global_db y global (.fat y .dat): los dos
     que se copian encima de los del juego (47 MB). Para quitarlo se vuelven a poner los de ORIGEN.
     --sin     partes que no se cambian        --con brillo   tambien los numeros del resplandor de PC (en la 360 queman los blancos)
     --parte   0 = como la 360, 1 = como PC    --reposo  segundos hasta la camara de reposo (pruebas)
     --cielos  donde buscar las fotos del cielo si ORIGEN no trae todos los paquetes (estan repartidas entre global, common y startchunk: son 44 archivos)
Las unidades de luz de las dos versiones no son las mismas (la de PC va con exposicion automatica): a cada hora se escala lo de PC para que el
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
HORAS = sorted({i / 96 for i in range(97)} | {.165, .172, .18, .19, .195, .20, .205, .215, .225, .235, .24, .245, .255, .265, .275, .285, .30, .325, .70, .715, .725, .735, .745, .755, .765, .775, .782, .785, .79, .795, .80, .805, .815, .82, .828, .835})
# Con la curva de color de PC en los programas de tono (switch/shaders/pasos/tono_pc.py) los colores de PC van tal cual. Lo que queda aqui son las dos cosas que en PC
# no salen de estos numeros, medidas con parejas de fotos del mismo sitio y hora (pruebas/120-graficos/guiones/lin.py):
# la luz de la sombra, que PC toma de una foto del cielo y sale mas azul que sus propios colores, y la claridad del cielo.
# Los colores de los datos van en gamma y la intensidad en lineal (comprobado leyendo las constantes del sombreador): aqui las cuentas son en lineal.
LIN = lambda c: tuple(max(x, 0.) ** 2.2 for x in c)
GAM = lambda c: tuple(max(x, 0.) ** (1 / 2.2) for x in c)
CIELO_DIA = (.79, 1.04, 1.20)
AZUL = [(0., (1., 1., 1.)), (.30, (1., 1., 1.)), (.36, CIELO_DIA), (.68, CIELO_DIA), (.76, (.85, 1.03, 1.12)), (.80, (1., 1., 1.)), (1., (1., 1., 1.))]
CLARO = [(0., 1.), (1., 1.)]
CIELO_NOCHE = [(0., .3), (.165, .3), (.205, 1.), (.795, 1.), (.835, .3), (1., .3)]      # el cielo, las nubes y la bruma de noche: la curva de la 360 los hundia y la de PC no
# En PC las farolas alumbran calles y fachadas; en la 360 no dan luz. De noche la luz ambiente de las ciudades lleva su color (medido en San Francisco y Las Vegas)
CIUDADES = (0x022772d2, 0x04ede139, 0x064e82e3, 0x0650df0f, 0x078424b8, 0x0786499e, 0x078753f1)      # Chicago, Detroit, Nueva York, Las Vegas, Miami, Los Angeles, San Francisco
FAROLAS = [(0., (1.8, .93, .45)), (.165, (1.8, .93, .45)), (.195, (1., 1., 1.)), (.805, (1., 1., 1.)), (.833, (1.8, .93, .45)), (1., (1.8, .93, .45))]
# PC sube la exposicion sola cuando hay poca luz: desde las 4 la sombra se ve casi igual de clara que de dia, y el sol recien salido apenas pinta (medido en Los Angeles de 3:35 a 7:00). Al
# anochecer lo mismo al reves: la sombra sigue clara hasta las 22:36 y la noche cae entre esa hora y las 23:00 (medido en Washington)
# cuanto de esta regla, claridad de la luz del cielo (lineal) y tono sobre los colores de PC
ALBA = [(0., 0.), (.165, 0.), (.205, 1.), (.300, 1.), (.345, 0.), (.660, 0.), (.700, 1.), (.795, 1.), (.835, 0.), (1., 0.)]
ALBA_CLARIDAD = [(0., .05), (.165, .05), (.215, 1.05), (.250, 1.2), (.270, 1.05), (.700, 1.1), (.750, 1.), (.765, .85), (.782, .75), (.800, .7), (.835, .05), (1., .05)]
ALBA_TONO = [(0., (.8, .97, 1.4)), (.215, (.8, .97, 1.4)), (.250, (1., 1., 1.)), (.715, (1., 1., 1.)), (.737, (1.05, 1.03, .9)), (.750, (1.1, 1., .85)), (.765, (.95, 1., 1.1)), (.782, (.8, 1., 1.35)), (1., (.8, 1., 1.35))]
# la 360 tiene la vista adaptada a la noche (LightAdaptation: x4-6 de luz) hasta .26; en PC el alba empieza antes. Lo que no es luz de sol o de cielo va con la hora cambiada
ANTES = [(0., 0.), (.165, .165), (.180, .215), (.210, .262), (.285, .285), (.715, .715), (.790, .738), (.820, .785), (.835, .835), (1., 1.)]
CON_ANTES = (*(('LightAdaptation', q) for q in ('DarkAdaptation', 'LightAdaptation')), *(('AerialScattering', q) for q in ('SkyColor', 'TerrainColor', 'IntensityMax', 'Distance')), ('Fog', 'Color'),
             *(('HdrLighting', q) for q in ('AerialSky', 'AerialTerrain', 'Fog', 'LightEntity', 'Emissive', 'SunHalo')), *(('Bloom', q) for q in ('IntensityV2', 'LuminanceThresholdV2', 'Size', 'Sharpness')), ('ParticlesAmbient', 'AmbientHDR'), ('ParticlesAmbient', 'AmbientColor'))
# de dia la bruma de los montes y del cielo es la de PC (color e intensidad, en nuestras unidades de luz): la de la 360 pesa el doble y es azul
BRUMA_DIA = [(0., 0.), (.30, 0.), (.36, 1.), (.64, 1.), (.70, 0.), (1., 0.)]
ALBA_SOL = [(0., 1.), (.18, 1.), (.20, .05), (.252, .05), (.268, .25), (.284, .42), (.300, .65), (.345, 1.), (.655, 1.), (.700, .65), (.716, .42), (.732, .25), (.748, .05), (.800, .05), (.820, 1.), (1., 1.)]
SUELO = [(0., 1.), (.165, 1.), (.205, 1.3), (.30, 1.3), (.36, 1.2), (.64, 1.2), (.69, 1.7), (.795, 1.7), (.835, 1.), (1., 1.)]      # la luz de lo que mira arriba: en PC el suelo ademas refleja el cielo y sale mas claro que las paredes
ALBA_CIELO = [(0., 0.), (.165, 0.), (.205, 5.), (.28, 6.), (.30, 4.), (.33, 0.), (.67, 0.), (.70, 4.), (.72, 6.), (.795, 5.), (.835, 0.), (1., 0.)]      # HdrLighting/Cloud, por lo menos
NIEBLA = .5      # la niebla baja (Fog) de la 360; en PC con buen tiempo no hay
BRUMA = 1.      # cuanto de la distancia de la bruma de PC: en la 360 tapa a 1000 m y en PC a 2500


# El mal tiempo: el motor de la 360 no cambia el panorama de nubes, solo la luz, y oscurece el cielo azul. Se le quita el color y se aclara: gris de lluvia
GRIS = .08
TONO_LLUVIA = (1.14, 1., .82)      # la sombra con lluvia, sobre los colores de PC: gris neutro (medido en Washington de 19:42 a 20:18)
NUBE = [(0., .35), (.22, .35), (.24, .8), (.30, 2.), (.42, 3.), (.62, 3.2), (.70, 1.9), (.78, .8), (.82, .35), (1., .35)]
SOL_TAPADO = [(0., 1.), (.27, .5), (.36, .75), (.62, .75), (.68, .3), (.76, .3), (.82, 1.), (1., 1.)]      # con lluvia el sol bajo no llega a las paredes
NOCHE_LLUVIA = [(0., .4), (.22, .4), (.30, 1.), (.74, 1.), (.82, .4), (1., .4)]      # la noche de lluvia de la 360 es gris claro: bruma y luna mas bajas
CIELO_LLUVIA = [(0., .4), (.15, .4), (.18, .04), (.25, .04), (.29, .5), (.34, 1.), (.68, 1.), (.75, .3), (.78, .04), (.83, .04), (.86, .4), (1., .4)]      # el cielo que calcula el motor se pone naranja con el sol en el horizonte
SIN_SOL = [(0., .05), (1., .05)]      # el disco del sol, su halo y sus destellos: tapados
AMBIENTE_LLUVIA = [(0., .65), (.22, .65), (.27, 1.5), (.36, 1.65), (.62, 1.65), (.70, 1.6), (.78, 1.), (.83, .65), (1., .65)]


def ambiente(ex, padre_x, op, padre_p, parte, sin, ciudad=False, lluvia=False):
    """ficha nueva de la 360 a partir de la suya y de la de PC"""
    def cx(*r):
        try: return curva_x(nodo_x(ex, 'Graphics', *r) or nodo_x(padre_x, 'Graphics', *r))
        except KeyError: return curva_x(nodo_x(padre_x, 'Graphics', *r))      # curvas con puntos sin valor
    cp = lambda *r: curva_p(nodo_p(op, 'Graphics', *r) or nodo_p(padre_p, 'Graphics', *r))
    mezcla = lambda a, b, k: tuple(x + (y - x) * k for x, y in zip(a, b)) if isinstance(a, tuple) else a + (b - a) * k
    N = {}
    if 'luz' not in sin:
        lx, sx, ax = cx('HdrLighting', 'Light'), cx('Sun', 'Color'), cx('HdrLighting', 'Ambient'); lp, sp, ap = cp('HdrLighting', 'Light'), cp('Sun', 'Color'), cp('HdrLighting', 'Ambient')
        bx, bp = {k: cx('Ambient', k) for k in AMB if nodo_x(padre_x, 'Graphics', 'Ambient', k)}, {k: cp('Ambient', k) for k in AMB}
        S = []; A = []; B = {k: [] for k in bx}; E = []
        for t in HORAS:
            dia = max(0., min(1., (t - .20) / .02, (.80 - t) / .02)) * parte      # de noche la luz es la de la luna: se queda la de la 360
            l3, s3, a3 = en(lx, t), LIN(en(sx, t)), en(ax, t); lP, sP, aP = en(lp, t), LIN(en(sp, t)), en(ap, t); azul = tuple(x * y for x, y in zip(en(AZUL, t) if not lluvia else TONO_LLUVIA, en(FAROLAS, t) if ciudad else (1., 1., 1.)))
            medio = lambda b: sum(Y(LIN(en(b[k], t))) for k in ('Sky', 'North', 'South', 'Ground')) / 4
            sol3, sola, luz3, luza = l3 * Y(s3), a3 * medio(bx), lP * Y(sP), aP * medio(bp)
            f = (sol3 * .6 + sola) / max(luz3 * .6 + luza, 1e-6); fn = sola / max(luza, 1e-6); fa = fn + (f - fn) * dia / max(parte, 1e-6)
            E.append((t, f))
            sol = mezcla(tuple(l3 * x for x in s3), tuple(lP * f * x * (1. if 'alba' in sin else en(ALBA_SOL, t)) for x in sP), dia); S.append((t, sol)); A.append((t, a3))
            ta = min(max(t, .25), .73); ga, w = en(ALBA_CLARIDAD, t) / max(Y(LIN(en(bp['Sky'], ta))), 1e-6), 0. if 'alba' in sin else en(ALBA, t)
            for k in B: B[k].append((t, mezcla(LIN(en(bx[k], t)), tuple((en(SUELO, t) if k in ('Sky', 'Spec') and 'alba' not in sin else 1.) * mezcla(aP * fa * q, ga * z, w) * x / max(a3, 1e-6) for x, q, z in zip(LIN(en(bp[k], t)), azul, tuple(z * u / max(v, 1e-6) for z, u, v in zip(en(ALBA_TONO, t), LIN(en(bp[k], ta)), LIN(en(bp[k], t)))))), parte)))
        m = max(1., *(max(v) for k in B for _, v in B[k])); A = [(t, v * m) for t, v in A]; B = {k: [(t, GAM(x / m for x in v)) for t, v in c] for k, c in B.items()}
        L = [(t, max(en(lx, t), max(v))) for t, v in S]; S = [(t, GAM(x / max(l, 1e-6) for x in v)) for (t, v), (_, l) in zip(S, L)]      # si el color no cabe, sube la intensidad
        N.update({('Sun', 'Color'): S, ('HdrLighting', 'Light'): L, ('HdrLighting', 'Ambient'): A, **{('Ambient', k): c for k, c in B.items()}})
    if 'alba' not in sin:
        x = cx('HdrLighting', 'Cloud'); N['HdrLighting', 'Cloud'] = [(t, mezcla(en(x, t), max(en(x, t), en(ALBA_CIELO, t)), parte)) for t in HORAS]
    # las zonas de cielo mas claro (desierto, Miami, California...) se quemaban por la tarde
    if 'cielo' not in sin: x = N.get(('HdrLighting', 'Cloud')) or cx('HdrLighting', 'Cloud'); z = .78 if 4.9 < en(cx('HdrLighting', 'Cloud'), .70) < 5.1 else 1.; N['HdrLighting', 'Cloud'] = [(t, en(x, t) * en([(.62, 1.), (.68, z), (.76, z), (.82, 1.)], t) * (1 + (en(CLARO, t) - 1) * parte)) for t in HORAS]
    if 'bruma' not in sin:
        x, p = cx('AerialScattering', 'Range'), cp('AerialScattering', 'Range'); N['AerialScattering', 'Range'] = [(t, mezcla(en(x, t), max(en(x, t), en(p, t)), BRUMA * parte)) for t in HORAS]
        for q in ('AerialSky', 'AerialTerrain', 'Fog', 'Cloud'):
            x = N.get(('HdrLighting', q)) or cx('HdrLighting', q); N['HdrLighting', q] = [(t, en(x, t) * (1 + (en(CIELO_NOCHE, t) - 1) * parte)) for t in HORAS]
        if 'luz' not in sin:
            for q, c in (('AerialSky', 'SkyColor'), ('AerialTerrain', 'TerrainColor')):
                xi, xc, pi, pc = N['HdrLighting', q], N.get(('AerialScattering', c)) or cx('AerialScattering', c), cp('HdrLighting', q), cp('AerialScattering', c); r = []
                for t in HORAS:
                    u = en(BRUMA_DIA, t) * parte; r.append((t, mezcla(tuple(en(xi, t) * x for x in LIN(en(xc, t))), tuple(en(pi, t) * en(E, t) * x for x in LIN(en(pc, t))), u)))
                N['HdrLighting', q] = [(t, max(max(v), 1e-4)) for t, v in r]; N['AerialScattering', c] = [(t, GAM(x / max(max(v), 1e-4) for x in v)) for t, v in r]
        x = cx('Fog', 'MaxIntensity'); N['Fog', 'MaxIntensity'] = [(t, en(x, t) * (1 + (NIEBLA - 1) * parte)) for t in HORAS]
    if 'brillo' not in sin:
        for k in ('IntensityV2', 'LuminanceThresholdV2', 'Sharpness'):
            x, p = cx('Bloom', k), cp('Bloom', k); N['Bloom', k] = [(t, mezcla(en(x, t), en(p, t), parte)) for t in HORAS]
    if 'alba' not in sin:
        for q in CON_ANTES:
            try: x = N.get(q) or cx(*q)
            except Exception: continue
            N[q] = [(t, mezcla(en(x, t), en(x, en(ANTES, t)), parte)) for t in HORAS]
    if 'luz' not in sin and parte > .5:      # la fecha: decide de donde viene el sol a cada hora
        d = {}
        for o in (padre_p, op):
            q = nodo_p(o, 'Graphics', 'DateAndPosition')
            if q: d.update({k: struct.unpack('<i', v)[0] for k, v in q[1] if k in (h32('Day'), h32('Month'))})
        F = tuple((k,) + dec(struct.pack('<f', d[h32(k)]), 1) for k in ('Day', 'Month')); g = nodo_x(ex, 'Graphics'); q = nodo_x(g, 'DateAndPosition') or ('DateAndPosition', [], [])
        q = (q[0], list(F) + [a for a in q[1] if a[0] not in ('Day', 'Month')], q[2]); g = (g[0], g[1], [q] + [h for h in g[2] if h[0] != q[0]]); ex = (ex[0], ex[1], [g if h[0] == 'Graphics' else h for h in ex[2]])
    for r, c in N.items(): ex = pon(ex, ('Graphics',) + r, claves(simplifica(c, 18)))
    return ex, N


def biblioteca(b, parte=1., sin=(), reposo=0, cielos_pc=()):
    B = Biblio(b); F = B.fichas(); P = fichas(Fcb(open(PC, 'rb').read())); X = B.elem(F[PADRE_X])[0]; r = {}
    for k, p in ZONAS.items():
        if k not in F: print('no esta %08x' % k); continue
        r[k], _ = ambiente(B.elem(F[k])[0], X, P[p], P[PADRE_P], parte, sin, k in CIUDADES, k == LLUVIA)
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
    for k, t in (BUEN_TIEMPO if 'despejado' not in sin and parte > .5 else {}).items():
        e = B.elem(F[k])[0]; m = dict(zip(('Morning', 'Noon', 'Evening'), t)); A = []
        for a, n, v in e[1]:
            q = m.get(a.split('_')[0]) if isinstance(v, str) and '_' in a else None; A.append((a, n, 'graphics\\sky\\%s_%s.xbt' % (q, v.split('_')[-1].split('.')[0]) if q else v))
        r[k] = pon((e[0], A, e[2]), ('BlendFactor',), claves(CAMBIOS)) if nodo_x(e, 'BlendFactor') else (e[0], A, e[2])
    if reposo:
        e = B.elem(F[0x7b2a1])[0]; r[0x7b2a1] = (e[0], [(a, *dec(struct.pack('<f', reposo), 1)) if a == 'CameraDemoModeTimer' else (a, t, v) for a, t, v in e[1]], e[2])
    return B.cambia(r), len(r)


# ---- cielo: panoramas de 1024 x 256 en YCoCg-R (Y en 8 bits; Cg en el alfa y Co en el rojo de un DXT5 de 512 x 128). a: manana, b: mediodia, c: tarde (la noche se queda)
CIELOS = [(c, h) for c in ('0-mission\\medium', '1_cirrus\\cirrus', '2_low\\low', '3_medium\\medium', '4_high\\high', '5_cover\\cover') for h in 'abcd']      # la noche (d) va igual, pero tiene que ir: si no, el juego deja puesta la foto de la manana
NUBES = (0x0785f28a, 0x0785f2dc, 0x07861956, 0x0785f2a7, 0x07863ac4, 0x0786dc2a, 0x07875034, 0x0785f8ba)      # ProtoCloudSet: que panoramas lleva cada ambiente
# PC lleva un solo cielo de buen tiempo, azul claro con nubes blancas; la 360 pone en media America uno gris y tapado. Con los panoramas que ya trae: que foto va en cada parte del dia
AZULES = ('1_cirrus\\cirrus_a', '2_low\\low_b', '1_cirrus\\cirrus_c')
BUEN_TIEMPO = {**{k: AZULES for k in (0x0785f28a, 0x0785f2dc, 0x07863ac4, 0x07875034)}, 0x07861956: (None, AZULES[1], None), 0x0786dc2a: (None, AZULES[1], None)}
CAMBIOS = [(0., 0.), (.165, 0.), (.20, 1.), (.25, 1.), (.25, 0.), (.317, 0.), (.371, 1.), (.5, 1.), (.5, 0.), (.65, 0.), (.70, 1.), (.75, 1.), (.75, 0.), (.80, 0.), (.833, 1.), (1., 1.)]
GRADO = {k: (1., (1., 1., 1.), 1.) for k in 'abcd'}      # cuanto color, tono y claridad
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
    os.makedirs(d + q, exist_ok=True); r = {} if 'cielo' in sin or 'panorama' in sin else cielos(op.get('--cielos', o), parte)
    b = lee(o + q + 'global_db.fat', R2); n, k = biblioteca(b, parte, sin, float(op.get('--reposo', 0)), r)
    cambia(o + q + 'global_db.fat', d + q + 'global_db.fat', {R2: n}, comprime=comprime); assert lee(d + q + 'global_db.fat', R2) == n
    print(k, 'fichas cambiadas;', len(b), '->', len(n), 'bytes')
    if r:
        from nombres import clave
        r = {'%016X' % clave(v.replace(v.split('\\')[-1], 'pc_' + v.split('\\')[-1])): x for v, x in r.items()}
        cambia(o + q + 'global.fat', d + q + 'global.fat', r, anade=True, comprime=comprime, comprime_mas=True); assert all(lee(d + q + 'global.fat', k) == v for k, v in r.items()); print(len(r), 'archivos de cielo')


if __name__ == '__main__': main()
