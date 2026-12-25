"""Genera el parche de Xenia: python parches.py HASH [offline] [exito] [mision] [recompensas] [respuestas] [compra] [cargar] [gancho=DIR,DIR...] [salida=ARCHIVO]"""
import sys,struct
def lee_partida():
    """82CC2FA8 (exito offline) salta a 82C2E030, que lee un XML de partida; aqui se adapta a la maquina 82CC3040"""
    t=b"cache:\\The Crew\\1.gameSave\0";t+=bytes(-len(t)%4);S=0x82CC2FB0;hi=(S+0x8000)>>16;lo=S&0xFFFF
    w=[(0x82CC2FA8,0x48000000|((0x82C2E030-0x82CC2FA8)&0x3FFFFFC))]
    w+=[(S+i,struct.unpack(">I",t[i:i+4])[0]) for i in range(0,len(t),4)]
    w+=[(0x82C2E060,0x83BC0058),(0x82C2E088,0x813C0058)]              # sesion en +0x58
    w+=[(a,0x60000000) for a in (0x82C2E0C0,0x82C2E0C4,0x82C2E0C8)]    # 82BC7670 se repite despues en 82BC8778
    w+=[(0x82C2E0CC,0x3FE00000|hi),(0x82C2E0D0,0x397F0000|lo),(0x82C2E114,0x389F0000|lo)]  # ruta
    w+=[(0x82C2E1E0,0x813C0058),(0x82C2E1E4,0x39000000),(0x82C2E1E8,0x99090000)]  # partida leida: no es nueva
    w+=[(a,0x60000000) for a in (0x82C2E1EC,0x82C2E1F0,0x82C2E1F4,0x82C2E1F8)]     # conserva el nombre guardado
    w+=[(0x82C2E218,0x48000024),(0x82C2E240,0x3940000F)]              # siguiente estado: 0xF
    return w+tipo_kit()
def tipo_kit():
    """La partida no guarda de que clase es cada kit (+0x148: serie, calle...); en linea lo ponia 82A53798 al recibir el garaje. Sin ello, al reabrir, el juego cree que no hay coche de calle.
    82C2E208 (partida ya leida; r29 = jugador) llama aqui: por cada coche ([+0xA0], +0xA4>>14) y kit ([+0x10], +0x14>>14, 0x1C8 bytes) consulta 827D2768(servicio [app+0x170C], &id +0x140)"""
    D=lambda op,t,a,i:op<<26|t<<21|a<<16|i&0xFFFF
    X=lambda t,a,b,x:31<<26|t<<21|a<<16|b<<11|x<<1
    cmpli=lambda a,i:D(10,24,a,i);lwz=lambda t,o,a:D(32,t,a,o);addi=lambda t,a,i:D(14,t,a,i);cuenta=lambda t,a:21<<26|a<<21|t<<16|18<<11|14<<6|31<<1
    C=["tipo",X(12,8,0,339),D(36,12,1,-8)]+[D(62,r,1,-0x10-8*(31-r)) for r in range(27,32)]+[D(37,1,1,-0xA0),lwz(27,0xA0,29),lwz(11,0xA4,29),cuenta(28,11),
        "coche",cmpli(28,0),("eq","fin"),lwz(11,0,27),lwz(31,0x10,11),lwz(11,0x14,11),cuenta(30,11),
        "kit",cmpli(30,0),("eq","otro"),lwz(11,0x148,31),cmpli(11,0),("ne","sigue"),D(15,11,0,0x83B0),lwz(11,-0x1F78,11),lwz(3,0x170C,11),cmpli(3,0),("eq","sigue"),
        addi(4,31,0x140),("bl",0x827D2768),cmpli(3,0),("eq","sigue"),lwz(11,0x144,3),D(36,11,31,0x148),
        "sigue",addi(31,31,0x1C8),addi(30,30,-1),("","kit"),"otro",addi(27,27,4),addi(28,28,-1),("","coche"),
        "fin",addi(1,1,0xA0)]+[D(58,r,1,-0x10-8*(31-r)) for r in range(27,32)]+[lwz(12,-8,1),X(12,8,0,467),addi(3,1,0x70),0x4E800020]       # addi r3,r1,0x70: la instruccion sustituida
    w,_=arma(C,TIPO);return w+[(0x82C2E208,0x48000001|(TIPO-0x82C2E208)&0x3FFFFFC)]
