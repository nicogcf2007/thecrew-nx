"""Registros del PowerPC en variables de cada funcion en vez de en el contexto (en memoria): r14-r31 y f14-f31 (los que una
funcion llamada tiene que devolver como estaban) y r0, r2, r11, r12 y f0 (los que ninguna llamada conserva ni usa de argumento).
Idea de ff13-nx (non_volatile_as_local, non_argument_as_local); aqui es la ultima pasada, sobre generated-opt, y lo que cruza una
llamada en esos registros se busca en el codigo sin tocar (generated) y se pasa a mano por el contexto.
Uso: registros.py analiza GENERATED SALIDA.pkl      que funciones leen al entrar o dejan al salir alguno de ellos
     registros.py aplica SALIDA.pkl CARPETA [--solo ARCHIVO...]   reescribe la carpeta (una vez)
     registros.py comprueba SALIDA.pkl CARPETA"""
import collections, glob, os, pickle, re, sys, time
from multiprocessing import Pool

NOMBRES = [f'r{i}' for i in range(14, 32)] + [f'f{i}' for i in range(14, 32)] + ['r0', 'r2', 'r11', 'r12', 'f0']
BIT = {n: 1 << i for i, n in enumerate(NOMBRES)}
NV = (1 << 36) - 1                       # los que hay que conservar
VOL = ((1 << len(NOMBRES)) - 1) & ~NV    # los que no
REG = r'(?:r(?:1[4-9]|2\d|3[01]|0|2|11|12)|f(?:1[4-9]|2\d|3[01]|0))'
USO = re.compile(r'\bctx\.(' + REG + r')\b')
FUNC = re.compile(r'^DEFINE_REX_FUNC\((\w+)\) \{')
ETQ = re.compile(r'^(loc_\w+):')
GOTO = re.compile(r'\bgoto (loc_\w+);')
LLAMA = re.compile(r'(?<![\w>.])(\w+)\(ctx, base\)')
IND = re.compile(r'REX_CALL_INDIRECT_FUNC')
ENTERO = re.compile(r'^ctx\.(' + REG + r')\.(?:u64|s64|f64)\s*=(?!=)(.*)$')
PARTE = re.compile(r'^ctx\.(' + REG + r')\.\w+\s*[-+|&^*/]?=(?!=)')
GUARDA = re.compile(r'^REX_(?:STACK_)?STORE_U64\((.*), ctx\.(' + REG + r')\.u64\);$')
GUARDA32 = re.compile(r'^REX_(?:STACK_)?STORE_U32\(.*ctx\.r1\b.*, ctx\.(' + REG + r')\.u32\);$')
AYUDA = re.compile(r'^__(save|rest)(gprlr|fpr|vmx)_(\d+)$')
RARO = re.compile(r'\bppc_setjmp\b|\bppc_longjmp\b|&ctx\b|= ctx;|\(ctx\)')


def ayuda(n):
    """(lee, guarda, escribe) de __savegprlr_N y compania"""
    m = AYUDA.match(n)
    if not m:
        return None
    k = int(m[3]); rs = 0
    if m[2] == 'gprlr':
        rs = sum(BIT[f'r{i}'] for i in range(k, 32))
    elif m[2] == 'fpr':
        rs = sum(BIT[f'f{i}'] for i in range(k, 32))
    lee = BIT['r12'] if not (m[1] == 'rest' and m[2] == 'gprlr') else 0
    esc = (BIT['r12'] if m[1] == 'rest' and m[2] == 'gprlr' else 0) | (BIT['r11'] if m[2] == 'vmx' else 0)
    return (lee, rs if m[1] == 'save' else 0, esc | (rs if m[1] == 'rest' else 0))


def funciones(archivo):
    s = open(archivo, encoding='utf-8', errors='replace').read().replace('\r', '').split('\n')
    i = 0
    while i < len(s):
        m = FUNC.match(s[i])
        if m:
            z = i + 1
            while s[z] != '}':
                z += 1
            yield m[1], s, i, z
            i = z
        i += 1


