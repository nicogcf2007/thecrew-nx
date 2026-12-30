"""Bancos de sonido de PC en IMA ADPCM -> Vorbis. El FMOD de la 360 lee XMA y Vorbis, pero no trae descodificador de ADPCM: los coches con uno de esos
bancos (F40, M4, BRZ, Sagaris...) se quedaban sin motor. Necesita ffmpeg con libvorbis.
  python -X utf8 herramientas/pc_adpcm.py ORIGEN.fat DESTINO.fat [CALIDAD]     pasa todos los que haya en ese .fat
FMOD guarda de cada sonido solo los paquetes de audio (tamano de 16 bits y datos) y el CRC32 de la cabecera de codigos de libvorbis, que busca en una
tabla que lleva dentro: las de libvorbis con calidades 0 a 10 estan todas (comprobado con las 161 del ejecutable de la 360)."""
import struct,subprocess,sys,os,zlib,numpy as np
PASO=[7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767]
PASO=np.array(PASO); SALTO=np.array([-1,-1,-1,-1,2,4,6,8]*2); HZ={1:8000,2:11000,3:11025,4:16000,5:22050,6:24000,7:32000,8:44100,9:48000}
def ima(b,ch,n):
    """bloques de 36 bytes por canal: primera muestra e indice, y 64 pasos de 4 bits (el ultimo no se usa) -> (pcm16, encaje entre bloques: ~1 si esta bien leido, <0,2 si no)"""
    m=len(b)//(36*ch); a=np.frombuffer(b[:m*36*ch],np.uint8).reshape(m,9,ch,4) if ch>1 else np.frombuffer(b[:m*36],np.uint8).reshape(m,9,1,4); o=np.zeros((m,64,ch),np.int16); bien=1.
    for c in range(ch):
        k=a[:,0,c]; p=k[:,:2].copy().view('<i2')[:,0].astype(np.int64); i=np.clip(k[:,2].astype(np.int64),0,88); d=a[:,1:,c].reshape(m,32); q=np.stack([d&15,d>>4],2).reshape(m,64); ini=p
        for j in range(64):
            o[:,j,c]=p; s=PASO[i]; x=q[:,j].astype(np.int64); e=(s>>3)+np.where(x&1,s>>2,0)+np.where(x&2,s>>1,0)+np.where(x&4,s,0); p=np.clip(p+np.where(x&8,-e,e),-32768,32767); i=np.clip(i+SALTO[x],0,88)
        if m>8:      # el salto de un bloque al siguiente no puede ser mayor que los de dentro (los bloques van sueltos: no encajan al milimetro)
            y=np.diff(o[...,c].astype(np.int64)); bien=min(bien,1/max(1e-9,float(np.sqrt(((o[1:,0,c].astype(np.int64)-o[:-1,63,c])**2).mean()))/max(1.,float(np.sqrt((y**2).mean())))))
    return o.reshape(-1,ch)[:n],bien
def paquetes(o):
    p=0; r=[]; a=b''
    while p<len(o):
        k=o[p+26]; s=o[p+27:p+27+k]; p+=27+k
        for x in s:
            a+=o[p:p+x]; p+=x
            if x<255: r.append(a); a=b''
    return r
def vorbis(pcm,hz,ch,q):
    """(crc de la cabecera de codigos, tabla de saltos [(muestra, sitio)], paquetes con su tamano)"""
    o=subprocess.run(['ffmpeg','-v','error','-f','s16le','-ar',str(hz),'-ac',str(ch),'-i','-','-c:a','libvorbis','-q:a',str(q),'-f','ogg','-'],input=pcm.astype('<i2').tobytes(),capture_output=True,check=True).stdout
    id_,_,cab,*l=paquetes(o); corto,largo=1<<(id_[28]&15),1<<(id_[28]>>4); assert (corto,largo)==(256,2048),(corto,largo)      # los que da por hechos FMOD
    n=ant=0; t=[]; d=b''; sig=43520
    for x in l:
        b=largo if x[0]&2 else corto; n+=ant//4+b//4 if ant else 0; ant=b
        if n>=sig and n<len(pcm): t.append((n,len(d))); sig=n+44032
        d+=struct.pack('<H',len(x))+x
    assert n>=len(pcm),(n,len(pcm)); return zlib.crc32(cab),t,d
def es_ima(b): return b[:4]==b'FSB5' and struct.unpack_from('<I',b,24)[0]==7
def pasa(b,q=5):
    """banco FSB5 en ADPCM -> en Vorbis, con los mismos nombres, frecuencias, muestras y resumen (el proyecto .fev lo comprueba)"""
    v,n,sh,nom,datos,modo=struct.unpack_from('<6I',b,4); assert es_ima(b) and v==1; o=60; S=[]; D=60+sh+nom
    for _ in range(n):
        w,=struct.unpack_from('<Q',b,o); o+=8; mas=w&1; hz=HZ.get(w>>1&15,48000); tr=[]
        while mas:
            c,=struct.unpack_from('<I',b,o); mas=c&1; z=c>>1&0xffffff; tr.append((c>>25,b[o+4:o+4+z])); o+=4+z
            if c>>25==2: hz,=struct.unpack('<I',tr[-1][1][:4])
        assert all(t!=1 for t,_ in tr); S.append((w,hz,1+(w>>5&1),(w>>6&0xfffffff)*16,w>>34,tr))
    cab=b''; d=b''
    for w,hz,ch,sitio,k,tr in S:
        pcm,bien=ima(b[D+sitio:D+sitio+-(-k//64)*36*ch],ch,k); assert bien>.3 and len(pcm)==k,(bien,len(pcm),k)
        crc,t,x=vorbis(pcm,min((32000,44100,48000),key=lambda y:abs(y-hz)),ch,q); tr=tr+[(11,struct.pack('<2I',crc,8*len(t))+b''.join(struct.pack('<2I',*y) for y in t))]
        cab+=struct.pack('<Q',w&0x3e|1|(len(d)//16)<<6|k<<34)+b''.join(struct.pack('<I',(i<len(tr)-1)|len(y)<<1|z<<25)+y for i,(z,y) in enumerate(tr)); d+=x+b'\0'*(2+-(len(x)+2)%32)
    nombres=b[60+sh:D].rstrip(b'\0')+b'\0'; nombres+=b'\0'*(-(60+len(cab)+len(nombres))%32)
    return b[:4]+struct.pack('<7I',v,n,len(cab),len(nombres),len(d),15,1)+b[32:60]+cab+nombres+d
if __name__=='__main__':
    sys.path.insert(0,'herramientas'); from fat_cambia import indice,cambia; from concurrent.futures import ThreadPoolExecutor
    a,z=sys.argv[1:3]; q=float(sys.argv[3]) if len(sys.argv)>3 else 5; g=open(a[:-4]+'.dat','rb'); r={}
    for h,(_,e,_,n,p) in indice(a)[1].items():
        g.seek(p); c=g.read(28)
        if e==0 and es_ima(c): g.seek(p); r[h]=g.read(n)
    with ThreadPoolExecutor(3) as x: s=dict(zip(r,x.map(lambda b:pasa(b,q),r.values())))
    print(len(s),'bancos: %d KB -> %d KB'%(sum(map(len,r.values()))//1024,sum(map(len,s.values()))//1024)); cambia(a,z,s)
