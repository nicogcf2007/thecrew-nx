"""Quita las referencias a Xbox de los textos del juego (archivos loc, formato nbCF) para el port a Switch.

  python -X utf8 herramientas/textos_nintendo.py [ENTRADA] [SALIDA] [--cambios ARCHIVO] [--probar]

  ENTRADA  carpeta con los HASH16.bin extraídos (por defecto juego/ext/loc)
  SALIDA   carpeta donde se escriben SOLO los archivos cambiados (por defecto switch/out/textos/loc)
  --cambios ARCHIVO  escribe antes -> después de cada texto cambiado (contiene texto del juego: no publicar)
  --probar           pruebas: lectura/escritura sin cambios (bytes idénticos) y verificación de los cambios

Formato: cabecera de 16 bytes y una lista de campos. Cada campo: clave (#clave numérica, cabecera
50 67 39 BF 04 + u32) y valor. Un texto es E8 A3 D6 29 02 E8 A3 D6 29 + longitud + UTF-16LE terminado en 0.
Longitud: 1 byte; FF + u32 si pasa de 0xFD. FE + u32 es una referencia a un texto anterior: el valor es
(posición del campo) - (posición del texto referenciado).

Los textos nuevos se identifican por archivo + clave + hash corto (sha1) del original. Este guion no
guarda los textos originales: los traducidos a mano son los que aparecen en MANUAL y el resto se
cambia con reglas mecánicas (TERMINOS) aplicadas al texto original que se lee en tiempo de ejecución.
"""
import hashlib
import os
import re
import struct
import sys

RAIZ = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
ENTRADA_DEF = os.path.join(RAIZ, 'juego', 'ext', 'loc')
SALIDA_DEF = os.path.join(RAIZ, 'switch', 'out', 'textos', 'loc')

TIPO_TEXTO = bytes.fromhex('e8a3d629')   # valor de texto
CABECERA_CAMPO = bytes.fromhex('506739bf')  # cabecera de campo con clave
SEPARADORES = re.compile(r'(\n\n|\n|\u2028|\u2029)')
MARCAS = re.compile(r'%[A-Za-z_][A-Za-z_0-9]*%|%[sdif]|\{\d+\}|<[^>]*>|\\n|\n|\u2028|\u2029')
XBOX_RX = re.compile(r'xbox|kinect|microsoft|gamertag|\bX360\b|xenon', re.I)

# Idioma de cada archivo (HASH16). EN/ES tienen traducción a mano; el resto, reglas mecánicas.
IDIOMA = {
    '4147293A4367D86D': 'en', '5F9C326BC50D3DCB': 'en', '8BD8E4FD2657DB09': 'en', 'ED1412CA2D867CBE': 'en',
    '8A2E9BE442300740': 'es', '94F580B5C45AE2E6': 'es',
    '255C69F9C6263DD4': 'de', '3B8772A8404CD872': 'de',
    '2F4D52CFCB074F4D': 'nl', '3196499E4D6DAAEB': 'nl',
    '2AB04C060B750A2A': 'no', '346B57578D1FEF8C': 'no',
    '4F38E06E0C3BB46B': 'da', '51E3FB3F8A5151CD': 'da',
    '4529DB58011AC6F2': 'it', '5BF2C00987702354': 'it',
    '40D4C591C1688395': 'pt', '5E0FDEC047026633': 'pt',
    '4AC5FEA7CC49F10C': 'pl', '541EE5F64A2314AA': 'pl',
    '85C2BE1B8F6330BE': 'fr', '9B19A54A0909D518': 'fr',
    'E04A1273882D8EFF': 'sv', 'FE9109220E476B59': 'sv',
    'EFA6378C457EB901': 'fi', 'F17D2CDDC3145CA7': 'fi',
    'EA5B2945850CFC66': 'ru', 'F4803214036619C0': 'ru',
}