HUECO=0x826240E0                                              # funcion de 0x43DC bytes sin ninguna referencia (huecos.py); 82C654B0 si se usa: metodo +0xC de 83BD2BA8
RES,HAB,MED=HUECO+0x120,HUECO+0x1F0,HUECO+0xD00
def recompensas():
    """82A56B80 ya tiene a mano la mision (r3), los puntos (r27), el jugador (r29) y la respuesta+0x10 (r26): calcula lo que
    antes mandaba el servidor. experiencia = por segundo[nivel] x factor PvE x medalla; igual el dinero; mas los regalos de la mision. Un punto de mejora por nivel, como en 83471C50 (subida de nivel original).
    puntos_a_medalla(), antes: r31 = 0 bronce... 3 platino. Hasta el 24-12 se tomaban los puntos por la medalla y el premio salia x1 a x1,15 segun sus dos ultimos bits"""
    D=lambda op,t,a,i:op<<26|t<<21|a<<16|i&0xFFFF
    X=lambda t,a,b,x,op=31:op<<26|t<<21|a<<16|b<<11|x<<1
    lwz,lbz,stw,lfs,addi,lis=(lambda t,o,a,op=op:D(op,t,a,o) for op in(32,34,36,48,14,15))
    li=lambda t,i:D(14,t,0,i);mr=lambda a,b:X(b,a,b,444);add=lambda t,a,b:X(t,a,b,266);sub=lambda t,b,a:X(t,a,b,40)   # sub t=b-a
    cmpli=lambda a,i:D(10,24,a,i);cmpl=lambda a,b:X(24,a,b,32);slwi=lambda a,b,n:21<<26|b<<21|a<<16|n<<11|(31-n)<<1
    fmuls=lambda d,a,c:59<<26|d<<21|a<<16|c<<6|25<<1;ent=lambda d,b:X(d,0,b,15,63);stfiwx=lambda f,a,b:X(f,a,b,983)
    si=lambda cond,et:(cond,et)   # salto condicional en cr6
    C=[mr(28,3),addi(4,-0x10,26),lwz(5,0x20,29),lwz(6,0x10,29),lwz(7,0x68,29),lwz(8,0x7C,29),lwz(9,0x4D0,29),   # nivel, exp, dinero, creditos, puntos
       cmpli(3,0),si("eq","fin"),D(15,10,0,0x83B0),lwz(10,-0x1F78,10),lwz(10,0x15F8,10),cmpli(10,0),si("eq","fin"),   # r10 = tabla de progresion
       lwz(11,0x394,3),add(7,7,11),lwz(11,0x398,3),add(8,8,11),lbz(11,0x32C,3),cmpli(11,0),si("eq","fin"),            # regalos; da experiencia?
       mr(11,5),lwz(12,0x320,3),cmpli(12,0),si("eq","tab"),cmpl(11,12),si("le","tab"),mr(11,12),                      # nivel maximo de la mision
       "tab",slwi(11,11,2),add(11,10,11),21<<26|31<<21|12<<16|2<<11|28<<6|29<<1,add(12,10,12)]                        # r12 = tabla + (medalla&3)*4
    for por_seg,factor,medalla,sal,reg in((0x1F8,0x51C,0x594,0x2C,6),(0x2C0,0x520,0x5A4,0x30,7)):
        C+=[lfs(0,por_seg,11),lfs(13,factor,10),fmuls(0,0,13),lfs(13,medalla,12),fmuls(0,0,13),ent(0,0),li(0,sal),stfiwx(0,4,0),lwz(0,sal,4),add(reg,reg,0)]
    C+=["sube",slwi(11,5,2),add(11,10,11),lwz(0,0x128,11),cmpl(6,0),si("lt","fin"),lwz(12,0x128,10),cmpl(5,12),si("ge","tope"),sub(6,6,0),addi(5,1,5),addi(9,1,9),si("","sube"),
        "tope",mr(6,0),"fin",stw(5,0x28,4),stw(6,0x2C,4),stw(7,0x30,4),stw(8,0x34,4),stw(9,0x38,4),0x4E800020]
    pos,n={},0
    for c in C:
        if isinstance(c,str):pos[c]=n
        else:n+=1
    B,w,i={"eq":(12,26),"le":(4,25),"lt":(12,24),"ge":(4,24)},[(0x82A56C3C,0x48000001|(MED-0x82A56C3C)&0x3FFFFFC)],0
    assert n*4<=0x120
    for c in C:
        if isinstance(c,str):continue
        if isinstance(c,tuple):
            d=(pos[c[1]]-i)*4;c=16<<26|B[c[0]][0]<<21|B[c[0]][1]<<16|d&0xFFFC if c[0] else 0x48000000|d&0x3FFFFFC
        w.append((HUECO+4*i,c));i+=1
    assert w[-1][1]==0x4E800020 and w[-1][0]<RES
    w[-1]=(w[-1][0],0x48000000|HAB-w[-1][0]&0x3FFFFFC)       # al acabar, entrega las habilidades
    return w+puntos_a_medalla()+habilidades()
