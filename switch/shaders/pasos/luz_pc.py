"""La luz de PC en los sombreadores de la 360:
  sol     la luz del sol de lado: la 360 la pone al cuadrado (NdotL * NdotL) y PC no. 0,9 deja igual el mediodia
  chapa   el reflejo del entorno en los coches: en PC el del metal no crece de canto, y ninguno llega a los bajos y huecos (oclusion). El mapa del entorno de la 360
          esta unas 7 veces por encima de la luz de la escena: con su barniz (20 % de frente) los coches salian grises, de plastico
  pintura la pintura metalizada (materiales 5 a 7): en PC casi no tiene color propio, lo que se ve es el reflejo del entorno tenido con el suyo
          La lisa (material 15, que pone pc_pintura.py) es la que la 360 no tiene: todo su color y solo el reflejo del barniz
  cristal los cristales de los coches: reflejan de frente un 4 % (la 360, un 20 %) y tapan algo menos: se ve el interior
  hueco   (con pintura) las molduras y escapes recibian luz ambiente cero
  pilotos el cristal de los faros y pilotos: lo mismo, reflejaba tanto que de dia salian blanquecinos
  cielo   la bruma blanca tapaba el cielo hasta arriba: ahora se queda junto al horizonte, y el azul es mas vivo
  halo    el resplandor de las luces
  espejo  el cristal de los retrovisores: la 360 lo pinta con todo el brillo del cielo y se ve blanco
  python -X utf8 luz_pc.py DESTINO [sol,chapa,pintura,cristal,pilotos,espejo,cielo,halo]     de out/glsl_opt a DESTINO/ps_HUELLA.glsl"""
import re, sys, os, glob
os.chdir(os.path.dirname(os.path.abspath(__file__)) + '/..')
def sol(t):
    n = 0
    for m in set(re.findall(r'dk_sel\(true, \((_\d+) \* \1\), _\d+\)', t)):
        d = re.search(rf'float {m} = clamp\((_\d+), 0\.0, 1\.0\);', t)
        if d and re.search(rf'float {d[1]} = dot\(_\d+(?:\.\w+)?, -g_UboPixel\.v\[74u\]\.\w+\);', t): t = t.replace(f'dk_sel(true, ({m} * {m}), ', f'dk_sel(true, ({m} * 0.9), '); n += 1
    return t, n
BARNIZ, OTROS, VIDRIO = (float(x) for x in os.environ.get('CHAPA', '1.8 .35 .25').split())      # el reflejo del barniz (3 = el de un espejo de verdad), el de lo que no es pintura y el de los cristales
def chapa(t):
    a = re.search(r'vec3 (_\d+) = (\(\(_\d+\.xyz \* \(\(_\d+\.xxx \* _\d+\) \+ vec3\(1\.0\)\)\.xyz\)\.xyz \* _\d+\.\w{3}\)) \+ \(\(\(_\d+\.\w{3} \* \(\(_\d+\.yyy \* ', t)
    if not a: return t, 0
    b = re.search(r'(_\d+)\.x = \(\(\((_\d+\.\w) \* (_\d+)\) - 1\.0\) \* (_\d+\.\w)\) \+ 1\.0;\n\s*vec3 (_\d+) = \1\.yzw \* \1\.xxx;', t); assert b, 'fresnel'
    g = re.search(r'vec4 (_\d+) = texture\(dk_tex_b\d, [^;]*\);\n\s*vec4 _\d+ = vec4\(\1\.x, \1\.z, ', t); assert g, 'G3'
    f = b[3]; e = re.search(rf'float {f} = (?:abs\((_\d+)\)|abs\(1\.0 - clamp)', t); assert e, 'canto'
    n = f'''vec3 dk_metal = {a[2]};
    vec3 dk_barniz = {a[1]} - dk_metal;
    float dk_ao = {g[1]}.y < 0.02 ? 0.7 : min(1.3 * {g[1]}.y, 1.0), dk_nv = 1.0 - {f};
    vec3 {b[5]} = (dk_barniz * (({BARNIZ / 3 * .04:.4f} + ({BARNIZ / 3 * .96:.4f} * pow(max(1.0 - dk_nv, 0.0), 5.0))) * clamp(pow(dk_nv + dk_ao, 0.1) + dk_ao - 1.0, 0.0, 1.0))) + (dk_metal * ((1.0 - {b[4]}) * clamp(pow(dk_nv + dk_ao, 0.5) + dk_ao - 1.0, 0.0, 1.0)));'''
    v = f'vec3 {b[5]} = {b[1]}.yzw * {b[1]}.xxx;'; assert t.count(v) == 1; return t.replace(v, n), 1
