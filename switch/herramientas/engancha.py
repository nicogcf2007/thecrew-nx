"""El C++ generado llama directamente a la funcion original (__imp__sub_X), asi que un gancho de la app (sub_X) solo se ve en
las llamadas por tabla. Aqui las llamadas directas a las funciones de la lista pasan por el gancho. Va al final, tras tras2.sh.
Uso: engancha.py CARPETA...   (app/generated app/generated-opt)"""
import re, sys, pathlib
# Llamadas directas que tiene que haber: siguiente camara (camara.cpp), copia de un plano de video, su orden y BinkDoFrame (video.cpp),
# obstaculos de la IA (guarida.cpp), sesion en linea (online.cpp), cuadro de la pagina de la wiki (wiki.cpp),
# camara de lo tapado y su uso (oclusion.cpp), vistas y distancias (distancias.cpp), tarjeta de la pieza ganada (online.cpp), respuestas locales (piezas.cpp),
# valor de una habilidad y su respuesta al guardarse (piezas.cpp), nombre de un participante y modo del panel del grupo (hud.cpp), abrir una pelicula (online.cpp),
# acercar la pizarra de coches y empezar a elegir en ella (hud.cpp), siguiente medalla en la pantalla de premio esconder los packs sin comprar y apuntar una pieza entregada (paquetes.cpp), enviar las piezas compradas (piezas.cpp)
FUNCIONES = {'82E54C90': 2, '8279D2C0': 1, '8279DA88': 1, '8270F468': 2, '8355CFF0': 4, '8355CE30': 1, '83A1EC08': 4, '83593AF8': 6, '824CEA00': 4, '82ACF860': 1,
             '835D0838': 1, '835D1A98': 1, '835D0300': 1, '835D14B8': 1, '82C06F70': 5, '834756C0': 1, '823FBB68': 1, '82A59B38': 2, '82BC65F8': 5, '82ADDDF8': 6, '82AC4848': 2,
             '82FD80F0': 1, '82A06140': 2, '82A12650': 2, '825ECF78': 11, '82AB3300': 3, '82C06CF8': 6, '82A58058': 1, '83471080': 2, '82475FF0': 2, '83499608': 2, '83499ED0': 1, '82461D38': 1, '82630BB8': 2, '8263B930': 22, '8279A148': 2, '828EAD98': 3, '825D4CE0': 6, '83492678': 2, '82ADD388': 1}  # las cuatro de antes de 8263B930: una mision, en cada cuadro (piezas.cpp); la velocidad y la direccion de un coche, y las huellas de una rueda (manejo.cpp); y la ultima de todas, guardar la partida (guardado.cpp); 8279A148, montar la fisica de un coche (el nitro, camara.cpp); 828EAD98, los pasos de la portada, y 825D4CE0, poner las opciones de fabrica (online.cpp); 83492678, los pasos de la fisica (garaje.cpp)
# (8279D2C0 y 8279DA88: el golpe en la chapa y rellenar los puntos de su jaula, choques.cpp)
# solo dentro de esa funcion: abrir la partida al entrar y la foto del jugador (online.cpp); abrir y cerrar el telefono y el panel del jugador (peliculas.cpp); lo tapado de cada objeto (oclusion.cpp); la espera antes de mover las peliculas (moto.cpp); donde se dibuja cada rueda (manejo.cpp); guardar las opciones y avisar de como fue (online.cpp)
DENTRO = {'8278BF50': ('83414990',), '82791528': ('83414990',), '82979120': ('83414990',), '827517E0': ('8275A4A8',), '82C2E030': ('822DCC50',), '82374A50': ('8239A790', '826116D0'), '82AB6F88': ('823A4060',), '82AAE2F8': ('8239EB88',), '82AAEF38': ('823A4060',), '82A83868': ('8239EB88',), '83639730': ('83623730', '836393A8'), '823A10D8': ('8397D708',), '825D1B58': ('826529A0',), '82652D00': ('822CF690',)}
# Fallo del juego (temblor en la vista interior): cada pieza movil manda su posicion partida en entero y fraccion para que la GPU no la
# redondee (a 80 km del origen un float salta de 8 en 8 mm), pero 8274A440 las manda cambiadas: matriz = entero + fraccion, resto = parte
# entera. Con v60 y v61 cruzados va como en las demas funciones (8256E828, 833DF740...). En el ejecutable son 8274A5A4 y 8274A5A8
V = lambda a, b: (b'simde_mm_store_ps(ctx.v%d.f32, simde_mm_round_ps(simde_mm_load_ps(ctx.v62.f32), ' % a,
                  b'simde_mm_store_ps(ctx.v%d.f32, simde_mm_sub_ps(simde_mm_load_ps(ctx.v62.f32), simde_mm_load_ps(ctx.v%d.f32)));' % (b, a))