def puntos_a_medalla():
    """r31 = medalla de la mision (r3) con los puntos r27: 829C8170 da 0 ninguna, 1 bronce... 4 platino, y solo la llevan las que dice
    8295CB60 (ficha 82667118; las 82 de historia, 17 de faccion y 6 mas), como mira 82A56B80 despues. r26+0x10: identificador. Sigue en recompensas() con r3 y LR como estaban"""
    D=lambda op,t,a,i:op<<26|t<<21|a<<16|i&0xFFFF
    X=lambda t,a,b,x:31<<26|t<<21|a<<16|b<<11|x<<1
    mr=lambda a,b:X(b,a,b,444);cmpli=lambda a,i:D(10,24,a,i)
    C=[X(12,8,0,339),D(36,12,1,-8),D(37,1,1,-0x70),mr(28,3),D(14,31,0,0),cmpli(3,0),("eq","fin"),
       D(15,11,0,0x83B0),D(32,11,11,-0x1F78),D(32,3,11,0x152C),D(14,4,26,0x10),("bl",0x82667118),cmpli(3,0),("eq","fin"),("bl",0x8295CB60),cmpli(3,0),("eq","fin"),
       mr(3,28),mr(4,27),("bl",0x829C8170),cmpli(3,1),("le","fin"),D(14,31,3,-1),
       "fin",D(14,1,1,0x70),D(32,12,1,-8),X(12,8,0,467),mr(3,28),0]
    w,_=arma(C,MED);w[-1]=(w[-1][0],0x48000000|HUECO-w[-1][0]&0x3FFFFFC);return w
