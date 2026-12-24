"""Junta el perfil que escribe la version medidora (compila.ps1 perfil, app/src/perfil.cpp) para compilar la rapida (compila.ps1 lto).
  python perfil_junta.py perfil/crew_1.stream [crew_2.stream ...] [--elf out/nx-perfil/thecrew] [--carpeta switch/perfil]
Todos los .stream tienen que ser de la MISMA version medidora: con --elf se comprueba que ninguno sea anterior a ella.
gcov-tool merge-stream SUMA a los .gcda que ya haya, asi que la carpeta tiene que estar vacia. Despues se rellena el resumen de cada
.gcda (la escritura por trozos lo deja a cero y GCC creeria que todo se usa mucho): sesiones y la cuenta mas alta.
De banjo-nx, sa2-nx y sasrt-nx (tools/pgo_merge.py y tools/pgo_summary.py, GPL-3.0)."""
import argparse, os, struct, subprocess, sys, time
from pathlib import Path

import numpy as np

HERRAMIENTA = 'C:/devkitPro/devkitA64/bin/aarch64-none-elf-gcov-tool.exe'
RESUMEN, CUENTAS, MARCA = 0xA1000000, 0x01A10000, 0x67636461


def registros(d):
    if len(d) < 16 or struct.unpack_from('<I', d, 0)[0] != MARCA: raise ValueError('no es un .gcda')
    p = 16
    while p + 8 <= len(d):
        t, n = struct.unpack_from('<Ii', d, p)
        if n < 0: n = 0  # cuentas todas a cero: su numero en negativo y sin datos
        yield t, p + 8, n
        p += 8 + n


def main():
    a = argparse.ArgumentParser()
    a.add_argument('stream', nargs='+')
    a.add_argument('--elf')
    a.add_argument('--carpeta', default=str(Path(__file__).resolve().parents[1] / 'perfil'))
    a = a.parse_args()
    c = Path(a.carpeta)
    c.mkdir(exist_ok=True)
    if any(c.glob('*.gcda')): sys.exit(f'{c} ya tiene .gcda: apartalos antes, se sumarian')
    for s in a.stream:
        t = os.path.getmtime(s)
        print(s, time.strftime('%Y-%m-%d %H:%M', time.localtime(t)), os.path.getsize(s) >> 20, 'MB')
        if a.elf and t < os.path.getmtime(a.elf): sys.exit('es anterior a la version medidora')
    for s in a.stream:
        if subprocess.run([HERRAMIENTA, 'merge-stream', s]).returncode: sys.exit('gcov-tool ha fallado con ' + s)
    f = sorted(c.glob('*.gcda'))
    if not f: sys.exit(f'no hay .gcda en {c}: el .stream nombra otra carpeta (la del PC que compilo la medidora)')
    tope = 0
    for x in f:
        d = x.read_bytes()
        for t, p, n in registros(d):
            if t == CUENTAS and n >= 8: tope = max(tope, int(np.frombuffer(d, '<u8', n // 8, p).max()))
    puestos = 0
    for x in f:
        d = bytearray(x.read_bytes())
        for t, p, n in registros(d):
            if t == RESUMEN and n >= 8:
                struct.pack_into('<II', d, p, len(a.stream), min(tope, 0xFFFFFFFF))
                puestos += 1
                break
        x.write_bytes(d)
    print(f'{len(f)} .gcda, {puestos} resumenes puestos, cuenta mas alta {tope}')


if __name__ == '__main__': main()
