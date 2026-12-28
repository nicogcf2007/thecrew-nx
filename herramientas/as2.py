"""ActionScript 2 minimo -> acciones AVM1, y donde meterlas en una pelicula GFX 8 (las del juego). Para adaptar peliculas de PC al motor de 360.
  compila("function f(a) { if (a == 1) return 'x'; this.b.c = a + 1; }") -> bytes
  Pelicula(contenedor nbCF).init('IT.Widgets.AS.HUDGroup', fuente)      al final de la definicion de esa clase
                           .cuadro('HUDObjectiveBar', 1, fuente)        despues de las acciones de ese cuadro del clip (nombre exportado, 'spriteN' o 'raiz')
                           .bytes() -> contenedor nuevo
Entiende: var, asignar, if/else, while, for, return, function (con y sin nombre), llamadas, new, [], a[b], {a: 1}, ?:, && || !, comparaciones, + - * / % & |, fscommand('orden')."""
import re, struct
TK = re.compile(r"""\s*(?://[^\n]*\n\s*|/\*.*?\*/\s*)*(?:(\d+\.?\d*)|('(?:[^'\\]|\\.)*'|"(?:[^"\\]|\\.)*")|([A-Za-z_$][\w$]*)|(===|!==|==|!=|<=|>=|&&|\|\||\+\+|--|\+=|-=|[-+*/%<>=!?:;,.(){}\[\]&|]))""", re.S)
PR = [['||'], ['&&'], ['|'], ['&'], ['==', '!=', '===', '!=='], ['<', '>', '<=', '>='], ['+', '-'], ['*', '/', '%']]
OP = {'|': b'\x61', '&': b'\x60', '==': b'\x49', '!=': b'\x49\x12', '===': b'\x66', '!==': b'\x66\x12', '<': b'\x48', '>': b'\x67', '<=': b'\x67\x12', '>=': b'\x48\x12', '+': b'\x47', '-': b'\x0b', '*': b'\x0c', '/': b'\x0d', '%': b'\x3f'}
act = lambda c, x: bytes([c]) + struct.pack('<H', len(x)) + x
cad = lambda s: act(0x96, b'\0' + s.encode('latin1') + b'\0')
def num(v): return act(0x96, b'\x07' + struct.pack('<i', v)) if isinstance(v, int) else act(0x96, b'\x06' + (lambda b: b[4:] + b[:4])(struct.pack('<d', v)))
salta = lambda c, n: act(c, struct.pack('<h', n))
class C:
    def __init__(s, t):
        s.t = []; p = 0; t = t.rstrip() + '\n'
        while p < len(t) and t[p:].strip():
            m = TK.match(t, p)
            if not m or m.end() == p:
                if re.fullmatch(r'\s*(//[^\n]*\n\s*|/\*.*?\*/\s*)*', t[p:], re.S): break
                raise SyntaxError(t[p:p + 60])
            k = next(i for i in range(1, 5) if m[i] is not None); s.t.append((k, m[k])); p = m.end()
        s.i = 0
    def ve(s, n=0): return s.t[s.i + n][1] if s.i + n < len(s.t) and s.t[s.i + n][0] > 2 else None
    def toma(s, x=None):
        k, v = s.t[s.i]
        if x is not None and (v != x or k <= 2): raise SyntaxError(f'esperaba {x} y hay {v}: ' + ' '.join(q[1] for q in s.t[max(0, s.i - 8):s.i + 4]))
        s.i += 1; return v
    def si(s, x):
        if s.ve() == x: s.i += 1; return True
    def bloque(s):
        if s.si('{'):
            r = b''
            while not s.si('}'): r += s.linea()
            return r
        return s.linea()
    def funcion(s):
        n = '' if s.ve() == '(' else s.toma(); s.toma('('); a = []
        while not s.si(')'): a.append(s.toma()); s.si(',')
        c = s.bloque(); x = n.encode() + b'\0' + struct.pack('<H', len(a)) + b''.join(q.encode() + b'\0' for q in a) + struct.pack('<H', len(c))
        return b'\x9b' + struct.pack('<H', len(x)) + x + c
    def linea(s):
        if s.si(';'): return b''
        if s.ve() == '{': return s.bloque()
        if s.si('var'):
            r = b''
            while True:
                n = s.toma(); r += cad(n) + (s.expr() + b'\x3c' if s.si('=') else b'\x41')
                if not s.si(','): break
            s.si(';'); return r
        if s.si('if'):
            s.toma('('); e = s.expr(); s.toma(')'); a = s.bloque(); b = s.bloque() if s.si('else') else b''
            if b: a += salta(0x99, len(b))
            return e + b'\x12' + salta(0x9d, len(a)) + a + b
        if s.si('while'):
            s.toma('('); e = s.expr(); s.toma(')'); a = s.bloque(); return s.vuelta(e, a)
        if s.si('for'):
            s.toma('('); i = s.linea(); e = s.expr(); s.toma(';'); p = s.simple(); s.toma(')'); a = s.bloque(); return i + s.vuelta(e, a + p)
        if s.si('return'):
            r = act(0x96, b'\x03') if s.ve() in (';', '}') else s.expr(); s.si(';'); return r + b'\x3e'
        if s.ve() == 'function' and s.ve(1) != '(': s.toma(); return s.funcion()
        r = s.simple()
        if not s.si(';') and s.ve() not in ('}', None): raise SyntaxError('no lo entiendo (¿a = b = c?): ' + ' '.join(q[1] for q in s.t[max(0, s.i - 8):s.i + 6]))
        return r
    @staticmethod
    def vuelta(e, a):
        r = e + b'\x12' + salta(0x9d, len(a) + 5) + a; return r + salta(0x99, -len(r) - 5)
    def simple(s):
        """asignacion o llamada suelta"""
        e = s.unario(); o = s.ve()
        if o in ('=', '+=', '-=', '++', '--'):
            s.toma(); k = e[-1:]; d = e[:-1]; assert k in b'\x1c\x4e', 'no se puede asignar'
            v = s.expr() if o == '=' else e + (b'\x50' if o == '++' else b'\x51' if o == '--' else s.expr() + OP[o[0]])
            return d + v + (b'\x1d' if k == b'\x1c' else b'\x4f')
        return e + b'\x17'
    def expr(s):
        e = s.binario(0)
        if s.si('?'):
            a = s.expr(); s.toma(':'); b = s.expr(); a += salta(0x99, len(b)); return e + b'\x12' + salta(0x9d, len(a)) + a + b
        return e
    def binario(s, n):
        if n == len(PR): return s.unario()
        a = s.binario(n + 1)
        while s.ve() in PR[n]:
            o = s.toma(); b = s.binario(n + 1)
            if o in ('&&', '||'): b = b'\x17' + b; a += b'\x4c' + (b'\x12' if o == '&&' else b'') + salta(0x9d, len(b)) + b
            else: a += b + OP[o]
        return a
    def unario(s):
        if s.si('!'): return s.unario() + b'\x12'
        if s.si('-'): return num(0) + s.unario() + b'\x0b'
        if s.si('new'):
            n = s.toma(); d = cad(n)
            if s.ve() != '.': return s.args() + d + b'\x40'
            d += b'\x1c'
            while s.si('.'): n = s.toma(); u = d; d = d + cad(n) + b'\x4e'
            return s.args() + u + cad(n) + b'\x53'
        k, v = s.t[s.i]
        if k == 1: s.i += 1; e = num(float(v) if '.' in v else int(v))
        elif k == 2: s.i += 1; e = cad(re.sub(r'\\(.)', lambda m: {'n': '\n'}.get(m[1], m[1]), v[1:-1]))
        elif s.si('('): e = s.expr(); s.toma(')')
        elif s.si('['):
            L = []
            while not s.si(']'): L.append(s.expr()); s.si(',')
            e = b''.join(L[::-1]) + num(len(L)) + b'\x42'
        elif s.si('{'):
            e = b''; n = 0
            while not s.si('}'): q = s.t[s.i]; s.i += 1; s.toma(':'); e += cad(q[1].strip("'\"")) + s.expr(); n += 1; s.si(',')
            e += num(n) + b'\x43'
        elif s.si('function'): e = s.funcion()
        elif v in ('true', 'false'): s.i += 1; e = act(0x96, bytes([5, v == 'true']))
        elif v == 'null': s.i += 1; e = act(0x96, b'\x02')
        elif v in ('undefined', 'undef'): s.i += 1; e = act(0x96, b'\x03')
        else:
            n = s.toma()
            if n == 'fscommand' and s.ve() == '(': e = act(0x83, b'FSCommand:' + s.t[s.i + 1][1][1:-1].encode() + b'\0\0') + act(0x96, b'\x03'); s.i += 3
            elif s.ve() == '(': e = s.args() + cad(n) + b'\x3d'
            else: e = cad(n) + b'\x1c'
        while s.ve() in ('.', '['):
            if s.toma() == '.': m = cad(s.toma())
            else: m = s.expr(); s.toma(']')
            e = s.args() + e + m + b'\x52' if s.ve() == '(' else e + m + b'\x4e'
        return e
    def args(s):
        s.toma('('); L = []
        while not s.si(')'): L.append(s.expr()); s.si(',')
        return b''.join(L[::-1]) + num(len(L))
