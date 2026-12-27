import sys,struct,collections
sys.path.insert(0,'herramientas'); from pc_malla import *
def skid(d,e):
    p=[t for t in tr(d,e)[0] if t[0]=='SKID'][0][5]+20; n,=struct.unpack_from(e+'I',d,p); return [struct.unpack_from(e+'I2H',d,p+4+8*k) for k in range(n)]
def clus(d,e):
    p=[t for t in tr(d,e)[0] if t[0]=='SKND'][0][5]+20; assert d[p:p+4] in(b'CLUS',b'SULC'),d[p:p+4]; sz,=struct.unpack_from(e+'I',d,p+8); q=p+20; G=[]
    while q<p+sz:
        n,=struct.unpack_from(e+'I',d,q); q+=4; g=[]
        for _ in range(n):
            if e=='<': m,t1,t2,ni,st,nv,fl=struct.unpack_from('<4I2HI',d,q); q+=24; g.append((m,t1,t2,ni,st,nv,fl,None))
            else:
                m,z,t1,t2,ni,st,nv,fl=struct.unpack_from('>2H3I3H',d,q); pal=struct.unpack_from('>48H',d,q+22); fin,=struct.unpack_from('>H',d,q+118); q+=120; g.append((m,t1,t2,ni,st,nv,fl,[x for x in pal if x!=0xffff],z,fin))
        G.append(g)
    n,=struct.unpack_from(e+'I',d,q); return G,n,q+4
if __name__=='__main__':
    n='graphics\\vehicles\\abarth\\500\\01-full_stock\\01-full_stock_body\\body_00.xbg'
    for s,d,e in(('pc',depc(n),'<'),('360',dex(n),'>')):
        S=skid(d,e); G,k,q=clus(d,e); L=lods(d,e)[0]; print('##',s,'skins',len(S),len(G),k)
        us=collections.defaultdict(list)
        for i,l in enumerate(L):
            for x in l['dib']: us[x[1]].append((i,x[2]))
        for i,h in enumerate(S): print('  ',i,'%08X'%h[0],h[1:],'lod',sorted({a for a,_ in us[i]}),[c[:8] if c[7] is None else c for c in G[i]][:5])
    a=depc(n);b=dex(n);h={x[0] for x in skid(a,'<')}; hb={x[0] for x in skid(b,'>')}; print('comunes',len(h&hb),'solo 360',['%08X'%x for x in hb-h])
