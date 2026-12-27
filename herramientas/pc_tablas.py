"""Tablas de coches y piezas de The Crew (Item, VehicleConfig, Model...: un archivo por tabla en global_db). 360 en big endian, PC en little endian.
Cabecera de 32 bytes, nombre de 32, 44 por columna (tipo, tamano, clave, nombre) y filas con 16 bytes por celda (el valor en los 8 ultimos o en 4)."""
import struct
def lee(b,e=None):
    e=e or ('>' if b[:4]==b'\0\2\x24\xdb' else '<')
    h=struct.unpack_from(e+'8I',b); n=b[32:64].split(b'\0')[0].decode('latin1')
    if h[0]!=0x224db or h[5]!=44*h[3]: return None
    c=[(b[76+44*i:108+44*i].split(b'\0')[0].decode('latin1'),)+struct.unpack_from(e+'3I',b,64+44*i) for i in range(h[3])]
    a=16*len(c); p=64+h[5]
    return n,h,c,[b[p+a*i:p+a*i+a] for i in range(h[4])]

TABLAS={'Item':('9A8A49EB2F7B2742','ModelID'),'VehicleConfig':('4C9C251098AC378D','CarModel'),'DressList':('23C6ACF9BEAD0D01','ModelId'),
        'Rim':('A5CA1EEB2A384164','ModelId'),'Color':('B2952BC51A6BCD76','ModelId'),'Sticker':('CAFEB11FC697B05E','ModelId'),
        'CarInteriorPattern':('C2E0A5672130A565','ModelId'),'Model':('E8E053BAC512EBAA','id')}
def valor(c): return struct.unpack_from('>Q',c,8)[0]
def anade(b,a,columna,modelos,vale=lambda i:True):
    """La tabla b (360) con las filas de la tabla a (PC) de esos modelos que le falten; las columnas se casan por su nombre"""
    n,h,cb,fb=lee(b); _,_,ca,fa=lee(a); sitio={c[0]:i for i,c in enumerate(ca)}; q=sitio[columna]; k=0 if cb[0][3] else None
    vacia=dict((c[0],b'\0'*16) for c in cb); ya=set(fb); ids={x[:16] for x in fb} if k==0 else set(); m=[]
    for f in fa:
        cel=[f[16*i:16*i+16] for i in range(len(ca))]
        if valor(cel[q]) not in modelos: continue
        x=b''.join(cel[sitio[c[0]]] if c[0] in sitio else vacia[c[0]] for c in cb)
        if x in ya or x[:16] in ids or (k==0 and not vale(valor(x))): continue
        m.append(x)
    r=sorted(fb+m,key=lambda x:[valor(x[i:i+16]) for i in range(0,len(x),16)][:1 if k==0 else 2]) if m else fb   # van en orden de id
    g=bytearray(b[:64+h[5]]); struct.pack_into('>I',g,16,len(r)); struct.pack_into('>I',g,24,len(r)*16*len(cb))
    return bytes(g)+b''.join(r),len(m)
def fusiona(db360,dbpc,modelos,fichas='E26D62BE1730A8AA'):
    """{'HASH16': bytes} con las tablas que cambian. Solo entran las piezas que la 360 ya tiene descritas (en su archivo de fichas)"""
    import os
    e=open(os.path.join(db360,fichas+'.bin'),'rb').read(); r={}; cuenta={}
    for t,(h,c) in TABLAS.items():
        b=open(os.path.join(db360,h+'.bin'),'rb').read(); assert lee(b)[0]==t
        x,n=anade(b,open(os.path.join(dbpc,h+'.bin'),'rb').read(),c,modelos,lambda i:struct.pack('>I',i&0xffffffff) in e)
        cuenta[t]=n
        if n: r[h]=x
    return r,cuenta
if __name__=='__main__':
    # Sin filas nuevas la tabla sale identica: python -X utf8 herramientas/pc_tablas.py
    for t,(h,c) in TABLAS.items():
        b=open('juego/ext/global_db/%s.bin'%h,'rb').read(); a=open('pc-origen/ext/global_db_patch/%s.bin'%h,'rb').read()
        assert anade(b,a,c,set())[0]==b,t
        _,_,k,f=lee(b); assert len(b)==64+44*len(k)+16*len(k)*len(f) and f==sorted(f,key=lambda x:[valor(x[i:i+16]) for i in range(0,len(x),16)][:1 if k[0][3] else 2]),t
    print('tablas: bien')
