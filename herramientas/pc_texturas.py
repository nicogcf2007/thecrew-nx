"""Convierte texturas .xbt de The Crew de PC (DDS) al formato de Xbox 360 (mosaico de Xenos, 1/4 de resolucion).
  python -X utf8 herramientas/pc_texturas.py --prueba RUTA...   convierte texturas que hay en las dos versiones y las compara con la buena"""
import re,sys,struct
import numpy as np
def l2(n): return max(n-1,0).bit_length()
def desp(x,y,pitch,b):
    """GetTiledOffset2D con vectores: x,y en bloques, pitch en bloques, b = log2 de los bytes por bloque"""
    pitch=(pitch+31)&~31; m=((x>>5)+(y>>5)*(pitch>>5))<<(b+7); u=((x&7)+((y&0xE)<<2))<<b
    o=m+((u&~0xF)<<1)+(u&0xF)+((y&1)<<4)
    return ((o&~0x1FF)<<3)+((y&16)<<7)+((o&0x1C0)<<2)+((((y&8)>>2)+(x>>3)&3)<<6)+(o&0x3F)
def cola(w,h,mip):
    """GetPackedMipOffset en bloques de 4x4: (nivel empaquetado?, x, y)"""
    lw,lh=l2(w),l2(h); s=min(lw,lh)
    if s>4+mip: return False,0,0
    base=max(s-4,0); p=mip-base
    if p<3: x,y=(0,16>>p) if lw>lh else (16>>p,0)
    else:
        o=(1<<((lw if lw>lh else lh)-base))>>(p-2); x,y=(o,0) if lw>lh else (0,o)
    return True,x//4,y//4