CROMA = float(os.environ.get('CROMA', '.5'))      # el cielo del mapa del entorno de la 360 es mucho mas azul que el de PC
DIFUSO, NEGRO, GANA, METAL, CAPA, LISO = (float(x) for x in os.environ.get('PINTURA', '.7 .035 4.4 .04 .3 2.4').split())
# el color con el que refleja PC (lineal) sale del nuestro por GANA y NEGRO (deshace la conversion de pc_pintura.py); METAL: el mapa del entorno, a la escala de la luz; CAPA y LISO: el barniz, sin tenir, de la metalizada y de la lisa
def id_(t):
    """el color, con el material en el alfa, y donde se lee"""
    if '15.96875' not in t: return None
    for g in re.findall(r'(_\d+)\.w', t[:t.index('15.96875') + 400]):
        d = re.search(rf'\n( *)vec4 {g} = texture\([^;]*\);', t)
        if not d: continue
        x = re.search(rf'float (_\d+) = {g}\.w;', t); x = x[1] if x else 'nada'
        if re.search(rf'15\.96875[0-9., ]*\)? \* (?:{g}\.w|{x}\b)|(?:{g}\.w+|{x}) \* (?:vec\d\([0-9., ]*)?15\.96875|{g}\.www \* vec3\([0-9., ]*15\.96875', t): return g, d
def hueco(t, g):
    """las molduras, escapes y antenas sin mapa de oclusion la llevan a cero: en la 360 no recibian luz ambiente y quedaban negras. Lo mismo que el resto del coche"""
    m = re.search(rf'( *)vec4 (_\d+) = texture\([^;]*\);\n(?:[^\n]*\n)?( *vec4 {g} = texture\([^;]*\);\n)', t); assert m, 'oclusion'
    n = m[0].replace(m[3], ''); i = n.index('\n') + 1; return t.replace(m[0], m[3] + n[:i] + f'{m[1]}if ({m[2]}.y < 0.02 && {g}.w > 0.1) {m[2]}.y = 0.55;\n' + n[i:], 1)
def pintura(t):
    q = id_(t)
    if not q: return t, 0
    t = hueco(t, q[0]) if 'v[74u]' in t and SOL.search(t) and 'dk_metal' not in t else t; q = id_(t)
    g, d = q; i = f"\n    float dk_id = floor(16.0 * fract(15.96875 * {g}.w));\n    bool dk_pintura = dk_id > 4.5 && dk_id < 7.5;"
    if 'dk_metal' in t:
        m = re.search(r'vec3 dk_metal = \(\((_\d+)\.xyz \* .*\.xyz\)\.xyz \* (_\d+\.\w{3})\);\n', t); assert m, 'metal'
        k = re.search(r'\+ \(\(\((_\d+\.\w{3}) \* \(\(_\d+\.yyy \* _\d+\) \+ vec3\(1\.0\)\)\.xyz\)\.xyz \* (_\d+)\)\.xyz \* _\d+\.\w{3}\)\.xyz;', t); assert k, 'barniz de la pintura'
        r = re.search(r'\(dk_metal \* \(\(1\.0 - (_\d+\.\w)\)', t); assert r, 'reparto'
        w = re.search(rf'{re.escape(k[1][:-3])}{k[1][-1]} = (_\d+\.\w) \* g_UboPixel\.v\[min\(_\d+, 256u\)\]\.x;', t); assert w, 'fuerza del barniz'; w = f'{w[1]} * dk_cielo'
        t = t.replace(m[0], m[0] + f'''    vec3 dk_cielo = mix(vec3(dot({k[2]}, vec3(0.2126, 0.7152, 0.0722))), {k[2]}, {CROMA});
    if (dk_pintura) {{ dk_metal = mix(vec3(dot({m[1]}.xyz, vec3(0.2126, 0.7152, 0.0722))), {m[1]}.xyz, {CROMA}) * clamp(({g}.xyz * {GANA}) - {NEGRO}, 0.0, 1.0) * ({METAL} / max(1.0 - {r[1]}, 0.05)); dk_barniz = {CAPA} * {w}; }}
    else if (dk_id > 14.5) {{ dk_metal = vec3(0.0); dk_barniz = {LISO} * {w}; }}
    else dk_metal *= {OTROS};
''', 1)
        x = re.search(r'    vec3 dk_barniz = _\d+ - dk_metal;\n', t); assert x, 'barniz'; t = t.replace(x[0], '', 1).replace(m[0], m[0] + x[0], 1)
    elif 'v[74u]' in t and SOL.search(t): i += f'\n    if (dk_pintura) {g}.xyz *= {DIFUSO};'
    else: return t, 0
    return t.replace(d[0], d[0] + i, 1), 1