def habilidades():
    """habilidades que desbloquea la mision (r3: lista en +0x3A0, cuantas en +0x3A4>>14) para el jugador (r29): las marca en +0x444 y avisa al juego,
    como hace 82836F10 con la respuesta del servidor. Sin ellas no hay radar de torres (52), concesionarios (23-27), eventos (33-42)..."""
    D=lambda op,t,a,i:op<<26|t<<21|a<<16|i&0xFFFF
    X=lambda t,a,b,x:31<<26|t<<21|a<<16|b<<11|x<<1
    mr=lambda a,b:X(b,a,b,444);cmpli=lambda a,i:D(10,24,a,i);bl=lambda a:('bl',a)
    C=[cmpli(3,0),0x4D9A0020,X(12,8,0,339),D(36,12,1,-8),D(62,30,1,-0x18),D(62,31,1,-0x10),D(37,1,1,-0x80),D(14,30,0,0),          # beqlr; marco
       "otra",D(32,11,28,0x3A4),21<<26|11<<21|11<<16|18<<11|14<<6|31<<1,X(24,30,11,32),("ge","fin"),
       D(32,11,28,0x3A0),21<<26|30<<21|10<<16|2<<11|29<<1,X(3,11,10,23),cmpli(3,0),("eq","sig"),
       D(32,11,3,0),D(32,11,11,0xC),X(11,9,0,467),0x4E800421,cmpli(3,0x46),("ge","sig"),mr(31,3),                               # numero de habilidad (70 = ninguna)
       mr(4,31),D(14,3,29,0x448),bl(0x8289DCB0),21<<26|3<<21|11<<16|24<<6|31<<1,cmpli(11,0),("ne","sig"),                        # ya la tenia?
       mr(4,31),D(14,3,29,0x448),bl(0x8289DC30),D(34,11,29,0x45C),cmpli(11,0),("eq","sig"),
       D(15,11,0,0x83B0),D(32,11,11,-0x1F78),mr(4,31),D(14,5,0,1),D(14,3,11,0x2D60),bl(0x82842038),                               # aviso de habilidad nueva
       "sig",D(14,30,30,1),("","otra"),
       "fin",mr(3,28),D(14,1,1,0x80),D(32,12,1,-8),X(12,8,0,467),D(58,30,1,-0x18),D(58,31,1,-0x10),0x4E800020]
    pos,n,w={},0,[];B={"eq":(12,26),"ge":(4,24),"ne":(4,26)}
    for c in C:
        if isinstance(c,str):pos[c]=n
        else:n+=1
    for c in C:
        if isinstance(c,str):continue
        a=HAB+4*len(w)
        if isinstance(c,tuple):
            if c[0]=='bl':c=0x48000001|c[1]-a&0x3FFFFFC
            else:
                d=HAB+4*pos[c[1]]-a;c=16<<26|B[c[0]][0]<<21|B[c[0]][1]<<16|d&0xFFFC if c[0] else 0x48000000|d&0x3FFFFFC
        w.append((a,c))
    assert HAB+4*n<=HUECO+0x400
    return w
