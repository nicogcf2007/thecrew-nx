"""Permiso de cuatro nucleos para el acceso directo que Sphaira crea de sdmc:/switch/thecrew/thecrew.nro.
   acceso_directo.py [D:]          escribe atmosphere/contents/ID/exefs/main.npdm (los mismos bytes que escribiria el programa)
   acceso_directo.py --quita [D:]  lo borra (y sus carpetas, si quedan vacias)"""
import hashlib, os, re, struct, sys
a = [x for x in sys.argv[1:] if not x.startswith('--')]; D = (a[0] if a else 'D:') + '/atmosphere/contents'
R = 'sdmc:/switch/thecrew/thecrew.nro'; h, = struct.unpack('<Q', hashlib.sha256((R + R).encode()).digest()[:8])
ID = 0x05 << 56 | h & 0x00FFFFFFFFFFF000; P = f'{D}/{ID:016X}/exefs'; f = P + '/main.npdm'
if not os.path.isdir(D): sys.exit(f'no existe {D}: tarjeta sin conectar')
if '--quita' in sys.argv:
    if not os.path.isfile(f): sys.exit('no estaba')
    os.remove(f)
    for d in (P, os.path.dirname(P)):
        if not os.listdir(d): os.rmdir(d)
    sys.exit(print('quitado', f))
t = open(os.path.dirname(os.path.abspath(__file__)) + '/../fh1sdk/src/core/forwarder_npdm.inc').read()
b = bytearray(int(x, 16) for x in re.findall(r'0x([0-9A-Fa-f]{2})\b', t[t.index('kForwarderNpdm['):]))
aci, acid = (int(re.search(n + r' = (0x[0-9A-Fa-f]+)', t).group(1), 16) for n in ('kForwarderNpdmAci0', 'kForwarderNpdmAcid'))
for o in (aci + 0x10, acid + 0x210, acid + 0x218): struct.pack_into('<Q', b, o, ID)
v = open((a[0] if a else 'D:') + '/atmosphere/package3', 'rb').read(64); ams, = struct.unpack_from('<I', v, 0x38)  # 0x010B0200: 1.11.2
if ams >> 8 >= 0x010800:  # RexSwitchEnsureForwarderNpdm: force_debug, del bit 18 al 19
    for o in range(0, len(b) - 3, 4):
        if b[o:o + 4] == b'\xff\xff\x04\x00': b[o + 2] = 8
os.makedirs(P, exist_ok=True); open(f, 'wb').write(b); assert open(f, 'rb').read() == b
print(f'{f}: {len(b)} bytes; Atmosphere {ams >> 24}.{ams >> 16 & 255}.{ams >> 8 & 255}')