# Tabla de términos para la sustitución mecánica (lo que no tiene traducción a mano).
TERMINOS = {
    'en': dict(mando='controller', sd='SD card', apodo='nickname', grupo='Friends Party', live_may='ONLINE'),
    'es': dict(mando='mando', sd='tarjeta SD', apodo='apodo', grupo='Grupo de amigos', live_may='EN LÍNEA'),
    'de': dict(mando='Controller', sd='SD-Karte', apodo='Nickname', grupo='Freunde-Party', live_may='ONLINE'),
    'nl': dict(mando='controller', sd='sd-kaart', apodo='nickname', grupo='Vriendenparty', live_may='ONLINE'),
    'no': dict(mando='kontroller', sd='SD-kort', apodo='kallenavn', grupo='Venne-party', live_may='ONLINE'),
    'da': dict(mando='controller', sd='SD-kort', apodo='kaldenavn', grupo='Venneparty', live_may='ONLINE'),
    'sv': dict(mando='kontroll', sd='SD-kort', apodo='smeknamn', grupo='Vänparty', live_may='ONLINE'),
    'fi': dict(mando='ohjain', sd='SD-kortti', apodo='nimimerkki', grupo='Kaveriparty', live_may='ONLINE'),
    'it': dict(mando='controller', sd='scheda SD', apodo='nickname', grupo='Gruppo di amici', live_may='ONLINE'),
    'pt': dict(mando='controle', sd='cartão SD', apodo='apelido', grupo='Festa de amigos', live_may='ONLINE'),
    'pl': dict(mando='kontroler', sd='karta SD', apodo='pseudonim', grupo='Grupa znajomych', live_may='ONLINE'),
    'fr': dict(mando='manette', sd='carte SD', apodo='pseudo', grupo='Groupe d’amis', live_may='EN LIGNE'),
    'ru': dict(mando='контроллер', sd='SD-карта', apodo='никнейм', grupo='Группа друзей', live_may='ОНЛАЙН'),
}

# Traducciones a mano, si estan (textos_manual.py, no se publica): archivo -> {clave: (sha1[:8] del original, texto nuevo
# o lista de segmentos)}. Una lista se une con los mismos separadores (\n\n, \n, \u2028) que tenia el original. Sin ese
# archivo, todos los idiomas pasan por las reglas mecanicas.
try:
    from textos_manual import MANUAL
except ImportError:
    MANUAL = {}


def decodifica(datos):
    """UTF-16LE terminado en 0 -> str sin el 0 final."""
    assert len(datos) % 2 == 0 and datos[-2:] == b'\0\0', 'texto UTF-16 mal formado'
    return datos[:-2].decode('utf-16le')


def codifica(texto):
    return texto.encode('utf-16le') + b'\0\0'


def ser_texto(datos, ancha=False):
    """Valor de texto completo: tipo, 02, tipo, longitud y datos. Longitud 1 byte o FF + u32."""
    n = len(datos)
    enc = b'\xff' + struct.pack('<I', n) if (ancha or n > 0xFD) else bytes([n])
    return TIPO_TEXTO + b'\x02' + TIPO_TEXTO + enc + datos


def leer(b):
    """Divide el archivo en tokens. Lanza ValueError si la forma no es la conocida."""
    if b[:4] != b'nbCF' or struct.unpack_from('<I', b, 4)[0] != 2:
        raise ValueError('cabecera no nbCF v2')
    p = 16
    n = 5 if b[p] == 0xFF else 1
    toks = [('cabecera', 0, b[:16]), ('root', p, b[p:p + n + 6])]
    p += n + 6
    while p < len(b):
        if b[p:p + 4] == CABECERA_CAMPO:
            if b[p + 4] != 4:
                raise ValueError('tipo de campo desconocido en %d' % p)
            clave = struct.unpack_from('<I', b, p + 5)[0]
            con_fin = p + 9 < len(b)
            if con_fin and b[p + 9] != 0:
                raise ValueError('separador desconocido en %d' % p)
            toks.append(('M', p, clave, b[p + 4], con_fin))
            p += 9 + (1 if con_fin else 0)
        elif b[p:p + 4] == TIPO_TEXTO and b[p + 4] == 2 and b[p + 5:p + 9] == TIPO_TEXTO:
            l = b[p + 9]
            if l == 0xFE:
                toks.append(('R', p, struct.unpack_from('<I', b, p + 10)[0]))
                p += 14
            elif l == 0xFF:
                n = struct.unpack_from('<I', b, p + 10)[0]
                toks.append(('S', p, b[p + 14:p + 14 + n], True))
                p += 14 + n
            else:
                toks.append(('S', p, b[p + 10:p + 10 + l], False))
                p += 10 + l
        else:
            raise ValueError('valor desconocido en %d' % p)
    if p != len(b):
        raise ValueError('sobran bytes')
    return toks