COM,TIPO=HUECO+0x400,HUECO+0xC00
def compra():
    """Entrega coches con la logica original del servidor (834717F8), que nadie llama. fab: arma el coche con un inventario vacio; pre: precio de la ficha.
    - BuyNewCar (codigo B11F578E): 834756C0 desvia a com con r3 = manejador (PlayerInventory en +0x910) y r4 = objeto (peticion +0x88, respuesta +0x8C).
    - BuyDress, el kit del taller (codigo F70D87D3): kit; inventario en +0x8E8; el coche con el kit nuevo va en la lista de la respuesta (+0x18, 823CD060).
      Cobra como 83472038: 1 dolares, 2 creditos, 4 fichas (sin precio conocido, se rechaza). Si falla queda el error por defecto (+8 = 1) y no se cobra.
    - Primer coche: viaja en ValidateMission (modelo +0x68, CarBuyParams +0x78) y se devuelve en la respuesta +0xC8. 82A5A6B4 llama a mis (r29 peticion, r30 jugador, r31 respuesta)"""
    D=lambda op,t,a,i:op<<26|t<<21|a<<16|i&0xFFFF
    X=lambda t,a,b,x:31<<26|t<<21|a<<16|b<<11|x<<1
    mr=lambda a,b:X(b,a,b,444);cmpli=lambda a,i:D(10,24,a,i);cmpl=lambda a,b:X(24,a,b,32);bl=lambda a:('bl',a);lwz=lambda t,o,a:D(32,t,a,o);stw=lambda t,o,a:D(36,t,a,o);li=lambda t,i:D(14,t,0,i);addi=lambda t,a,i:D(14,t,a,i);ld=lambda t,o,a:D(58,t,a,o)
    cmpld=lambda a,b:31<<26|24<<21|1<<21|a<<16|b<<11|32<<1
    entra=[X(12,8,0,339),stw(12,-8,1)]+[D(62,r,1,-0x10-8*(31-r)) for r in range(27,32)]+[D(37,1,1,-0xA0)]
    sale=[addi(1,1,0xA0)]+[ld(r,-0x10-8*(31-r),1) for r in range(27,32)]+[lwz(12,-8,1),X(12,8,0,467),0x4E800020]
    limpia=[lwz(11,0,3),lwz(11,0x18,11),X(11,9,0,467),0x4E800421]                                                             # metodo +0x18: vaciar
    app=lambda r:[D(15,r,0,0x83B0),lwz(r,-0x1F78,r)]
    C=["com",D(40,11,3,0x10),D(10,24,11,0xF70D),("eq","kit"),D(10,24,11,0xB11F),("eq","coche"),0xA1630010,0x48000000|(0x834756C4-COM-24)&0x3FFFFFC,"coche"]+entra+[mr(31,3),lwz(30,0x88,4),lwz(29,0x8C,4),mr(3,29)]+limpia+[ld(4,0x40,30),bl("pre"),addi(11,3,1),cmpli(11,0),("eq","fin")]+app(10)+[
        lwz(10,0x1514,10),lwz(28,0x474,10),lwz(7,0x68,28),lwz(8,0x7C,28),D(34,11,30,0x38),
        cmpli(11,1),("ne","cred"),cmpl(7,3),("lt","fin"),X(7,3,7,40),("","bien"),
        "cred",cmpli(11,2),("ne","fin"),cmpl(8,4),("lt","fin"),X(8,4,8,40),
        "bien",mr(27,7),stw(8,0x50,1),addi(3,31,0x910),ld(4,0x40,30),addi(5,30,0x48),addi(8,29,0x18),bl("fab"),cmpli(3,0),("ne","fin"),
        lwz(8,0x50,1),lwz(9,0x84,28),stw(27,0xC,29),stw(8,0x10,29),stw(9,0x14,29),li(11,0),stw(11,8,29),"fin",li(3,1)]+sale
    C+=["mis",ld(4,0x68,29),li(11,-1),cmpld(4,11),("eq","nada"),li(11,0),cmpld(4,11),("ne","hay"),"nada",mr(3,30),0x4E800020,                      # mision sin coche
        "hay"]+entra+app(3)+[lwz(3,0x1510,3),D(15,3,3,1),addi(3,3,0x910-0x7D70),addi(5,29,0x78),addi(8,31,0xC8),bl("fab"),cmpli(3,0),("ne","sin"),   # inventario del manejador de BuyNewCar (svc+0x8290)
        ld(4,0x68,29),bl("pre"),addi(11,3,1),cmpli(11,0),("eq","sin"),lwz(7,0x30,31),li(8,0),cmpl(7,3),("lt","pon"),X(8,3,7,40),"pon",stw(8,0x30,31),
        "sin",mr(3,30)]+sale
    C+=["fab"]+entra+[mr(28,3),mr(29,4),mr(30,5),mr(31,8),addi(3,28,0x10)]+limpia+[addi(3,28,0x344)]+limpia+[li(27,0x78),
        "mas",addi(3,28,0x344),bl(0x823C05D8),addi(27,27,-1),cmpli(27,0),("ne","mas"),                                       # 0x78 mascaras de piezas
        mr(3,28),mr(4,29),mr(5,30),mr(6,28),addi(7,1,0x60),mr(8,31),li(9,0),bl(0x834717F8)]+sale
    C+=["pre"]+entra+app(31)+[lwz(10,0x1554,31),cmpli(10,0),("eq","no"),lwz(27,0x200,10),lwz(9,0x204,10),21<<26|9<<21|9<<16|18<<11|14<<6|31<<1,
        "busca",cmpli(9,0),("eq","no"),ld(7,8,27),cmpld(7,4),("eq","ficha"),addi(27,27,0xD8),addi(9,9,-1),("","busca"),
        "no",li(3,-1),li(4,0),("","ya"),
        "ficha",mr(3,27),bl(0x827EF780),stw(3,0x50,1),lwz(11,0xBC,27),stw(11,0x54,1),D(34,11,27,0xC1),cmpli(11,0),("eq","listo"),
        addi(4,1,0x50),addi(5,1,0x54),bl(0x823D5308),"listo",lwz(3,0x50,1),lwz(4,0x54,1),"ya"]+sale                            # con rebaja si la ficha la tiene
    C+=["kit"]+entra+[mr(31,3),lwz(30,0x88,4),lwz(29,0x8C,4),mr(3,29)]+limpia+[                                               # BuyDress: lista de coches +0x34, cada uno con sus kits +0x18
        lwz(11,0x3C,30),cmpli(11,0),("eq","kfin"),lwz(10,0x48,30),lwz(11,0x20,10),cmpli(11,0),("eq","kfin"),lwz(27,0x2C,10)]+app(10)+[
        lwz(11,0x1514,10),lwz(11,0x474,11),lwz(7,0x68,11),lwz(8,0x7C,11),lwz(9,0x84,11),lwz(11,0x1510,10),lwz(11,0x7EB0,11),
        D(15,6,0,0x82BD),D(14,6,6,0xBE28),"mira",cmpli(11,0),("eq","kfin"),lwz(5,0x14,11),cmpl(5,6),("eq","taller"),lwz(11,4,11),("","mira"),
        "taller",lwz(11,0x10,11),D(34,5,11,0x2472),cmpli(5,0),("ne","paga"),D(34,5,30,0x30),                                  # ventana del taller: +0x2472 pagado por la historia; precio +0x2A50 dolares, +0x2A54 creditos, +0x2A58 fichas
        cmpli(5,1),("ne","kcred"),lwz(6,0x2A50,11),cmpl(7,6),("lt","kfin"),X(7,6,7,40),("","paga"),
        "kcred",cmpli(5,2),("ne","kfich"),lwz(6,0x2A54,11),cmpl(8,6),("lt","kfin"),X(8,6,8,40),("","paga"),
        "kfich",cmpli(5,4),("ne","kfin"),lwz(6,0x2A58,11),cmpl(9,6),("lt","kfin"),X(9,6,9,40),
        "paga",stw(7,0x50,1),stw(8,0x54,1),stw(9,0x58,1),addi(3,29,0x18),bl(0x823CD060),cmpli(3,0),("eq","kfin"),
        mr(8,3),addi(3,31,0x8E8),ld(4,0x10,27),addi(5,27,0x18),bl("fab"),cmpli(3,0),("ne","kmal"),
        lwz(7,0x50,1),lwz(8,0x54,1),lwz(9,0x58,1),stw(7,0xC,29),stw(8,0x10,29),stw(9,0x14,29),li(11,0),stw(11,8,29),("","kfin"),
        "kmal",mr(3,29)]+limpia+["kfin",li(3,1)]+sale
    w,pos=arma(C,COM);assert pos["com"]==COM and w[-1][0]<TIPO
    return w+[(0x82A5A6B4,0x48000001|(pos["mis"]-0x82A5A6B4)&0x3FFFFFC)]
