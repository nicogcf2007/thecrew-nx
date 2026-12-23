"""Lee un XEX2: identidad, integridad por bloques e imagen descifrada.
  python -I xex.py info   default.xex
  python -I xex.py bloque default.xex SALIDA   (SALIDA.lzx + parametros, o SALIDA.bin si no usa LZX)
La clave de los XEX de tienda no viene aqui: se pone en la variable XEX2_RETAIL_KEY o en clave-xex.txt, junto a este
archivo (32 cifras hexadecimales). Un XEX ya descifrado no la necesita.
"""
import hashlib, os, struct, sys
from Crypto.Cipher import AES
K = os.path.join(os.path.dirname(os.path.abspath(__file__)), "clave-xex.txt")
CLAVES = {"devkit": bytes(16)}
if t := os.environ.get("XEX2_RETAIL_KEY") or (os.path.exists(K) and open(K).read()): CLAVES["retail"] = bytes.fromhex(t.strip())
u32 = lambda b, o: struct.unpack_from(">I", b, o)[0]
u16 = lambda b, o: struct.unpack_from(">H", b, o)[0]
x = open(sys.argv[2], "rb").read()
assert x[:4] == b"XEX2", "no es XEX2"
datos, seg, n = u32(x, 8), u32(x, 16), u32(x, 20)
h = {u32(x, 24 + 8 * i): u32(x, 28 + 8 * i) for i in range(n)}
print("sha256", hashlib.sha256(x).hexdigest(), "bytes", len(x))
print("flags_modulo %08X  imagen %08X bytes  base %08X  region %08X  entrada %08X" % (
    u32(x, 4), u32(x, seg + 4), u32(x, seg + 0x110), u32(x, seg + 0x178), h.get(0x10100, 0)))
if 0x40006 in h:
    e = h[0x40006]
    print("media_id %08X version %08X base_version %08X title_id %08X disco %d/%d" % (
        *struct.unpack_from(">4I", x, e), x[e + 18], x[e + 19]))
if 0x183FF in h:
    o = h[0x183FF]; print("pe", x[o + 4:o + u32(x, o)].split(b"\0")[0].decode())
if 0x406FF in h:
    o = h[0x406FF]; print("multidisco", x[o + 4:o + u32(x, o)].hex())
if 0x200FF in h:
    o = h[0x200FF]
    print("librerias", " ".join(x[p:p + 8].rstrip(b"\0").decode() for p in range(o + 4, o + u32(x, o), 16)))
ff = h[0x3FF]; tam, cif, com = u32(x, ff), u16(x, ff + 4), u16(x, ff + 6)
print("cifrado", cif, "compresion", com)
def descifra(clave):
    if not cif: return x[datos:]
    k = AES.new(clave, AES.MODE_ECB).decrypt(x[seg + 0x150:seg + 0x160])
    d = x[datos:]; d = d[:len(d) & ~15]
    return AES.new(k, AES.MODE_CBC, bytes(16)).decrypt(d)
for nombre, clave in CLAVES.items():
    d = descifra(clave)
    if com == 2:
        t = u32(d, 0) if False else u32(x, ff + 12)
        if hashlib.sha1(d[:t]).digest() == x[ff + 16:ff + 36]: break
    elif com in (0, 1) and d[:2] == b"MZ": break
else: raise SystemExit("Ninguna clave valida el primer bloque" + ("" if "retail" in CLAVES else ": falta XEX2_RETAIL_KEY"))
print("clave", nombre)
if com == 2:
    ventana, t, dig = u32(x, ff + 8), u32(x, ff + 12), x[ff + 16:ff + 36]
    p, nb, sal = 0, 0, bytearray()
    while t:
        b = d[p:p + t]
        if hashlib.sha1(b).digest() != dig: raise SystemExit(f"SHA-1 incorrecto en el bloque {nb}")
        st, dig2, q = u32(b, 0), b[4:24], 24
        while (c := u16(b, q)):
            sal += b[q + 2:q + 2 + c]; q += 2 + c
        p += t; t, dig = st, dig2; nb += 1
    print("bloques", nb, "SHA-1 correctos; ventana", hex(ventana), "lzx", len(sal))
    if sys.argv[1] == "bloque":
        open(sys.argv[3] + ".lzx", "wb").write(sal)
        print("PARAM", ventana, u32(x, seg + 4))
else:
    sal = bytearray()
    if com == 1:
        p = 0
        for o in range(ff + 8, ff + tam, 8):
            a, z = u32(x, o), u32(x, o + 4); sal += d[p:p + a] + bytes(z); p += a
    else: sal += d
    if sys.argv[1] == "bloque": open(sys.argv[3] + ".bin", "wb").write(sal)
