"""Guiones de las misiones de PC (Wild Run) con los bloques que tiene la 360.
  python -X utf8 herramientas/pc_guiones.py                      plantillas de mision que usan bloques que la 360 no conoce, y cuantas misiones cuelgan de cada una
  python -X utf8 herramientas/pc_guiones.py PLANTILLA [BLOQUE..] sus bloques, uno por linea, y a donde lleva cada enlace (numeros en hexadecimal)

Una mision es un grafo: bloques CMissionAtom... con entradas (StartLinkID, StopLinkID...) y salidas (EndLinkID...), unidos por enlaces que solo dicen a que
bloque llegan (TargetID). El guion comun esta en la plantilla (global_db) y cada mision solo cambia sus variables. Un bloque que la 360 no conoce se queda
sin crear y el guion se corta ahi: adapta() pone en su lugar los de la 360 que hacen lo mismo."""
import sys,struct,collections
sys.path.insert(0,'herramientas')
from fcb import Fcb,h32,fichas
CL,TX,ID,DESTINO=h32('hid_DTCTH_ClassName'),0xB8B29C27,h32('ID'),h32('TargetID')
U=lambda d:struct.unpack_from('<I',d)[0]
u=lambda v:struct.pack('<I',v); f=lambda v:struct.pack('<f',v)
# nombres de los que la 360 no tiene, sacados de su resumen
NUEVOS={h32('CMissionAtom'+n):n for n in '''DragsterWarmUp WaitTutorial ArrestManagement CheckDrift CheckMonster PointDragster PointPVE StartBoost ComputeInstantChallenge
CheckSpeedTrap CheckStuntRace VariableListNumber ChooseInstantCar ChooseSummitCar BonusPoliceArrest PointStuntRace PointTimeAttack SetNitroModifier'''.split()}
MODERADOR={0x87AF81B2,0xC43E66FA}      # envuelven un numero o un si/no del trafico
LLEGADA={0x793A320:0x76AD85B,0x793B795:0x761EB39}      # al cruzar la meta de los Drag: la 360 no da nunca por acabada esa pelicula y la prueba se queda ahi; las de sus carreras
PUNTOS={'derrape':0x7D01,'aire':0x7D02}      # un GetSpeed con este enlace en VarEntID no da la velocidad: da los puntos que lleva la prueba (switch/app/src/retos.cpp)
def anda(o):
    yield o
    for h in o[2]: yield from anda(h)
def copia(o): return o[0],list(o[1]),[copia(h) for h in o[2]]
class Guion:
    def __init__(s,ficha,C):
        s.f=copia(ficha); s.C=C; s.b={}; s.L={}
        for o in anda(s.f):
            q=dict(o[1])
            if o[0] in(h32('ListMissionAtom'),h32('ListMissionAtomVariable'),h32('ListMissionAtomLink')): s.L.setdefault(o[0],o)
            if CL in q and ID in q: s.b[U(q[ID])]=o
        s.n=max(s.b,default=0)
    def clase(s,i): v=U(dict(s.b[i][1])[CL]); return s.C.get(v,'')[12:] or NUEVOS.get(v) or '%08X'%v
    def falta(s,i): return U(dict(s.b[i][1])[CL]) not in s.C
    def dato(s,i,k):
        k=h32(k) if isinstance(k,str) else k
        return next((d for q,d in s.b[i][1] if q==k),None)
    def pon(s,i,k,d):
        v=s.b[i][1]; k=h32(k) if isinstance(k,str) else k
        for j,(q,_) in enumerate(v):
            if q==k: v[j]=(k,d); return
        v.append((k,d))
    def es(s,i,n): s.pon(i,CL,u(h32('CMissionAtom'+n))); s.b[i][1][:]=[x for x in s.b[i][1] if x[0]!=TX]
    def lista(s,i,k):
        """los enlaces de una entrada o salida"""
        k=h32(k) if isinstance(k,str) else k
        return [U(d) for h in s.b[i][2] if h[0]==k for e in h[2] for _,d in e[1]]
    def pon_lista(s,i,k,l):
        o=s.b[i]; o[2][:]=[h for h in o[2] if h[0]!=h32(k)]
        if l: o[2].append((h32(k),[],[(h32(k+'Element'),[(h32(k+'Value'),u(x))],[]) for x in l]))
    def solo(s,i,campos,listas):
        s.b[i][1][:]=[x for x in s.b[i][1] if x[0] in {CL,TX,ID,h32('AtomPosition')}|{h32(k) for k in campos}]
        s.b[i][2][:]=[x for x in s.b[i][2] if x[0] in {h32(k) for k in listas}]
    def nuevo(s,n,campos=(),que='ListMissionAtomVariable'):
        """bloque nuevo; devuelve su numero"""
        s.n+=1; o=(h32(que+'Value'),[(CL,u(h32('CMissionAtom'+n))),(ID,u(s.n))]+([] if que=='ListMissionAtomLink' else [(h32('AtomPosition'),bytes(8))])+[(h32(k),d) for k,d in campos],[])
        s.L[h32(que)][2].append((h32(que+'Element'),[],[o])); s.b[s.n]=o; return s.n
    def enlace(s,i): return s.nuevo('Link',[('TargetID',u(i))],'ListMissionAtomLink')
    def llega(s,l,i): s.pon(l,DESTINO,u(i))
    def ve(s,l):
        """de un enlace a su bloque"""
        d=s.dato(l,DESTINO) if l in s.b else None; return U(d) if d else None
    def paso(s,i): s.es(i,'Output'); s.solo(i,(),('StartLinkID','EndLinkID'))
    def numero(s,v): return s.enlace(s.nuevo('VariableNumber',[('Value',f(v))]))
    def texto(s,v): return s.enlace(s.nuevo('VariableString',[('String',v.encode()+b'\0')]))
    def marcador(s,l,que,unidad,cada=.5):
        """a partir del enlace l, los puntos que lleva en pantalla, al dia cada poco"""
        g=s.nuevo('GetSpeed',[('VarEntID',u(PUNTOS[que]))]); c=s.nuevo('Concat'); s.pon_lista(c,'ParamtersID',[s.enlace(g),s.texto(unidad)])
        t=lambda n,v:s.enlace(s.nuevo(n,[('Type',u(v))]))
        m=s.nuevo('MessageHUD',[('Message',u(s.enlace(c))),('Duration',u(s.numero(cada+.4))),('Type',u(t('HudObjectiveType',1))),('Content',u(t('HudObjectiveContent',0))),('IconType',u(t('HudIconType',0)))],'ListMissionAtom')
        d=s.nuevo('Delay',[('VarNumberID',u(s.numero(cada)))],'ListMissionAtom'); a,b=s.enlace(m),s.enlace(d); s.llega(l,m)
        # el reloj: mensaje y espera a la vez, y al acabar la espera otra vez los dos
        o=s.nuevo('Output',(),'ListMissionAtom'); r=s.enlace(o); s.llega(l,o); s.pon_lista(o,'StartLinkID',[l,r]); s.pon_lista(o,'EndLinkID',[a,b])
        s.pon_lista(m,'StartLinkID',[a]); s.pon_lista(d,'StartLinkID',[b]); s.pon_lista(d,'EndLinkID',[r])
