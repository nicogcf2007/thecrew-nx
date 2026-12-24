"""Botones de estilo Nintendo Switch para los iconos XBT del mando de Xbox 360 (gui.fat/gui.dat de The Crew).

Uso (desde la raiz del proyecto):
  python -X utf8 herramientas/botones_nintendo.py                # escribe switch/out/botones/xbt/HASH16.bin
  python -X utf8 herramientas/botones_nintendo.py --prueba       # solo comprueba codificar/decodificar
  python -X utf8 herramientas/botones_nintendo.py --ext CARPETA --out CARPETA

Cada textura es un XBT (Xbox 360): cabecera de 0x5C bytes y, a partir de ahi, bloques DXT5 en mosaico
(tiled) con el orden de bytes 8in16. El guion lee el nivel base, dibuja el boton nuevo y lo vuelve a
codificar con la misma longitud, la misma cabecera y el mismo mosaico. Los dibujos son propios (Pillow).

Los nombres son los del juego (x360_A, x360_LB...) segun las cadenas de las peliculas GFX; los hashes se
identificaron por su aspecto (el hash de ruta no se ha podido calcular), por eso la tabla dice 'visual'.
"""
import argparse
import io
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXT_DEF = os.path.join(RAIZ, 'juego', 'ext', 'gui')
OUT_DEF = os.path.join(RAIZ, 'switch', 'out', 'botones', 'xbt')
CABECERA = 0x5C          # donde empiezan los bloques de la textura (despues del descriptor D3D)
FORMATO_DXT5 = 20
FORMATO_DXT1 = 18
COLOR_TEXTO = (255, 255, 255, 255)
COLOR_CUERPO = (33, 36, 33, 255)   # gris muy oscuro, casi negro (valores exactos en RGB565)

# hash16 (nombre del fichero dentro de gui.fat), nombre del juego (hipotesis), tipo de dibujo, parametros
TABLA = [
    # cara: A/B/X/Y de Xbox (colores) -> letra Nintendo de esa posicion
    ('CD4E439E042B136D', 'x360_A', 'cara', 'B'), ('E354A4C090934004', 'x360_B', 'cara', 'A'), ('92436D02A8C0744F', 'x360_B', 'cara', 'A'),
    ('D650414B0B359D1A', 'x360_X', 'cara', 'Y'), ('56919E5649F9D1B5', 'x360_X', 'cara', 'Y'),
    ('5D4EF9F9C9458E40', 'x360_Y', 'cara', 'X'), ('63957BDDD25F0CAB', 'x360_Y', 'cara', 'X'),
    # hombro y gatillo
    ('61DD8E3B1AE80BD7', 'x360_LB', 'hombro', 'L'), ('24E6646B2236883D', 'x360_LB', 'hombro', 'L'),
    ('895D6FD7A7DEFA38', 'x360_RB', 'hombro', 'R'), ('44EAD7B79499F1AB', 'x360_RB', 'hombro', 'R'),
    ('90074FDAB746338C', 'x360_LT', 'gatillo', 'ZL'), ('B7590B1E28352224', 'x360_LT', 'gatillo', 'ZL'),
    ('CF0A61461BAD54AE', 'x360_RT', 'gatillo', 'ZR'), ('D755B8C29E9A5BB2', 'x360_RT', 'gatillo', 'ZR'),
    # palanca (con y sin muesca) y su version clic
    ('8382E9213862D4A0', 'x360_LS', 'palanca', 'L'), ('89E7AC2F542A679B', 'x360_LS', 'palanca', 'L'),
    ('24CE2309F1EB3319', 'x360_RS', 'palanca', 'R'), ('E9EB1FF3E2851E0D', 'x360_RS', 'palanca', 'R'),
    ('1E2DA5E1842B437E', 'x360_LS_Clic', 'palanca_clic', 'L'), ('B9616FC94DA2A4C7', 'x360_RS_Clic', 'palanca_clic', 'R'),
    # inicio / atras (circulo con texto y pastilla de flechas)
    ('D404C5C52701DA17', 'x360_start', 'mas', 'circulo'), ('0535B2E9B759B982', 'x360_back', 'menos', 'circulo'),
    ('D5874EB001A1BDBF', 'x360_Menu', 'mas', 'pastilla'), ('9A2ED1E8204CAE6D', 'x360_View', 'menos', 'pastilla'),
]


