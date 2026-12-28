"""Todos los vehiculos que tiene la copia de PC y no la 360, de una vez: coches y motos (estas, con pc_moto.py).
  python -X utf8 herramientas/pc_todo.py ORIGEN DESTINO [--solo ID,ID...] [--sin ID,ID...]     (carpetas data_xenon, como pc_monta.py; ID de modelo, en hexadecimal)
Escribe en DESTINO/coches.txt la lista: modelo, kit, nombre. Los kits van en thecrew_coches_extra.
Las preparaciones de Wild Run (Monster, Drift, Drag) no existen en la 360: cada coche que las tiene se copia como un modelo aparte, con esa preparacion de serie."""
import os,sys,struct; sys.path.insert(0,'herramientas')
import pc_tablas as Tb, pc_monta as Mo, pc_moto as Bi, nombres as N
from pc_moto import cambia_ids,busca,dato,filas
from fcb import h32
NUEVO=0x7e20000; SERIE=0x37568e; VESTIDOS={0x7938315:' MONSTER',0x7938316:' DRIFT',0x7938317:' DRAG'}; MOTO=3111815039; TEXTO=60000
CONOCIDOS={0x78ff059:'mazda\\rx7',0x79033a7:'chevrolet\\c7',0x7902ae4:'cadillac\\eldorado_57',0x79036a1:'nissan\\240z',0x7926525:'mini\\countryman',0x791102b:'mercedes\\300slr',
  0x7927764:'mercedes\\slr722',0x7903a3c:'ruf\\rt35',0x7926653:'aston-martin\\vanquish',0x7926061:'bmw\\x6m',0x79036a2:'lotus\\exige_s',0x7903a3d:'lotus\\evora_gte'}
