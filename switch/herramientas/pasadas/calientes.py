"""Separa las funciones que se usan al jugar (unas 10.000 de 138.000) en archivos propios, thecrew_hot.N.cpp, para compilarlas con
perfil y optimizacion al enlazar sin rehacer el resto. Va la ultima: el perfil reconoce cada funcion por su archivo y su linea.
Uso: calientes.py elige GENERATED-OPT SALIDA.txt ORDEN.ld [ELF.nmc:CAPTURA.bin ...]   las de orden.ld, las vistas en capturas de la
                                                                      consola y las pequenas a las que llaman (para meterlas dentro)
     calientes.py aplica GENERATED-OPT LISTA.txt [ARCHIVOS]"""
import bisect, collections, glob, os, re, struct, sys

FUNC = re.compile(r'^DEFINE_REX_FUNC\((\w+)\) \{')
LLAMA = re.compile(r'(?<![\w>.])(\w+)\(ctx, base\)')
PEQUE = 45


def limpia(n):
    return n[7:] if n.startswith('__imp__') and not n.startswith('__imp____imp__') and n[7:].startswith(('sub_', '__')) else n


def trozos(f):
    """(nombre o None, lineas) seguidos"""
    s = open(f, encoding='utf-8', errors='replace', newline='').read().replace('\r', '').split('\n')
    i = 0; fuera = []
    while i < len(s):
        m = FUNC.match(s[i])
        if m:
            if fuera:
                yield None, fuera
                fuera = []
            z = i + 1
            while s[z] != '}':
                z += 1
            yield m[1], s[i:z + 1]
            i = z + 1
            continue
        fuera.append(s[i]); i += 1
    if fuera:
        yield None, fuera


def archivos(g):
    return sorted(glob.glob(g + '/thecrew_recomp.*.cpp'), key=lambda x: int(x.split('.')[-2]))


def muestras(par):
    nmc, cap = par.split('::'); S = []
    for l in open(nmc, errors='replace'):
        p = l.rstrip('\n').split(' ', 2)
        if len(p) == 3 and p[1] in 'tTwW':
            S.append((int(p[0], 16), p[2].split('(')[0]))
    S.sort(); A = [x[0] for x in S]; W = collections.Counter()
    b = open(cap, 'rb').read(); n = struct.unpack_from('<4I', b)[2]
    for i in range(n):
        x = struct.unpack_from('<28I', b, 16 + i * 112)
        if x[2] >= A[0]:
            W[limpia(S[bisect.bisect_right(A, x[2]) - 1][1])] += 1
    return W


def elige(g, sal, orden, pares):
    H = {limpia(m[1]) for m in re.finditer(r'\.text\.(\S+?)\)', open(orden).read())}; n0 = len(H)
    for p in pares:
        H |= set(muestras(p))
    tam = {}; hijas = {}
    for f in archivos(g):
        for n, l in trozos(f):
            if n:
                tam[n] = len(l)
                if n in H:
                    hijas[n] = {limpia(x) for x in LLAMA.findall('\n'.join(l))}
    H &= set(tam); n1 = len(H)
    H |= {c for n in H for c in hijas.get(n, ()) if tam.get(c, 999) <= PEQUE}
    open(sal, 'w', newline='\n').write('\n'.join(sorted(H)) + '\n')
    print(n0, 'en orden.ld;', n1, 'con las de la consola;', len(H), 'con las pequenas que llaman;', sum(tam[n] for n in H), 'lineas de', sum(tam.values()))


def aplica(g, lista, cuantos):
    H = set(open(lista).read().split()); D = {}; C = []; total = 0; otras = []  # declaraciones que otras pasadas ponen al principio
    if glob.glob(g + '/thecrew_hot.*.cpp'):
        sys.exit('ya estaba aplicada')
    for f in archivos(g):
        R = []; toca = False
        for l in open(re.sub(r'thecrew_recomp\.(\d+)\.cpp$', r'thecrew_funcs.\1.h', f), encoding='utf-8'):
            m = re.match(r'^DECLARE_REX_FUNC\((\w+)\);', l)
            if m:
                D.setdefault(m[1], l.strip())
        for n, l in trozos(f):
            if n in H:
                C.append((n, l)); total += len(l); toca = True
            else:
                R += l
                if not n:
                    otras += [x for x in l if x.strip() and 'thecrew_funcs.' not in x and not x.startswith('//')]
        if toca:
            open(f, 'w', encoding='utf-8', newline='\n').write('\n'.join(R))
    usa = set()
    for n, l in C:
        usa.add(n); usa |= {limpia(x) for x in re.findall(r'\b(?:__imp__)*(?:sub_[0-9A-F]{8}|arreglo_\w+|__(?:save|rest)\w+|[A-Z]\w+|_\w+)\b', '\n'.join(l))}
    dec = [D[n] for n in sorted(D) if n in usa or limpia(n) in usa]
    open(g + '/thecrew_hot.h', 'w', encoding='utf-8', newline='\n').write('#pragma once\n\n#include "thecrew_pch.h"\n\n' + '\n'.join(dec) + '\n')
    por = total / cuantos; k = 0; van = 0; A = [[]]
    for n, l in C:
        if van >= por * (k + 1) and k + 1 < cuantos:
            k += 1; A.append([])
        A[k] += l + ['']; van += len(l)
    for i, l in enumerate(A):
        t = '\n'.join(l); pon = []
        for x in otras:
            m = re.search(r'(\w+)\(', x)
            if (x.startswith('#include') and 'CREW_' in t) or (m and m[1] + '(' in t):
                pon.append(x)
        open(f'{g}/thecrew_hot.{i}.cpp', 'w', encoding='utf-8', newline='\n').write('#include "thecrew_hot.h"\n' + '\n'.join(pon) + '\n' + t)
    s = open(g + '/sources.cmake', encoding='utf-8').read()
    if 'GENERATED_HOT' not in s:
        s += '\n# calientes.py: las funciones que se usan al jugar\nfile(GLOB GENERATED_HOT ${CMAKE_CURRENT_LIST_DIR}/thecrew_hot.*.cpp)\n'
        open(g + '/sources.cmake', 'w', encoding='utf-8', newline='\n').write(s)
    print(len(C), 'funciones,', total, 'lineas, en', len(A), 'archivos;', len(dec), 'declaraciones')


if __name__ == '__main__':
    if sys.argv[1] == 'elige':
        elige(sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5:])
    else:
        aplica(sys.argv[2], sys.argv[3], int(sys.argv[4]) if len(sys.argv) > 4 else 48)
