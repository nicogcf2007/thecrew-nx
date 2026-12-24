"""Dibuja el icono de la aplicacion (256x256): una carretera al atardecer. Es un dibujo propio, sin nada del juego.
Uso: python switch/herramientas/icono.py  -> switch/app/icono.jpg"""
from pathlib import Path
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont
N, S = 256, 4
W = N * S
im = Image.new('RGB', (W, W)); d = ImageDraw.Draw(im)
H = int(W * .56)                                   # horizonte
def mezcla(a, b, t): return tuple(round(x + (y - x) * t) for x, y in zip(a, b))
for y in range(H): d.line([(0, y), (W, y)], fill=mezcla((12, 18, 34), (26, 120, 170), (y / H) ** 1.6))
sol = Image.new('RGB', (W, W)); ds = ImageDraw.Draw(sol)
ds.ellipse([W * .5 - W * .17, H - W * .17, W * .5 + W * .17, H + W * .17], fill=(120, 215, 255))
im = Image.composite(sol, im, sol.convert('L').point(lambda v: 255 if v else 0))
b = sol.filter(ImageFilter.GaussianBlur(W * .06))

im = ImageChops.add(im, Image.eval(b, lambda v: int(v * .55))); d = ImageDraw.Draw(im)
alt = [.10, .16, .13, .22, .17, .28, .19, .12, .0, .0, .11, .20, .31, .24, .15, .21, .12, .09]   # ciudad
for i, a in enumerate(alt):
    x = i * W / len(alt); d.rectangle([x, H - a * W * .8, x + W / len(alt) + 1, H], fill=(10, 14, 24))
d.rectangle([0, H, W, W], fill=(16, 19, 26))
d.polygon([(W * .47, H), (W * .53, H), (W * 1.02, W), (W * -.02, W)], fill=(38, 42, 52))
for lado in (-1, 1):
    d.polygon([(W * (.5 + lado * .028), H), (W * (.5 + lado * .031), H), (W * (.5 + lado * .50), W), (W * (.5 + lado * .45), W)], fill=(235, 240, 245))
for a, c in ((.05, .12), (.2, .34), (.48, .72)):   # linea central
    y0, y1 = H + (W - H) * a, H + (W - H) * c; g0, g1 = W * .003 + W * .022 * a, W * .003 + W * .022 * c
    d.polygon([(W / 2 - g0, y0), (W / 2 + g0, y0), (W / 2 + g1, y1), (W / 2 - g1, y1)], fill=(250, 200, 60))
def letra(t):
    for f in ('C:/Windows/Fonts/ariblk.ttf', 'DejaVuSans-Bold.ttf'):
        try: return ImageFont.truetype(f, t)
        except OSError: pass
    return ImageFont.load_default(t)
capa = Image.new('L', (W, W)); dc = ImageDraw.Draw(capa)
dc.text((W / 2, W * .845), 'THE CREW', font=letra(int(W * .148)), fill=255, anchor='mm')
capa = capa.transform((W, W), Image.AFFINE, (1, .18, -W * .152, 0, 1, 0), Image.BICUBIC)          # inclinada
som = capa.filter(ImageFilter.GaussianBlur(W * .012)).point(lambda v: min(255, v * 2))
im.paste((8, 10, 16), (0, 0, W, W), som); im.paste((255, 255, 255), (0, 0, W, W), capa)
s = Path(__file__).resolve().parents[1] / 'app' / 'icono.jpg'
im.resize((N, N), Image.LANCZOS).save(s, quality=92, subsampling=0, progressive=False); print(s, s.stat().st_size)