def arma(C,base):
    """coloca una lista de instrucciones con etiquetas (str), saltos (condicion,etiqueta) y llamadas ('bl',dir)"""
    pos,n,w={},0,[];B={"eq":(12,26),"ge":(4,24),"ne":(4,26),"lt":(12,24),"le":(4,25)}
    for c in C:
        if isinstance(c,str):pos[c]=n
        else:n+=1
    for c in C:
        if isinstance(c,str):continue
        a=base+4*len(w)
        if isinstance(c,tuple):
            if c[0]=='bl':c=0x48000001|(base+4*pos[c[1]] if isinstance(c[1],str) else c[1])-a&0x3FFFFFC
            else:
                d=base+4*pos[c[1]]-a;c=16<<26|B[c[0]][0]<<21|B[c[0]][1]<<16|d&0xFFFC if c[0] else 0x48000000|d&0x3FFFFFC
        w.append((a,c))
    return w,{k:base+4*v for k,v in pos.items()}
def respuestas():
    """las demas respuestas vacias pisaban experiencia y dinero; torres, coleccionables y lugares se marcan en la lista del jugador"""
    D=lambda op,t,a,i:op<<26|t<<21|a<<16|i&0xFFFF
    X=lambda t,a,b,x:31<<26|t<<21|a<<16|b<<11|x<<1
    sal=lambda de,a:0x48000000|(a-de)&0x3FFFFFC
    H=RES;L=H+0x30                                             # detras de recompensas(), en la misma funcion sin uso
    hab=[D(58,12,11,0x38),D(62,12,4,0x18)]                            # habilidad: id de la peticion (+0x38) a la respuesta (+0x18)
    for de,a in((0x20,0x20),(0x10,0x24),(0x68,0x28),(0x4D0,0x2C)):hab+=[D(32,12,3,de),D(36,12,4,a)]   # nivel, exp, dinero y puntos no cambian
    w=[(H+4*i,v) for i,v in enumerate(hab)]+[(H+4*len(hab),sal(H+4*len(hab),0x82A59B38)),(0x8263BD5C,sal(0x8263BD5C,H)|1)]
    # lugar nuevo: r3 jugador, r4 peticion, r5 respuesta; suma lo que fija la tabla (25 de experiencia y 2000 dolares) y marca el lugar
    lug=[D(15,10,0,0x83B0),D(32,10,10,-0x1F78),D(32,10,10,0x15F8),D(32,8,3,0x20),D(32,6,3,0x10),D(32,7,3,0x68),D(32,0,10,0x6EC),X(6,6,0,266),D(32,0,10,0x6F0),X(7,7,0,266),
         D(32,9,3,0x4D0),21<<26|8<<21|11<<16|2<<11|29<<1,X(11,10,11,266),D(32,0,11,0x128),X(24,6,0,32),16<<26|12<<21|24<<16|0x24,D(32,12,10,0x128),X(24,8,12,32),16<<26|4<<21|24<<16|0x14,X(6,0,6,40),D(14,8,8,1),D(14,9,9,1),0x4BFFFFD4,X(0,6,0,444),
         D(38,8,5,0x70),D(36,6,5,0x74),D(36,7,5,0x78),D(44,9,5,0x7C),
         D(40,9,4,0x30),D(32,10,3,0x4C4),21<<26|9<<21|11<<16|29<<11|3<<6|28<<1,D(14,12,0,1),30<<26|9<<21|9<<16|58>>5<<5|(58&31)<<6,X(12,12,9,27),X(0,11,10,21),X(0,0,12,444),X(0,11,10,149),X(5,4,5,444)]
    w+=[(L+4*i,v) for i,v in enumerate(lug)]+[(L+4*len(lug),sal(L+4*len(lug),0x82A57EB0)),(0x8263A35C,0x60000000),(0x8263A360,sal(0x8263A360,L))]
    for f,llama,lista in((0x82A4F398,0x8263C228,0x47C),(0x82A4F3A8,0x8263C270,0x498)):  # coleccionable, torre: bit = numero de la peticion (+0x30)
        w+=[(llama,0x60000000),(f,D(40,4,4,0x30)),(f+4,D(14,3,3,lista+4)),(f+8,sal(f+8,0x8289DC30))]
    w+=[(0x82A54C78,D(32,4,3,0x68)),                                  # elogios: el dinero no cambia
        (0x8263C1A8,D(32,3,31,0x474)),(0x8263C1AC,D(32,4,3,0x68)),(0x8263C1B8,D(32,3,31,0x474)),(0x8263C1BC,D(32,4,3,0x7C)),(0x8263C1C4,D(32,10,31,0x474)),(0x8263C1C8,D(32,11,10,0x4D0))]
    assert L+4*len(lug)+4<=HAB
    return w