def adapta_una(ficha,C):
    g=Guion(ficha,C); falta=[i for i in g.b if g.falta(i)]
    for i in g.b:      # los modos y paneles de pantalla que la 360 no tiene: los de una prueba contra el reloj
        n=g.clase(i)
        if n=='MissionHUDGroupMode' and U(g.dato(i,'Type'))>6: g.pon(i,'Type',u(2))
        if n=='VariableArchetype' and int.from_bytes(g.dato(i,'Entity') or b'','little') in LLEGADA: g.pon(i,'Entity',LLEGADA[int.from_bytes(g.dato(i,'Entity'),'little')].to_bytes(8,'little'))
        if n=='HideEntities': g.paso(i)      # la 360 lo tiene, pero no lo usa ninguna mision suya
        if n=='HudIconType' and U(g.dato(i,'Type'))>7: g.pon(i,'Type',u(4 if U(g.dato(i,'Type'))==0xF else 3))      # con un icono desconocido no cambia ni el titulo
        if n=='MissionHUDType' and U(g.dato(i,'Type'))>0x21: g.pon(i,'Type',u({0x23:1,0x28:1}.get(U(g.dato(i,'Type')),7)))
    for i in falta:
        n=g.clase(i)
        if n in('ChooseSummitCar','ChooseInstantCar','WaitTutorial','AFD7562B'): g.paso(i)
        elif n.startswith('Point'): g.es(i,'PointRace'); g.solo(i,(),('StartLinkID',))
        elif n=='DragsterWarmUp':      # calentar ruedas y salida: aqui, la salida de las carreras, que ya sujeta el coche
            sujeta={g.ve(l) for l in g.lista(i,0x5199B837)}; sale=[l for l in g.lista(i,'OnTeleportLink') if g.ve(l) not in sujeta]
            g.es(i,'StartingGrid'); g.solo(i,('VarEntID','VarTeleportEntID','VarSyncTimeID'),('StartLinkID','EndLinkID','OnTeleportLink','OnStart321GoLink','GoLinkID')); g.pon_lista(i,'OnTeleportLink',sale)
        elif n in('CheckDrift','CheckMonster'):      # derrapar o saltar hasta que acabe el tiempo
            for l in g.lista(i,'StartTimerLinkID') or g.lista(i,'StartLinkID'): empieza=l
            para=g.lista(i,'StopLinkID'); g.paso(i); g.pon_lista(i,'StartLinkID',para); g.marcador(empieza,'derrape' if n=='CheckDrift' else 'aire',' PTS')
        elif n=='CheckStuntRace':
            g.es(i,'CheckWaypoint'); g.solo(i,('EntityPath','LoopNumber','BreadcrumId','SplitTimeID'),('StartLinkID','EndLinkID','UpdateWaypointID','UpdateLapID','StartTimerLinkID'))
        elif n=='CheckSpeedTrap':      # los radares son los puntos de paso: en cada uno, a cuanto se pasa; y al acabar el tiempo, lo mismo que al acabar el recorrido
            radar=g.lista(i,0x567B5E4F); para=g.lista(i,'StopLinkID'); fin=g.lista(i,'EndLinkID'); letrero=g.ve(U(g.dato(i,0x05914B98)))
            g.es(i,'CheckWaypoint'); g.solo(i,('EntityPath',),('StartLinkID','EndLinkID','StartTimerLinkID')); g.pon_lista(i,'UpdateWaypointID',radar)
            c=g.nuevo('Concat'); g.pon_lista(c,'ParamtersID',[g.enlace(g.nuevo('GetSpeed')),g.texto(' KM/H')])
            for l in g.b:
                if g.clase(l)=='Link' and g.ve(l)==letrero: g.llega(l,c)
            if para: o=g.nuevo('Output',(),'ListMissionAtom'); g.pon_lista(o,'StartLinkID',para); g.pon_lista(o,'EndLinkID',fin); [g.llega(l,o) for l in para]
        elif n=='ArrestManagement':
            g.es(i,'TakeDownManagement'); g.solo(i,('VarEntID',),('StartLinkID','EndLinkID'))
        elif n in('BonusPoliceArrest','13E6CE2C','1A54620E','StartBoost'): g.paso(i); g.pon_lista(i,'EndLinkID',[])
        elif n=='FA755417': g.es(i,'VariableNumber'); g.pon(i,'Value',f(1))      # que intento es: solo hay uno
        elif U(g.dato(i,CL)) in MODERADOR:
            v=g.ve(U(g.dato(i,'VarValueID')))
            for l in g.b:
                if g.clase(l)=='Link' and g.ve(l)==i: g.llega(l,v)
    return g
