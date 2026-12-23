"""Resume las medidas del motor en un registro. Uso: vivo.py [registro] [n]"""
from pathlib import Path; RAIZ = Path(__file__).resolve().parents[2].as_posix()
import re, sys
f = sys.argv[1] if len(sys.argv) > 1 else RAIZ + '/pruebas/51-sin-imagen/registro.log'; n = int(sys.argv[2]) if len(sys.argv) > 2 else 8
t = open(f, encoding='utf8', errors='replace').read()
def q(p): return re.findall(p, t)
A = q(r'\] last \d+ s: ([\d.]+) swap.*?, (\d+) draws per frame \((\d+) rejected.*?GPU ([\d.]+) ms.*?([\d.]+) MB uploaded')
B = q(r'changing data next to the store: per frame ([\d.]+) MB \((\d+) ranges\), ([\d.]+) without room(?:; (\d+) lookups in buffers handed out in pieces; (\d+) reused copies checked, (\d+) old)?')
C = q(r'per draw on the ring: setup ([\d.]+) us, textures ([\d.]+), state ([\d.]+), vertices ([\d.]+), indices ([\d.]+), constants and draw ([\d.]+)')
D = q(r'geometry across frames: .*?([\d.]+) MB hashed, .*?([\d.]+) changes, ([\d.]+) to.*?(\d+) MB of \d+ used, (\d+) known')
E = q(r'the ring waited for the GPU ([\d.]+) ms')
print('FPS dibujos rechazos GPUms MBsubidos | MBcambiantes trozos sin_sitio por_final miradas viejas | us: ajuste texturas estado vertices indices resto | MBhuella cambios volatiles MBalmacen rangos | espera')
m = min(len(A), len(C), len(D), len(E))
for i in range(-min(n, m), 0): print(*A[i], '|', *(B[i] if len(B) >= -i else ('-',)), '|', *C[i], '|', *D[i], '|', E[i])