ANILLO,CUEVA=0x83B7A000,0x82C2E030  # 256 entradas de 64 bytes; codigo en el lector en linea (no usar con cargar)
def ganchos(dirs):
    """anota cada llamada: n, reloj, gancho, r3, r4, r5, y 10 direcciones de retorno (lo lee anillo.py)"""
    import os;sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)));import ppc
    c=[0xF941FFF0,0x3D600000|ANILLO>>16,0x616B0000|ANILLO&0xFFFF,0x814B4000,0x394A0001,0x914B4000,0x554034B2,0x7D6B0214,
       0x914B0000,0x7C0C42E6,0x900B0004,0x7C0802A6,0x900B0008,0x906B000C,0x908B0010,0x90AB0014,0x918B0018,0x81410000]
    N=9;fin=len(c)+5*N
    for i in range(N):c+=[0x2B0A0000,0x419A0000|(fin-len(c)-1)*4&0xFFFC,0x800AFFF8,0x900B001C+4*i,0x814A0000]
    c+=[0xE941FFF0,0x4E800020];w=[(CUEVA+4*i,v) for i,v in enumerate(c)];q=CUEVA+4*len(c)
    for a in dirs:
        o=ppc.u(a);assert o>>26 not in(16,18,19),'%08X empieza con salto'%a
        w+=[(q,0x7D8802A6),(q+4,0x48000001|(CUEVA-q-4)&0x3FFFFFC),(q+8,0x7D8803A6),(q+12,o),(q+16,0x48000000|(a+4-q-16)&0x3FFFFFC),(a,0x48000000|(q-a)&0x3FFFFFC)];q+=20
    assert q<=CUEVA+548;return w
