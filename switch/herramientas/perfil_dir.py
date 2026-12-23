"""Direcciones mas muestreadas dentro de una funcion. Uso: perfil_dir.py REGISTRO ELF FUNCION [desde] [hasta]: agrupa de 64 en 64 bytes"""
import re, sys, subprocess, collections
f, elf, fn = sys.argv[1:4]; d = int(sys.argv[4]) if len(sys.argv) > 4 else 0; h = int(sys.argv[5]) if len(sys.argv) > 5 else 10**6
o = subprocess.run(['C:/devkitPro/devkitA64/bin/aarch64-none-elf-nm', '-S', '--defined-only', elf], capture_output=True, text=True, errors='replace').stdout
S = [x.split() for x in o.splitlines()]; S = [(int(x[0], 16), int(x[1], 16), x[3]) for x in S if len(x) == 4 and fn in x[3]]; print([(hex(a), b, n) for a, b, n in S])
C = collections.Counter()
for b in open(f, encoding='utf8', errors='replace').read().split('\n==== ')[1:][d:h]:
    for a, k in re.findall(r'pc image\+0x([0-9a-f]+) x(\d+)', b):
        a = int(a, 16)
        if any(s <= a < s + z for s, z, _ in S): C[a] += int(k)
T = sum(C.values()); print(T, 'muestras'); G = collections.Counter()
for a, k in C.items(): G[a & ~63] += k
for a, k in sorted(G.items()): 
    if k * 200 >= T: print(f'{a:x} {100*k/T:5.1f}%')
print('sueltas:', ' '.join(f'{a:x}:{100*k/T:.1f}' for a, k in C.most_common(24)))
