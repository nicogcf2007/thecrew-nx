"""Desensambla acciones AVM1 de un GFX dentro de un contenedor nbCF: python -I avm1.py ARCHIVO PATRON [CONTEXTO]"""
import re, struct, sys
d = open(sys.argv[1], "rb").read(); g = d.index(b"GFX"); n = struct.unpack_from("<I", d, g + 4)[0]; d = d[g:g + n]
N = {0x06:"play",0x07:"stop",0x0B:"sub",0x0C:"mul",0x0D:"div",0x0E:"==",0x0F:"<",0x10:"and",0x11:"or",0x12:"not",0x17:"pop",0x1C:"getvar",0x1D:"setvar",0x26:"trace",0x3C:"defvar",0x3D:"call",0x3E:"return",0x40:"new",0x41:"defvar0",0x42:"array",0x43:"object",0x47:"add2",0x48:"<2",0x49:"==2",0x4C:"dup",0x4E:"getmember",0x4F:"setmember",0x50:"inc",0x51:"dec",0x52:"callmethod",0x66:"===",0x67:">"}
sal = []
def acc(b, p, z, cp):
    while p < z:
        a = b[p]; q = p + 1; x = b""
        if a & 0x80:
            if q + 2 > z: return
            l = struct.unpack_from("<H", b, q)[0]; q += 2; x = b[q:q + l]; q += l
        t = N.get(a, "op%02X" % a)
        try:
            if a == 0x88: cp = [s.decode("latin-1") for s in x[2:].split(b"\0")[:-1]]; t = "pool %d" % len(cp)
            elif a == 0x96:
                r, i = [], 0
                while i < len(x):
                    k = x[i]; i += 1
                    if k == 0: e = x.index(b"\0", i); r.append(repr(x[i:e].decode("latin-1"))); i = e + 1
                    elif k == 1: r.append("%g" % struct.unpack_from("<f", x, i)); i += 4
                    elif k in (2, 3): r.append(("null", "undef")[k - 2])
                    elif k == 4: r.append("reg%d" % x[i]); i += 1
                    elif k == 5: r.append(str(bool(x[i]))); i += 1
                    elif k == 6: r.append("%g" % struct.unpack("<d", x[i + 4:i + 8] + x[i:i + 4])); i += 8
                    elif k == 7: r.append(str(struct.unpack_from("<i", x, i)[0])); i += 4
                    elif k == 8: r.append(repr(cp[x[i]])); i += 1
                    elif k == 9: r.append(repr(cp[struct.unpack_from("<H", x, i)[0]])); i += 2
                    else: break
                t = "push " + ", ".join(r)
            elif a == 0x9B: t = "FUNCION " + x.split(b"\0")[0].decode("latin-1")
            elif a == 0x8E: t = "FUNCION2 " + x.split(b"\0")[0].decode("latin-1")
            elif a in (0x99, 0x9D): t = ("salta", "si")[a == 0x9D] + " -> %X" % (q + struct.unpack("<h", x)[0])
            elif a == 0x81: t = "gotoFrame %d" % struct.unpack("<H", x)
            elif a == 0x8C: t = "gotoLabel " + x[:-1].decode("latin-1")
            elif a == 0x87: t = "reg%d=" % x[0]
            elif a == 0x83: t = "url " + x.replace(b"\0", b" ").decode("latin-1")
        except (IndexError, ValueError, struct.error): t += " ?"
        sal.append("%06X %s" % (p, t)); p = q
def tags(p, z, donde):
    fr = 0
    while p + 2 <= z:
        h = struct.unpack_from("<H", d, p)[0]; p += 2; c, l = h >> 6, h & 63
        if l == 63: l = struct.unpack_from("<I", d, p)[0]; p += 4
        e = p + l
        if e > z: return
        if c == 1: fr += 1
        elif c == 43: sal.append("## etiqueta %s frame %d %s" % (donde, fr, d[p:e].split(b"\0")[0].decode("latin-1")))
        elif c == 39: tags(p + 4, e, "sprite%d" % struct.unpack_from("<H", d, p)[0])
        elif c == 12: sal.append("## %s frame %d" % (donde, fr)); acc(d, p, e, [])
        elif c == 59: sal.append("## init sprite%d" % struct.unpack_from("<H", d, p)[0]); acc(d, p + 2, e, [])
        elif c in (26, 70) and l > 8 and b"\x96" in d[p:e]: 
            i = d.find(b"\x88", p, e)
            if i >= 0: sal.append("## evento en %s frame %d" % (donde, fr)); acc(d, i, e, [])
        p = e
nb = d[8] >> 3; tags(8 + (5 + 4 * nb + 7) // 8 + 4, len(d), "raiz")
k = int(sys.argv[3]) if len(sys.argv) > 3 else 12; ult = -1
for i, s in enumerate(sal):
    if re.search(sys.argv[2], s):
        a = max(ult + 1, i - k)
        if a > ult + 1: print("...")
        print("\n".join(x[:150] for x in sal[a:i + k + 1])) if i + k > ult else None
        ult = max(ult, i + k)
print("acciones", len(sal))