def escribir(toks, cambia):
    """Vuelve a escribir los tokens. cambia(clave, datos) devuelve datos nuevos o None (sin cambio)."""
    out = bytearray()
    pos_nueva, orig, fin = {}, {}, {}
    clave = None
    for t in toks:
        if t[0] in ('cabecera', 'root'):
            out += t[2]
        elif t[0] == 'M':
            clave = t[2]
            out += CABECERA_CAMPO + bytes([t[3]]) + struct.pack('<I', clave) + (b'\0' if t[4] else b'')
        elif t[0] == 'S':
            p, datos, ancha = t[1], t[2], t[3]
            orig[p] = datos
            nd = cambia(clave, datos)
            pos_nueva[p] = len(out)
            fin[p] = datos if nd is None else nd
            out += ser_texto(fin[p], ancha) if nd is None else ser_texto(fin[p])
        elif t[0] == 'R':
            p, v = t[1], t[2]
            tg = p - v
            assert tg in orig, 'referencia a un texto que no es anterior'
            src = orig[tg]
            nd = cambia(clave, src)
            d = src if nd is None else nd
            pos_nueva[p] = len(out)
            if d == fin[tg]:
                out += TIPO_TEXTO + b'\x02' + TIPO_TEXTO + b'\xfe' + struct.pack('<I', pos_nueva[p] - pos_nueva[tg])
            else:  # el texto de esta clave ya no coincide con el referenciado: se escribe completo
                fin[p] = d
                out += ser_texto(d)
    return bytes(out)


def marcas(texto):
    return MARCAS.findall(texto)


def unir(segmentos, original):
    """Une los segmentos nuevos con los separadores del original."""
    partes = SEPARADORES.split(original)
    seps = partes[1::2]
    if len(segmentos) != len(seps) + 1:
        raise ValueError('nº de segmentos %d no coincide con %d separadores' % (len(segmentos), len(seps)))
    out = segmentos[0]
    for s, seg in zip(seps, segmentos[1:]):
        out += s + seg
    return out


def caso(original, termino):
    """Mayúsculas del término según el original: MAYÚSCULAS -> todo; Palabra -> inicial; si no, tal cual."""
    if len(original) > 1 and original.isupper():
        return termino.upper()
    if original[:1].isupper() and original[1:].islower():
        return termino[:1].upper() + termino[1:]
    return termino


