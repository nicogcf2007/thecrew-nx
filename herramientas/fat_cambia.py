"""Cambia archivos dentro de un par .fat/.dat (Dunia FAT2 v5) sin tocar el original: rehace el .dat con los nuevos en
su sitio, sin comprimir, y corrige el indice (sin comprimir: esquema 0 y tamano 0, como los que trae el juego). Los originales del proyecto son enlaces duros compartidos: NUNCA escribir encima de ellos.
  python fat_cambia.py ORIGEN.fat DESTINO.fat CARPETA... [--anade]    (en CARPETA, los nuevos con su nombre: HASH16.bin; con --anade pueden no estar en el original)
Desde otro guion: from fat_cambia import cambia"""
import os, shutil, struct, sys
def indice(fat):
    b = open(fat, 'rb').read(); assert b[:4] == b'2TAF' and struct.unpack_from('<I', b, 4)[0] == 5, 'no es FAT2 v5'
    n = struct.unpack_from('<I', b, 12)[0]; r = {}
    for k in range(n):
        o = 16 + 24 * k; e = struct.unpack_from('<6I', b, o)
        r[f'{e[3]:08X}{e[2]:08X}'] = (o, e[0] & 3, e[0] >> 2, e[4] & 0x3FFFFFFF, e[5] << 2 | e[4] >> 30)  # sitio, esquema, tam, comprimido, posicion
    return b, r
def cambia(origen, destino, nuevos, anade=False, comprime=None, comprime_mas=False):
    """nuevos: {'HASH16': bytes}. Rutas al .fat; el .dat va al lado. Con anade=True, los que no esten se ponen al final (el indice va ordenado por hash).
    Con comprime=lzo1x.comprime, los que iban comprimidos (esquema 1) lo siguen estando: el juego lee los otros a trocitos.
    Con comprime_mas=True tambien se comprimen los que se anaden."""
    a, d = origen[:-4] + '.dat', destino[:-4] + '.dat'
    assert not (os.path.exists(d) and os.path.samefile(a, d)), 'el destino es el original'
    b, idx = indice(origen); b = bytearray(b); t = d + '.tmp'; p = fin = 0; nuevos = {h.upper(): x for h, x in nuevos.items()}
    mas = sorted(set(nuevos) - set(idx)); assert anade or not mas, mas
    with open(a, 'rb') as g, open(t, 'wb') as f:
        # El juego calcula las posiciones sumando tamanos: los archivos van pegados y en el orden original
        for h, (o, _, _, n, pos) in sorted(idx.items(), key=lambda q: (q[1][4], q[1][3])):
            assert pos == fin, f'hueco antes de {h}: {fin} {pos}'
            fin = pos + n; e = struct.unpack_from('<6I', b, o); g.seek(pos); x = nuevos.get(h); w0 = e[0]
            if x is None: x = g.read(n)
            elif comprime and e[0] & 3 == 1: w0 = len(x) << 2 | 1; x = comprime(x)
            else: w0 = 0
            f.write(x); struct.pack_into('<6I', b, o, w0, e[1], e[2], e[3], (p & 3) << 30 | len(x), p >> 2); p += len(x)
        assert fin == os.path.getsize(a), 'sobra algo al final del .dat'
        for h in mas: x = nuevos[h]; w0 = len(x) << 2 | 1 if comprime and comprime_mas else 0; x = comprime(x) if w0 else x; f.write(x); b += struct.pack('<6I', w0, 0, int(h[8:], 16), int(h[:8], 16), (p & 3) << 30 | len(x), p >> 2); p += len(x)
    if mas:
        q = 16 + 24 * len(idx); t2 = sorted((b[i:i + 24] for i in range(16, len(b), 24)), key=lambda e: struct.unpack_from('<2I', e, 8)[::-1]); b[16:] = b''.join(t2); struct.pack_into('<I', b, 12, len(t2))
    os.replace(t, d); open(destino + '.tmp', 'wb').write(b); os.replace(destino + '.tmp', destino)
if __name__ == '__main__':
    a = [x for x in sys.argv[1:] if x != '--anade']; n = {f[:16]: open(os.path.join(c, f), 'rb').read() for c in a[2:] for f in os.listdir(c) if f.endswith('.bin')}
    cambia(a[0], a[1], n, anade='--anade' in sys.argv); print(len(n), 'cambiados en', a[1])
