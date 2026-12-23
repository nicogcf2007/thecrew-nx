"""Resume rex_profile.log: CPU por hilo y funciones mas usadas. Uso: perfil.py REGISTRO [ELF] [desde] [hasta] (numero de informe)"""
import re, sys, subprocess, bisect, collections
f = sys.argv[1]; elf = sys.argv[2] if len(sys.argv) > 2 else None; d = int(sys.argv[3]) if len(sys.argv) > 3 else 9; h = int(sys.argv[4]) if len(sys.argv) > 4 else 17
L = open(f, encoding='utf8', errors='replace').read().split('\n==== ')[1:]; print(len(L), 'informes')
S = []
if elf:
    o = subprocess.run(['C:/devkitPro/devkitA64/bin/aarch64-none-elf-nm', '-C', '--defined-only', elf], capture_output=True, text=True, errors='replace').stdout
    for x in o.splitlines():
        p = x.split(' ', 2)
        if len(p) == 3 and p[1] in 'tTwW': S.append((int(p[0], 16), p[2]))
    S.sort(); A = [s[0] for s in S]
def nom(a):
    i = bisect.bisect_right(A, a) - 1 if S else -1; return S[i][1][:90] if i >= 0 else hex(a)
cpu = collections.defaultdict(list); pcs = collections.defaultdict(collections.Counter); esp = collections.defaultdict(list); tot = []
for b in L[d:h]:
    m = re.search(r'game ([\d.]+) fps \| CPU total (\d+)%', b); tot.append((m.group(1), m.group(2)))
    for t in re.split(r'\n-- thread ', b)[1:]:
        m = re.match(r'(\d+) "([^"]*)": CPU ([\d.]+)%.*?priority (0x\w+)', t)
        if not m: continue
        n = m.group(2) + ' ' + m.group(1) + ' ' + m.group(4); cpu[n].append(float(m.group(3)))
        w = re.search(r'(\d+) samples, (\d+)% waiting', t); esp[n].append(int(w.group(2)) if w else 0)
        for a, k in re.findall(r'pc image\+0x([0-9a-f]+) x(\d+)', t): pcs[n][nom(int(a, 16))] += int(k)
print('fps/CPU', *('/'.join(x) for x in tot)); N = max(1, len(tot))
for n, v in sorted(cpu.items(), key=lambda x: -sum(x[1]))[:16]: print(f'{sum(v)/N:6.1f}%  espera {sum(esp[n])/len(esp[n]):3.0f}%  {n}')
for n, v in sorted(cpu.items(), key=lambda x: -sum(x[1]))[:7]:
    c = pcs[n]; T = sum(c.values()) or 1; print(f'\n== {n}: {T} muestras'); [print(f'  {100*k/T:5.1f}%  {x}') for x, k in c.most_common(16)]
G = collections.Counter(); H = collections.defaultdict(collections.Counter)
for n, v in cpu.items():
    c = pcs[n]; T = sum(c.values())
    for x, k in c.items(): G[x] += k / T * sum(v) / N; H[x][n.split(' (')[0]] += k / T * sum(v) / N
print('\n== todas las hebras, % de un nucleo'); [print(f'{k:6.2f}%  {x}   <- {", ".join(f"{a} {b:.1f}" for a, b in H[x].most_common(3))}') for x, k in G.most_common(int(sys.argv[5]) if len(sys.argv) > 5 else 45)]
j = sum(k for x, k in G.items() if x.startswith(('sub_', '__imp__sub_', '__save', '__rest'))); print(f'codigo del juego {j:.0f}%, resto {sum(G.values())-j:.0f}%')
