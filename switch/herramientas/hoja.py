"""Hoja con las últimas N fotos swap*.bin de una carpeta. Uso: hoja.py CARPETA SALIDA.png [N]"""
from pathlib import Path; RAIZ = Path(__file__).resolve().parents[2].as_posix()
import sys, os, glob
sys.path.insert(0, RAIZ + '/herramientas'); import ve
from PIL import Image, ImageDraw
n = int(sys.argv[3]) if len(sys.argv) > 3 else 9
F = sorted((f for f in glob.glob(sys.argv[1] + '/swap*.bin') if 'ramp' not in f), key=os.path.getmtime)[-n:]
H = Image.new('RGB', (3 * 480, (len(F) + 2) // 3 * 270))
for i, f in enumerate(F):
    try: im = ve.lee(f)[0].convert('RGB').resize((480, 270))
    except Exception as e: print(f, e); continue
    ImageDraw.Draw(im).text((6, 4), os.path.basename(f), fill=(255, 255, 0)); H.paste(im, (i % 3 * 480, i // 3 * 270))
H.save(sys.argv[2]); print(len(F), 'fotos')
