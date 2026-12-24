# The Crew for Nintendo Switch

A native port of **The Crew (2014, Xbox 360)** to the Nintendo Switch: the game's PowerPC code is translated to C++ and
compiled for the console, and its GPU commands are drawn with deko3d. No emulator and no servers.

*[Español más abajo](#español)*

> **Based on FH1-nx (https://github.com/KazekiKitten/fh1-nx), licensed under the GNU GPL v3.** This is a modified version
> of its renderer and SDK for another game. It is not an FH1-nx release and its authors do not support it.

**This repository has no game files, no translated game code and no ready-made NRO** (an NRO contains the translated
game). You need your own copy of the game, a Switch that runs homebrew, and to build it yourself. Unofficial fan project,
not affiliated with Ubisoft, Microsoft or Nintendo.

## Status: playable, slow, work in progress

Seen on a real console:

- Boots, enters the career, drives in free roam and missions with sound, and closes cleanly (hold + and − for 3 s).
- Handheld, 1020/460/1331 MHz (CPU/GPU/memory): **12.6 FPS** on average over 328 s, between 6.8 and 18.3.
- With the CPU at 1785 MHz, the GPU at 614 and the memory at 1600: **15.6 FPS** on average over 207 s, lowest 7.2.
- Same clocks with the shader cache, the fourth core and the hand-written instance loop: **17.7 FPS** on average over 542 s,
  lowest 11.5.
- Latest session: **18.5 FPS** on average, lowest 13.2, and a clean exit.
- The CPU is the limit (about 315 % of the 400 % four cores give, with the main thread the longest); the GPU needs about 36 ms
  per frame and waits another 16.

Done and checked on the PC, not on the console yet:

- **Map.** Closing it took about 9 s with the console's speed imitated on the PC, and now takes about 2.4 s: the camera's
  way down is shorter, the road pieces around the car are put together in a few frames instead of 0.5 ms per frame, and the
  HUD is no longer thrown away and built again. The game files it reads again and again stay in the memory that is left over.
- **Nintendo buttons and texts** on the screen, without the store, code and Uplay entries of the main menu. The language and
  the player's name are the console's.
- **A start that sometimes stopped with "Disc Read Error".** Freeing physical memory in the SDK left a moment in which another
  thread could be given the same pages and then lose them. 2 of 48 starts failed on the PC before, none of 136 after.
- **Hot code together.** The 7,200 functions used while driving were spread over 93 MB of program. They are now next to each
  other: the main thread spends 95 % of its time in 785 pages of 4 KB instead of 2,775. What it gains is still to be measured.

Known problems:

- Closing the map takes several seconds in the version tested on the console (see above).
- Short freezes: 102 frames of 0.1 s or more in the last 10-minute session, a few of 0.5 s and one of 1.7 s. None compiled a
  shader on the spot (that was the earlier cause; a cache made on the PC with 29,664 shaders fixed it). The cause of the ones
  left is still unknown; the program now samples every thread during a frame of more than 250 ms to find it.
- Some parts of the HUD turned green while the map was open: the renderer reused vertices of an earlier frame. Fixed on the
  PC (22 green frames before, none after, in the same sequence); not yet checked on the console.
- After closing the game, the console's power menu froze once and the console had to be forced off. The cause is unknown. The
  program now leaves the GPU idle and stops the sound before it ends; whether that helps is not known yet.
- Once, on the PC, the sound engine asked for a thread with a corrupt stack size. There is a guard for it; the cause is
  unknown.

It only starts with an existing save, made with the [offline patches](https://github.com/nicogcf2007/thecrew-offline-360)
in Xenia or with the [PC version](https://github.com/nicogcf2007/thecrew-recomp); a first start without one is untested.

## How it works

1. The [offline patches](https://github.com/nicogcf2007/thecrew-offline-360) are applied to your `default.xex`.
2. The SDK's code generator (`shiftglue-sdk`, a ReXGlue 0.10 fork with a Switch layer) writes about 138,000 functions of
   C++. `switch/herramientas/pasadas` then rewrites them to suit the Switch's CPU.
3. `switch/motor` reads the game's GPU command lists and draws them with deko3d. The Crew reuses the same EDRAM area with
   several formats and sizes in one frame, and its CPU reads the depth back to skip hidden objects; most of our changes to
   the renderer are about that.
4. The shaders come from your disc and are translated and compiled on the PC.

`switch/pc-dk` implements the part of deko3d the renderer uses on top of OpenGL 4.6, so the same renderer runs on a PC.
It is slow and does not prove the console's hardware or its compiled shaders, but it finds everything else without
touching the console.

## Build

See [docs/BUILD.md](docs/BUILD.md). It is long and has only been done on one Windows PC.

| Path | What it is |
|---|---|
| `switch/app/` | The program, its settings and the generator's configuration |
| `switch/motor/` | The renderer, from FH1-nx with changes for this game |
| `switch/pc-dk/` | deko3d on OpenGL for the PC |
| `switch/fotograma/` | Draws one saved frame on the console (FH1-nx's replay tool) |
| `switch/herramientas/` | Post-generation passes, shader cache, profiler reports, SD card helpers |
| `switch/shaders/pasos/` | The shader chain, step by step |
| `switch/fh1sdk`, `referencia/fh1-nx` | Submodules: the SDK and FH1-nx |
| `sdk/` | Our changes to the SDK, FFmpeg and the shader tools, as patches, and the script that applies them |
| `herramientas/` | Disc and executable tools |

Code comments are mostly in Spanish.

## Credits

- [KazekiKitten and the FH1-nx contributors](https://github.com/KazekiKitten/fh1-nx): the renderer, the SDK branch and
  most of the generator passes. FH1-nx builds on many others, listed in [its README](https://github.com/KazekiKitten/fh1-nx#credits):
  ChanseyIsTheBest (renut_nx_ultimate_base, sa2-nx), arcanite24 (Pinyon Shift, ShiftGlue), depende3000 and StevensND
  (nfsmw-nx), nebadasSwifty (masseffect-nx), banjo-nx, masterspike52 (reNut), hedge-dev (XenosRecomp), SwitchWakerHD (uam).
- itsv1eds, watchdogs-nx: the index that lets the generator finish with a game this large.
- PalindromicBreadLoaf: lsfg-deko3d (GPL-3.0), in `switch/motor/lsfg-deko3d`.
- Jimenez, Echevarria, Masia, Navarro and Gutierrez: SMAA (MIT), in `switch/motor/smaa`.
- Tom Clay for the ReXGlue SDK, and the [Xenia](https://xenia.jp) project.
- fincs and devkitPro for deko3d, uam and devkitA64; switchbrew for libnx.

## License

GPL-3.0, see [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md), which keeps FH1-nx's additional terms. The Crew is a trademark
of Ubisoft Entertainment.

---

## Español

Port nativo de **The Crew (2014, Xbox 360)** a Nintendo Switch: el código del juego se convierte a C++ y se compila para
la consola, y lo que manda a la gráfica se dibuja con deko3d. Sin emulador y sin servidores.

**Aquí no hay archivos del juego, ni código convertido, ni un NRO listo** (el NRO lleva dentro el juego convertido). Hace
falta tu propia copia, una Switch con homebrew y compilarlo tú.

**Estado:** se juega, pero va lento. En consola: 12,6 FPS de media en portátil con los relojes normales y 15,6 con la CPU
a 1785 MHz; con la caché de shaders y el cuarto núcleo, 17,7 y 18,5. Quedan tirones cortos sin causa conocida, un fallo de
partes verdes del HUD con el mapa abierto (corregido en el PC, falta verlo en la consola) y, una vez, el menú de apagado de
la consola se congeló tras cerrar el juego. Solo se ha probado con una partida ya empezada.

**Última versión, comprobada en el PC y pendiente de la consola:** cerrar el mapa pasa de unos 9 s a unos 2,4; botones y
textos de Nintendo, sin la tienda ni Uplay en el menú principal, con el idioma y el nombre de la consola; y las funciones
que se usan al conducir van juntas dentro del programa, para que el procesador falle menos al buscarlas.

Los pasos para compilar están en [docs/BUILD.md](docs/BUILD.md). Está basado en
[FH1-nx](https://github.com/KazekiKitten/fh1-nx) (GPL-3.0), modificado para este juego; no es una versión oficial suya.
