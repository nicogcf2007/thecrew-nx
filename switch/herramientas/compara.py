"""Compara dos pruebas de fotograma.exe: la imagen final y todas las copias. Uso: compara.py CARPETA_A CARPETA_B [diferencia.png]"""
from pathlib import Path; RAIZ = Path(__file__).resolve().parents[2].as_posix()
import sys, os, struct, numpy as np
sys.path.insert(0, RAIZ + '/herramientas'); import ve
from PIL import Image
a, b = sys.argv[1:3]
def im(p): return np.asarray(ve.lee(p)[0]).astype(int)
x, y = im(a + '/front.bin'), im(b + '/front.bin'); d = np.abs(x - y).max(-1)
print(f'final: iguales {np.mean(d == 0) * 100:.2f} %, dif > 2: {np.mean(d > 2) * 100:.3f} %, > 8: {np.mean(d > 8) * 100:.3f} %, max {d.max()}, media {d.mean():.4f}')
R = []
for n in sorted(os.listdir(a + '/resolved')):
    if not os.path.exists(f'{b}/resolved/{n}'): print('falta', n); continue
    p, q = open(f'{a}/resolved/{n}', 'rb').read(), open(f'{b}/resolved/{n}', 'rb').read()
    if p == q: R.append((0, n)); continue
    if len(p) != len(q): print('otro tamano', n); continue
    u, v = im(f'{a}/resolved/{n}'), im(f'{b}/resolved/{n}'); e = np.abs(u - v).max(-1); R.append((np.mean(e > 8) * 100, n, f'max {e.max()} media {e.mean():.3f}'))
print(sum(r[0] == 0 for r in R), 'de', len(R), 'copias sin diferencias visibles'); [print('  ', f'{r[0]:.2f} % > 8', *r[1:]) for r in sorted(R, reverse=True)[:8] if r[0]]
if len(sys.argv) > 3:
    Image.fromarray(np.concatenate([x, y, np.repeat(np.clip(d * 8, 0, 255)[..., None], 3, -1)], 1).astype(np.uint8)).resize((x.shape[1] * 3 // 2, x.shape[0] // 2)).save(sys.argv[3])
