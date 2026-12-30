"""El tono final de PC en los 20 sombreadores que acaban la imagen: la curva blanda de PC y su tabla de color hecha polinomio (c70-c72), en vez de la curva de la
360. fh1_dk_dibujos.cpp pone c70-c72 segun la hora y el clima; con c71.w a 0 (thecrew_color_pc = 0) queda la de la 360. Unos acaban con la gamma y otros en lineal.
Los canales van barajados: el orden se averigua calculando el final de cada uno en Python y moviendo un canal cada vez.
  python -X utf8 tono_pc.py DESTINO     de out/glsl_opt a DESTINO/ps_HUELLA.glsl"""
import re, sys, os, math, random
os.chdir(os.path.dirname(os.path.abspath(__file__)) + '/..')
F = '''vec3 dk_tono_pc(vec3 x)
{
    vec3 c = max(x, vec3(0.0)) * g_UboPixel.v[71u].w;
    vec3 g = min(1.035 * c / (c + 0.133), vec3(1.0));
    vec3 q = g * (g * (g * g_UboPixel.v[70u].xyz + g_UboPixel.v[71u].xyz) + g_UboPixel.v[72u].xyz);
    q = clamp(mix(vec3(dot(q, vec3(0.2126, 0.7152, 0.0722))), q, g_UboPixel.v[70u].w), 0.0, 1.0);
    return %s;
}

void main()'''
class V:
    def __init__(s, v): object.__setattr__(s, 'v', list(v))
    def __getattr__(s, n):
        r = [s.v['xyzw'.index(c)] for c in n]; return r[0] if len(r) == 1 else V(r)
    def __setattr__(s, n, x): s.v['xyzw'.index(n)] = x
def op(f):
    def g(*a):
        n = max((len(x.v) for x in a if isinstance(x, V)), default=0)
        return V(f(*[x.v[i] if isinstance(x, V) else x for x in a]) for i in range(n)) if n else f(*a)
    return g
for n, f in dict(add=lambda a, b: a + b, sub=lambda a, b: a - b, mul=lambda a, b: a * b, truediv=lambda a, b: a / b if b else 1e30).items():
    setattr(V, f'__{n}__', lambda a, b, f=op(f): f(a, b)); setattr(V, f'__r{n}__', lambda a, b, f=op(f): f(b, a))
V.__neg__ = op(lambda a: -a)
def vec(k):
    def g(*a):
        r = []; [r.extend(x.v if isinstance(x, V) else [float(x)]) for x in a]; return V((r * k if len(r) == 1 else r)[:k])
    return g
E = dict(vec2=vec(2), vec3=vec(3), vec4=vec(4), bvec3=vec(3), mix=op(lambda a, b, t: (b if t else a) if isinstance(t, bool) else a + (b - a) * t), clamp=op(lambda x, a, b: min(max(x, a), b)),
         min=op(min), max=op(max), abs=op(abs), exp2=op(lambda x: 2.0 ** min(x, 99)), log2=op(lambda x: math.log2(x) if x > 0 else -99.), floor=op(math.floor), fract=op(lambda x: x % 1), sqrt=op(lambda x: abs(x) ** .5),
         dot=lambda a, b: sum(p * q for p, q in zip(a.v, b.v)), greaterThan=op(lambda a, b: a > b), equal=op(lambda a, b: a == b), lessThan=op(lambda a, b: a < b))
E['vec3b'] = None
def saca(t):
    """(la x lineal de antes de la curva, la variable final, si acaba con gamma, orden de los canales)"""
    m = t[t.index('\nvoid main()'):]; o = re.search(r'out_var_SV_Target0 = mix\((_\d+),', m)[1]
    x = {a + (b or '') for a, b in re.findall(r'greaterThan\((?:_\d+\.(?:xxx|yyy|zzz|www)|_\d+|g_UboPixel\.v\[\d+u\]\.\w{3}), (_\d+)(\.\w{3})?\)', m)}
    if len(x) != 1: return None, x
    x = x.pop(); b = x.split('.')[0]; L = m.split('\n'); i0 = next(i for i, l in enumerate(L) if re.search(rf'vec3 {b} = ', l)); i1 = next(i for i, l in enumerate(L) if f'vec4 {o} = ' in l)
    def corre(q):
        r = random.Random(5); U = [V(r.uniform(.2, .9) for _ in range(4)) for _ in range(256)]; U[69].x = 1.0; e = dict(E, g_UboPixel=type('u', (), {'v': U}))
        for k in range(i1 + 1):
            l = L[k].strip()
            if k == i0:
                alias = re.fullmatch(rf'vec3 {b} = (_\d+)\.xyz;', l); e[b] = V(q); continue
            d = re.fullmatch(r'(?:vec[234]|bvec3|float) (_\d+);', l)
            if d: e[d[1]] = V([0.] * 4); continue
            s = re.fullmatch(r'(?:(?:vec[234]|bvec3|float|bool) )?(_\d+(?:\.\w)?) = (.*);', l)
            if not s: continue
            p = re.sub(r'(\d+)u\b', r'\1', s[2])
            try: exec(f'{s[1]} = {p}', e)
            except Exception: e[s[1].split('.')[0]] = V([.5] * 4)          # texturas y demas: da igual, van antes de la x
        return e[o].v[:3]
    q = [.21, .33, .47]; a = corre(q); orden = []
    for c in range(3):
        w = list(q); w[c] *= 1.05; d = [abs(p - n) for p, n in zip(a, corre(w))]; k = max(range(3), key=lambda i: d[i])
        if d[k] < 1e-6 or sorted(d)[1] > d[k] * .02: return None, (x, o, d)
        orden.append(k)
    final = L[i1]; p = re.search(r'vec4\((_\d+)\.x|vec4\(exp2\((_\d+)\.x', final); g = 'exp2' in final or bool(p and p[1] and re.search(rf'{p[1]}\.x = exp2', m)); return (x, o, g, orden, L[i1]), None
def cambia(t):
    r, mal = saca(t)
    if r is None: return None, mal
    x, o, g, orden, l = r
    if sorted(orden) != [0, 1, 2]: return None, r
    s = ''.join('xyz'[orden.index(k)] for k in range(3))
    n = f'{l}\n    if (g_UboPixel.v[71u].w > 0.0)\n    {{\n        vec3 dk_pc = dk_tono_pc({x}.{s});\n        {o}.x = dk_pc.x;\n        {o}.y = dk_pc.y;\n        {o}.z = dk_pc.z;\n    }}'
    assert t.count(l) == 1 and t.count('\nvoid main()') == 1
    return t.replace(l, n).replace('void main()', F % ('q' if g else 'pow(q, vec3(2.2))'), 1), (x, o, 'gamma' if g else 'lineal', s)
if __name__ == '__main__':
    d = sys.argv[1]; os.makedirs(d, exist_ok=True); nl = '\n'
    for h in re.findall(r'0x([0-9A-F]{16})ull', open('../motor/fh1_color_pc.h', encoding='utf-8').read()):
        t = open(f'out/glsl_opt/ps_{h}.glsl', encoding='utf-8', newline='').read(); assert not re.search(r'v\[7[012]u\]', t); r, q = cambia(t.replace('\r\n', nl))
        print('NO' if r is None else 'si', h, q)
        if r: open(f'{d}/ps_{h}.glsl', 'w', encoding='utf-8', newline='').write(r)