def flujo(L):
    n = len(L); etq = {}; pila = []; cierre = {}; abre = []
    for k, l in enumerate(L):
        m = ETQ.match(l)
        if m:
            etq[m[1]] = k
        if l.startswith('}') and pila:
            cierre[pila.pop()] = k
        if l.endswith('{'):
            pila.append(k)
    suc = [None] * n
    for k, l in enumerate(L):
        sig = [k + 1] if k + 1 < n else []
        if l.startswith('switch ('):
            z = cierre[k]
            suc[k] = [j for j in range(k, z) if L[j].startswith(('case ', 'default:'))]
        elif l.startswith('goto '):
            suc[k] = [etq[x] for x in GOTO.findall(l) if x in etq]
        elif l.startswith('return') or l.startswith('__builtin_trap') or l.startswith('REX_FATAL'):
            suc[k] = []
        elif l.startswith('} else') or l.startswith('else'):
            suc[k] = sig + ([cierre[k] + 1] if k in cierre and cierre[k] + 1 < n else [])
        else:
            suc[k] = sig + [etq[x] for x in GOTO.findall(l) if x in etq]
            if l.startswith('if (') and k in cierre and cierre[k] + 1 < n:
                suc[k].append(cierre[k])
            if re.search(r'\breturn;', l) and not l.startswith('if') and not l.startswith('{'):
                suc[k] = []
    return suc


def sentencias(cuerpo):
    L = []
    for x in cuerpo:
        t = x.strip()
        if t and not t.startswith('//') and not t.startswith('REX_FUNC_PROLOGUE'):
            c = t.find('  //')
            L.append(t[:c].rstrip() if c > 0 else t)
    return L


def mira(nombre, L):
    """lecturas, escrituras y llamadas de cada sentencia"""
    n = len(L); lee = [0] * n; esc = [0] * n; ll = {}; guarda = {}; g32 = {}
    for k, l in enumerate(L):
        c = LLAMA.findall(l); ind = bool(IND.search(l))
        r = w = 0
        m = ENTERO.match(l)
        if m:
            w = BIT[m[1]]
            for x in USO.findall(m[2]):
                r |= BIT[x]
        else:
            m = PARTE.match(l)
            for x in USO.findall(l):
                r |= BIT[x]
            if m:
                w = BIT[m[1]]
        m = GUARDA.match(l)
        if m and BIT[m[2]] & NV:
            guarda[k] = BIT[m[2]]
        m = GUARDA32.match(l)
        if m and BIT[m[1]] & NV:
            g32[k] = BIT[m[1]]
        if c or ind:
            ll[k] = (c, ind)
        lee[k] = r; esc[k] = w
    return lee, esc, ll, guarda, g32


def analiza_f(nombre, L):
    n = len(L)
    if not n:
        return None
    lee, esc, ll, guarda, g32 = mira(nombre, L)
    suc = flujo(L)
    T = NV | VOL
    # hacia delante: puede seguir sin escribir (SE) / puede estar escrito (E)
    SE = [0] * n; E = [0] * n; visto = [False] * n; SE[0] = T; visto[0] = True; cola = [0]
    salva = 0; salva32 = 0; escrito = 0
    ent = [None] * n
    for k, (c, i) in ll.items():
        s = g = w = 0
        for x in c:
            a = ayuda(x)
            if a:
                s |= a[0]; g |= a[1]; w |= a[2]
        ent[k] = (s, g, w)
    while cola:
        k = cola.pop()
        w = esc[k] | (ent[k][2] if ent[k] else 0)
        se = SE[k] & ~w; e = E[k] | w
        for j in suc[k]:
            if not visto[j] or (SE[j] | se) != SE[j] or (E[j] | e) != E[j]:
                visto[j] = True; SE[j] |= se; E[j] |= e; cola.append(j)
    entra = 0; llam = []
    donde = []
    for k in range(n):
        if not visto[k]:
            continue
        r = lee[k]; w = esc[k]
        if ent[k]:
            r |= ent[k][0]; salva |= ent[k][1] & ~E[k]
            if not any(AYUDA.match(x) and x.startswith('__rest') for x in ll[k][0]):
                w |= ent[k][2]
        if k in guarda and not guarda[k] & E[k]:
            salva |= guarda[k]; r &= ~guarda[k]
            if guarda[k] & lee[k] and L[k].count('ctx.') > 2:
                pass
        if k in g32 and not g32[k] & E[k]:
            salva32 |= g32[k]; r &= ~g32[k]
        x = r & SE[k]
        if x:
            entra |= x; donde.append((L[k][:100], x))
        escrito |= w
        if k in ll:
            llam.append((k, [y for y in ll[k][0] if not AYUDA.match(y)], ll[k][1], SE[k]))
    raro = any(RARO.search(x) for x in L)
    return dict(entra=entra, salva=salva | salva32, salva32=salva32, escribe=escrito, llama=llam, raro=raro, donde=donde[:6])