def adapta(P,F,C,diga=print):
    """cambia en P (fichas de PC) las plantillas de mision que la 360 no tiene"""
    for t in list(P):
        if t in F: continue
        if not any(CL in dict(o[1]) and (U(dict(o[1])[CL]) in NUEVOS or U(dict(o[1])[CL])==h32('CMissionAtomMissionHUDGroupMode')) for o in anda(P[t])): continue
        g=adapta_una(P[t],C); P[t]=g.f; q=collections.Counter(g.clase(i) for i in g.b if g.falta(i)); diga('guion %X adaptado%s'%(t,', sin pasar: '+' '.join(q) if q else ''))
def ver(g,cuales=()):
    from pc_misiones import nombres_campos
    NN=nombres_campos(); nn=lambda k:NN.get(k,'%08X'%k); ent=collections.defaultdict(list)
    def plano(o,cam=''):
        for k,d in o[1]:
            if k not in(CL,TX,ID,h32('AtomPosition'),h32('WizardName'),0x0DC4C1D2): yield nn(k).replace('Value',''),d
        for h in o[2]: yield from plano(h)
    for i,o in g.b.items():
        for k,d in plano(o):
            if len(d)==4 and U(d) in g.b and U(d)!=i: ent[U(d)].append((i,k))
    corto=lambda i:'%X:%s'%(i,g.clase(i)); es_enlace=lambda i:g.clase(i)=='Link'
    def valor(d):
        s=d.rstrip(b'\0')
        if len(s)>2 and all(31<c<127 for c in s): return repr(s.decode())
        if len(d)==4: x=struct.unpack('<f',d)[0]; return '%X%s'%(U(d),' (%.4g)'%x if 1e-3<abs(x)<1e7 else '')
        return d[:24].hex()
    for i in cuales or [i for i in g.b if not es_enlace(i)]:
        s=[]
        for k,d in plano(g.b[i]):
            j=U(d) if len(d)==4 else None
            if j in g.b and es_enlace(j):
                t=g.ve(j); s.append('%s=>%s'%(k,' '.join('%s.%s'%(corto(a),b) for a,b in ent[j] if a==t) or (corto(t) if t in g.b else '?')) if t!=i else '%s(%X)<=%s'%(k,j,' '.join('%s.%s'%(corto(a),b) for a,b in ent[j] if a!=i)))
            else: s.append('%s=%s'%(k,valor(d)))
        print('%-32s %s'%(corto(i),'  '.join(s)[:900]))
if __name__=='__main__':
    a=sys.argv[1:]; sys.argv=sys.argv[:1]
    import pc_misiones as Mi, pc_monta as M
    C=Mi.clases(); P=M.ficheros(Mi.PC); F=fichas(Fcb(open(Mi.X+'734E9B272C67528F.bin','rb').read()))
    if a:
        t=int(a[0],16); g=adapta_una(P[t],C) if '--adaptada' in a else Guion(P[t],C); ver(g,[int(x,16) for x in a[1:] if x[0]!='-'])
    else:
        for t in P:
            if t in F or not any(CL in dict(o[1]) and U(dict(o[1])[CL]) in NUEVOS for o in anda(P[t])): continue
            g=Guion(P[t],C); print('%X'%t,len(g.b),'bloques; faltan:',' '.join(sorted({g.clase(i) for i in g.b if g.falta(i)})))
