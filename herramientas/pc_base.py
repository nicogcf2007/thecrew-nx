"""El mapa de PC de antes de Wild Run, para saber que piezas anadio (pc_mapa.py compara los dos): de los zone_*.dat (decenas de GB) guarda solo los archivos del mapa.
  7z x -so COPIA.7z RUTA/uno.dat RUTA/otro.dat | python -X utf8 herramientas/pc_base.py CARPETA_FAT SALIDA uno=BYTES otro=BYTES
CARPETA_FAT: donde estan los .fat, ya sacados. Lee por la entrada estandar los .dat seguidos, en el orden en que se nombran, con su tamano. Necesita
%TEMP%/quiero.pkl: las claves (hexadecimal) que se quieren guardar."""
import sys,os,struct,pickle
D=sys.argv[1]; S=sys.argv[2]; L=sys.argv[3:]
Q={int(k,16) for k in pickle.load(open(os.environ['TEMP']+'/quiero.pkl','rb'))}
f=sys.stdin.buffer
for n in L:
    w,t=n.split('='); t=int(t); b=open(D+w+'.fat','rb').read(); c,=struct.unpack_from('<I',b,12)
    E=[struct.unpack_from('<6I',b,16+24*k) for k in range(c)]; E=[e for e in E if (e[3]<<32|e[2]) in Q]; E.sort(key=lambda e:(e[5]<<2)|(e[4]>>30))
    pos=0; o=open(S+w+'.dat','wb'); R=[]
    for e in E:
        a=(e[5]<<2)|(e[4]>>30); m=e[4]&0x3FFFFFFF
        if a<pos: print('retroceso',w,a,pos); continue
        while pos<a: x=f.read(min(a-pos,1<<20)); assert x; pos+=len(x)
        x=f.read(m); assert len(x)==m; pos+=m; p=o.tell(); o.write(x); o.write(b'\0'*(-len(x)%16)); R.append((e[2],e[3])); R[-1]=(e[0],e[1],e[2],e[3],(p&3)<<30|m,p>>2)
    while pos<t: x=f.read(min(t-pos,1<<20)); assert x,(pos,t); pos+=len(x)
    o.close(); k=sorted(R,key=lambda e:(e[3]<<32|e[2])); open(S+w+'.fat','wb').write(b[:12]+struct.pack('<I',len(k))+b''.join(struct.pack('<6I',*e) for e in k)+b[16+24*c:]); print(w,len(R),flush=True)
print('fin',flush=True)
