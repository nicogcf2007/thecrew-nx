# Building

The steps below are the ones we ran, on one Windows 11 PC, put in order. Nobody has repeated them from a clean copy yet;
if one fails, open an issue. Everything made from the game (executable, C++, shaders, NRO) stays on your computer:
`.gitignore` keeps it out of the repository, and please keep it out of issues too.

Run the `.ps1` files with PowerShell and the `.sh` files with Git Bash, from the root of the repository.

## 1. Tools

- Windows x64, Visual Studio (C++ tools and Windows SDK), LLVM/Clang (22.1.8 here), CMake 3.25+, Ninja, Git.
- Python 3.11+ with `pycryptodome xxhash numpy pillow`.
- [devkitPro](https://devkitpro.org) in `C:\devkitPro` with `switch-dev`, `deko3d`, `switch-zlib` and `switch-zstd`, and in
  its MSYS2 `gcc`, `cmake`, `ninja` and `zstd`.

Open the *x64 Native Tools* prompt so that Clang finds Microsoft's headers. `switch/entorno.ps1` uses whatever is in the
`PATH`; if there is a `compilador\` folder with portable tools (`llvm`, `cmake`, `ninja`, `winsdk`), it uses those.

## 2. Sources

```sh
git submodule update --init
bash sdk/preparar.sh
```

`preparar.sh` gets the SDK's own submodules, replaces the symbolic links Git for Windows writes as text files, applies the
patches of `sdk/` and copies the shader tools from FH1-nx to `switch/shaders/herramientas`.

| Patch | Applies to |
|---|---|
| `shiftglue-sdk.patch` | `switch/fh1sdk` (KazekiKitten/shiftglue-sdk, 85384aa) |
| `ffmpeg.patch` | `switch/fh1sdk/thirdparty/FFmpeg`: configuration for the Switch, from renut_nx_ultimate_base |
| `shader-tools.patch` | XenosRecomp, uam and FH1-nx's shader packer |

## 3. The game

Put your discs in `juego/` as `The Crew (Disc 1).iso` and `The Crew (Disc 2).iso`. `xex.py` needs the retail XEX key in
`XEX2_RETAIL_KEY`; it is not included.

```sh
python herramientas/xiso.py extrae "juego/The Crew (Disc 2).iso" juego/disco2 default.xex
python herramientas/xiso.py extrae "juego/The Crew (Disc 2).iso" juego/disco2 data_xenon
python herramientas/xiso.py extrae "juego/The Crew (Disc 2).iso" juego/disco2 ContentList.xml
python herramientas/xex.py bloque juego/disco2/default.xex juego/disco2/juego
mkdir -p switch/app/assets
python herramientas/xex_parcheado.py juego/disco2/default.xex juego/disco2/juego.bin \
    "xenia/patches/555308CB - The Crew.patch.toml" switch/app/assets/default.xex
python herramientas/instala.py switch/consola/thecrew/datos
```

SHA-256 of disc 2's `default.xex`: `928fdc60628b2b0a58133f691772279755c0b6278be557bc64224aff2fa7ecf1`.

## 4. The game's C++

```sh
powershell -File switch/generador-fh1.ps1          # the generator, rexglue.exe
powershell -File switch/genera.ps1                 # switch/app/generated, under two minutes
bash switch/tras.sh                                # first passes, in place
cp -r switch/app/generated switch/app/generated-opt
bash switch/tras2.sh                               # second passes, on the copy
bash switch/tras3.sh                               # this game's own passes, on the copy, once
```

`tras3.sh` runs, in this order: `comprueba_locales.py` (must say 0 avisos), `instancias.py` (the hand-written loop),
`carga_celdas.py` (more road pieces per frame while loading), `registros.py` (the registers a call keeps, and those no call
uses, as local variables instead of memory; it looks through the untouched code for the few places where a caller and a callee
share one, and passes those by hand), `calientes.py` (moves the 8,236 functions used while playing, `app/calientes.txt`, to
their own files, so that they can be built with a profile without building the rest again) and `engancha.py` (direct calls to
the hooked functions).

The passes are FH1-nx's, except those of `tras3.sh` and `espera_cuadro.py`. Two of them have changes:
`loop_locals.py` (it cut loops in the middle of a `switch`) and `leaf_dead_stores.py`.

## 5. Shaders

Host tools, from `switch/shaders/herramientas`:

```sh
# XenosRecomp, with Clang. Put DXC 1.9.2607's dxcompiler.dll next to XenosRecomp.exe afterwards
cmake -S reblue-XenosRecomp -B build-xenos -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang \
    -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_C_FLAGS=-march=x86-64-v2 -DCMAKE_CXX_FLAGS=-march=x86-64-v2 \
    -DXENOS_RECOMP_RENUT=ON -DXENOS_RECOMP_DXIL=OFF
cmake --build build-xenos --target XenosRecomp
# SPIRV-Cross, tag vulkan-sdk-1.4.363.0, with Clang
git clone --depth 1 --branch vulkan-sdk-1.4.363.0 https://github.com/KhronosGroup/SPIRV-Cross spirv-cross-src
cmake -S spirv-cross-src -B build-spirv-cross -G Ninja -DCMAKE_BUILD_TYPE=Release -DSPIRV_CROSS_ENABLE_TESTS=OFF
cmake --build build-spirv-cross --target spirv-cross
# uam for the PC, from devkitPro's MSYS2 shell
cmake -S uam -B build-uam -G Ninja -DCMAKE_BUILD_TYPE=Release -DUAM_FORCE_TOOL=ON
cmake --build build-uam
```

The chain:

```sh
clang -O2 herramientas/fat.c -o herramientas/fat.exe
mkdir -p switch/shaders/archivos
herramientas/fat.exe juego/disco2/data_xenon/shadersobj.fat juego/disco2/data_xenon/shadersobj.dat switch/shaders/archivos
powershell -File switch/shaders/pasos/xenos.ps1    # Xbox 360 shaders to SPIR-V
powershell -File switch/shaders/pasos/deko.ps1     # SPIR-V to GLSL, and a test compile
python switch/shaders/pasos/centra.py
python switch/shaders/pasos/optimiza.py            # out/glsl to out/glsl_opt
python switch/shaders/pasos/optimiza.py --comprueba
cd switch/shaders
python herramientas/tools/deko3d_shader_package.py --glsl out/glsl_opt --out out/paquete_opt --cache out/xenos.cpp --level 12
python herramientas/tools/fh1_shader_library.py --containers archivos --glsl out/glsl_opt --out out/fh1_shaders.nfsspv
cd ../..
```

Three small vertex shaders (15, 24 and 27 words) belong to Direct3D itself and are not on the disc.
`switch/herramientas/envuelve.py` wraps them from a copy of the running game's memory. The offsets written in it are those of
our own copy, so you have to find them in yours; then translate them like the others and add their folder to
`--containers`. This is the least finished part of the chain.

### Precompiled cache

Without it the console compiles each shader the first time it appears, and the game stops while it does.

```sh
powershell -File switch/herramientas/variantes/compila.ps1
powershell -File switch/herramientas/variantes/compila_comprueba.ps1
cd switch
mkdir -p out/dksh
out/variantes/variantes.exe shaders/out/paquete_opt/deko3d_glsl.bin out/dksh out/variantes/lista.txt
python herramientas/variantes/compila_lista.py out/variantes/lista.txt 8                                  # hours
python herramientas/variantes/empaqueta.py out/shadercache_dksh.bin CABECERA out/variantes/lista.txt
out/variantes/comprueba.exe out/shadercache_dksh.bin out/variantes/lista.txt
cd ..
```

`CABECERA` is any `shadercache_dksh.bin` your console wrote by itself: start the game once without the cache and copy it
from the SD card. Only its first 16 bytes are used (format and compiler options).

## 6. The NRO

```sh
powershell -File switch/uam-nx.ps1                 # the shader compiler that goes inside the program
powershell -File switch/compila.ps1 nx             # switch/out/nx/thecrew.nro
```

`switch/app/icono-local.jpg` (256x256, JPEG, ignored by Git) replaces the icon if it exists.

### Order of the functions

`switch/app/orden.ld` tells the linker which functions to put together. It is only a list of addresses, made like this:

```sh
# on the PC, while the program drives by itself; more than one run can be added up
switch/out/pc/thecrew.exe --thecrew_prueba_min=4 --thecrew_muestra_en=m1.txt --thecrew_muestra_desde=50 ...
python switch/herramientas/orden.py switch/app/orden.ld switch/out/nx/thecrew switch/out/pc/thecrew.map m1.txt \
    --consola rex_profile.log=thecrew.elf          # optional: profiles of the console with the program they came from
```

`thecrew_captura_s = 20` in `thecrew.toml` writes what the three busiest threads do during 20 s to
`logs/rex/captura1.bin`, and once more after the map; `switch/herramientas/captura_consola.py` reads it.

### With a profile

```sh
powershell -File switch/compila.ps1 perfil         # switch/out/perfil: counts which way the code goes; slow. Play it for 10 minutes
python switch/herramientas/perfil_junta.py crew_1.stream --elf switch/out/perfil/thecrew     # the file it leaves in perfil/
powershell -File switch/compila.ps1 lto            # switch/out/lto: built with those counts, and optimised as a whole when linking
```

Copy the counting build as `/switch/thecrew-medir.nro` ("The Crew (medir)" in the menus, which only list one program per folder). It takes
`/switch/thecrew/thecrew.nro` as its own path, so it uses the same game, save and settings, and leaves its file in `/switch/thecrew/perfil/`.

Both take the functions that are not used while playing from `switch/out/nx`, which has to be built first. GCC finds each
function by its file and line: the profile is only good for the same sources in the same folder. From sa2-nx and banjo-nx.

### Nintendo buttons and texts

```sh
mkdir -p juego/ext/gui juego/ext/loc
D=switch/consola/thecrew/datos/0000000000000000/555308CB/00000002/555308CB00000000/data_xenon
herramientas/fat.exe $D/gui.fat $D/gui.dat juego/ext/gui
herramientas/fat.exe $D/X360_WW/localization.fat $D/X360_WW/localization.dat juego/ext/loc
python -X utf8 herramientas/botones_nintendo.py    # draws the buttons, switch/out/botones/xbt
python -X utf8 herramientas/textos_nintendo.py     # the texts that name Xbox, switch/out/textos/loc
python -X utf8 switch/herramientas/nintendo.py switch/out/nintendo
```

It writes new `gui.*` and `X360_WW/localization.*`, which replace those in the `data_xenon` folder above **on the card**; keep
the originals. The game finds each file by adding up the sizes of the ones before it, so `fat_cambia.py` writes the whole
`.dat` again, in order and without gaps.

## 7. The SD card

```text
sdmc:/switch/thecrew/
  thecrew.nro
  thecrew.toml              switch/thecrew.toml from this repository
  deko3d_glsl.bin           switch/shaders/out/paquete_opt
  fh1_shaders.nfsspv        switch/shaders/out
  shadercache_dksh.bin      switch/out
  juego/                    default.xex (the patched one, from switch/app/assets), ContentList.xml, data_xenon/
  datos/                    from instala.py (0000000000000000/...)
  datos/partida/cache/The Crew/1.gameSave     your save
```

About 8 GB. Hold R while opening any game to start hbmenu with enough memory, and open The Crew. Hold + and − for 3 seconds
to close it. `logs/medida.txt` has the FPS every 5 seconds; attach it and the newest log to any report.

**Four cores.** Started with R, a program gets three CPU cores. Through a forwarder made with Sphaira, the program writes
`atmosphere/contents/<title>/exefs/main.npdm` for that forwarder the first time, asking for the four, and it counts from
the next start. `switch/herramientas/acceso_directo.py` writes or removes the same file from the PC. With four cores every
thread may use the fourth: on the console that gave 19.1 FPS against 17.6 with it left to the system
(`thecrew_compara_nucleos = true` compares the three layouts again while you drive).

**Language and name** come from the console (`thecrew_idioma_consola = false` and `user_language` choose another).

**Buttons** go by position, as on an Xbox pad: the bottom one (B) is A and the left one (Y) is X.
`input_xbox_layout = false` goes by letter instead.

**Clocks.** `switch/herramientas/relojes.py` adds or removes a sys-clk profile (1785/768/1600). In handheld mode we saw the
GPU stay at 614 MHz. Overclocking costs battery and heat.

## On the PC

```sh
powershell -File switch/compila.ps1 pc                        # the game with no picture
powershell -File switch/compila.ps1 vk -Objetivo thecrew-dk   # the same with the Switch's renderer on OpenGL
```

Run them with `--game_data_root=`, `--user_data_root=` and, for the second, `--fh1_renderer=deko3d`. Useful settings:
`thecrew_prueba_min` drives by itself for some minutes and writes `medida.txt`; `CREW_COMPRUEBA_INSTANCIAS=1` compares the
hand-written loop with the original, copy by copy.