def mecanico(texto, idioma):
    """Sustitución mecánica de las referencias a Xbox con la tabla TERMINOS."""
    T = TERMINOS[idioma]
    s = texto
    s = re.sub(r'Xbox\s?360[\s-]*(?:controller|kontroll|manette|kontroler|controle|контроллер|ohjain|håndkontroll)\w*',
               lambda m: caso(m.group(0), T['mando']), s, flags=re.I)
    s = re.sub(r'Xbox\s?360[\s-]*(?:hard\s?drive|harddisk|festplatte|disque\s+dur|disco\s+(?:duro|r[íi]gido)|harde?\s?schijf|disco\s+fisso|dysk|жестк|жёстк)\w*',
               lambda m: caso(m.group(0), T['sd']), s, flags=re.I)
    s = re.sub(r"Groupe d[’']amis\s+Xbox\s?Live", lambda m: caso(m.group(0), T['grupo']), s, flags=re.I)
    s = re.sub(r'(?:Party\s+|Grupo\s+|Grupa\s+|Gruppo\s+)?Xbox\s?Live[\s-]*(?:PARTY|Party|party|gruppe\w*|gruppevenner\w*|partyvrienden\w*|Grupa\w*|grupa\w*)',
               lambda m: caso(m.group(0), T['grupo']), s, flags=re.I)
    s = re.sub(r'Xbox\s?Live', lambda m: T['live_may'] if m.group(0).isupper() else 'Nintendo Switch Online', s, flags=re.I)
    s = re.sub(r'Xbox\s?(?:One|360)', lambda m: 'NINTENDO SWITCH' if m.group(0).isupper() else 'Nintendo Switch', s, flags=re.I)
    s = re.sub(r'(?:LOJA|SKLEP|MARCHÉ|МАГАЗИН|Loja|Sklep|Marché|Магазин)\s+XBOX\b',
               lambda m: 'NINTENDO eSHOP' if m.group(0).isupper() else 'Nintendo eShop', s, flags=re.I)
    s = re.sub(r'Xbox\s?(?:Games\s+)?Stor\w*|XBOX\s?(?:GAMES\s+)?STORE|Xbox-(?:kauppa|butiken|butik|Store)\w*',
               lambda m: 'NINTENDO eSHOP' if m.group(0).isupper() else 'Nintendo eShop', s, flags=re.I)
    s = re.sub(r'(?:www\.|live\.)?xbox\.com', 'nintendo.com', s, flags=re.I)
    s = re.sub(r'\bX360\b', 'Nintendo Switch', s)
    s = re.sub(r'gamertag', lambda m: caso(m.group(0), T['apodo']), s, flags=re.I)
    s = re.sub(r'Kinect', lambda m: caso(m.group(0), 'Motion'), s, flags=re.I)
    s = re.sub(r'Microsoft\s?®?', 'Nintendo', s, flags=re.I)
    s = re.sub(r'Xbox', lambda m: 'NINTENDO SWITCH' if m.group(0).isupper() else 'Nintendo Switch', s, flags=re.I)
    return s


def ajusta(clave, original, nuevo, archivo, avisos):
    if marcas(original) != marcas(nuevo):
        raise ValueError('%s %x: las marcas no coinciden: %r -> %r' % (archivo, clave or 0, marcas(original), marcas(nuevo)))
    if len(original) <= 40 and len(nuevo) > 2 * len(original) + 4:
        avisos.append('%s %x: crece mucho (%d -> %d)' % (archivo, clave or 0, len(original), len(nuevo)))


def nuevo_texto(archivo, clave, datos, avisos):
    """Devuelve el texto nuevo (bytes UTF-16) o None si no cambia."""
    original = decodifica(datos)
    manual = MANUAL.get(archivo, {}).get(clave)
    if manual is not None:
        if hashlib.sha1(datos).hexdigest()[:8] != manual[0]:
            raise ValueError('%s %x: el original no es el que se tradujo' % (archivo, clave))
        valor = manual[1]
        nuevo = unir(valor, original) if isinstance(valor, list) else valor
    else:
        if not XBOX_RX.search(original):
            return None
        nuevo = mecanico(original, IDIOMA.get(archivo, 'en'))
    if nuevo == original:
        return None
    ajusta(clave, original, nuevo, archivo, avisos)
    return codifica(nuevo)


def escapa(texto):
    """Una sola línea: saltos y separadores escritos como \\n y \\u...."""
    return texto.replace('\\', '\\\\').replace('\n', '\\n').replace('\u2028', '\\u2028').replace('\u2029', '\\u2029')


