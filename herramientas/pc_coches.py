"""Lee por su nombre los archivos de coches de la copia de PC y de la de Xbox 360 (las dos, del usuario; ver docs/WILDRUN.md).
  python -X utf8 herramientas/pc_coches.py --indice       apunta que archivo esta en cada .fat (se hace solo la primera vez)"""
import sys,os,struct,pickle,collections,glob
sys.path.insert(0,'herramientas'); import nombres as N
D='pc-origen/The Crew (Worldwide)/data_win32/'; IND='herramientas/.indice-pc.pkl'
ORIGINAL=next((d for d in(os.environ.get('CREW_DATOS',''),'pc/usuario','switch/consola/thecrew/datos') if d and os.path.isdir(d)),'switch/consola/thecrew/datos')      # la 360 instalada (instala.py), sin coches anadidos
X=glob.glob(ORIGINAL+'/0000000000000000/555308CB/00000002/*/data_xenon/**/*.fat',recursive=True)
def apunta():
    """({clave: (fat, comprimido, tamano)} de PC, el ultimo parche manda; {clave: (fat, comprimido)} de la 360, con los del disco)"""
    from fat_cambia import indice
    p={int(h,16):(f,n,t) for f in('startchunk_patch','startchunk_patch_1','common_patch','common_patch_1','world_patch','world_patch_1','vehicles','vehicles_patch','vehicles_patch_1','global','global_patch','global_patch_1') for h,(_,_,t,n,_) in indice(D+f+'.fat')[1].items()}; x={}
    for f in X+glob.glob('juego/disco2/data_xenon/**/*.fat',recursive=True):
        for h,(_,_,_,n,_) in indice(f)[1].items(): x.setdefault(int(h,16),(os.path.basename(f)[:-4],n))
    return p,x
if not os.path.exists(IND) or sys.argv[1:]==['--indice']: pickle.dump(apunta(),open(IND,'wb'))
pc,x=pickle.load(open(IND,'rb'))[:2]; nx=N.nombres()
def lzo(a,n):
    o=bytearray(); i=0; st=0; L=len(a)
    def ext(b):
        nonlocal i; t=b
        while a[i]==0: t+=255; i+=1
        t+=a[i]; i+=1; return t
    if a[0]>17: t=a[0]-17; i=1; o+=a[i:i+t]; i+=t; st=t if t<4 else 4
    while 1:
        t=a[i]; i+=1
        if t<16:
            if st==0:
                if t==0: t=ext(15)
                o+=a[i:i+t+3]; i+=t+3; st=4; continue
            if st==4: m=0x801+(t>>2)+(a[i]<<2); l=3
            else: m=1+(t>>2)+(a[i]<<2); l=2
            i+=1; nx=t&3
        elif t>=64: m=1+((t>>2)&7)+(a[i]<<3); i+=1; l=(t>>5)+1; nx=t&3
        elif t>=32:
            t&=31
            if t==0: t=ext(31)
            l=t+2; m=1+((a[i]|a[i+1]<<8)>>2); nx=a[i]&3; i+=2
        else:
            h=(t&8)<<11; t&=7
            if t==0: t=ext(7)
            l=t+2; m=h+((a[i]|a[i+1]<<8)>>2); nx=a[i]&3; i+=2
            if not m: return bytes(o)
            m+=0x4000
        p=len(o)-m
        if m>=l: o+=o[p:p+l]
        else:
            for _ in range(l): o.append(o[p]); p+=1
        o+=a[i:i+nx]; i+=nx; st=nx
IDX={}
def lee(fat,c):
    if fat not in IDX:
        b=open(fat,'rb').read(); IDX[fat]={ (e[3]<<32|e[2]):e for e in (struct.unpack_from('<6I',b,16+24*k) for k in range(struct.unpack_from('<I',b,12)[0]))}
    e=IDX[fat].get(c)
    if not e: return None
    with open(fat[:-3]+'dat','rb') as f: f.seek((e[5]<<2)|(e[4]>>30)); a=f.read(e[4]&0x3FFFFFFF)
    return lzo(a,e[0]>>2) if e[0]&3 else a
def depc(n):
    c=N.clave(n); return lee(D+pc[c][0]+'.fat',c) if c in pc else None
def dex(n):
    c=N.clave(n)
    for f in X:
        if os.path.basename(f)[:-4]==x.get(c,('',))[0]:
            r=lee(f,c)
            if r: return r
if __name__=='__main__' and sys.argv[1:]!=['--indice']:
    print('== mazda rx7 en PC'); 
    for n in sorted(k for k in nx if '\\mazda\\rx7\\' in k and N.clave(k) in pc)[:60]:
        i=pc[N.clave(n)]; print('  %8d %s  %s'%(i[2],i[0],n[17:]))
    com=[k for k in nx if N.clave(k) in pc and N.clave(k) in x and k.startswith('graphics\\vehicles\\') and 'common' not in k]
    e=collections.defaultdict(list); [e[k[-3:]].append(k) for k in com]; print({k:len(v) for k,v in e.items()})
    for t in e:
        for n in sorted(e[t])[:2]:
            a,b=depc(n),dex(n); print('--',n[9:],len(a or b''),len(b or b'')); print('  pc ',(a or b'')[:56].hex(' ',4)); print('  360',(b or b'')[:56].hex(' ',4))
