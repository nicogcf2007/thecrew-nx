"""Consulta la imagen: python -I ppc.py f DIR... | x DIR... | v DIR N
f: desensambla la funcion que contiene DIR; x: quien la llama o apunta; v: N palabras"""
import struct, sys, bisect, os
from capstone import Cs, CS_ARCH_PPC, CS_MODE_64, CS_MODE_BIG_ENDIAN
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "juego", "disco2", "juego.bin")
d = open(R, "rb").read(); B = 0x82000000
fs = [(a, (c >> 8 & 0x3FFFFF) * 4) for a, c in struct.iter_unpack(">II", d[0x203400:0x203400 + 0xAE3D8]) if a]
fs.sort(); ini = [f[0] for f in fs]
def func(a):
    i = bisect.bisect_right(ini, a) - 1
    return fs[i] if i >= 0 and a < sum(fs[i]) else None
u = lambda a: struct.unpack_from(">I", d, a - B)[0]
def txt(a):
    if not B + 0x600 <= a < B + len(d): return ""
    s = d[a - B:a - B + 90].split(b"\0")[0]
    return ' "' + s.decode() + '"' if len(s) > 3 and all(32 <= c < 127 for c in s) else ""
cs = Cs(CS_ARCH_PPC, CS_MODE_64 | CS_MODE_BIG_ENDIAN)
def dis(a, z):
    hi = {}
    for p in range(a, z, 4):
        w = u(p); i = next(cs.disasm(d[p - B:p - B + 4], p), None); n = ""
        op, rt, ra, im = w >> 26, w >> 21 & 31, w >> 16 & 31, w & 0xFFFF; s = im - 65536 if im & 32768 else im
        if op == 15 and ra == 0: hi[rt] = im << 16
        elif ra in hi and op in (14, 32, 34, 36, 38, 40, 44, 48, 50):
            t = hi[ra] + s & 0xFFFFFFFF; n = " ; %08X%s" % (t, txt(t))
            if op == 14: hi[rt] = t
            elif op in (32, 34, 40): hi.pop(rt, None)
        print("%08X %s%s" % (p, (i.mnemonic + " " + i.op_str) if i else ".long %08X" % w, n))
if __name__ == "__main__":
    m, ar = sys.argv[1], [int(x, 16) for x in sys.argv[2:]]
    if m == "f":
        for a in ar:
            f = func(a) or (a, 64); print("== func %08X tam %X" % f); dis(f[0], sum(f))
    elif m == "v":
        for i in range(ar[1]): t = u(ar[0] + i * 4); print("%08X: %08X%s" % (ar[0] + i * 4, t, txt(t)))
    else:
        import numpy as np
        for T in ar:
            w = np.frombuffer(d, ">u4").astype(np.int64)
            for i in np.nonzero(w == T)[0]: print("%08X dato -> %08X" % (B + i * 4, T))
            k = np.arange(0x2C0000 // 4, 0x1A19400 // 4); c = w[k]; g = c & 0x3FFFFFC; g = np.where(g & 0x2000000, g - 0x4000000, g)
            for i in k[((c >> 26) == 18) & (B + k * 4 + g == T)]:
                f = func(B + int(i) * 4); print("%08X %s %08X en func %08X" % (B + i * 4, "bl" if w[i] & 1 else "b", T, f[0] if f else 0))
            s = c & 0xFFFF; s = np.where(s & 0x8000, s - 65536, s); lo = T & 0xFFFF; ha = (T + 0x8000 >> 16) & 0xFFFF
            cand = k[(s & 0xFFFF == lo) & np.isin(c >> 26, [14, 32, 34, 36, 38, 40, 44])]
            for i in cand:
                r = w[i] >> 16 & 31
                for j in range(int(i) - 1, int(i) - 40, -1):
                    if w[j] >> 26 == 15 and (w[j] >> 21 & 31) == r:
                        if w[j] >> 16 & 31 == 0 and w[j] & 0xFFFF == ha:
                            f = func(B + int(i) * 4); print("%08X ref(op%d) %08X en func %08X" % (B + i * 4, w[i] >> 26, T, f[0] if f else 0))
                        break
