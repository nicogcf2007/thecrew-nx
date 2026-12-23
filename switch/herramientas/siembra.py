"""Mete en un volcado FH1FRM01 datos que solo vivian en la GPU. siembra.py ENTRADA SALIDA DIRECCION_HEX BYTES VALOR32_HEX (big endian, repetido)"""
import sys, struct
e, s, a, n, v = sys.argv[1:]; a, n, v = int(a, 16), int(n), struct.pack('>I', int(v, 16)); d = bytearray(open(e, 'rb').read()); p = 16
def u():
    global p; p += 4; return struct.unpack_from('<I', d, p - 4)[0]
p += 4 * u() if 0 else 0
k = u(); p += 4 * k
for _ in range(u()):
    u(); k = u(); p += 4 * k
k = u(); p += 4 * k
c = p; nb = u()
for _ in range(nb):
    b, k = u() & 0x1FFFFFFF, u()
    if b < a + n and a < b + k: print('ya hay bloque %08X %X' % (b, k), bytes(d[p + max(0, a - b):p + max(0, a - b) + 16]).hex())
    p += k
d[p:p] = struct.pack('<2I', a, n) + v * (n // 4); struct.pack_into('<I', d, c, nb + 1); open(s, 'wb').write(d); print(nb + 1, 'bloques')