def niveles(w,h,mips,bb):
    """por nivel: (desplazamiento dentro de los datos, pitch en bloques, x, y, ancho y alto en bloques) y el tamano total; la base y los niveles van en paginas de 4 KB"""
    r=[]; al=lambda v,n:(v+n-1)//n*n; p2=lambda v:1<<l2(v)
    pb=al(max(al(w,128)//4,1),32); alto=al((h+3)//4,32); pos=0; fijo=None
    for k in range(mips):
        em,x,y=cola(w,h,k); bw,bh=((max(w>>k,1)+3)//4,(max(h>>k,1)+3)//4)
        if k==0: r.append((0,pb,x,y,bw,bh)); pos=al(pb*alto*bb,4096); continue
        if em and fijo is not None: r.append((*fijo,x,y,bw,bh)); continue
        n=k if not em else max(min(l2(w),l2(h))-4,0)
        pk=al(max((max(p2(w)>>n,1)+3)//4,1),32); ak=al(max((max(p2(h)>>n,1)+3)//4,1),32); r.append((pos,pk,x,y,bw,bh))
        if em: fijo=(pos,pk)
        pos+=al(pk*ak*bb,4096)
    return r,pos
def v16(a): return a.reshape(-1,2)[:,::-1].reshape(a.shape)
def cabecera(w,h,mips,fmt,bb,g3=0xd10):
    r,tot=niveles(w,h,mips,bb); base=r[1][0] if mips>1 else 0; pitch=(w+127)//128*128//32
    return struct.pack('>13I',3,1,0,0,0,0xffff0000,0xffff0000,0x80000002|pitch<<22,fmt|0x40,(h-1)<<13|(w-1),g3,(mips-1)<<6,(base if mips>1 else 0)|0xa00)
def mosaico(nv,w,h,bb):
    """nv: matrices (alto,ancho,bb) en bloques, ya en el formato final"""
    r,tot=niveles(w,h,len(nv),bb); o=np.zeros(tot,np.uint8); b={8:3,16:4}[bb]
    for (p,pk,x0,y0,bw,bh),m in zip(r,nv):
        y,x=np.mgrid[0:bh,0:bw]; d=p+desp(x+x0,y+y0,pk,b); o[(d[...,None]+np.arange(bb)).ravel()]=v16(np.ascontiguousarray(m[:bh,:bw])).ravel()
    return o.tobytes()
def lee360(b):
    """(w,h,formato,[bloques por nivel]) de un .xbt de 360"""
    g=struct.unpack_from('>6I',b,68); w,h=(g[2]&0x1fff)+1,(g[2]>>13&0x1fff)+1; n=(g[4]>>6&15)+1; f=g[1]&63; bb=8 if f==18 else 16
    d=np.frombuffer(b,np.uint8,offset=92); r,_=niveles(w,h,n,bb); s=[]
    for p,pk,x0,y0,bw,bh in r:
        y,x=np.mgrid[0:bh,0:bw]; q=p+desp(x+x0,y+y0,pk,3 if bb==8 else 4); s.append(v16(d[(q[...,None]+np.arange(bb)).ravel()].reshape(bh,bw,bb)))
    return w,h,f,s
def leepc(a):
    n,=struct.unpack_from('<I',a,8); h,w=struct.unpack_from('<2I',a,n+12); m=max(struct.unpack_from('<I',a,n+28)[0],1); cc=a[n+84:n+88].decode('latin1'); bb=8 if cc=='DXT1' else 16
    p=n+128; s=[]
    if cc not in('DXT1','DXT5','ATI2'): return w,h,cc,None
    for k in range(m):
        bw,bh=(max(w>>k,1)+3)//4,(max(h>>k,1)+3)//4; s.append(np.frombuffer(a,np.uint8,bw*bh*bb,p).reshape(bh,bw,bb)); p+=bw*bh*bb
    return w,h,cc,s
def bc4(b):
    """bloques (...,8) -> (...,16) valores"""
    b=b.astype(np.int32); a0,a1=b[...,0:1],b[...,1:2]; c=sum(b[...,2+i].astype(np.int64)<<(8*i) for i in range(6)); i=np.stack([(c>>(3*k))&7 for k in range(16)],-1)
    t8=np.concatenate([a0,a1]+[((7-k)*a0+k*a1)/7 for k in range(1,7)],-1); t6=np.concatenate([a0,a1]+[((5-k)*a0+k*a1)/5 for k in range(1,5)]+[a0*0,a0*0+255],-1)
    return np.take_along_axis(np.where(a0>a1,t8,t6),i,-1)
def color(b,dxt1=True):
    """bloques de color (...,8) -> (...,16,3)"""
    b=b.astype(np.int64); c0,c1=b[...,0]|b[...,1]<<8,b[...,2]|b[...,3]<<8
    q=lambda c:np.stack([(c>>11&31)*255/31,(c>>5&63)*255/63,(c&31)*255/31],-1); A,B=q(c0),q(c1); g=(c0>c1)[...,None]|(not dxt1)
    t=np.stack([A,B,np.where(g,(2*A+B)/3,(A+B)/2),np.where(g,(A+2*B)/3,0)],-2); i=sum(b[...,4+k]<<(8*k) for k in range(4)); i=np.stack([(i>>(2*k))&3 for k in range(16)],-1)
    return np.take_along_axis(t,i[...,None],-2)
def verde(v):
    """valores (...,16) -> bloque de color con el dato en el canal verde (rojo a 255 y azul a 0, como las de 360)"""
    a,b=v.max(-1),v.min(-1); hi=np.round(a*63/255).astype(np.int64); lo=np.round(b*63/255).astype(np.int64); A,B=hi*255/63,lo*255/63
    p=np.stack([A,B,(2*A+B)/3,(A+2*B)/3],-1); i=np.abs(v[...,None]-p[...,None,:]).argmin(-1); i[hi==lo]=0
    c0,c1=hi<<5|0xF800,lo<<5|0xF800; ix=sum(i[...,k].astype(np.int64)<<(2*k) for k in range(16))
    return np.stack([c0&255,c0>>8,c1&255,c1>>8]+[ix>>(8*k)&255 for k in range(4)],-1).astype(np.uint8)
def nm(b): return np.concatenate([b[...,0:8],verde(bc4(b[...,8:16]))],-1)      # ATI2 (x,y) -> DXT5 (alfa=x, verde=y)
def alfa(v):
    """valores (...,16) de 0 a 255 -> bloque de transparencia de DXT5"""
    a,b=v.max(-1),v.min(-1); a,b=np.round(a).astype(np.int64),np.round(b).astype(np.int64); p=np.stack([a,b]+[((7-k)*a+k*b)/7 for k in range(1,7)],-1); i=np.abs(v[...,None]-p[...,None,:]).argmin(-1); i[a==b]=0
    x=sum(i[...,k].astype(np.int64)<<(3*k) for k in range(16)); return np.stack([a,b]+[x>>(8*k)&255 for k in range(6)],-1).astype(np.uint8)
def tinta(c):
    """colores (...,16,3) de 0 a 255 -> bloque de color de cuatro tonos, entre los dos extremos del eje en el que mas cambian"""
    m=c.mean(-2,keepdims=True); d=c-m; cov=np.einsum('...ki,...kj->...ij',d,d); eje=np.linalg.eigh(cov)[1][...,-1]; t=np.einsum('...ki,...i->...k',d,eje)
    q=lambda x:(lambda y:(y[...,0]*31/255+.5).astype(np.int64)<<11|(y[...,1]*63/255+.5).astype(np.int64)<<5|(y[...,2]*31/255+.5).astype(np.int64))(np.clip(m[...,0,:]+x[...,None]*eje,0,255))
    c0,c1=q(t.max(-1)),q(t.min(-1)); c0,c1=np.maximum(c0,c1),np.minimum(c0,c1); f=lambda c:np.stack([(c>>11&31)*255/31,(c>>5&63)*255/63,(c&31)*255/31],-1); A,B=f(c0),f(c1)
    p=np.stack([A,B,(2*A+B)/3,(A+2*B)/3],-2); i=((c[...,:,None,:]-p[...,None,:,:])**2).sum(-1).argmin(-1); i[c0==c1]=0; x=sum(i[...,k].astype(np.int64)<<(2*k) for k in range(16))
    return np.stack([c0&255,c0>>8,c1&255,c1>>8]+[x>>(8*k)&255 for k in range(4)],-1).astype(np.uint8)
def sueltos(a):
    """los formatos raros de PC, a DXT5: DXT3 y 32 bits sin comprimir"""
    n,=struct.unpack_from('<I',a,8); h,w=struct.unpack_from('<2I',a,n+12); m=max(struct.unpack_from('<I',a,n+28)[0],1); cc=a[n+84:n+88]; p=n+128; s=[]
    bits,*mas=struct.unpack_from('<5I',a,n+88)
    if cc!=b'DXT3' and (bits!=32 or sorted(mas[:3])!=[0xff,0xff00,0xff0000]): return None
    for k in range(m):
        x,y=max(w>>k,1),max(h>>k,1); bw,bh=(x+3)//4,(y+3)//4
        if cc==b'DXT3':
            b=np.frombuffer(a,np.uint8,bw*bh*16,p).reshape(bh,bw,16); p+=b.size; v=np.stack([b[...,j//2]>>(4*(j&1))&15 for j in range(16)],-1)*17.; s.append(np.concatenate([alfa(v),b[...,8:]],-1))
        else:
            v=np.frombuffer(a,'<u4',x*y,p).reshape(y,x); p+=4*x*y; v=np.pad(v,((0,bh*4-y),(0,bw*4-x)),'edge'); d=lambda q:(v&q).astype(np.float64)/(q&-q) if q else np.full(v.shape,255.)
            v=np.stack([d(q) for q in mas],-1).reshape(bh,4,bw,4,4).transpose(0,2,1,3,4).reshape(bh,bw,16,4); s.append(np.concatenate([alfa(v[...,3]),tinta(v[...,:3])],-1))
    return s
def pixeles(b,dxt1):
    """bloques -> (color, transparencia) de 0 a 255, en bloques de 16"""
    return color(b[...,-8:],dxt1),(np.full(b.shape[:2]+(16,),255.) if dxt1 else bc4(b[...,:8]))
def medio(a):
    """color medio de una textura de PC, de 0 a 1; None si es casi todo hueco"""
    w,h,cc,s=leepc(a)
    if s is None or cc=='ATI2': return None
    c=pixeles(s[min(len(s)-1,4)],cc=='DXT1')[0]/255; k=c.mean(-1); return tuple(c[k>.05].mean(0)) if (k>.05).mean()>.2 else None
def metal(r,fuerza=.35):
    """para xbt(cambia=): suma al color el del reflejo r (textura de PC) alli donde es metal; en PC los metales tienen el color a negro"""
    wr,hr,cr,sr=leepc(r)
    if sr is None or cr=='ATI2': return None
    def f(s,cc,w,h):
        o=[]
        for k,b in enumerate(s):
            j=next((i for i in range(len(sr)) if max(wr>>i,1)<=max(w>>k,1)),None)
            if cc not in('DXT1','DXT5') or j is None or sr[j].shape[:2]!=b.shape[:2]: o.append(b); continue
            c,a=pixeles(b,cc=='DXT1'); m,_=pixeles(sr[j],cr=='DXT1'); l=m.mean(-1,keepdims=True)/255; t=np.clip((l-.3)/.2,0,1)*np.clip(1.4-c.mean(-1,keepdims=True)/90,0,1); n=tinta(np.clip(c+fuerza*t*m,0,255))
            q=t.max((-1,-2))>0; n=np.where(q[...,None],n,b[...,-8:]) if cc=='DXT5' else np.where((q&((b[...,0].astype(int)|b[...,1].astype(int)<<8)>(b[...,2].astype(int)|b[...,3].astype(int)<<8)))[...,None],n,b); o.append(np.concatenate([b[...,:8],n],-1) if cc=='DXT5' else n)
        return o
    return f
def brilla(r):
    """para xbt(cambia=): en la mascara de un material de PC, el rojo es sombra; en la 360, cuanto refleja: se quita donde el reflejo r (textura de PC) no es de metal"""
    wr,hr,cr,sr=leepc(r)
    if sr is None or cr=='ATI2': return None
    def f(s,cc,w,h):
        o=[]
        for b in s:
            j=next((x for x in sr if x.shape[:2]==b.shape[:2]),None)
            if cc!='DXT1' or j is None: o.append(b); continue
            c=color(b); l=pixeles(j,cr=='DXT1')[0].mean(-1)/255; c[...,0]*=np.clip((l-.3)/.4,0,1); o.append(tinta(c))
        return o
    return f
def xbt(a,quita=2,cambia=None):
    w,h,cc,s=leepc(a); n,=struct.unpack_from('<I',a,8)
    if s is None: s=sueltos(a)
    if s is None: raise ValueError('formato sin convertir '+repr(cc))
    q=min(quita,len(s)-1); s=s[q:]; w,h=max(w>>q,1),max(h>>q,1)
    if cambia: s=cambia(s,cc,w,h)
    if cc=='ATI2': s=[nm(b) for b in s]
    bb=8 if cc=='DXT1' else 16; f=18 if cc=='DXT1' else 20
    c=a[:4][::-1] if a[:4]==b'TBX\0' else a[:4]
    return b'\0XBT'+struct.pack('>3I',0x0f,0x28,4)+b''.join(a[i:i+4][::-1] for i in range(16,32,4))+a[32:n]+cabecera(w,h,len(s),f,bb)+mosaico(s,w,h,bb)
GOMA=re.compile(r'(?i)\\i_tire\\maps\\\w+_(ao|o|s)(_b)?[.]xbt$')      # las que van en el sitio de la textura de brillo
def goma(b,brillo=40/255):
    """la sombra de una goma de PC (_ao, gris) -> la textura _s de las de 360: rojo y azul la sombra, verde el brillo. Sin esto la goma refleja como un espejo"""
    w,h,f,s=lee360(b); assert f==18; r=[]; m=color(s[0]).reshape(-1,3).mean(0)
    if m[1]<.6*m[0]: return b                       # ya lleva el brillo aparte
    for m in s:
        m=m.astype(np.int64); c=[m[...,0]|m[...,1]<<8,m[...,2]|m[...,3]<<8]; i=sum(m[...,4+k]<<(8*k) for k in range(4)); g=c[0]>c[1]
        d=[x&0xF81F|np.round((x>>5&63)*brillo).astype(np.int64)<<5 for x in c]; i=np.where(g&(d[0]<=d[1]),0,i)
        r.append(np.stack([d[0]&255,d[0]>>8,d[1]&255,d[1]>>8]+[i>>(8*k)&255 for k in range(4)],-1).astype(np.uint8))
    return b[:92]+mosaico(r,w,h,8)
if __name__=='__main__':
    sys.path.insert(0,'herramientas')
    from pc_coches import depc,dex
    val=lambda f,b:np.concatenate([bc4(b[...,:8])[...,None],color(b[...,8:],False)],-1) if f==20 else color(b)
    for n in sys.argv[2:]:
        a,b=depc(n),dex(n); c=xbt(a); C,B=lee360(c),lee360(b); d=[i for i in range(92) if c[i]!=b[i]]
        print('##',n[-70:],leepc(a)[:3],'bytes',len(c),len(b),'cabecera distinta en',d); 
        if C[:3]!=B[:3]: print('   tamano',C[:3],B[:3]); continue
        for k,(p,q) in enumerate(zip(C[3],B[3])):
            e=np.abs(val(C[2],p)-val(B[2],q)); print('   nivel %d %4dx%-4d bloques iguales %3.0f%%  error medio por canal'%(k,p.shape[1]*4,p.shape[0]*4,100*(p==q).all(-1).mean()),np.round(e.reshape(-1,e.shape[-1]).mean(0),1),'medias',np.round(val(C[2],p).reshape(-1,e.shape[-1]).mean(0)),np.round(val(B[2],q).reshape(-1,e.shape[-1]).mean(0)))