def limpia(n):
    return n[7:] if n.startswith('__imp__sub_') else n


def fich1(f):
    r = {}
    for nombre, s, i, z in funciones(f):
        a = analiza_f(nombre, sentencias(s[i + 1:z]))
        r[nombre] = a or dict(entra=0, salva=0, salva32=0, escribe=0, llama=[], raro=False, donde=[])
        r[nombre]['archivo'] = os.path.basename(f)
    return r


def vivos(L, lee, esc, ll, entra, deja, guarda):
    """hacia atras: que registros se leen despues de cada llamada antes de escribirse"""
    n = len(L); suc = flujo(L); pre = [[] for _ in range(n)]
    for k in range(n):
        for j in suc[k]:
            pre[j].append(k)
    V = [0] * n; S = [0] * n; cola = list(range(n)); en = [True] * n
    while cola:
        k = cola.pop(); en[k] = False
        s = 0
        for j in suc[k]:
            s |= V[j]
        if not suc[k]:
            s = deja
        S[k] = s
        r = lee[k]; w = esc[k]
        if k in ll:
            for x in ll[k][0]:
                a = ayuda(x)
                if a:
                    r |= a[0]; w |= a[2]
                else:
                    r |= entra.get(limpia(x), 0)
        v = r | (s & ~w)
        if v != V[k]:
            V[k] = v
            for j in pre[k]:
                if not en[j]:
                    en[j] = True; cola.append(j)
    return S


GLOBAL = {}


def prepara(archivo):
    GLOBAL.update(pickle.load(open(archivo, 'rb')))


def fich2(a):
    f, deja, solo = a
    entra, puede = GLOBAL['entra'], GLOBAL['puede']
    r = []
    for nombre, s, i, z in funciones(f):
        if solo is not None and nombre not in solo:
            continue
        L = sentencias(s[i + 1:z])
        if not L:
            continue
        lee, esc, ll, guarda, g32 = mira(nombre, L)
        if not ll:
            continue
        S = vivos(L, lee, esc, ll, entra, deja.get(nombre, 0), guarda)
        for k, (c, ind) in ll.items():
            for x in c:
                q = S[k] & puede.get(limpia(x), 0)
                if q and not AYUDA.match(x):
                    r.append((nombre, limpia(x), q, L[k][:60]))
            if ind and S[k] & VOL:
                r.append((nombre, '?', S[k] & VOL, L[k + 1][:90] if k + 1 < len(L) else ''))
    return r


def nombres(m):
    return ' '.join(n for n in NOMBRES if BIT[n] & m)


def analiza(gen, salida):
    fs = sorted(glob.glob(gen + '/thecrew_recomp.*.cpp'), key=os.path.getsize, reverse=True)
    t0 = time.time()
    with Pool(9) as p:
        F = {}
        for r in p.imap_unordered(fich1, fs):
            F.update(r)
        print(len(F), 'funciones a los', round(time.time() - t0), 's', flush=True)
        entra = {n: a['entra'] for n, a in F.items()}
        for n in F:
            if AYUDA.match(n):
                entra[n] = 0
        cambia = True
        while cambia:
            cambia = False
            for n, a in F.items():
                if AYUDA.match(n):
                    continue
                e = entra[n]
                for k, c, ind, se in a['llama']:
                    for x in c:
                        e |= se & entra.get(limpia(x), 0)
                if e != entra[n]:
                    entra[n] = e; cambia = True
        puede = {n: (a['escribe'] | (VOL if any(x[2] for x in a['llama']) else 0)) & ~a['salva'] for n, a in F.items()}
        for n in F:
            if AYUDA.match(n):
                puede[n] = 0
        cambia = True
        while cambia:
            cambia = False
            for n, a in F.items():
                if AYUDA.match(n):
                    continue
                e = puede[n]
                for k, c, ind, se in a['llama']:
                    for x in c:
                        e |= puede.get(limpia(x), 0) & ~a['salva']
                if e != puede[n]:
                    puede[n] = e; cambia = True
        entra = {n: e for n, e in entra.items() if e}
        nv = {n: e & NV for n, e in puede.items() if e & NV}
        print('leen al entrar', len(entra), '| escriben sin guardar un registro que hay que conservar', len(nv))
    pickle.dump(dict(entra=entra, puede=puede), open(salida + '.t', 'wb'))
    print('a los', round(time.time() - t0), 's', flush=True)
    with Pool(9, prepara, (salida + '.t',)) as p:
        deja = {}; ronda = 0; solo = None; por = {}
        while True:
            ronda += 1
            arch = fs if solo is None else [gen + '/' + x for x in sorted({F[n]['archivo'] for n in solo})]
            for r in p.imap_unordered(fich2, [(f, deja, solo) for f in arch]):
                for x in r:
                    por.setdefault(x[0], [])
                if solo is not None:
                    for n in {x[0] for x in r}:
                        por[n] = []
                for x in r:
                    por[x[0]].append(x)
            R = [x for v in por.values() for x in v]
            nuevo = dict(deja)
            for quien, de, q, l in R:
                if de != '?':
                    nuevo[de] = nuevo.get(de, 0) | q
            print('ronda', ronda, 'dejan al salir', len(nuevo))
            if nuevo == deja or ronda > 12:
                break
            solo = {n for n in nuevo if nuevo[n] != deja.get(n)}
            deja = nuevo
    os.remove(salida + '.t'); print('en', round(time.time() - t0), 's')
    pickle.dump(dict(entra=entra, deja=deja, puede=puede, usos=R, raras={n for n, a in F.items() if a['raro']},
                     donde={n: F[n]['donde'] for n in entra}, salva32={n: a['salva32'] for n, a in F.items() if a['salva32']},
                     nv=nv), open(salida, 'wb'))