def prepara(coches,lista,solo,sin,F):
    def antes(P,T):
        tab=lambda t:Tb.lee(T[Tb.TABLAS[t][0]]); val=lambda f,i:Tb.valor(f[16*i:16*i+16]); col=lambda t:[c[0] for c in tab(t)[2]]
        cm,cv=col('Model'),col('VehicleConfig'); im,iv=cm.index('VehicleType'),cv.index('StarterkitLevel'); mod={val(f,0):f for f in tab('Model')[3]}; cfg=tab('VehicleConfig')[3]
        vale=lambda i:(not solo or i in solo) and i not in sin
        def texto(e):      # las ediciones (el Mini S 2010 de calle) no lo repiten: es el de la ficha de la que salen
            q=dict(e[1]); u=lambda k:int.from_bytes(q[h32(k)][:4],'little') if h32(k) in q else 0
            return u('ModelNameTextID') or (texto(P[u('FatherArchetypeID')]) if u('FatherArchetypeID') in P else 0)
        nm=[];nc=[];nd=[];np={t:[] for t in('Item','Rim','Color','Sticker','CarInteriorPattern')}; hechas=set(); num=-1; fila={t:{val(x,0):x for x in tab(t)[3]} for t in np}
        def cita(e,o):
            o|={int.from_bytes(d,'little') for _,d in e[1] if len(d)==8}; [cita(h,o) for h in e[2]]; return o
        for m,f in mod.items():
            ks=sorted((val(x,iv),val(x,0),val(x,2),x) for x in cfg if val(x,1)==m)
            if val(f,im)==MOTO or m not in P: continue
            serie=next((k for _,k,d,_ in ks if d==SERIE),0)
            if (m not in F or m in CONOCIDOS) and serie and vale(m): coches.append((CONOCIDOS.get(m,'nuevo\\%x'%m),m,[serie])); lista.append((m,serie,texto(P[m]),''))
            for d,s in VESTIDOS.items():
                z=[k for _,k,e,_ in ks if e==d]
                if not z: continue
                num+=1; n=NUEVO+16*num; t=TEXTO+num      # siempre el mismo numero, se traigan los que se traigan: la partida guarda el coche por el
                if not vale(m): continue
                e=P[n]=cambia_ids(P[m],{m:n}); viejo=texto(e); e[1][:]=[(c,x) for c,x in e[1] if c!=h32('ModelNameTextID')]+[(h32('ModelNameTextID'),t.to_bytes(4,'little'))]; Mo.TEXTOS[t]=(viejo,s)
                P[n+1]=cambia_ids(P[z[-1]],{z[-1]:n+1,m:n,d:SERIE})
                g=bytearray(f)
                for i in range(len(cm)):
                    if val(f,i)==m: struct.pack_into('>Q',g,16*i+8,n)
                nm.append(bytes(g)); g=bytearray(next(x for _,k,_,x in ks if k==z[-1])); [struct.pack_into('>Q',g,16*i+8,v) for i,v in((0,n+1),(1,n),(2,SERIE))]; nc.append(bytes(g))
                # las piezas del kit estan en las tablas a nombre del coche de siempre: si ese no se trae, van a nombre de la copia (sin fila el juego no entrega el coche)
                for t in np:
                    c=col(t)
                    for i in sorted(cita(P[n+1],set())&set(fila[t])-hechas):
                        x=fila[t][i]; q=val(x,[y.lower() for y in c].index('modelid'))
                        if q==Mo.NADA or q==m and m not in F or q in mod and q!=m: continue      # NADA: vale para todos (ruedas de Monster y Drag), y asi se queda
                        g=bytearray(x); struct.pack_into('>Q',g,16*[y.lower() for y in c].index('modelid')+8,n); hechas.add(i)
                        if 'DressID' in c and val(x,c.index('DressID'))==d: struct.pack_into('>Q',g,16*c.index('DressID')+8,SERIE)
                        np[t].append((i,bytes(g)))
                coches.append(('nuevo\\%x'%n,n,[n+1])); lista.append((n,n+1,viejo,s))
                for x in tab('DressList')[3]:
                    if val(x,0)==m and val(x,1)==SERIE: g=bytearray(x); struct.pack_into('>Q',g,8,n); nd.append(bytes(g))
        for t,mas in(('Model',nm),('VehicleConfig',nc),('DressList',nd)):
            h=Tb.TABLAS[t][0]; q=col(t).index({'Model':'VehicleType','VehicleConfig':'CarDress'}.get(t,col(t)[1])); T[h]=filas(T[h],lambda c:t!='Model' and c[q] in VESTIDOS,lambda f,c:mas)
        for t,l in np.items():
            if l: h=Tb.TABLAS[t][0]; ya={i for i,_ in l}; T[h]=filas(T[h],lambda c:c[0] in ya,lambda f,c:[x for _,x in l])
        return {}
    return antes
if __name__=='__main__':
    a=sys.argv[1:]; ids=lambda k:{int(x,16) for x in a[a.index(k)+1].split(',')} if k in a else set(); solo,sin=ids('--solo'),ids('--sin')
    B=Mo.Biblio(open(Mo.X+Mo.R2,'rb').read()); F=B.fichas(); coches=[]; lista=[]; hechas=[]; motos=[]; op=dict(Bi.OPCIONES); op['--motos']=[m for m,_,_ in Bi.MOTOS if (not solo or m in solo) and m not in sin]
    uno,otro=prepara(coches,lista,solo,sin,F),Bi.prepara(op,hechas,motos)
    def antes(P,T):
        r=uno(P,T); r.update(otro(P,T)); coches.extend(('nuevo\\%x'%o.modelo,o.modelo,[o.kit]) for o in motos); lista.extend((o.modelo,o.kit,next((int.from_bytes(d,'little') for c,d in P[o.modelo][1] if c==h32('ModelNameTextID')),0),'') for o in motos); return r
    Mo.monta(a[0],a[1],coches,antes=antes)
    if motos: Bi.acaba(a[1],hechas,motos)
    t=Mo.nombres_pc(); open(os.path.join(a[1],'coches.txt'),'w',encoding='utf-8').write(''.join('%x %x %s%s\n'%(m,k,t.get(i,'?').replace('%BRAND_NAME%','').strip(),s) for m,k,i,s in lista))
    print(len(lista),'vehiculos; thecrew_coches_extra =',','.join('%x'%k for _,k,_,_ in lista))
