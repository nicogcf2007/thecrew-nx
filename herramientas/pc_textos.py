"""Anade a los textos de la 360 (loc, nbCF: lista de (texto, numero) en orden de numero) los que solo tiene la version de PC."""
import sys,struct; sys.path.insert(0,'herramientas')
from fcb import Fcb,U
TX,NU=0x29d6a3e8,0xbf396750
def textos(b): return {U(dict(h[1])[NU])[0]:dict(h[1])[TX] for h in Fcb(b).raiz[2]}
def anade(b,nuevos):
    """nuevos = {numero: texto en utf-16 terminado en cero}"""
    ya=textos(b); n=sorted(i for i in nuevos if i not in ya)
    if not n: return b
    assert n[0]>max(ya),'el numero %d va en medio'%n[0]
    o,d,k=struct.unpack_from('<2I',b,8)+struct.unpack_from('<I',b,17); assert b[16]==255 and k==len(ya)==d,(b[16],k,len(ya),d); r=[]
    for i in n:
        t=nuevos[i]; assert len(t)<254; r.append(b'\0'+struct.pack('<I',TX)+b'\2'+struct.pack('<I',TX)+bytes([len(t)])+t+struct.pack('<I',NU)+b'\4'+struct.pack('<I',i))
    c=b[:8]+struct.pack('<2I',o+len(n),d+len(n))+b'\xff'+struct.pack('<I',k+len(n))+b[21:]+b''.join(r); z=textos(c); assert z=={**ya,**{i:nuevos[i] for i in n}}; return c
if __name__=='__main__':
    import glob,os
    for f in sorted(glob.glob('juego/ext/loc/*.bin')):
        b=open(f,'rb').read()
        if b[:4]!=b'nbCF' or len(b)<300000: continue
        try: t=textos(b)
        except KeyError: continue
        print(os.path.basename(f)[:16],len(t),max(t),t.get(0x90a9,b'').decode('utf-16le')[:-1])
