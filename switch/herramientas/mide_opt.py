"""Tamano y registros (uam de la consola) de los shaders mas caros, antes y despues del optimizador, con las constantes de
   especializacion de un dibujo tipico. Uso: mide_opt.py [pasos]"""
from pathlib import Path; RAIZ = Path(__file__).resolve().parents[2].as_posix()
import sys, os, re, subprocess, struct, tempfile, concurrent.futures as cf
S = RAIZ + '/switch/shaders'; sys.path.insert(0, S + '/herramientas/tools')
import deko3d_glsl_opt as o
P2 = 'alpha,tess,bonerow,vszero,vsout,pszero,pred,predmul,sext,bool01,sel,alphamask,earlyhoist,ifmerge,dowhile,selsame,deadcomp,guardsel,lightbranch,txq,earlyz,bonesel'
P7 = P2 + ',fetchspec,vsepi,fetchendian,constwords,txqfold,deadbranch,tapsplit,blockfetch,localarr,fltclamp,boundslot'
PASOS = sys.argv[1] if len(sys.argv) > 1 else P7
UAM = S + '/herramientas/build-uam/uam.exe'
env = dict(os.environ, UAM_BANJO_FLAGS=str(1471 | 2048 | 8192 | 65536 | 1048576 | 4194304 | 8388608), PATH='C:/devkitPro/msys2/usr/bin;' + os.environ['PATH'])
V = 'CF6FDA71CCEB57C6 C4C50A1E5F17088A 975A52DAC9639FB8 BA512935CEAACC53'.split()
F = '2DD43BA05AC1EEFB 57A8DBACD07C4BC6 D7578067381B47EF D7D9C4E3E32A10FE 3805633B5B4DCDD0 8269469338E4451F BEE5BCB288FDBE3B AAA2C761CBC6CC98'.split()
def uam(n, t):
    d = tempfile.mkdtemp(); f = d + '/a.glsl'; open(f, 'w', newline='\n').write(t)
    r = subprocess.run([UAM, '-s', 'vert' if n[0] == 'v' else 'frag', '-o', d + '/a.dksh', f], capture_output=True, text=True, env=env)
    if r.returncode: return (r.stdout + r.stderr)[:200]
    b = open(d + '/a.dksh', 'rb').read(); m, h, c, cod, off, np = struct.unpack_from('<6I', b)
    pr = struct.unpack_from('<IIII', b, off)  # tipo, entrada, num_gprs, ...
    return f'{cod - 0x100:7d} B  {pr[2]:3d} regs'
def define(t, val):  # como Variante: cambia el valor por defecto de las constantes declaradas
    nl = t.find('\n') + 1
    return t[:nl] + ''.join(f'#define SPIRV_CROSS_CONSTANT_ID_{i} {v}u\n' for i, v in val.items() if f'SPIRV_CROSS_CONSTANT_ID_{i}' in t) + t[nl:]
def uno(n):
    t = open(f'{S}/out/glsl/{n}.glsl', encoding='utf-8').read(); q = o.optimise(t, PASOS, 'vert' if n[0] == 'v' else 'frag', n[3:])
    val = {932: 5, 937: 0xffffffff, 938: 0xffffffff, 939: 0} if n[0] == 'v' else {909: 1}
    if n[0] == 'v':
        for k in range(16): val[920 + k if k < 12 else 933 + k - 12] = (38 | 256) + 1 if k % 2 else 57 + 1  # 2x float16 / 3x float32
        for w in range(4): val[958 + w] = 0x5F5F5F5F
    ids = sorted(set(re.findall(r'SPIRV_CROSS_CONSTANT_ID_(\d+)', q)), key=int)
    return n, uam(n, t), uam(n, q), uam(n, define(q, val)), len(t), len(q), ids
with cf.ThreadPoolExecutor(5) as g:
    for r in g.map(uno, ['vs_' + x for x in V] + ['ps_' + x for x in F]): print(r[0], '| antes', r[1], '| opt', r[2], '| espec', r[3], '| texto', r[4], r[5], ' '.join(r[6])[:90])
