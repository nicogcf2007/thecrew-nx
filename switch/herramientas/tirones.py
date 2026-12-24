"""Que hace cada hilo durante los cuadros largos. Uso: tirones.py rex_profile.log ELF [solo_informe]"""
import re, sys, subprocess, bisect
f, elf = sys.argv[1:3]; uno = int(sys.argv[3]) if len(sys.argv) > 3 else None
S = []
for x in subprocess.run(['C:/devkitPro/devkitA64/bin/aarch64-none-elf-nm', '-C', '--defined-only', elf], capture_output=True, text=True, errors='replace').stdout.splitlines():
    p = x.split(' ', 2)
    if len(p) == 3 and p[1] in 'tTwW': S.append((int(p[0], 16), p[2]))
S.sort(); A = [s[0] for s in S]
def nom(a):
    i = bisect.bisect_right(A, a) - 1; return re.sub(r'\(.*', '', S[i][1])[:44] if i >= 0 else hex(a)
L = open(f, encoding='utf8', errors='replace').read().split('\n==== ')[1:]
for n, b in enumerate(L):
    if uno is not None and n != uno: continue
    cab = b.split('\n', 1)[0][:110]
    m = re.search(r'== during the hitches: (.*?) ==\n(.*?)(?=\n==[^=]|\Z)', b, re.S)
    if not m: continue
    print(f'#### {n} {cab}\n     {m.group(1)}')
    for t in re.split(r'(?:^|\n)-- thread ', m.group(2))[1:]:
        c = t.split('\n'); q = re.match(r'"([^"]*)": (\d+) samples.*?(\d+)% waiting', c[0])
        if not q: continue
        if int(q.group(3)) >= 95 and uno is None and not q.group(1).startswith(('Main', 'Render', 'GPU C', 'Loading')): continue
        print(f'  {q.group(1)[:16]:16} {q.group(2):>4} muestras, espera {q.group(3)}%')
        for l in c[1:7]:
            w = re.match(r'\s*([\d.]+)%\s+(pc|stack)(.*)', l)
            if w: print(f'     {w.group(1):>5}% {w.group(2):5}', ' < '.join(nom(int(a, 16)) for a in re.findall(r'\+0x([0-9a-f]+)', w.group(3))[:9]))
