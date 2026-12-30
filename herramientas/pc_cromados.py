"""Cuanto reflejan las molduras, rejillas, escapes y logotipos de los coches (materiales ITCarPatch), segun la version de PC (las dos copias, del usuario).
  python -X utf8 herramientas/pc_cromados.py VEHICLES_FAT DESTINO_FAT [--mira]
PC guarda el reflejo de frente de cada material (cromo 0,8; plastico 0,02). En la 360 es el primer numero de acc49935, y en muchos o falta (y entonces refleja como un espejo:
la antena y los plasticos salian blancos) o es el de un plastico en piezas cromadas. Cuando PC lo saca de una textura, se hace con ella una mascara (canal verde). Vale para los coches de la 360 y para los traidos de PC."""
import sys, os, struct, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
A = sys.argv[1:]; sys.argv = sys.argv[:1]
import numpy as np
import nombres as N, pc_coche as K, pc_materiales as M, pc_texturas as T, fat_cambia, lzo1x
REF, F0, F0T = 0xacc49935, 0xc415efb7, 0x27bb7987
f4 = lambda d: struct.unpack('<4f', d) if d and len(d) == 16 else None
clave = lambda h: struct.unpack('<I', next((d for c, d in h[1] if c == M.CAMPO), b'\0' * 4)[:4])[0]
def abre(b):
    o, _ = M.lee(b[20:]); vk = next((c for h in o[2] for c, _ in h[1] if c != M.CAMPO), 494360628)
    return o, vk, {clave(h): next((d for c, d in h[1] if c == vk), b'') for h in o[2]}, dict(o[1]).get(M.CLASE, b'').rstrip(b'\0')
MASCARA, OPCIONES = 0x07c60c22, 0x0d62c703      # la textura de sombra (rojo), reflejo (verde) y recorte (azul), y cuanto pesa cada uno
nm = lambda d: d.rstrip(b'\0').decode('latin1').lower() if d and len(d) > 4 else None
def mascara(r, occ):
    """la mascara de la 360 con el reflejo de la textura r de PC en el verde, y la sombra de la suya (occ) en el rojo"""
    a = K.saca(r); w, h, cc, sr = T.leepc(a) if a else (0, 0, '', None); b = K.saca(occ) if occ else None; so = T.leepc(b) if b else None
    if sr is None: return None
    def f(s, c_, w, h):
        o = []
        for q in s:
            v = np.clip(T.pixeles(q, cc == 'DXT1')[0].mean(-1) / 255, 0, 1) ** 2.2 if cc != 'ATI2' else np.full(q.shape[:2] + (16,), .04); z = np.stack([v * 0 + .8, v, v * 0 + 1], -1) * 255
            j = next((x for x in so[3] if x.shape[:2] == q.shape[:2]), None) if so and so[3] is not None and so[2] != 'ATI2' else None
            if j is not None: m = T.pixeles(j, so[2] == 'DXT1')[0]; z[..., 0], z[..., 2] = m[..., 0], m[..., 2]
            n = T.tinta(z); o.append(n if cc == 'DXT1' else np.concatenate([T.alfa(v * 0 + 255.), n], -1))
        return o
    return T.xbt(a, max(0, int(np.log2(max(w, h) / 256))), f)
def reflejo(p):
    """lo que refleja de frente en PC, de 0 a 1, o None si el material no lo dice"""
    c = f4(p.get(F0)); return None if c is None else sum(max(v, 0) ** 2.2 for v in c[:3]) / 3 * (.5 + .5 * min(max(c[3], 0), 1))
def arregla(b, a, nuevas):
    """b: el material de la 360; a: el de PC. Devuelve el nuevo, o None si ya esta bien. En nuevas quedan las mascaras que hagan falta"""
    o, vk, q, _ = abre(b); p = abre(a)[2]; v = f4(q.get(REF)); t = nm(p.get(F0T)) or nm(p.get(0x7a6d290c)); que = {}
    if t:
        occ = nm(q.get(MASCARA)); z = 'graphics\\vehicles\\common_maps\\cromo\\%016x.xbt' % N.clave(t + '|' + (occ or ''))
        if z not in nuevas: nuevas[z] = mascara(t, occ)
        if nuevas[z]: k = f4(q.get(OPCIONES)) or (1, 1, 1, 1); que = {MASCARA: z.encode() + b'\0', OPCIONES: struct.pack('<4f', k[0] if occ else 1, 1, k[2] if occ else 0, k[3]), REF: struct.pack('<4f', 1, *(v[1:] if v else (64, .5, .2)))}; r = 1
    if not que:
        r = reflejo(p)
        if r is None:
            if v: return None
            r = .04
        r = min(max(r, .02), 1)
        if v and abs(v[0] - r) < .03: return None
        que = {REF: struct.pack('<4f', r, *(v[1:] if v else (64, .5, .2)))}
    o[2] = [h for h in o[2] if clave(h) not in que] + [[M.VALOR, [(M.CAMPO, struct.pack('<I', k)), (vk, d)], []] for k, d in que.items()]; return b[:20] + M.escribe(o), 'textura' if MASCARA in que else v and v[0], r
def main():
    f = A[0]; s = {}; nuevas = {}; n = collections.Counter()
    for h, v in fat_cambia.indice(f)[1].items():
        c = int(h, 16)
        if v[2] > 4000 or v[1] > 4000 or c not in K.pc: continue
        b = K.lee(f, c)
        if not b or b[:4] != b'\0MAT' or abre(b)[3] != b'ITCarPatch': continue
        n['todos'] += 1; w = arregla(b, K.lee(K.D + K.pc[c][0] + '.fat', c), nuevas)
        if w: s[h if isinstance(h, str) else '%016X' % c] = w[0]; n['con textura' if w[1] == 'textura' else 'sin dato' if w[1] is None else 'sube' if w[2] > w[1] else 'baja'] += 1
        if w and '--mira' in A: print('%016X' % c, w[1], '->', round(w[2], 3))
    s.update({'%016X' % N.clave(z): b for z, b in nuevas.items() if b}); print(dict(n), len(nuevas), 'mascaras', sum(len(b or b'') for b in nuevas.values())); '--mira' in A or fat_cambia.cambia(f, A[1], s, anade=True, comprime=lzo1x.comprime, comprime_mas=True)
if __name__ == '__main__': main()
