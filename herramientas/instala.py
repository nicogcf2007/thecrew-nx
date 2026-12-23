"""Coloca los 5 paquetes en la carpeta de contenido, con su cabecera. Omite lo ya copiado.
  python instala.py              para Xenia: xenia/content
  python instala.py pc/usuario   para la version de PC o de Switch (cabeceras de 328 bytes, las que espera ReXGlue)"""
import os,sys,struct,runpy
m=runpy.run_path("herramientas/stfs.py")
R=(sys.argv[1] if len(sys.argv)>1 else "xenia/content")+"/0000000000000000/555308CB";FIN=b"" if len(sys.argv)>1 else struct.pack(">I",0xFFFFFFFF)
for d,o,n in m["P"]:
    f=open(m["ISO"]%d,"rb");f.seek(o+0x411);t=f.read(256).decode("utf-16-be").split("\0")[0]
    os.makedirs(R+"/Headers/00000002",exist_ok=True)
    c=struct.pack(">II",1,2)+t.encode("utf-16-be").ljust(256,b"\0")+n.encode().ljust(42,b"\0")
    c=c.ljust(0x138,b"\0")+struct.pack(">QII",0,0x555308CB,0)
    open(f"{R}/Headers/00000002/{n}.header","wb").write(c+FIN)
    for r,ini,tam in m["tabla"](f,o):
        s=f"{R}/00000002/{n}/{r}"
        if os.path.exists(s) and os.path.getsize(s)==tam: continue
        os.makedirs(os.path.dirname(s),exist_ok=True)
        with open(s+".tmp","wb") as g:
            for b in m["leer"](f,o,ini,tam): g.write(b)
        os.replace(s+".tmp",s)
    print(n,t,"listo",flush=True)