MACRO = """
// Registros en variables de cada funcion (herramientas/pasadas/registros.py)
#ifndef REX_REGISTRO
#if defined(REX_DEAD_DEFS_POISON)
#define REX_REGISTRO(n) PPCRegister n; n.u64 = 0xDEADBEEFDEADBEEFull
#else
#define REX_REGISTRO(n) PPCRegister n{}
#endif
#endif  // REX_REGISTRO
// (fin de registros.py)
"""
HOJA = re.compile(r'^\s*REX_LEAF_STORE\(\w+, (' + REG + r')\);$')
TARDE = re.compile(r'^(\s*)((?:__imp__)?\w+)\(ctx, base\);\s*$')


def pasa(m, sentido):
    return ' '.join(f'ctx.{n} = n_{n};' if sentido else f'n_{n} = ctx.{n};' for n in NOMBRES if BIT[n] & m)


def aplica_f(nombre, B, d, C):
    """B: lineas entre la cabecera y la llave. Devuelve las nuevas."""
    entra, deja, usos = d['entra'], d['deja'], d['usos_de'].get(nombre, {})
    e = entra.get(nombre, 0); x = deja.get(nombre, 0)
    texto = '\n'.join(B)
    if AYUDA.match(nombre) or nombre in d['raras'] or RARO.search(texto):
        C['sin tocar'] += 1
        return B
    if 'REX_LEAF_LOCAL(' in texto:
        R = []
        for l in B:
            m = HOJA.match(l)
            if m and not BIT[m[1]] & x:
                C['hojas: guardados que sobran'] += 1
                continue
            R.append(l)
        return R
    usa = 0
    for n in USO.findall(texto):
        usa |= BIT[n]
    for c in LLAMA.findall(texto):
        a = ayuda(c)
        if a:
            usa |= a[0] | (BIT['r12'] if c.startswith('__rest') else 0)
    if not usa:
        return B
    usa |= e | x
    r12 = any(m and m[1] == 'r12' and m[2].strip() != 'ctx.lr;' for m in (ENTERO.match(l.strip()) for l in B))
    R = []; escrito = 0; recto = True
    for l in B:
        t = l.strip()
        if 'REX_FUNC_PROLOGUE' in l:
            R.append(l)
            for n in NOMBRES:
                if BIT[n] & usa:
                    R.append(f'\tREX_REGISTRO(n_{n});')
            if e:
                R.append('\t' + pasa(e, 0))
            continue
        if t.startswith('//'):
            R.append(l)
            continue
        if recto:  # el principio de la funcion, hasta el primer salto: guardar en la pila lo de quien llama sobra
            if ETQ.match(t) or t.startswith(('if ', 'goto ', 'switch ', '}', '{')):
                recto = False
            else:
                m = GUARDA.match(t)
                if m and BIT[m[2]] & NV & ~(escrito | e) and not set(USO.findall(m[1])) - {'r12'}:
                    C['guardados que sobran'] += 1
                    continue
                m = ENTERO.match(t) or PARTE.match(t)
                if m:
                    escrito |= BIT[m[1]]
                m = re.match(r'REX_LOAD_F\d+\(ctx\.(' + REG + r')\b', t)
                if m:
                    escrito |= BIT[m[1]]
        m = TARDE.match(l)
        if m:
            c = limpia(m[2]); a = AYUDA.match(c)
            if a and a[2] != 'vmx':
                C[a[1] + a[2]] += 1
                if a[2] == 'gprlr' and a[1] == 'save':
                    R.append('\tREX_STACK_STORE_U32(ctx.r1.u32 + -8, n_r12.u32);')
                elif a[2] == 'gprlr':
                    R.append('\tn_r12.u64 = REX_STACK_LOAD_U32(ctx.r1.u32 + -8);')
                    R.append('\tctx.lr = n_r12.u64;')
                else:
                    R.append('\tctx.fpscr.disableFlushMode();')
                continue
            q = ayuda(c)[0] if a else entra.get(c, 0)
            v = [n for n in NOMBRES if BIT[n] & q & NV]  # quien llamo a esta puede tenerlos en el contexto: se le devuelven
            if v:
                R.append(m[1] + '{ ' + ' '.join(f'const PPCRegister g_{n} = ctx.{n};' for n in v)); C['entregas con vuelta'] += 1
            if q:
                R.append(m[1] + pasa(q, 1)); C['entregas'] += 1
            R.append(l)
            q = 0 if a else usos.get(c, 0) & deja.get(c, 0)
            if q:
                R.append(m[1] + pasa(q, 0)); C['recogidas'] += 1
            if v:
                R.append(m[1] + ' '.join(f'ctx.{n} = g_{n};' for n in v) + ' }')
            continue
        if 'REX_CALL_INDIRECT_FUNC' in l:
            if r12:  # los trozos de excepcion reciben el marco en r12 y se llaman por puntero
                R.append(re.match(r'\s*', l)[0] + pasa(BIT['r12'], 1)); C['r12 por puntero'] += 1
            R.append(USO.sub(r'n_\1', l))
            continue
        if LLAMA.search(l):
            raise SystemExit(f'{nombre}: llamada en una forma que no espero: {l}')
        l = USO.sub(r'n_\1', l)
        if x and re.search(r'\breturn;', l):
            l = re.sub(r'\breturn;', '{ ' + pasa(x, 1).replace('\\', '') + ' return; }', l)
        R.append(l)
    if x and not any(re.search(r'\breturn;', l) for l in R[-2:]):
        R.append('\t' + pasa(x, 1))
    C['convertidas'] += 1
    return R