def fuente(tam):
    for ruta in ('C:/Windows/Fonts/segoeuib.ttf', 'C:/Windows/Fonts/arialbd.ttf', 'DejaVuSans-Bold.ttf'):
        try:
            return ImageFont.truetype(ruta, tam)
        except OSError:
            pass
    return ImageFont.load_default(size=tam)


# ---------------------------------------------------------------- lectura de la textura
def info(b):
    f = struct.unpack_from('>6I', b, 0x44)
    return dict(
        tiled=(f[0] >> 31) & 1, pitch=((f[0] >> 22) & 0x1FF) << 5, fmt=f[1] & 0x3F, endian=(f[1] >> 6) & 3,
        w=(f[2] & 0x1FFF) + 1, h=((f[2] >> 13) & 0x1FFF) + 1, mmax=(f[4] >> 6) & 0xF)


def desp_mosaico(x, y, pitch, l2):
    """Direccion de un bloque en una textura en mosaico de 32x32 bloques (GetTiledOffset2D)."""
    pitch = (pitch + 31) & ~31
    macro = ((x >> 5) + (y >> 5) * (pitch >> 5)) << (l2 + 7)
    micro = ((x & 7) + ((y & 0xE) << 2)) << l2
    off = macro + ((micro & ~0xF) << 1) + (micro & 0xF) + ((y & 1) << 4)
    a = (off & ~0x1FF) << 3
    b = (y & 16) << 7
    c = (off & 0x1C0) << 2
    e = ((((y & 8) >> 2) + (x >> 3)) & 3) << 6
    return a + b + c + e + (off & 0x3F)


def swap16(a):
    """Intercambia los bytes de cada palabra de 16 bits (orden 8in16 del Xenos)."""
    a = a.copy()
    flat = a.reshape(-1)
    n = len(flat) & ~1
    flat[:n] = flat[:n].reshape(-1, 2)[:, ::-1].reshape(-1)
    return a