CAMBIA = {'8274A440': list(zip(V(61, 60), V(60, 61)))}
# La ficha de un coche en el servidor se rechazaba si una pieza de carroceria pasaba de la 7680 (coches de Wild Run, paquetes.cpp)
TOPES = {'82C69278': (b', 7680, xer)', b', 65535, xer)', 2)}
# La distancia de dibujo rebajada no cuenta para lo cercano (app/src/cercania.inc)
W = b'\tsimde_mm_store_ps(ctx.v4.f32, simde_mm_mul_ps(simde_mm_load_ps(ctx.v5.f32), simde_mm_load_ps(ctx.v7.f32)));'
METE = {'8363A1A8': (b'#include "../src/cercania.inc"', W, b'\tCrewCercania(ctx.v4.f32, ctx.v124.f32);')}
# Lineas de mas del hilo de dibujo, cada una detras (o en lugar) de otra que sale una sola vez en su funcion: descartar lo lejano sin raiz (lejos.inc),
# recordar donde esta cada material (materiales.inc) y pedir antes los bloques de parametros (anticipa.inc). %R: n_ o ctx., segun el C++
MAS = {'8363A1A8': (b'#include "../src/lejos.inc"', ((b'\t// addi r11,r29,63', b'\tif (CrewLejos(ctx.v126.f32, ctx.v127.f32, ctx.v124.f32, %Rr24.u32, %Rr29.u32, base)) goto loc_8363A5F8;'),
                                                    (b'\tCrewCercania(ctx.v4.f32, ctx.v124.f32);', b'\tCrewLejosMira(ctx.v4.f32, ctx.v124.f32);'))),
       '8393DF70': (b'#include "../src/anticipa.inc"', ((b'\t// lwz r22,0(r11)', b'\tCrewAnticipaBloque(%Rr11.u32, ctx.r7.u32, ctx.r6.u32, base);'),))}