def textos_por_clave(toks):
    """Texto de cada clave (resuelve las referencias). Para las pruebas."""
    pos = {}
    res = {}
    clave = None
    for t in toks:
        if t[0] == 'M':
            clave = t[2]
        elif t[0] == 'S':
            pos[t[1]] = t[2]
            res[clave] = t[2]
        elif t[0] == 'R':
            res[clave] = ('REF', t[1] - t[2])
    for c, v in list(res.items()):
        if isinstance(v, tuple):
            res[c] = pos[v[1]]
    return res


def principal(argv):
    ent, sal, cambios, probar = ENTRADA_DEF, SALIDA_DEF, None, False
    args = list(argv)
    if '--probar' in args:
        probar = True
        args.remove('--probar')
    if '--cambios' in args:
        i = args.index('--cambios')
        cambios = args[i + 1]
        del args[i:i + 2]
    if args:
        ent = args[0]
    if len(args) > 1:
        sal = args[1]

    archivos = sorted(f for f in os.listdir(ent) if f.lower().endswith('.bin'))
    avisos, total, cambiados, sin_formato, lineas = [], 0, {}, [], []
    for f in archivos:
        arch = f[:-4]
        b = open(os.path.join(ent, f), 'rb').read()
        try:
            toks = leer(b)
        except ValueError:
            sin_formato.append(f)
            if re.search(rb'X\x00B\x00O\x00X\x00', b, re.I):
                raise SystemExit('ERROR: %s tiene Xbox en un formato no reconocido' % f)
            continue
        total += 1
        previstos = {}

        def cambia(clave, datos, arch=arch, previstos=previstos):
            r = nuevo_texto(arch, clave, datos, avisos)
            if r is not None:
                previstos[clave] = decodifica(r)
            return r

        salida = escribir(toks, cambia)
        # Prueba 1: sin cambios, los bytes se reproducen idénticos
        if escribir(toks, lambda c, d: None) != b:
            raise SystemExit('PRUEBA 1 FALLA: %s no se reproduce igual' % f)
        if salida == b:
            continue
        # Prueba 2: al volver a leer la salida, solo cambian los textos previstos y con el texto previsto
        antes = textos_por_clave(toks)
        despues = textos_por_clave(leer(salida))
        if set(antes) != set(despues):
            raise SystemExit('PRUEBA 2 FALLA: %s cambia el número de campos' % f)
        difs = [c for c in antes if decodifica(antes[c]) != decodifica(despues[c])]
        if set(difs) != set(previstos) or any(decodifica(despues[c]) != previstos[c] for c in previstos):
            raise SystemExit('PRUEBA 2 FALLA: %s: difieren otros textos o no los previstos' % f)
        cambiados[arch] = len(difs)
        for c in difs:
            lineas.append('%s | %s | %x | %s -> %s' % (arch, IDIOMA.get(arch, '?'), c,
                                                      escapa(decodifica(antes[c])), escapa(decodifica(despues[c]))))
        if not probar:
            os.makedirs(sal, exist_ok=True)
            open(os.path.join(sal, f), 'wb').write(salida)

    print('archivos leídos: %d; sin formato de texto (copia sin cambios): %d' % (total, len(sin_formato)))
    print('archivos con cambios: %d' % len(cambiados))
    for arch, n in sorted(cambiados.items(), key=lambda kv: IDIOMA.get(kv[0], '')):
        print('  %s %-4s %4d textos' % (arch, IDIOMA.get(arch, '?'), n))
    print('textos cambiados en total: %d' % sum(cambiados.values()))
    for a in avisos:
        print('AVISO:', a)
    if cambios:
        open(cambios, 'w', encoding='utf-8').write('\n'.join(lineas) + '\n')
        print('cambios escritos en', cambios, '(contiene texto del juego: no publicar)')
    if probar:
        print('PRUEBA 1 OK: %d archivos con formato reconocido se reproducen byte a byte' % total)
        print('PRUEBA 2 OK: en cada archivo cambiado solo difieren los textos previstos')
        print('PRUEBA 3 OK: las marcas coinciden en cada texto cambiado (se comprueba al cambiar)')
    return 0


if __name__ == '__main__':
    sys.exit(principal(sys.argv[1:]))
