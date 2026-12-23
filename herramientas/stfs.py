"""Paquetes STFS de solo lectura dentro de las ISO, sin copiar el paquete.
  python -I stfs.py lista | python -I stfs.py extrae DESTINO nombre [nombre...]   (nombre sin ruta, p. ej. global_db.fat)
Las ISO: "juego/The Crew (Disc 1).iso" y "juego/The Crew (Disc 2).iso"."""
import os, runpy, struct, sys
ISO = "juego/The Crew (Disc %d).iso"
X = runpy.run_path(os.path.join(os.path.dirname(os.path.abspath(__file__)), "xiso.py"))
def paquetes():
    """[(disco, posicion, nombre)] de los 5 paquetes instalables, buscados en el indice de cada disco"""
    r = []
    for d in (1, 2):
        f, base, sector, tam = X["abrir"](ISO % d)
        r += sorted((d, o, n.split("/")[-1]) for n, o, t in X["recorrer"](f, base, sector, tam)
                    if n.startswith("Content/0000000000000000/555308CB/00000002/"))
    return r
P = paquetes()
B = 4096
def pos(n):
    r, b = n, 170
    for _ in range(3):
        r += (n + b) // b
        if n < b: break
        b *= 170
    return 0xB000 + r * B
def leer(f, o, ini, tam):
    n = ini
    while tam:
        k = min(170 - n % 170, (tam + B - 1) // B)     # tramo contiguo entre tablas hash
        f.seek(o + pos(n)); d = f.read(min(k * B, tam))
        if not d: raise SystemExit("lectura cortada")
        yield d; tam -= len(d); n += k
def tabla(f, o):
    f.seek(o + 0x379); v = f.read(0x24); assert v[2] & 1, "no es de solo lectura"
    nb, ini = struct.unpack_from("<H", v, 3)[0], int.from_bytes(v[5:8], "little")
    t = b"".join(leer(f, o, ini, nb * B)); E = [t[i:i + 64] for i in range(0, len(t), 64)]
    def ruta(e):
        p = struct.unpack_from(">H", e, 0x32)[0]; n = e[:e[0x28] & 63].decode("latin-1")
        assert n not in ("", ".", "..") and not set(n) & set('/\\:'), n
        return n if p == 0xFFFF else ruta(E[p]) + "/" + n
    for e in E:
        if e[0x28] & 63 and not e[0x28] & 0x80:
            assert e[0x28] & 0x40, "archivo fragmentado"
            yield ruta(e), int.from_bytes(e[0x2F:0x32], "little"), struct.unpack_from(">I", e, 0x34)[0]
for d, o, _ in P if __name__ == "__main__" else ():
    f = open(ISO % d, "rb")
    for r, i, t in tabla(f, o):
        if sys.argv[1] == "lista": print(f"{t:>11} D{d} {r}")
        elif r.split("/")[-1] in sys.argv[3:]:
            s = os.path.join(sys.argv[2], r.split("/")[-1])
            with open(s, "wb") as g:
                for b in leer(f, o, i, t): g.write(b)
            print(t, r)
