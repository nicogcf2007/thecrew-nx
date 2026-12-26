"""La foto del panel del jugador. Sin servidores el juego nunca la recibe y deja girando el circulo de carga: aqui es un retrato de Claude al
volante, dibujado por este guion, que ocupa el sitio de una imagen de la version de PlayStation que en la 360 no se usa.
Uso: foto_jugador.py [SALIDA.png]   Desde nintendo.py: foto() -> {HASH16: bytes}"""
import math, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
import botones_nintendo as b

HASH = '9CFAF95023D6E077'  # la misma que en switch/app/src/online.cpp
CREMA, CREMA2, BARRO, SOMBRA, TINTA = (244, 239, 228), (222, 210, 190), (217, 119, 87), (178, 84, 56), (32, 28, 26)


def rayo(d, cx, cy, ang, r0, r1, a0, a1, color):
    """Un brazo del destello: ancho a0 en el centro y a1 en la punta, redondeada"""
    c, s = math.cos(ang), math.sin(ang)
    p = lambda r, a: (cx + r * c - a * s, cy + r * s + a * c)
    d.polygon([p(r0, -a0), p(r1, -a1), p(r1, a1), p(r0, a0)], fill=color)
    x, y = p(r1, 0)
    d.ellipse([x - a1, y - a1, x + a1, y + a1], fill=color)


def dibuja(n=128, k=8):
    N = n * k; u = N / 128
    y, x = np.mgrid[0:N, 0:N] / N
    t = np.clip(((x - .5) ** 2 + (y - .42) ** 2) ** .5 / .75, 0, 1)[..., None]
    im = Image.fromarray((np.array(CREMA) * (1 - t) + np.array(CREMA2) * t).astype('uint8'))
    d = ImageDraw.Draw(im); cx, cy = 64 * u, 57 * u
    largos = (46, 40, 47, 41, 45, 36, 30, 38, 46, 40, 45, 41)
    for paso, color, dx in ((0, SOMBRA, 1.6), (1, BARRO, 0)):
        for i, r in enumerate(largos):
            rayo(d, cx + dx * u, cy + 1.4 * dx * u, math.radians(i * 30 - 84), 0, r * u, 8.2 * u, 4.1 * u, color)
        r = 25 * u; d.ellipse([cx + dx * u - r, cy + 1.4 * dx * u - r, cx + dx * u + r, cy + 1.4 * dx * u + r], fill=color)
    # Ojos y sonrisa
    for s in (-1, 1):
        ex, ey = cx + s * 9.5 * u, cy - 1 * u
        d.ellipse([ex - 4 * u, ey - 6 * u, ex + 4 * u, ey + 6 * u], fill=TINTA)
        d.ellipse([ex - .4 * u, ey - 4.2 * u, ex + 2.4 * u, ey - 1.4 * u], fill=(255, 255, 255))
    d.arc([cx - 8 * u, cy + 1 * u, cx + 8 * u, cy + 14 * u], 25, 155, fill=TINTA, width=int(2.4 * u))
    # El volante, abajo
    vx, vy, R = 64 * u, 131 * u, 36 * u
    d.ellipse([vx - R, vy - R, vx + R, vy + R], outline=TINTA, width=int(8 * u))
    d.ellipse([vx - 10 * u, vy - 24 * u, vx + 10 * u, vy - 4 * u], fill=TINTA)
    d.rectangle([vx - R + 4 * u, vy - 15 * u, vx + R - 4 * u, vy - 9 * u], fill=TINTA)
    for s in (-1, 1):  # las manos: dos puntas del mismo barro
        hx, hy = vx + s * 27 * u, vy - 23 * u
        d.ellipse([hx - 8 * u, hy - 7 * u, hx + 8 * u, hy + 8 * u], fill=SOMBRA)
        d.ellipse([hx - 7 * u, hy - 7 * u, hx + 7 * u, hy + 6.4 * u], fill=BARRO)
    return im.resize((n, n), Image.LANCZOS).convert('RGBA')


def foto(ext=b.EXT_DEF):
    """La imagen en el formato del juego: la cabecera de otra de 128x128 y los pixeles de aqui"""
    for f in sorted(os.listdir(ext)):
        if os.path.getsize(os.path.join(ext, f)) == 16476:
            x = open(os.path.join(ext, f), 'rb').read(); d = b.info(x) if x[:4] == b'\0XBT' else {}
            if d.get('w') == d.get('h') == 128 and d['fmt'] == b.FORMATO_DXT5 and d['mmax'] == 0: break
    else: raise SystemExit('no hay ninguna imagen de 128x128')
    return {HASH: b.escribe_base(x, dibuja(), d)}


if __name__ == '__main__':
    s = sys.argv[1] if len(sys.argv) > 1 else 'foto.png'
    x = foto()[HASH]; dibuja(512, 3).save(s); y = b.decodifica(x)
    (y if isinstance(y, Image.Image) else Image.fromarray(y)).save(s[:-4] + '_juego.png'); print(len(x), 'bytes')
