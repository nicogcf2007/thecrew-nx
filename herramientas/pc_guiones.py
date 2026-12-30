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
LLEGADA={0x793A320:0x76AD85B,0x7940C85:0x76AD85B,0x7940C87:0x76AD85B,0x793B795:0x761EB39}      # al cruzar la meta de los Drag: la 360 no da nunca por acabada esa pelicula y la prueba se queda ahi; las de sus carreras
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
# La prueba de acelerones: lo que va dando el programa (switch/app/src/drag.inc), que lo lee cada GetSpeed con este numero en VarEntID
ACELERON={n:0x7D10+i for i,n in enumerate('aviso texto tiempo grados ronda hechas suena cambio calienta semaforo verde meta otra'.split())}
RONDAS,CALIENTA=3,5.5
AVISOS=(38593,38594,38595,38609,38712,38716,39015,39016,39017,39018,39019,39020,39054)      # los textos que ensena, para que pc_misiones los traiga
def acelerones(g):
    """la 7935736 como en PC: calentar los neumaticos, salir con el semaforo, cambiar a tiempo y tres rondas de las que cuenta la mejor"""
    de=lambda n:g.enlace(g.nuevo('GetSpeed',[('VarEntID',u(ACELERON[n]))]))
    igual=lambda n,v:g.enlace(g.nuevo('Compare',[('Value_1',u(de(n))),('Value_2',u(g.numero(v))),('Type',u(2))]))
    def une(i,sale,b,entra='StartLinkID'): l=g.enlace(b); g.pon_lista(i,sale,g.lista(i,sale)+[l]); g.pon_lista(b,entra,g.lista(b,entra)+[l])
    def espera(t): return g.nuevo('Delay',[('VarNumberID',u(g.numero(t)))],'ListMissionAtom')
    def prueba(v): t=g.nuevo('TestLogicAND',(),'ListMissionAtom'); g.pon_lista(t,'VarID',[v]); return t
    def suceso(n,a=None): return g.nuevo('OperatorSetNumber',[('VarLeftNumber',u(de(n))),('VarResultNumber',u(g.enlace(a or g.nuevo('VariableNumber',[('Value',f(0))]))))],'ListMissionAtom')
    def mensaje(partes,dura):
        if len(partes)>1: c=g.nuevo('Concat'); g.pon_lista(c,'ParamtersID',partes); partes=[g.enlace(c)]
        t=lambda n,v:g.enlace(g.nuevo(n,[('Type',u(v))]))
        return g.nuevo('MessageHUD',[('Message',u(partes[0])),('Duration',u(g.numero(dura))),('Type',u(t('HudObjectiveType',1))),('Content',u(t('HudObjectiveContent',0))),('IconType',u(t('HudIconType',0)))],'ListMissionAtom')
    dice=lambda:g.enlace(g.nuevo('FromTextID',[('VarTextID',u(de('texto')))])); uno=lambda n:next(i for i in g.b if g.clase(i)==n)
    empieza,parrilla,recorrido,cuenta=uno('Start'),uno('StartingGrid'),uno('CheckWaypoint'),uno('Countdown')
    # lo que va pasando: cada decima mira si hay algo que decir o que sonar
    o,d=g.nuevo('Output',(),'ListMissionAtom'),espera(.12); une(empieza,'EndLinkID',o); une(o,'EndLinkID',d); une(d,'EndLinkID',o)
    for v,m in((1,mensaje([dice()],1.7)),(2,mensaje([dice(),g.texto('  '),g.enlace(g.nuevo('ToTime',[('VarTimeID',u(de('tiempo')))]))],2.5)),(3,mensaje([dice(),g.texto('  '),de('grados'),g.texto(' C')],1.4))):
        t=prueba(igual('aviso',v)); une(o,'EndLinkID',t); une(t,'TrueLinkID',m)
    notas={g.ve(U(g.dato(i,'ValueTested'))):i for i in g.b if g.clase(i)=='Switch'}      # los que hacen sonar mal, bien o perfecto: el de 3 es el de los neumaticos y el de 4 el de los cambios
    rueda,cambio=sorted(notas,key=lambda v:U(g.dato(notas[v],'nbValues')))
    t,s=prueba(igual('suena',1)),suceso('cambio',cambio); une(o,'EndLinkID',t); une(t,'TrueLinkID',s); une(s,'EndLinkID',notas[cambio])
    # la ronda que toca, en el letrero CARRERA n
    for i in [i for i in g.b if g.clase(i)=='Concat']:
        for l in g.lista(i,'ParamtersID'):
            v=g.ve(l)
            if g.clase(v)=='VariableNumber' and g.dato(v,'Value')==f(1): g.llega(l,g.nuevo('GetSpeed',[('VarEntID',u(ACELERON['ronda']))]))
    # antes del semaforo, a calentar
    va=g.lista(parrilla,'GoLinkID'); listos=next(i for i in g.b if set(g.lista(i,'EndLinkID'))&set(va)); s,d=suceso('calienta'),espera(CALIENTA)
    g.pon_lista(listos,'EndLinkID',[l for l in g.lista(listos,'EndLinkID') if l not in va]); une(listos,'EndLinkID',s); une(s,'EndLinkID',d); g.pon_lista(d,'EndLinkID',va)
    suena=[l for l in g.lista(parrilla,'OnStart321GoLink') if g.ve(l)==notas[rueda]]; s=suceso('semaforo',rueda); g.pon_lista(parrilla,'OnStart321GoLink',[]); une(parrilla,'OnStart321GoLink',s); g.pon_lista(s,'EndLinkID',suena)
    une(parrilla,'EndLinkID',suceso('verde'))
    # sin la cuenta atras de cinco minutos: el panel ensena el tiempo que se lleva
    for i in list(g.b):
        l=g.lista(i,'EndLinkID')
        if any(g.ve(x)==cuenta for x in l): g.pon_lista(i,'EndLinkID',[x for x in l if g.ve(x)!=cuenta])
        if g.clase(i)=='MissionHUDType': g.pon(i,'Type',u(1))
    # la meta: el tiempo, y otra ronda o el final
    fin=g.lista(recorrido,'EndLinkID'); s,d,t=suceso('meta'),espera(4.4),prueba(igual('hechas',RONDAS)); g.pon_lista(recorrido,'EndLinkID',[]); une(recorrido,'EndLinkID',s); une(s,'EndLinkID',d); une(d,'EndLinkID',t)
    g.pon_lista(t,'TrueLinkID',fin); une(t,'FalseLinkID',suceso('otra'))
    for x in AVISOS: g.nuevo('TextID',[('Value',u(x))])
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
    if any(U(dict(o[1]).get(CL,bytes(4)))==h32('CMissionAtomDragsterWarmUp') for o in anda(ficha)): acelerones(g)
    return g
def llegada(r):
    """en el guion de una mision de Drag, la pelicula de la meta que pone ella encima de la de su plantilla (o ninguna): cuantas ha cambiado"""
    n=0; PADRE,META=h32('FatherArchetypeID'),0x4FA      # 4FA: la variable de la plantilla 7935736 que la guarda
    for o in anda(r):
        if not any(k==PADRE and U(d)==0x7935736 for k,d in o[1]): continue
        for h in anda(o):
            q=dict(h[1])
            if ID in q and U(q[ID])==META:
                for j,(k,d) in enumerate(h[1]):
                    if k==h32('Entity') and int.from_bytes(d,'little') in(*LLEGADA,0xFFFFFFFFFFFFFFFF): h[1][j]=(k,LLEGADA[0x793A320].to_bytes(8,'little')); n+=1
    return n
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
