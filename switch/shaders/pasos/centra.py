"""Paso posterior a deko.ps1: en las lecturas con coordenadas sin normalizar, un desfase de 1,5/1024 de texel, como Xenia: una
coordenada entera cae justo entre dos texeles y el redondeo elige a veces el anterior. Se puede repetir (no lo suma dos veces)."""
from pathlib import Path; RAIZ = Path(__file__).resolve().parents[3].as_posix()
import os, re, sys
D = sys.argv[1] if len(sys.argv) > 1 else RAIZ + '/switch/shaders/out/glsl'
r = re.compile(r'(texture\w*\(\w+, )((?:(?!texture)[^;]){0,80}?)( / vec\d\(uvec\d\(roundEven\()'); n = 0
deshacer = re.compile(r'(texture\w*\(\w+, )\(([^;]{0,90}?) \+ 0\.00146484375\)( / vec\d\(uvec\d\(roundEven\()')
for e in list(os.scandir(D)):
    t = open(e.path, encoding='utf-8', newline='').read()
    if 'roundEven(vec2(uvec2(textureSize(' not in t: continue
    s = r.sub(lambda m: f'{m[1]}({m[2]} + 0.00146484375){m[3]}', deshacer.sub(r'\1\2\3', t))
    assert s.count('0.00146484375') == s.count('roundEven(vec2(uvec2(textureSize('), e.name
    if s != t: open(e.path, 'w', encoding='utf-8', newline='').write(s); n += 1
print(n, 'cambiados')
