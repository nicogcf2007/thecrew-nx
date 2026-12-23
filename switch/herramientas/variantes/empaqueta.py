"""Une los shaders ya compilados (out/dksh/CLAVE.dksh) en un shadercache_dksh.bin para la consola.
   Uso: empaqueta.py SALIDA CABECERA LISTA [grupos] [extra.bin ...]
     CABECERA: una cache que la consola acepta (de ella salen los 16 primeros bytes: formato, motor y opciones de uam)
     LISTA:    lista de variantes.exe (CLAVE etapa grupo HASH); grupos: cuales entran (por defecto 0,1,2)
     extra:    caches del mismo formato cuyas entradas tambien entran (las de la consola, sin repetir clave)
   Las entradas van ordenadas por clave (CacheDkshFija busca por mitades)."""
from pathlib import Path; RAIZ = Path(__file__).resolve().parents[3].as_posix()
import concurrent.futures as cf
import os, struct, sys, xxhash

S = RAIZ + '/switch'
D = S + '/out/dksh'
MAX = 65536


def xx(d):
    return xxhash.xxh3_64_intdigest(d)


def lee(ruta):
    """{clave: (entrada, variante, datos)} de una cache en disco, comprobada."""
    b = open(ruta, 'rb').read()
    assert b[:4] == b'NFDK', ruta
    n, = struct.unpack_from('<I', b, 16)
    assert xx(b[32:]) == struct.unpack_from('<Q', b, 24)[0], f'{ruta}: suma mala'
    p, r = 32 + 24 * n, {}
    for i in range(n):
        k, e, v, t, _ = struct.unpack_from('<QIIII', b, 32 + 24 * i)
        r[k] = (e, v, b[p:p + t])
        p = (p + t + 3) & ~3
    assert p == len(b) or p == ((len(b) + 3) & ~3), f'{ruta}: sobran bytes'
    return b[:16], r


def uno(k):
    try:
        with open(f'{D}/{k}.dksh', 'rb') as f:
            return f.read()
    except FileNotFoundError:
        return None


def main():
    salida, cab, lista = sys.argv[1:4]
    grupos = {int(x) for x in (sys.argv[4] if len(sys.argv) > 4 else '0,1,2').split(',')}
    cabecera, _ = lee(cab)
    todo, faltan, claves = {}, 0, []
    for linea in open(lista):
        k, etapa, grupo, h = linea.split()
        if int(grupo) not in grupos:
            continue
        claves.append(k)
    # miles de archivos pequenos: el antivirus mira cada uno al abrirlo, asi que de 16 en 16
    with cf.ThreadPoolExecutor(16) as g:
        for k, d in zip(claves, g.map(uno, claves, chunksize=64)):
            if d is None:
                faltan += 1
            else:
                todo[int(k, 16)] = (0, 0, d)
    de_lista = len(todo)
    for extra in sys.argv[5:]:
        c, r = lee(extra)
        assert c == cabecera, f'{extra}: otra cabecera'
        for k, v in r.items():
            todo.setdefault(k, v)
    malos = [k for k, v in todo.items() if v[2][:4] != b'DKSH']
    assert not malos, f'{len(malos)} no son DKSH'
    assert len(todo) <= MAX, f'{len(todo)} pasan de {MAX}'
    orden = sorted(todo)
    q = bytearray()
    for k in orden:
        e, v, d = todo[k]
        q += struct.pack('<QIIII', k, e, v, len(d), 0)
    for k in orden:
        d = todo[k][2]
        q += d + b'\0' * (-len(d) % 4)
    tmp = salida + '.tmp'
    open(tmp, 'wb').write(cabecera + struct.pack('<II', len(orden), 0) + struct.pack('<Q', xx(bytes(q))) + q)
    c, r = lee(tmp)
    assert c == cabecera and list(r) == orden and all(r[k][2] == todo[k][2] for k in orden)
    os.replace(tmp, salida)
    print(f'{salida}: {len(orden)} shaders ({de_lista} de la lista, {len(orden) - de_lista} de otras caches), '
          f'{(len(q) + 32) / 1048576:.1f} MB; faltan {faltan}')


main()