def compila(t):
    c = C(t); r = b''
    while c.i < len(c.t): r += c.linea()
    return r
def etiqueta(t, x, larga=False): return (struct.pack('<H', t << 6 | len(x)) if len(x) < 63 and not larga else struct.pack('<HI', t << 6 | 63, len(x))) + x
def parte(d, p, z):
    r = []
    while p < z:
        h, = struct.unpack_from('<H', d, p); q = p + 2; l = h & 63
        if l == 63: l, = struct.unpack_from('<I', d, q); q += 4
        r.append([h >> 6, d[q:q + l], h & 63 == 63]); p = q + l
        if h >> 6 == 0: break
    return r
class Pelicula:
    def __init__(s, b):
        g = b.index(b'GFX'); n, = struct.unpack_from('<I', b, g + 4); d = b[g:g + n]; s.cab = b[:g]; s.cola = b[g + n:]
        k = 8 + (5 + 4 * (d[8] >> 3) + 7) // 8 + 4; s.pre = d[:k]; s.T = parte(d, k, len(d)); s.exp = {}
        for t, x, _ in s.T:
            if t == 56:
                i = 2
                for _ in range(struct.unpack_from('<H', x)[0]): c, = struct.unpack_from('<H', x, i); e = x.index(b'\0', i + 2); s.exp.setdefault(x[i + 2:e].decode('latin1'), c); i = e + 1
    def id(s, n): return int(n[6:]) if re.fullmatch(r'sprite\d+', n) else s.exp[n]
    def init(s, clase, fuente):
        c = s.exp['__Packages.' + clase]; k = next(k for k, (t, x, _) in enumerate(s.T) if t == 59 and struct.unpack_from('<H', x)[0] == c); x = s.T[k][1]
        assert x[-1] == 0; s.T[k][1] = x[:-1] + compila(fuente) + b'\0'; return s
    def cuadro(s, clip, n, fuente):
        if clip == 'raiz': L = s.T
        else: i = s.id(clip); k = next(k for k, (t, q, _) in enumerate(s.T) if t == 39 and struct.unpack_from('<H', q)[0] == i); L = parte(s.T[k][1], 4, len(s.T[k][1]))
        c = [j for j, (t, *_) in enumerate(L) if t == 1][n - 1]; L.insert(c, [12, compila(fuente) + b'\0'])
        if clip != 'raiz': s.T[k][1] = s.T[k][1][:4] + b''.join(etiqueta(*q) for q in L)
        return s
    def texto(s, viejo, nuevo):
        """cambia el texto fijo de los campos de texto que ponen eso"""
        v = viejo.encode('latin1') + b'\0'; k = [q for q in s.T if q[0] == 37 and q[1].endswith(v)]; assert k, viejo
        for q in k: q[1] = q[1][:-len(v)] + nuevo.encode('latin1') + b'\0'
        return s
    def trae(s, otra, mio, suyo):
        """el clip mio (un numero) pasa a ser el clip suyo de otra pelicula, con las formas, textos y clips que usa (las imagenes, por su nombre: ya tienen que estar en esta)"""
        D = {struct.unpack_from('<H', q)[0]: (t, q) for t, q, _ in otra.T if t in (2, 22, 32, 34, 83, 37, 39, 46, 84)}; fuente = {}; hechos = {}; nuevos = []
        for m, f in ((otra, lambda n, i: fuente.setdefault(i, n)), (s, lambda n, i: fuente.setdefault(n, i))):
            for t, x, _ in m.T:
                if t in (57, 71): e = x.index(b'\0'); i = e + (5 if t == 71 else 3); f(x[i + 2:x.index(b'\0', i + 2)].decode('latin1'), struct.unpack_from('<H', x, i)[0])
            for t, x, _ in m.T:
                if t == 1009: l = x[10]; f('*' + x[12 + l:12 + l + x[11 + l]].decode('latin1').lower(), struct.unpack_from('<H', x)[0])
        def bits(q, k, f):
            b = int.from_bytes(q[k:k + 32].ljust(32, b'\0'), 'big'); p = 0
            def u(n): nonlocal p; p += n; return b >> 256 - p & (1 << n) - 1
            f(u); return k + (p + 7) // 8
        def _matriz(u):
            for _ in 0, 1:
                if u(1): n = u(5); u(2 * n)
            n = u(5); u(2 * n)
        def _color(u): a, b, n = u(1), u(1), u(4); u(4 * n * (a + b))
        def boton(q):
            k = 5
            while q[k]:
                assert not q[k] & 0x30; struct.pack_into('<H', q, k + 1, pon(struct.unpack_from('<H', q, k + 1)[0])); k = bits(q, bits(q, k + 5, _matriz), _color)
        def dibujos(t, q):
            matriz = lambda k: bits(q, k, _matriz)
            k = 2 + (5 + 4 * (q[2] >> 3) + 7) // 8; morf = t in (46, 84); assert t not in (83, 84), t
            if morf: k += (5 + 4 * (q[k] >> 3) + 7) // 8 + 4
            n = q[k]; k += 1; assert n < 255
            for _ in range(n):
                c = q[k]; k += 1
                if c == 0: k += (3 if t in (2, 22) else 4) * (1 + morf)
                elif c >> 4 == 4:
                    v, = struct.unpack_from('<H', q, k)
                    if v != 65535: struct.pack_into('<H', q, k, fuente[fuente[v]])
                    k = matriz(k + 2)
                    if morf: k = matriz(k)
                else: assert 0, c
        libre = max(struct.unpack_from('<H', q)[0] for t, q, _ in s.T if t in (2, 20, 21, 22, 32, 34, 35, 36, 37, 39, 46, 48, 75, 83, 84, 1009) and len(q) > 1) + 1
        def pon(i, n=None):
            if i in hechos: return hechos[i]
            if i not in D: return None
            t, q = D[i]; q = bytearray(q)
            if t == 34: boton(q)
            elif t not in (37, 39): dibujos(t, q)
            if t == 37:
                k = 2 + (5 + 4 * (q[2] >> 3) + 7) // 8
                if q[k] & 1:
                    v = fuente.get(fuente.get(struct.unpack_from('<H', q, k + 2)[0]))
                    if v is None: return None
                    struct.pack_into('<H', q, k + 2, v)
            if t == 39:
                L = []
                for u, x, g in parte(q, 4, len(q)):
                    if u in (26, 70):
                        k = 3 if u == 26 else 4
                        if x[0] & 2:
                            v = pon(struct.unpack_from('<H', x, k)[0])
                            if v is None: continue
                            x = x[:k] + struct.pack('<H', v) + x[k + 2:]
                    L.append((u, x, g))
                q = bytearray(q[:4] + b''.join(etiqueta(*y) for y in L))
            hechos[i] = n = n or libre + len(nuevos); struct.pack_into('<H', q, 0, n); nuevos.append([t, bytes(q), True]); return n
        k = next(k for k, (t, q, _) in enumerate(s.T) if t == 39 and struct.unpack_from('<H', q)[0] == mio); pon(suyo, mio); s.T[k:k + 1] = nuevos; return s
    def importa(s):
        """[(pelicula de la que se trae, nombre)]"""
        r = []
        for t, x, _ in s.T:
            if t in (57, 71):
                e = x.index(b'\0'); i = e + (3 if t == 71 else 1); u = x[:e].decode('latin1'); n, = struct.unpack_from('<H', x, i); i += 2
                for _ in range(n): e = x.index(b'\0', i + 2); r.append((u, x[i + 2:e].decode('latin1'))); i = e + 1
        return r
    def sin(s, faltan):
        """lo que importa y no existe pasa a ser un clip vacio. faltan: {(pelicula, nombre)}"""
        L = []
        for t, x, g in s.T:
            if t in (57, 71):
                e = x.index(b'\0'); i = e + (3 if t == 71 else 1); u = x[:e].decode('latin1'); cab = x[:i]; n, = struct.unpack_from('<H', x, i); i += 2; q = []
                for _ in range(n):
                    e = x.index(b'\0', i + 2)
                    if (u, x[i + 2:e].decode('latin1')) in faltan: L.append([39, x[i:i + 2] + struct.pack('<3H', 1, 1 << 6, 0), False])
                    else: q.append(x[i:e + 1])
                    i = e + 1
                if not q: continue
                x = cab + struct.pack('<H', len(q)) + b''.join(q)
            L.append([t, x, g])
        s.T = L; return s
    def bytes(s):
        d = s.pre + b''.join(etiqueta(*q) for q in s.T); d = d[:4] + struct.pack('<I', len(d)) + d[8:]; c = bytearray(s.cab)
        assert c[:4] == b'nbCF' and len(c) == 40; struct.pack_into('<I', c, 27, len(d)); struct.pack_into('<I', c, 36, len(d) + 1); return bytes(c) + d + s.cola
