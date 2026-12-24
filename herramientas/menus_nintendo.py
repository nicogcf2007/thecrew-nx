"""Quita del menu principal (HUDLogin.swf, dentro de gui.dat) las opciones que en este port no llevan a ningun sitio: tienda,
canjear codigo y Uplay. Un salto por encima de los tres bloques que las anaden; el archivo mide lo mismo.
Desde otro guion: from menus_nintendo import menus -> {'HASH16': bytes}"""
import os, struct
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LOGIN = '7156FA501C0B56DE'
def menus(ext=R + '/juego/ext/gui'):
    d = bytearray(open(f'{ext}/{LOGIN}.bin', 'rb').read()); g = d.index(b'GFX')
    a, b = g + 0x10C7C, g + 0x10D68  # push 'c_txt' de la tienda ... _root.WhatPlatform == 5
    assert d[a:a + 4] == b'\x96\x02\x00\x08' and d[a + 5:a + 9] == b'\x96\x02\x00\x08' and d[a + 10] == 0x1C, 'otra version de HUDLogin.swf'
    assert d[b - 2:b + 4] == b'\x52\x17\x96\x02\x00\x08' and d[b + 5] == 0x1C
    d[a:a + 5] = b'\x99' + struct.pack('<Hh', 2, b - (a + 5))
    return {LOGIN: bytes(d)}
if __name__ == '__main__': print({h: len(x) for h, x in menus().items()})