def fich3(f):
    d = GLOBAL; C = collections.Counter()
    s = open(f, encoding='utf-8', errors='replace', newline='').read(); nl = '\r\n' if '\r\n' in s else '\n'
    s = s.replace('\r', '').split('\n')
    if any('REX_REGISTRO(' in l for l in s):
        return os.path.basename(f) + ': ya estaba', C
    R = []; i = 0
    while i < len(s):
        m = FUNC.match(s[i])
        if m:
            z = i + 1
            while s[z] != '}':
                z += 1
            R.append(s[i]); R += aplica_f(m[1], s[i + 1:z], d, C); R.append('}')
            i = z + 1
            continue
        R.append(s[i]); i += 1
    open(f, 'w', encoding='utf-8', newline='').write(nl.join(R))
    return '', C


def aplica(pkl, gen, solo):
    d = pickle.load(open(pkl, 'rb')); U = {}
    for quien, de, q, l in d['usos']:
        if de != '?':
            U.setdefault(quien, {}); U[quien][de] = U[quien].get(de, 0) | q
    d['usos_de'] = U
    pickle.dump(d, open(pkl + '.a', 'wb')); C = collections.Counter()
    fs = [f for f in sorted(glob.glob(gen + '/thecrew_recomp.*.cpp'), key=os.path.getsize, reverse=True)
          if not solo or os.path.basename(f) in solo]
    with Pool(9, prepara, (pkl + '.a',)) as p:
        for aviso, c in p.imap_unordered(fich3, fs):
            C += c
            if aviso:
                print(aviso)
    os.remove(pkl + '.a')
    h = gen + '/thecrew_pch.h'; t = open(h, encoding='utf-8', newline='').read()
    if 'REX_REGISTRO' not in t:
        open(h, 'w', encoding='utf-8', newline='').write(t.rstrip() + '\n' + MACRO)
    print(dict(C))


if __name__ == '__main__':
    if sys.argv[1] == 'aplica':
        aplica(sys.argv[2], sys.argv[3], sys.argv[4:])
    if sys.argv[1] == 'analiza':
        analiza(sys.argv[2], sys.argv[3])
