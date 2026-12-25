"""Quita de los menus de una mision, una prueba o un evento lo que solo sirve en linea (cooperativo, varios jugadores, enviar a un
amigo, ver el perfil): cada opcion se salta con un salto en su primer byte. Los archivos miden lo mismo. Los menus que se
quedarian vacios (solo de jugador contra jugador) no se tocan.
Desde otro guion: from menus_sin_red import menus -> {'HASH16': bytes}"""
import os, struct
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# Pelicula: ([(principio, fin) de cada opcion], [push 1 -> 0: "Solo" pasa a ser la primera y es la que sale elegida])
PELICULAS = {
    '1522B887AF05EC62': ([(0xAE4D7, 0xAE5DF)], []),  # cooperativo, varios, cooperativo, varios (seguidas)
    '31ED990803C8F9A3': ([(0x385D9, 0x38622), (0x38627, 0x38670), (0x38D39, 0x38D82), (0x38D87, 0x38DD0), (0x38A5C, 0x38AA5),
                          (0x398A0, 0x398E2)], [0x3871D]),
    '6835E7EB2D28A274': ([(0xF6FE, 0xF741), (0xF746, 0xF789), (0xF9F9, 0xFA3C), (0xFA41, 0xFA84)], [0xF88D]),
}
# Otras dos, cambiadas byte a byte: (sitio, antes, despues). Las mismas en el port de Switch (app/src/online.cpp)
CAMBIOS = {
    # Panel del jugador (pulsar el stick derecho): sin Bienvenido (Uplay y noticias), Centro operativo ni Marcadores. Quedan Premios, Estadisticas y Faccion
    '31571FCC0E42F960': [(0x38781, '9602000805', '990200DF00'), (0x388BD, '9602000805', '9902004100')],
    # Pantalla final de misiones y eventos: sin la clasificacion en linea, siempre vacia
    '9FF76F58F8ADF3D6': [(0x30E50, '01', '00'), (0x31187, '01', '00'), (0x31314, '01', '00'), (0x221F9, '49', '0B'),
                         (0x31863, '96020008961C96020008981C47', '96050007F6FFFFFF9902001B00')],
}
UNO = b'\x96\x05\x00\x07\x01\x00\x00\x00'  # push 1
def menus(ext=R + '/juego/ext/gui'):
    salida = {}
    for h, (opciones, unos) in PELICULAS.items():
        d = bytearray(open(f'{ext}/{h}.bin', 'rb').read()); g = d.index(b'GFX')
        for a, b in opciones:
            a += g; b += g
            assert d[a] == 0x96 and d[b - 2:b] == b'\x52\x17', ('otra version de la pelicula', h, hex(a - g))
            d[a:a + 5] = b'\x99' + struct.pack('<Hh', 2, b - (a + 5))
        for a in unos:
            assert d[g + a:g + a + 8] == UNO, ('otra version de la pelicula', h, hex(a))
            d[g + a + 4] = 0
        salida[h] = bytes(d)
    for h, cambios in CAMBIOS.items():
        d = bytearray(open(f'{ext}/{h}.bin', 'rb').read()); g = d.index(b'GFX')
        for a, antes, despues in cambios:
            antes, despues = bytes.fromhex(antes), bytes.fromhex(despues)
            assert d[g + a:g + a + len(antes)] == antes, ('otra version de la pelicula', h, hex(a))
            d[g + a:g + a + len(despues)] = despues
        salida[h] = bytes(d)
    return salida
if __name__ == '__main__': print({h: len(x) for h, x in menus().items()})
