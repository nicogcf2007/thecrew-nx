"""Comprueba los registros locales de loop_locals.py en todo el arbol: comprueba_locales.py CARPETA
Por cada registro r con local ll_r se sigue el flujo: ctx.r y ll_r valen o no valen en cada punto (IN: ll=ctx; OUT: ctx=ll; una
escritura deja sin valor al otro). Leer uno que no vale es un error; una llamada o un return leen todos los ctx."""
import re,sys,glob
from multiprocessing import Pool
TOK=re.compile(r'\b(?:ctx\.|ll_)([rfv]\d+|cr\d|xer|ctr|fpscr|lr|vscr_sat)\b')
LAB=re.compile(r'^(loc_\w+):$');GOTO=re.compile(r'\bgoto (loc_\w+);')
ASG=re.compile(r'^\s*(ctx\.|ll_)(\w+?)\.(?:u64|s64|f64)\s*=(?!=)\s*(.*)$')
ASGV=re.compile(r'^\s*simde_mm_store\w*\(\s*(?:\([^)]*\)\s*)?&?(ctx\.|ll_)(v\d+)\b[^,]*,(.*)$')
LLAMA=re.compile(r'\(ctx, base\)|REX_CALL|\(ctx\b|\bctx\)')
def func(nombre,B):
    L={m[1] for l in B for m in [re.match(r'\tREX_LOOP_LOCAL\(\w+, ll_(\w+), ',l)] if m}
    if not L:return []
    idx={r:i for i,r in enumerate(sorted(L))};n=len(idx);T=(1<<n)-1
    lab={};ops=[]
    for k,l in enumerate(B):
        m=LAB.match(l)
        if m:lab[m[1]]=k
    sw=None;suc=[];efe=[]
    casos={}
    for k,l in enumerate(B):
        c=l.strip();s=[k+1] if k+1<len(B) else [];e=()
        if c.startswith('//') or not c:pass
        elif re.match(r'switch \(',c):
            z=next(j for j in range(k,len(B)) if B[j].rstrip()=='\t}');s=[j for j in range(k,z) if B[j].strip().startswith(('case ','default:'))]
        elif c.startswith('__builtin_trap') or c.startswith('REX_FATAL'):s=[]
        else:
            g=[lab[x] for x in GOTO.findall(l) if x in lab]
            if c.startswith('goto '):s=g
            elif g:s=s+g
            if c.startswith('return'):s=[]
        suc.append(s)
        if not c.startswith('//') and c:
            m=re.match(r'REX_LOOP_(IN|OUT)\((?:ll_|ctx\.)(\w+)',c)
            if m:e=[(m[1],idx[m[2]])]
            elif c.startswith('REX_LOOP_LOCAL'):e=()
            else:
                e=[]
                x=l
                d=re.match(r'^\s*REX_DEAD_DEF\(\w+, (.*)\);$',l)
                if d:x=d[1]+';'
                m=ASG.match(x) or ASGV.match(x);w=None
                if m:w=(m[1],m[2]);x=m[3]
                for t in re.finditer(r'\b(ctx\.|ll_)(\w+)',x):
                    if t[2] in idx:e.append(('RC' if t[1]=='ctx.' else 'RL',idx[t[2]]))
                if LLAMA.search(x) or c.startswith('return'):e.append(('TODO',0))
                if w and w[1] in idx:e.append(('WC' if w[0]=='ctx.' else 'WL',idx[w[1]]))
                elif not w:
                    m=re.match(r'^\s*(?:--|\+\+)?(ctx\.|ll_)(\w+)\.[\w.\[\]]+\s*(?:[-+*/|&^]|<<|>>)?=(?!=)',l) or re.match(r'^\s*(?:--|\+\+)(ctx\.|ll_)(\w+)',l)
                    if m and m[2] in idx:e.append(('WC' if m[1]=='ctx.' else 'WL',idx[m[2]]))
                # escrituras por macro: REX_LOAD_F32(ll_f0, ..) y demas quedan como lectura (exige valor: puede dar falsos avisos)
        efe.append(e)
    E=[None]*len(B);E[0]=(T,0);cola=[0];mal={}
    while cola:
        k=cola.pop();c,l=E[k]
        for o,i in efe[k]:
            b=1<<i
            if o=='IN':
                if not c&b:mal[k]=('IN sin ctx',i)
                l|=b;c|=b
            elif o=='OUT':
                if not l&b:mal[k]=('OUT sin ll',i)
                c|=b;l|=b
            elif o=='RC' and not c&b:mal[k]=('lee ctx viejo',i)
            elif o=='RL' and not l&b:mal[k]=('lee ll sin cargar',i)
            elif o=='TODO' and c!=T:mal[k]=('sale o llama con ctx viejo',(~c&T).bit_length()-1)
            elif o=='WC':c|=b;l&=~b
            elif o=='WL':l|=b;c&=~b
        for s in suc[k]:
            v=E[s];n2=(c,l) if v is None else (v[0]&c,v[1]&l)
            if n2!=v:E[s]=n2;cola.append(s)
    R=sorted(idx,key=idx.get)
    return [(nombre,k,q,R[i],B[k].strip()[:110]) for k,(q,i) in sorted(mal.items())]
def fich(f):
    s=open(f,encoding='utf-8',errors='replace').read().replace('\r','').split('\n');r=[];i=0;n=0
    while i<len(s):
        m=re.match(r'DEFINE_REX_FUNC\((\w+)\) \{',s[i])
        if m:
            z=next(j for j in range(i,len(s)) if s[j]=='}');n+=any('REX_LOOP_LOCAL(' in x for x in s[i:i+60])
            r+=[(f.split('.')[-2],)+x for x in func(m[1],s[i:z+1])];i=z
        i+=1
    return n,r
if __name__=='__main__':
    F=glob.glob(sys.argv[1]+'/*_recomp.*.cpp');n=0;R=[]
    with Pool(4) as p:
        for a,b in p.imap_unordered(fich,F,4):n+=a;R+=b
    print(n,'funciones con locales;',len(R),'avisos en',len({x[1] for x in R}))
    import collections;print(collections.Counter(x[3] for x in R))
    vistos=set()
    for x in R:
        if x[1] not in vistos:vistos.add(x[1]);len(vistos)<=25 and print(*x)
