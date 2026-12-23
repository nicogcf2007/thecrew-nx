"""Relojes de sys-clk para The Crew: perfil del titulo desde el que se abre hbmenu (010065A014024000).
   relojes.py [config.ini]          pone 1785/768/1600 (guarda antes config.ini.antes-thecrew)
   relojes.py --quita [config.ini]  quita solo ese perfil
   --titulo=ID                      otro titulo (0589376B160F1000: el acceso directo que crea Sphaira 1.0.0)
   El resto del archivo no se toca. Si el titulo ya tenia perfil propio, no lo cambia y lo dice."""
import sys, re, os, shutil
T = '010065A014024000'
V = [('handheld_cpu', 1785), ('handheld_gpu', 768), ('handheld_mem', 1600), ('docked_cpu', 1785), ('docked_gpu', 768), ('docked_mem', 1600)]
T = next((x[9:].upper() for x in sys.argv[1:] if x.startswith('--titulo=')), T); assert re.fullmatch('[0-9A-F]{16}', T)
a = [x for x in sys.argv[1:] if not x.startswith('--')]; f = a[0] if a else 'D:/config/sys-clk/config.ini'
if not os.path.isfile(f): sys.exit(f'no existe {f}: tarjeta sin conectar o sin sys-clk')
b = open(f, 'rb').read(); s = b.decode('utf-8'); nl = '\r\n' if '\r\n' in s else '\n'
m = re.search(r'(?ims)^[ \t]*\[' + T + r'\][^\n]*\n?(.*?)(?=^[ \t]*\[|\Z)', s)
mio = m and dict(re.findall(r'(\w+)[ \t]*=[ \t]*(\d+)', m.group(1))) == {k: str(v) for k, v in V}
if '--quita' in sys.argv:
    if not m: sys.exit('ese perfil no esta: nada que quitar')
    if not mio: sys.exit('el perfil no es el que puso este guion: no lo toco\n' + m.group(0))
    n = s[:m.start()].rstrip('\r\n') + nl + (nl + s[m.end():] if s[m.end():] else '') if s[:m.start()].strip() else s[m.end():]
elif mio: sys.exit('ya estaba puesto')
elif m: sys.exit('el titulo ya tiene otro perfil: no lo toco\n' + m.group(0))
else:
    c = f + '.antes-thecrew'
    if not os.path.exists(c): shutil.copy2(f, c)
    n = (s.rstrip('\r\n') + nl + nl if s.strip() else '') + f'[{T}]' + nl + ''.join(f'{k}={v}{nl}' for k, v in V)
open(f, 'wb').write(n.encode('utf-8')); assert open(f, 'rb').read().decode('utf-8') == n
print('hecho:', f)
