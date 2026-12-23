"""Une caches de variantes de la capa del PC (fh1_dksh.bin, clave = huella del GLSL). Uso: une.py SALIDA ENTRADA [ENTRADA ...]"""
import sys, struct, xxhash
T = {}; cab = None
for f in sys.argv[2:]:
    e = open(f, 'rb').read(); assert e[:4] == b'NFDK', f; cab = cab or e[:16]; n, = struct.unpack_from('<I', e, 16); p = 32 + 24 * n; a = len(T)
    for i in range(n):
        k, x, y, l, _ = struct.unpack_from('<QIIII', e, 32 + 24 * i); T.setdefault((k, x, y), e[p:p + l]); p = (p + l + 3) & ~3
    print(f, n, 'entradas,', len(T) - a, 'nuevas')
q = b''.join(struct.pack('<QIIII', *c, len(d), 0) for c, d in T.items()) + b''.join(d + b'\0' * (-len(d) % 4) for d in T.values())
open(sys.argv[1], 'wb').write(cab + struct.pack('<II', len(T), 0) + struct.pack('<Q', xxhash.xxh3_64_intdigest(q)) + q); print(len(T), 'en total')
