"""Convierte los .bin de fotograma.exe (u32 ancho, alto, DkImageFormat, filas) en PNG.
   ve.py CARPETA SALIDA.png [ancho_celda] [DIR ...]   hoja con todas (o las DIR) las copias
   ve.py ARCHIVO.bin SALIDA.png                       una imagen a su tamano"""
import sys, os, struct, numpy as np
from PIL import Image, ImageDraw
def lee(p):
    d = open(p, 'rb').read(); w, h, f = struct.unpack_from('<3I', d); t = d[12:]
    n = len(t) // (w * h)
    if f == 28: a = np.frombuffer(t, np.uint8).reshape(h, w, 4)[..., :3] / 255.
    elif f == 52:
        v = np.frombuffer(t, np.uint32).reshape(h, w); a = np.stack([(v >> (10 * i)) & 1023 for i in range(3)], -1) / 1023.
    elif f == 32: a = np.nan_to_num(np.frombuffer(t, np.float16).reshape(h, w, 4)[..., :3].astype(np.float32))
    elif f == 35: a = np.frombuffer(t, np.uint16).reshape(h, w, 4)[..., :3] / 65535.
    elif f == 10:
        a = np.nan_to_num(np.frombuffer(t, np.float32).reshape(h, w)); m = np.percentile(a, 98) or 1; a = np.repeat((a / m)[..., None], 3, -1)
    elif f == 44:
        v = np.frombuffer(t, np.uint32).reshape(h, w); z = (v & 0xFFFFFF) / 16777215.; lo, hi = np.percentile(z, 2), np.percentile(z, 98)
        a = np.stack([(z - lo) / max(hi - lo, 1e-9)] * 2 + [(v >> 24) / 32.], -1)
    elif n == 4: a = np.frombuffer(t, np.uint8).reshape(h, w, 4)[..., :3] / 255.
    elif n == 2: b = np.frombuffer(t, np.uint8).reshape(h, w, 2) / 255.; a = np.dstack([b, b[..., :1] * 0])
    elif n == 1: a = np.repeat(np.frombuffer(t, np.uint8).reshape(h, w, 1) / 255., 3, -1)
    else: raise SystemExit(f'{p}: formato {f}, {n} bytes por texel')
    return Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8)), f
if __name__ == '__main__':
    e, s = sys.argv[1:3]
    if os.path.isfile(e): lee(e)[0].save(s); raise SystemExit
    c = int(sys.argv[3]) if len(sys.argv) > 3 else 300; q = sys.argv[4:]
    n = [x for x in sorted(os.listdir(e)) if x.endswith('.bin') and (not q or x[:-4] in q)]
    k = max(1, 1500 // c); H = int(c * .6) + 14; m = Image.new('RGB', (k * c, H * -(-len(n) // k)), (40, 0, 40)); d = ImageDraw.Draw(m)
    for i, x in enumerate(n):
        im, f = lee(os.path.join(e, x)); t = f'{x[:-4]} {im.width}x{im.height} f{f}'; im.thumbnail((c - 4, H - 16)); X, Y = i % k * c, i // k * H
        m.paste(im, (X, Y + 13)); d.text((X, Y), t, fill=(255, 255, 0))
    m.save(s)