def cristal(t):
    m = re.search(r'(_\d+\.x = )g_UboPixel\.v\[71u\]\.w( \* _\d+\.y;)', t)
    if not m: return t, 0
    t = t.replace(m[0], m[1] + '(0.8 + (0.2 * g_UboPixel.v[71u].w))' + m[2]); i = t.index('uintBitsToFloat(g_UboShared.v[34u].z)') - 400
    a, n = re.subn(r'(vec4\((_\d+)\.x, \2\.y, \2\.z, _\d+\.w)\)', r'\1 * 0.75)', t[i:]); assert n, 'transparencia'
    b, n = re.subn(r'(_\d+\.xxx \* )(max\(_\d+\.xyz, vec3\(0\.0\)\)\.zyx)', rf'\g<1>{VIDRIO} * \2', t[:i]); return b + a, 1 + (n != 1)
PILOTO = float(os.environ.get('PILOTO', '.45'))      # lo que alumbran: con la luz de PC salian quemados, con un halo rojo sobre media carroceria
def pilotos(t):
    if ' - 127.0)' not in t and '-127.0' not in t: return t, 0
    r, n = re.subn(r'\* g_UboPixel\.v\[31u\]\.zzz\)', f'* (g_UboPixel.v[31u].zzz * {VIDRIO}))', t)
    r = re.sub(r'g_UboPixel\.v\[12u\]\.w \* g_UboPixel\.v\[13u\]\.y|g_UboPixel\.v\[13u\]\.y \* g_UboPixel\.v\[12u\]\.w', f'(g_UboPixel.v[12u].w * g_UboPixel.v[13u].y * {PILOTO})', r); return r, n
CIELO = [float(x) for x in os.environ.get('CIELO', '3. 1.15 1.1').split()]      # cuanto antes acaba la bruma con la altura, viveza y claridad del panorama
def cielo(t):
    a = re.search(r'(_\d+\.x = exp2\()(\(-max\(_\d+\.y, 0\.0\)\) \* g_UboPixel\.v\[251u\]\.z)\);', t); b = re.search(r'vec3 (_\d+) = \((_\d+\.xyz \* g_UboPixel\.v\[31u\]\.yyy)\)\.xyz;', t)
    if not a or not b: return t, 0
    t = t.replace(a[0], f'{a[1]}({a[2]}) * {CIELO[0]});'); return t.replace(b[0], f'vec3 {b[1]} = {b[2]} * {CIELO[2]};\n    {b[1]} = max(mix(vec3(dot({b[1]}, vec3(0.2126, 0.7152, 0.0722))), {b[1]}, {CIELO[1]}), vec3(0.0));'), 1
def espejo(t):
    if 'g_UboPixel.v[31u].y, DK_IN_in_var_TEXCOORD0.w * g_UboPixel.v[31u].x' not in t: return t, 0
    r, n = re.subn(r'\(\((_\d+\.zzz) \* max\(', r'((\1 * 0.35 * max(', t); assert n == 1, 'espejo'; return r, 1
def halo(t):
    """el resplandor de las luces, un dibujo que se suma encima: de dia tapaba los pilotos y pintaba de rojo medio coche. c72.w: cuanto queda a esa hora (fh1_color_pc.h)"""
    m = re.findall(r'out_var_SV_Target0 = mix\((_\d+), ', t); assert len(m) == 1 and 'ubo=0x4 ' in t, 'halo'
    t = t.replace('ubo=0x4 ', 'ubo=0x6 ', 1).replace('layout(binding = 2, std140)', 'layout(binding = 1, std140) uniform type_ConstantBuffer_RenutUboPixel\n{\n    vec4 v[256];\n} g_UboPixel;\n\nlayout(binding = 2, std140)', 1)
    return t.replace(f'out_var_SV_Target0 = mix({m[0]}, ', f'out_var_SV_Target0 = mix(vec4({m[0]}.xyz * g_UboPixel.v[72u].w, {m[0]}.w), '), 1
SOL = re.compile(r'dk_sel\(true, \((_\d+) \* (?:\1|0\.9)\), _\d+\)')
if __name__ == '__main__':
    d = sys.argv[1]; que = (sys.argv[2] if len(sys.argv) > 2 else 'sol,chapa,pintura,cristal,pilotos,espejo,cielo,halo').split(','); os.makedirs(d, exist_ok=True); c = {}
    for f in sorted(glob.glob('out/glsl_opt/ps_*.glsl')):
        t = open(f, encoding='utf-8', newline='').read().replace('\r\n', '\n'); r = t
        for q in que:
            if q == 'sol' and 'v[74u]' not in r or q == 'chapa' and 'uint(35 + ' not in r or q == 'pintura' and r == t or q == 'cristal' and 'v[71u].w * ' not in r or q == 'cielo' and '128DB9F1C3F25648' not in f or q == 'halo' and '0650BFA2D4FB59B2' not in f: continue
            r, n = globals()[q](r)
            if n: c.setdefault(q, []).append(os.path.basename(f)[3:19])
        if r != t: open(d + '/' + os.path.basename(f), 'w', encoding='utf-8', newline='').write(r)
    for q, h in c.items(): print(q, len(h), ' '.join(h))