def bloques_base(b, d):
    """Bloques lineales (by, bx, 16 o 8) del nivel base, sin el orden de bytes aplicado."""
    bb = 16 if d['fmt'] == FORMATO_DXT5 else 8
    bx, by = (d['w'] + 3) // 4, (d['h'] + 3) // 4
    pitch_b = max(d['pitch'] // 4, 1)
    datos = np.frombuffer(b, np.uint8)
    out = np.zeros((by, bx, bb), np.uint8)
    for y in range(by):
        for x in range(bx):
            o = CABECERA + desp_mosaico(x, y, pitch_b, 4 if bb == 16 else 3)
            out[y, x] = datos[o:o + bb]
    return out


def decodifica(b):
    """Imagen RGBA del nivel base. Usa el decodificador DXT de Pillow (DDS en memoria)."""
    d = info(b)
    if d['fmt'] not in (FORMATO_DXT5, FORMATO_DXT1):
        raise ValueError('formato no soportado: %d' % d['fmt'])
    bl = bloques_base(b, d)
    if d['endian'] == 1:
        bl = swap16(bl)
    return _png_dxt(bl, d)


def _png_dxt(bl, d):
    raw = np.ascontiguousarray(bl).tobytes()
    cabecera = bytearray(128)
    cabecera[0:4] = b'DDS '
    struct.pack_into('<I', cabecera, 4, 124)
    struct.pack_into('<I', cabecera, 8, 0x0A1007)
    struct.pack_into('<II', cabecera, 12, bl.shape[0] * 4, bl.shape[1] * 4)
    struct.pack_into('<I', cabecera, 20, len(raw))
    struct.pack_into('<I', cabecera, 28, 1)
    struct.pack_into('<I', cabecera, 76, 32)
    struct.pack_into('<I', cabecera, 80, 4)
    cabecera[84:88] = b'DXT5' if d['fmt'] == FORMATO_DXT5 else b'DXT1'
    struct.pack_into('<I', cabecera, 108, 0x1000)
    im = Image.open(io.BytesIO(bytes(cabecera) + raw))
    im.load()
    return im.convert('RGBA').crop((0, 0, d['w'], d['h']))


# ---------------------------------------------------------------- codificacion DXT (vectorizada)
def _rgb565(c):
    r = np.round(c[:, 0] * 31 / 255).astype(np.uint16)
    g = np.round(c[:, 1] * 63 / 255).astype(np.uint16)
    bb = np.round(c[:, 2] * 31 / 255).astype(np.uint16)
    return (r << 11) | (g << 5) | bb


def _expande565(v):
    r = (v >> 11) & 31
    g = (v >> 5) & 63
    bb = v & 31
    return np.stack([(r << 3) | (r >> 2), (g << 2) | (g >> 4), (bb << 3) | (bb >> 2)], 1).astype(np.float32)


def _color_de(c0, c1, bloques_rgb):
    """Dado un par de extremos (565), devuelve (c0, c1 ya ordenados, indices, error por bloque)."""
    a = _rgb565(c0)
    b = _rgb565(c1)
    sw = a < b
    a, b = np.where(sw, b, a), np.where(sw, a, b)
    a = np.where((a == b) & (a < 0xFFFF), a + 1, a)  # c0 > c1: modo de 4 colores
    e0, e1 = _expande565(a), _expande565(b)
    pal = np.stack([e0, e1, (2 * e0 + e1) / 3, (e0 + 2 * e1) / 3], 1)  # (N,4,3)
    dist = ((bloques_rgb[:, :, None, :] - pal[:, None, :, :]) ** 2).sum(-1)  # (N,16,4)
    idx = dist.argmin(-1)
    err = dist.min(-1).sum(1)
    return a, b, idx, err


def codifica_color(bloques_rgb):
    """BC1 en modo de 4 colores (c0 > c1). bloques_rgb: (N,16,3) float 0..255. Devuelve (N,8) uint8.
    Prueba dos pares de extremos por bloque (luminancia y eje principal) y se queda con el de menor error."""
    n = np.arange(len(bloques_rgb))
    lum = bloques_rgb @ np.array([0.3, 0.59, 0.11], np.float32)
    cand = []
    cand.append((bloques_rgb[n, lum.argmax(1)], bloques_rgb[n, lum.argmin(1)]))
    media = bloques_rgb.mean(1, keepdims=True)
    cen = bloques_rgb - media
    cov = np.einsum('nki,nkj->nij', cen, cen)
    _, vec = np.linalg.eigh(cov)
    eje = vec[:, :, -1]                         # eje principal por bloque (N,3)
    t = np.einsum('nki,ni->nk', cen, eje)
    cand.append((bloques_rgb[n, t.argmax(1)], bloques_rgb[n, t.argmin(1)]))
    mejor = None
    for c_hi, c_lo in cand:
        a, b, idx, err = _color_de(c_hi, c_lo, bloques_rgb)
        if mejor is None:
            mejor = (a, b, idx, err)
        else:
            usa = err < mejor[3]
            mejor = (np.where(usa, a, mejor[0]), np.where(usa, b, mejor[1]),
                     np.where(usa[:, None], idx, mejor[2]), np.where(usa, err, mejor[3]))
    # refinamiento: minimos cuadrados de los dos extremos con las asignaciones actuales (3 vueltas)
    wa = np.array([1, 0, 2 / 3, 1 / 3], np.float32)
    wb = np.array([0, 1, 1 / 3, 2 / 3], np.float32)
    for _ in range(3):
        a_e, b_e, idx_c, err_c = mejor
        al = wa[idx_c]
        be = wb[idx_c]
        saa = (al * al).sum(1)
        sab = (al * be).sum(1)
        sbb = (be * be).sum(1)
        sa = (al[:, :, None] * bloques_rgb).sum(1)
        sb = (be[:, :, None] * bloques_rgb).sum(1)
        det = saa * sbb - sab * sab
        ok = np.abs(det) > 1e-3
        det_s = np.where(ok, det, 1.0)
        a_n = (sbb[:, None] * sa - sab[:, None] * sb) / det_s[:, None]
        b_n = (saa[:, None] * sb - sab[:, None] * sa) / det_s[:, None]
        a_n = np.clip(a_n, 0, 255)
        b_n = np.clip(b_n, 0, 255)
        ca, cb, ci, ce = _color_de(a_n, b_n, bloques_rgb)
        usa = ok & (ce < err_c)
        mejor = (np.where(usa, ca, a_e), np.where(usa, cb, b_e), np.where(usa[:, None], ci, idx_c),
                 np.where(usa, ce, err_c))
    c0, c1, idx, _ = mejor
    idx = idx.astype(np.uint32)
    word = (idx << (2 * np.arange(16, dtype=np.uint32))).sum(1, dtype=np.uint32)
    out = np.zeros((len(bloques_rgb), 8), np.uint8)
    out[:, 0:2] = np.stack([c0 & 0xFF, c0 >> 8], 1)
    out[:, 2:4] = np.stack([c1 & 0xFF, c1 >> 8], 1)
    out[:, 4:8] = np.stack([(word >> (8 * k)) & 0xFF for k in range(4)], 1)
    return out


def codifica_alfa(bloques_a):
    """Bloque de alfa de DXT5 (8 valores, modo a0 > a1). bloques_a: (N,16) float 0..255. Devuelve (N,8) uint8."""
    a0 = bloques_a.max(1)
    a1 = bloques_a.min(1)
    igual = a0 == a1
    a0 = np.where(igual & (a1 < 255), a1 + 1, a0)
    a0 = np.clip(a0, 0, 255).astype(np.float32)
    a1 = np.clip(a1, 0, 255).astype(np.float32)
    pal = np.stack([a0, a1, (6 * a0 + a1) / 7, (5 * a0 + 2 * a1) / 7, (4 * a0 + 3 * a1) / 7,
                    (3 * a0 + 4 * a1) / 7, (2 * a0 + 5 * a1) / 7, (a0 + 6 * a1) / 7], 1)  # (N,8)
    idx = np.abs(bloques_a[:, :, None] - pal[:, None, :]).argmin(-1).astype(np.uint64)  # (N,16)
    bits = (idx << (3 * np.arange(16, dtype=np.uint64))).sum(1, dtype=np.uint64)
    out = np.zeros((len(bloques_a), 8), np.uint8)
    out[:, 0] = a0.astype(np.uint8)
    out[:, 1] = a1.astype(np.uint8)
    for k in range(6):
        out[:, 2 + k] = ((bits >> np.uint64(8 * k)) & np.uint64(0xFF)).astype(np.uint8)
    return out


def a_bloques(rgba):
    """(H,W,4) uint8 -> (N,16,4) float por bloques de 4x4, en orden de fila de bloques."""
    h, w = rgba.shape[:2]
    bh, bw = h // 4, w // 4
    x = rgba.reshape(bh, 4, bw, 4, 4).transpose(0, 2, 1, 3, 4).reshape(bh * bw, 16, 4)
    return x.astype(np.float32)


def codifica_bloques(rgba, fmt):
    """RGBA (multiplo de 4) -> bloques lineales (N, 16 o 8) uint8 en DXT5 o DXT1."""
    bl = a_bloques(rgba)
    color = codifica_color(bl[:, :, :3])
    if fmt == FORMATO_DXT5:
        alfa = codifica_alfa(bl[:, :, 3])
        return np.concatenate([alfa, color], 1)
    return color


def escribe_base(original, rgba, d):
    """Devuelve los bytes nuevos: misma longitud y cabecera; solo cambian los bloques del nivel base."""
    fmt = d['fmt']
    w, h = d['w'], d['h']
    hh, ww = (h + 3) // 4 * 4, (w + 3) // 4 * 4
    lienzo = np.zeros((hh, ww, 4), np.uint8)
    lienzo[:h, :w] = np.asarray(rgba.convert('RGBA'))
    bl = codifica_bloques(lienzo, fmt)
    bx = ww // 4
    by = hh // 4
    bb = bl.shape[1]
    bl = bl.reshape(by, bx, bb)
    if d['endian'] == 1:
        bl = swap16(bl)
    out = bytearray(original)
    pitch_b = max(d['pitch'] // 4, 1)
    l2 = 4 if bb == 16 else 3
    for y in range(by):
        for x in range(bx):
            o = CABECERA + desp_mosaico(x, y, pitch_b, l2)
            out[o:o + bb] = bl[y, x].tobytes()
    return bytes(out)


# ---------------------------------------------------------------- dibujo Nintendo
def _caja_cuerpo(alfa, rgb, sat):
    """Caja del cuerpo: filas opacas oscuras (sin la muesca blanca de arriba) para las palancas."""
    op = alfa > 0.5
    oscuro = op & (rgb.max(-1) < 0.45)
    filas = np.where(oscuro.any(1))[0]
    cols_op = np.where(op.any(0))[0]
    if len(filas) == 0 or len(cols_op) == 0:
        return None
    return filas[0], cols_op[0], filas[-1], cols_op[-1]


def pon_texto(im, xy, texto, fuente_, anchor='mm'):
    """Escribe texto blanco con una mascara: evita el borde oscuro de los textos sobre fondo transparente."""
    mascara = Image.new('L', im.size, 0)
    x0, y0, x1, y1 = fuente_.getbbox(texto)  # la tinta de la letra, centrada (el centro de la fuente cuenta el hueco de arriba)
    ImageDraw.Draw(mascara).text((xy[0] - (x0 + x1) / 2, xy[1] - (y0 + y1) / 2), texto, font=fuente_, fill=255)
    im.paste(COLOR_TEXTO, (0, 0), mascara)


def dibuja(original, tipo, param):
    """Dibuja el boton con el mismo tamano que la textura original. original: PIL RGBA."""
    w, h = original.size
    K = 8
    arr = np.asarray(original).astype(np.float32) / 255
    alfa = arr[..., 3]
    rgb = arr[..., :3]
    op = alfa > 0.5
    ys, xs = np.where(op)
    x0, x1, y0, y1 = int(xs.min()), int(xs.max()), int(ys.min()), int(ys.max())
    im = Image.new('RGBA', (w * K, h * K), (0, 0, 0, 0))
    dr = ImageDraw.Draw(im)
    if tipo == 'palanca' or tipo == 'palanca_clic':
        cb = _caja_cuerpo(alfa, rgb, None)
        if cb is not None:
            y0 = cb[0]  # el cuerpo empieza donde empiezan las filas oscuras (la muesca queda fuera)
    bx0, by0, bx1, by1 = x0 * K, y0 * K, (x1 + 1) * K - 1, (y1 + 1) * K - 1
    bw, bh = bx1 - bx0 + 1, by1 - by0 + 1
    cx, cy = (bx0 + bx1) / 2, (by0 + by1) / 2
    r = min(bw, bh)
    if tipo == 'cara':
        dr.ellipse((bx0, by0, bx1, by1), fill=COLOR_CUERPO)
        f = fuente(int(0.74 * r))
        pon_texto(im, (cx, cy), param, f)
    elif tipo == 'hombro':
        dr.rounded_rectangle((bx0, by0, bx1, by1), radius=0.30 * r, fill=COLOR_CUERPO)
        f = fuente(int(0.74 * bh))
        pon_texto(im, (cx, cy), param, f)
    elif tipo == 'gatillo':
        dr.rounded_rectangle((bx0, by0, bx1, by1), radius=0.32 * r, fill=COLOR_CUERPO)
        f = fuente(int(0.52 * bw))
        while f.getlength(param) > 0.80 * bw and f.size > 4:
            f = fuente(f.size - 1)
        pon_texto(im, (cx, cy), param, f)
    elif tipo in ('palanca', 'palanca_clic'):
        dr.ellipse((bx0, by0, bx1, by1), fill=COLOR_CUERPO)
        clic = tipo == 'palanca_clic'
        f = fuente(int(0.50 * bh if clic else 0.60 * bh))
        pon_texto(im, (cx, cy), param, f)
        if clic:
            m = int(0.10 * bh)
            dr.ellipse((bx0 + m, by0 + m, bx1 - m, by1 - m), outline=(255, 255, 255, 255),
                       width=max(1, int(0.05 * bh)))
    elif tipo in ('mas', 'menos'):
        if param == 'pastilla':
            dr.rounded_rectangle((bx0, by0, bx1, by1), radius=0.30 * r, fill=COLOR_CUERPO)
        else:
            dr.ellipse((bx0, by0, bx1, by1), fill=COLOR_CUERPO)
        L = 0.46 * r
        t = max(2, int(0.13 * r))
        dr.rectangle((cx - L / 2, cy - t / 2, cx + L / 2, cy + t / 2), fill=COLOR_TEXTO)
        if tipo == 'mas':
            dr.rectangle((cx - t / 2, cy - L / 2, cx + t / 2, cy + L / 2), fill=COLOR_TEXTO)
    else:
        raise ValueError(tipo)
    nuevo = im.resize((w, h), Image.LANCZOS)
    if tipo in ('palanca', 'palanca_clic'):
        # la muesca blanca de arriba (si la hay) se conserva tal como estaba
        na = np.asarray(nuevo).astype(np.uint8).copy()
        org = np.asarray(original).astype(np.uint8)
        blanco = (org[..., 3] > 128) & (org[..., :3].min(-1) > 150) & (org[..., :3].max(-1) - org[..., :3].min(-1) < 60)
        arriba = np.zeros_like(blanco)
        arriba[:y0, :] = True
        mascara = blanco & arriba
        na[mascara] = org[mascara]
        nuevo = Image.fromarray(na)
    return nuevo


# ---------------------------------------------------------------- proceso
def procesa(ext, out, prueba):
    ficheros = {f[:16]: f for f in os.listdir(ext)}
    resumen = []
    for h16, nombre, tipo, param in TABLA:
        completo = [k for k in ficheros if k.startswith(h16)]
        if len(completo) != 1:
            resumen.append((h16, nombre, 'NO ENCONTRADO'))
            continue
        clave = completo[0]
        orig = open(os.path.join(ext, ficheros[clave]), 'rb').read()
        d = info(orig)
        if d['fmt'] != FORMATO_DXT5 and d['fmt'] != FORMATO_DXT1:
            resumen.append((clave, nombre, 'formato %d no tratado' % d['fmt']))
            continue
        antes = decodifica(orig)
        nuevo_img = dibuja(antes, tipo, param)
        nuevos = escribe_base(orig, nuevo_img, d)
        assert len(nuevos) == len(orig)
        ver = decodifica(nuevos)
        err = np.abs(np.asarray(ver).astype(float) - np.asarray(nuevo_img).astype(float)).mean()
        ida = decodifica(escribe_base(orig, antes, d))
        err_ida = np.abs(np.asarray(ida).astype(float) - np.asarray(antes).astype(float)).mean()
        if prueba:
            resumen.append((clave, nombre, 'tam %d/%d  ida-vuelta error medio %.2f  (nuevo vs dibujo %.2f)'
                            % (len(nuevos), len(orig), err_ida, err)))
        else:
            os.makedirs(out, exist_ok=True)
            with open(os.path.join(out, clave + '.bin'), 'wb') as f:
                f.write(nuevos)
            resumen.append((clave, nombre, 'escrito tam %d (%dx%d, DXT%d)' % (len(nuevos), d['w'], d['h'],
                                                                           5 if d['fmt'] == 20 else 1)))
    return resumen


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--ext', default=EXT_DEF, help='carpeta con los HASH16.bin extraidos de gui.fat')
    p.add_argument('--out', default=OUT_DEF, help='carpeta de salida para los XBT nuevos')
    p.add_argument('--prueba', action='store_true', help='solo prueba la ida y vuelta, no escribe')
    a = p.parse_args()
    for clave, nombre, estado in procesa(a.ext, a.out, a.prueba):
        print('%s  %-14s %s' % (clave, nombre, estado))


if __name__ == '__main__':
    sys.exit(main())