EN_LUGAR = {'839121B0': (b'#include "../src/materiales.inc"', b'__imp__sub_8260FA90(ctx, base);', b'CrewBuscaMaterial(ctx, base);')}
# El gancho de 83623730 necesita r30 y r31 de 83639730, que en el C++ optimizado son variables de la funcion: van en r8 y r9
PASA = (b'\tsub_83623730(ctx, base);', b'\tctx.r8.u64 = %sr30.u64; ctx.r9.u64 = %sr31.u64;')
# Todas sus llamadas, vengan de donde vengan, pasan por la app: el cuerpo cambia de nombre y __imp__sub_X lo pone peliculas.cpp (crear, destruir,
# ensenar y avanzar una pelicula de los menus, llamar a una funcion suya, las tarjetas de amigos y el cuadro del panel del jugador) o camara.cpp (lo que se
# mueve la camara al acelerar y con el nitro) o moto.cpp (colocar una pieza: 827F1980) o paquetes.cpp (el texto de un identificador) o fichas.cpp (leer las fichas: 833F4B90 y las cuatro que van detras, y desde 83539720) o trabajos.cpp (el reparto entre los hilos ayudantes: 83541270, 83540698 y 83540860) o monton.cpp (soltar memoria, 822CBEB8, y pedir y soltar una hoja de 16 KB) o manejo.cpp (si mantener B recoloca el coche, 82ABEDB0)
ENVUELVE = ('829384B0', '8292D468', '82A08368', '823A4060', '8239EB88', '8236F668', '82374118', '82367520', '82417ED8', '82AB2780', '82718F70', '833F4B90', '83538790', '835389F0', '83538B60', '83539520', '8353A1E8', '827F1980', '83539720', '83536BC8', '83536CF8', '83536DC0', '83527FF0', '83533F88', '83541270', '83540698', '83540860', '822CBEB8', '822EA9E0', '822EAA30', '82ABEDB0')
TODAS = re.compile(rb'\t(?:__imp__)?sub_(' + '|'.join(FUNCIONES).encode() + rb')\(ctx, base\);')
for carpeta in sys.argv[1:]:
    cambiadas = envueltas = puestas = 0
    hechas = dict.fromkeys(FUNCIONES, 0)
    for f in sorted(f for x in ('recomp', 'hot') for f in pathlib.Path(carpeta).glob(f'thecrew_{x}.*.cpp')):
        t = f.read_bytes(); n = t
        n = TODAS.sub(rb'\tsub_\1(ctx, base);', n)
        for x in TODAS.findall(n): hechas[x.decode()] += 1
        for x, y in DENTRO.items():
            i = n.find(b'DEFINE_REX_FUNC(sub_' + x.encode() + b') {'); j = n.find(b'DEFINE_REX_FUNC(', i + 1) if i >= 0 else -1
            for z in y if i >= 0 else ():
                j = n.find(b'DEFINE_REX_FUNC(', i + 1)
                n = n[:i] + n[i:j if j > 0 else None].replace(b'\t__imp__sub_' + z.encode() + b'(ctx, base);', b'\tsub_' + z.encode() + b'(ctx, base);') + (n[j:] if j > 0 else b'')
        for x, l in CAMBIA.items():
            i = n.find(b'DEFINE_REX_FUNC(sub_' + x.encode() + b') {'); j = n.find(b'\n}', i)
            if i < 0: continue
            c = n[i:j]
            for viejo, nuevo in l:
                assert c.count(viejo) + c.count(nuevo) == 1, (f, x, viejo)
                c = c.replace(viejo, nuevo); cambiadas += 1
            n = n[:i] + c + n[j:]
        for x, (viejo, nuevo, veces) in TOPES.items():
            i = n.find(b'DEFINE_REX_FUNC(sub_' + x.encode() + b') {'); j = n.find(b'\n}', i)
            if i < 0: continue
            assert n[i:j].count(viejo) + n[i:j].count(nuevo) == veces, (f, x)
            n = n[:i] + n[i:j].replace(viejo, nuevo) + n[j:]; cambiadas += 1
        for x, (inc, donde, que) in METE.items():
            i = n.find(b'DEFINE_REX_FUNC(sub_' + x.encode() + b') {'); j = n.find(b'\n}', i)
            if i < 0: continue
            nl = b'\r\n' if b'\r\n' in n[i:j] else b'\n'; c = n[i:j].replace(nl + que, b'')
            assert c.count(donde) == 1, (f, x)
            n = (n[:i] if inc in n else n[:i] + inc + nl) + c.replace(donde, donde + nl + que) + n[j:]; cambiadas += 1
        for x, (inc, l) in MAS.items():
            i = n.find(b'DEFINE_REX_FUNC(sub_' + x.encode() + b') {'); j = n.find(b'\n}', i)
            if i < 0: continue
            nl = b'\r\n' if b'\r\n' in n[i:j] else b'\n'; c = n[i:j]; R = b'n_' if b'REX_REGISTRO(n_r11)' in c else b'ctx.'
            for donde, que in l:
                que = que.replace(b'%R', R); c = c.replace(nl + que, b'')
                assert c.count(donde + nl) == 1, (f, x, donde)
                c = c.replace(donde + nl, donde + nl + que + nl); puestas += 1
            n = (n[:i] if inc in n else n[:i] + inc + nl) + c + n[j:]
        for x, (inc, viejo, nuevo) in EN_LUGAR.items():
            i = n.find(b'DEFINE_REX_FUNC(sub_' + x.encode() + b') {'); j = n.find(b'\n}', i)
            if i < 0: continue
            nl = b'\r\n' if b'\r\n' in n[i:j] else b'\n'; c = n[i:j]
            assert c.count(viejo) + c.count(nuevo) == 1, (f, x)
            n = (n[:i] if inc in n else n[:i] + inc + nl) + c.replace(viejo, nuevo) + n[j:]; puestas += 1
        if (k := n.find(PASA[0])) >= 0:
            i = n.rfind(b'DEFINE_REX_FUNC(', 0, k); d = b'n_' if b'n_r30' in n[i:k] else b'ctx.'; nl = b'\r\n' if b'\r\n' in n[i:k] else b'\n'
            if (que := PASA[1] % (d, d)) not in n[i:k]: n = n[:k] + que + nl + n[k:]
            cambiadas += 1
        for x in ENVUELVE:
            n = n.replace(b'\nDEFINE_REX_FUNC(sub_' + x.encode() + b') {', b'\n/*DEFINE_REX_FUNC(*/REX_EXTERN(__cuerpo__sub_' + x.encode() + b') {')
            envueltas += n.count(b'REX_EXTERN(__cuerpo__sub_' + x.encode() + b') {')
        if n != t: f.write_bytes(n); print(f)
    assert hechas == FUNCIONES, (carpeta, hechas)
    assert envueltas == len(ENVUELVE), envueltas
    assert puestas == sum(len(l) for _, l in MAS.values()) + len(EN_LUGAR), puestas
    assert cambiadas == sum(map(len, CAMBIA.values())) + len(METE) + len(TOPES) + 1, cambiadas
    print(carpeta, 'bien')