G=[int(x,16) for a in sys.argv if a.startswith("gancho=") for x in a[7:].split(",")]
P=[("Aceptar datos instalados como carpetas (824CEE50)",True,[(0x824CEF30,0x3B200001),(0x824CEF34,0x817C0000),(0x824CEF38,0x91775DCC),(0x824CEF3C,0x480002A0)]),
   ("Vista interior sin temblor: las piezas moviles mandaban cambiadas la parte entera y la fraccion de su posicion (8274A440)",True,[(0x8274A5A4,0x1B80F335),(0x8274A5A8,0x17BEE075)]),
   ("Uplay es otro programa del disco y sus servidores ya no estan: abrirlo no hace nada en vez de salir del juego (825ECF78)",True,[(0x825ECF78,0x4E800020)]),
   ("Mostrar Jugar offline: ProdOnly=1 (828EAF9C)","offline" in sys.argv,[(0x828EAF9C,0x38800001)]),
   ("Modo offline aunque ya haya perfil (82CC3040, estado 4)","offline" in sys.argv,[(0x82CC34C8,0x939F0044),(0x82CC34F8,0x939F0044)]),
   ("Servicios locales: exito; jugador nuevo con ID local 4000000000000001 (834756C0)","exito" in sys.argv,[(0x834756C0+4*i,v) for i,v in enumerate(
     ((0x48000000|(COM-0x834756C0)&0x3FFFFFC,) if "compra" in sys.argv else (0xA1630010,))+(0x80A4008C,0x2B0B5EAA,0x38600001,0x98650008,0x4C9A0020,0x3D604000,0x91650018,0x9065001C,0x4E800020))]),
   ("Comprar coche: la logica original del servidor (834717F8) y el cobro (834756C0 y 82A5A6B4 -> 826244E0)","compra" in sys.argv,compra()),
   ("Fin de mision: la respuesta lleva la mision completada (82633368)","mision" in sys.argv,[(0x82633368,0xE97E0030),(0x8263336C,0xF97D0020),(0x82633370,0x807F7814),(0x82633374,0x60000000)]
     +([] if "recompensas" in sys.argv else [(0x82A5A6CC,0x809E0010),(0x82A5A6DC,0x809E0068),(0x82A5A6EC,0x809E007C)])),
   ("Recompensas locales: experiencia, dinero, creditos y nivel y habilidades al acabar una mision (82A56C3C -> 826240E0)","recompensas" in sys.argv,recompensas()),
   ("Respuestas locales: habilidades, torres, coleccionables y lugares se apuntan sin borrar experiencia ni dinero","respuestas" in sys.argv,respuestas()),
   ("Leer la partida local 1.gameSave al entrar offline (82CC2FA8 -> 82C2E030)","cargar" in sys.argv,lee_partida())]
if G:P.append(("Registrador: "+" ".join("%08X"%g for g in G),True,ganchos(G)))
s=f'title_name = "The Crew"\ntitle_id = "555308CB"\nhash = "{sys.argv[1]}"\n'
for n,a,w in P:
    s+=f'\n[[patch]]\n    name = "{n}"\n    desc = ""\n    author = "the-crew-nx"\n    is_enabled = {str(a).lower()}\n'
    for d,v in w: s+=f'\n    [[patch.be32]]\n        address = 0x{d:08x}\n        value = 0x{v:08x}\n'
open(next((a[7:] for a in sys.argv if a.startswith("salida=")),"xenia/patches/555308CB - The Crew.patch.toml"),"w",newline="\n").write(s)
