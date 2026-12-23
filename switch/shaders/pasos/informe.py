# Tabla final de la cadena: indice.csv (un contenedor por fila) y out\report.txt (resumen y fallos agrupados por causa).
# Uso: python -I informe.py <carpeta switch\shaders>. Lee solo derivados (hlsl, spv, fail, glsl, dksh), no los .bin del juego.
import csv, glob, os, re, sys, collections

base = sys.argv[1]
out = os.path.join(base, 'out')
spv_dir = os.path.join(base, 'spirv')
rows = []
for f in sorted(glob.glob(os.path.join(out, 'hlsl', '*.hlsl'))):
    with open(f, encoding='utf-8', errors='replace') as fh:
        head = fh.readline()
    m = re.match(r'// (vertex|pixel) shader\s+hash=0x([0-9A-Fa-f]{16})', head)
    if not m:
        continue
    etapa = 'vs' if m.group(1) == 'vertex' else 'ps'
    h = m.group(2).upper()
    stem = os.path.splitext(os.path.basename(f))[0]          # "<archivo>" o "<archivo>.<indice>"
    archivo, _, idx = stem.partition('.')
    st = f'{etapa}_{h}'
    spv = os.path.join(spv_dir, st + '.spv')
    fail = os.path.join(spv_dir, st + '.fail')
    glsl = os.path.join(out, 'glsl', st + '.glsl')
    dksh = os.path.join(out, 'dksh', st + '.dksh')
    err = ''
    if os.path.isfile(fail):
        with open(fail, encoding='utf-8', errors='replace') as fh:
            txt = fh.read()
        err = next((l.strip() for l in txt.splitlines() if 'error' in l.lower()), txt.strip()[:200])
    rows.append({
        'hash': '0x' + h, 'etapa': etapa, 'archivo_bin': archivo + '.bin', 'contenedor': idx or '0',
        'spirv_ok': int(os.path.isfile(spv)), 'glsl_ok': int(os.path.isfile(glsl)),
        'dksh_ok': int(os.path.isfile(dksh) and os.path.getsize(dksh) > 0),
        'dksh_bytes': os.path.getsize(dksh) if os.path.isfile(dksh) else 0,
        'error_dxc': err, 'error_etapa': '' if os.path.isfile(spv) else ('dxc' if err else ''),
        'hlsl': os.path.relpath(f, base)})

with open(os.path.join(out, 'indice.csv'), 'w', newline='', encoding='utf-8') as fh:
    w = csv.DictWriter(fh, fieldnames=list(rows[0].keys()))
    w.writeheader()
    w.writerows(rows)

def tally(etapa):
    r = [x for x in rows if x['etapa'] == etapa]
    return (len(r), sum(x['spirv_ok'] for x in r), sum(x['glsl_ok'] for x in r), sum(x['dksh_ok'] for x in r))

lines = ['CADENA DE SHADERS DE THE CREW (Xbox 360 -> DKSH), generado por pasos/informe.py', '']
lines.append('etapa      contenedores  SPIR-V ok  GLSL ok  DKSH ok')
for et, nombre in (('vs', 'vertice'), ('ps', 'pixel')):
    n, s, g, d = tally(et)
    lines.append(f'{nombre:<10} {n:>12}  {s:>9}  {g:>7}  {d:>7}')
n = len(rows)
lines.append(f'{"total":<10} {n:>12}  {sum(x["spirv_ok"] for x in rows):>9}  '
             f'{sum(x["glsl_ok"] for x in rows):>7}  {sum(x["dksh_ok"] for x in rows):>7}')
lines.append('')
fails = [x for x in rows if not x['spirv_ok']]
by = collections.defaultdict(list)
for x in fails:
    key = re.sub(r'\d+', 'N', x['error_dxc'] or 'sin mensaje')
    key = re.sub(r'^.*?(error:)', r'\1', key)[:200]
    by[key].append(x)
lines.append(f'FALLOS EN XenosRecomp/DXC (sin SPIR-V): {len(fails)}, en {len(by)} causas')
for key, xs in sorted(by.items(), key=lambda kv: -len(kv[1])):
    ej = xs[0]
    lines.append(f'  {len(xs):5}  {key}')
    lines.append(f'         ejemplo: {ej["hash"]} ({ej["etapa"]}) de {ej["archivo_bin"]} contenedor {ej["contenedor"]}; hlsl: {ej["hlsl"]}')
lines.append('')
deko = os.path.join(out, 'report_deko.txt')   # copia del report.txt de tools/deko3d_shaders.py (pasos/deko.ps1)
if os.path.isfile(deko):
    with open(deko, encoding='utf-8', errors='replace') as fh:
        lines.append('ETAPA SPIRV-Cross -> GLSL -> uam (salida de tools/deko3d_shaders.py):')
        lines += ['  ' + l for l in fh.read().splitlines()]
with open(os.path.join(out, 'report.txt'), 'w', encoding='utf-8', newline='\n') as fh:
    fh.write('\n'.join(lines) + '\n')
print('\n'.join(lines))

