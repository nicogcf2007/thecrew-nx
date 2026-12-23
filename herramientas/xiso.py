"""Lector minimo de XDVDFS (ISO de Xbox 360).

  python -I xiso.py lista   ISO
  python -I xiso.py extrae  ISO DESTINO [PREFIJO]
"""
import os
import struct
import sys

SEC = 2048
MAGIC = b"MICROSOFT*XBOX*MEDIA"
BASES = (0, 0xFD90000, 0x2080000, 0x18300000)
RESERVADOS = {"con", "prn", "aux", "nul"}


def abrir(ruta):
    f = open(ruta, "rb")
    for base in BASES:
        f.seek(base + 32 * SEC)
        d = f.read(SEC)
        if d[:20] == MAGIC and d[-20:] == MAGIC:
            sector, tam = struct.unpack_from("<II", d, 20)
            return f, base, sector, tam
    raise SystemExit("No es XDVDFS: no aparece la firma")


def recorrer(f, base, sector, tam, ruta="", visto=None):
    visto = visto if visto is not None else set()
    if tam == 0 or sector in visto:
        return
    visto.add(sector)
    f.seek(base + sector * SEC)
    tabla = f.read(tam)
    pila, hechos = [0], set()
    while pila:
        o = pila.pop()
        if o in hechos or o + 14 > len(tabla):
            continue
        hechos.add(o)
        izq, der, s, t, attr, n = struct.unpack_from("<HHIIBB", tabla, o)
        if izq == 0xFFFF:
            continue
        nombre = tabla[o + 14:o + 14 + n].decode("latin-1")
        # Los nombres vienen de un archivo no fiable: nada de salir del destino.
        if (not nombre or nombre in (".", "..") or any(c in nombre for c in '/\\:')
                or nombre.split(".")[0].lower() in RESERVADOS):
            raise SystemExit(f"Nombre no valido en la ISO: {nombre!r}")
        completo = ruta + nombre
        if attr & 0x10:
            yield from recorrer(f, base, s, t, completo + "/", visto)
        else:
            yield completo, base + s * SEC, t
        if izq:
            pila.append(izq * 4)
        if der:
            pila.append(der * 4)


def main():
    orden, iso = sys.argv[1:3]
    f, base, sector, tam = abrir(iso)
    fin = os.path.getsize(iso)
    archivos = sorted(recorrer(f, base, sector, tam))
    cortados = [a for a in archivos if a[1] + a[2] > fin]
    print(f"base=0x{base:X} archivos={len(archivos)} "
          f"bytes={sum(a[2] for a in archivos)} fuera_de_la_ISO={len(cortados)}")
    if orden == "lista":
        for n, o, t in archivos:
            print(f"{t:>12} {o:>12X} {n}")
        return
    destino = sys.argv[3]
    prefijo = sys.argv[4].lower() if len(sys.argv) > 4 else ""
    for n, o, t in archivos:
        if not n.lower().startswith(prefijo):
            continue
        sal = os.path.join(destino, *n.split("/"))
        os.makedirs(os.path.dirname(sal), exist_ok=True)
        f.seek(o)
        with open(sal, "wb") as g:
            while t:
                b = f.read(min(t, 1 << 22))
                if not b:
                    raise SystemExit(f"Lectura cortada en {n}")
                g.write(b)
                t -= len(b)


if __name__ == "__main__":
    main()
