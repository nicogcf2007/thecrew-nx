# Elige archivos de archivos\ que contengan contenedores de vertice y de pixel (aprox. por magia) y los copia a prueba\entrada.
import os, sys, shutil
src, dst, n = sys.argv[1], sys.argv[2], int(sys.argv[3])
ps, vs = [], []
for f in sorted(os.listdir(src)):
    b = open(os.path.join(src, f), 'rb').read()
    if len(vs) < n and b'\x10\x2a\x11\x01' in b:
        vs.append(f)
    if len(ps) < n and b'\x10\x2a\x11\x00' in b:
        ps.append(f)
    if len(ps) >= n and len(vs) >= n:
        break
os.makedirs(dst, exist_ok=True)
for f in sorted(set(ps) | set(vs)):
    shutil.copy2(os.path.join(src, f), os.path.join(dst, f))
print(len(set(ps) | set(vs)), 'archivos copiados;', len(ps), 'con pixel;', len(vs), 'con vertice')
