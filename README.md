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
- Two later sessions: **18.5 FPS** (lowest 13.2) and **17.8 FPS** (lowest 13.9) on average, the second in the city.
- Then **19.8 FPS** on average while driving (575 s, 17 to 19 in the city) and **24.3 FPS** (326 s, 18 to 20 in the city).
- Then **25.8 FPS** (619 s): 30, the game's own limit, in the country and 21 to 26 in the city. CPU at 1785 MHz.
- **Latest session (24 December 2026, a new career, 29 minutes in one go): 27.8 FPS** on average, lowest 17.4. The first race
  runs at 21 to 24. First build made with GCC's profile and link-time optimisation; it closed cleanly.
- A shorter session on 25 December, in Detroit, a race and the zigzag: about 25 FPS on average, lowest 17.9. Seen there: whole
  cars in the opening scene, no shaking inside the car, a readable car board and no green dots.
- Latest session on 25 December: 26.1 FPS on average, the GPU at 36.5 ms per frame. The phone now opens without a freeze.
- No flicker when looking back, from the outside or the inside cameras, or with the nitro. The map opens and closes almost at
  once. Fast travel works well.
- Skills give their part, experience and money (below), and the part can be fitted. A story race with four cars and a helicopter
  was steady; its opening scene was slower, and some cars took a moment to show their bodies.
- Leaving the headquarters works: the crash in its help page (below) no longer happens.
- Threads that find a lock taken now look at it for 15 µs before sleeping: 17.9 FPS, against 14.8 when they sleep at once and
  16.3 with 5 µs (same drive, turns of 5 s).
- Nintendo buttons and texts, without the store, code and Uplay entries of the main menu; the language and the player's name
  are the console's.
- The CPU is the limit (about 315 % of the 400 % four cores give, with the main thread the longest); the GPU needs about 36 ms
  per frame and waits another 16.

Done and checked on the PC; on the console only where it says so:

- **DLC cars and missions that were already on the discs.** The Xbox store used to say what the player owned, and that store is gone. Off
  by default; nothing is downloaded and no game data is in this repository: it only works with what your own discs hold
  (`switch/app/src/paquetes.cpp`).
  - `thecrew_packs`: 47 packs, with 20 cars and 200 parts. The game's own gift notice hands them over at a car dealer; then they are in the
    phone, under the mobile garage. All 20 cars seen in the street, one by one.
  - `thecrew_misiones_dlc`: 16 faction missions on the map. All of them start, pay and go back to free driving, but they were won with a
    test shortcut: none has been raced to the end yet.
  - `thecrew_coches_extra = "2523014"`: a giant mining truck that is complete on the discs and was never sold. It comes with the packs.
  - Wild Run is not on the 360 discs (but see the next point).
- **Wild Run, from your own PC copy** ([docs/WILDRUN.md](docs/WILDRUN.md)). The 360 version never got it. The tools convert the vehicles, missions
  and map of a PC copy you own to the 360's formats: 105 vehicles (44 cars, 45 Monster, Drift and Drag versions and 16 motorbikes with their
  riders), 371 missions and the arenas, ramps and tracks that the expansion put on the map. Seen on the PC build, where
  all of them load and 28 missions have been tried; on a console, the bikes, the monster trucks and several cars. The game has no physics for
  two wheels, so the bikes run on those of a very narrow car, with their own lean, wheelies, slides and clutch.
- **A picture much closer to the PC version's**, compared with pairs of photos of the same car, place and time in The Crew Unlimited. New in
  the renderer: the PC's tone curve and colour of each hour, its automatic exposure (`motor/fh1_dk_exposicion.cpp`), and car paint (solid and metallic), glass, lamps
  and sky lit as it does (`shaders/pasos/luz_pc.py`, `tono_pc.py`). Wet streets reflect the buildings and the lights
  (`thecrew_lluvia_reflejo`). From your own PC copy: roads and pavements (`pc_calles.py`), about 700,000 more trees and bushes
  (`pc_arboles.py`) and the shine of trims and badges (`pc_cromados.py`). Not measured on a console yet; each part can be turned off.
- **Windscreen wipers and rain on the glass**, as on the PC: the 360 game has neither. The wipers come from the PC cars (`pc_limpia.py`,
  `limpia.cpp`), and the renderer clears the drops where they pass (`motor/fh1_dk_lluvia.cpp`). Not measured on a console yet.
- **A garage with its own tabs** for bikes, drift, monster and drag cars; before, all of them were under "stock" (`garaje.cpp`, `pc_hud.py`).
- **Options that are kept.** Offline, saving any option gave an error and nothing was stored, because they went to a server. Now they are written
  next to the save (`thecrew_opciones_en_archivo`). The title screen goes straight to the menu (`thecrew_portada_directa`).
- **Lighter dealers and workshops.** The game simulated the suspension of ten parked cars up to four times per frame. Once is enough: 37 ms of the main
  thread down to 17-23 on the PC (`thecrew_garaje_pasos`).
- **Faction missions pay without servers** (`thecrew_misiones_faccion`, on). Their result went to a server that no longer exists: no reward,
  no medal and no way back to free driving. One reached its normal ending, with test jumps to lose the police. The final screen of every mission now shows
  the money and the experience instead of zeros.
- **A mission intro that never ends: it was the test shortcuts, not the game.** The intro waits for the player's car to be placed, and two of
  the shortcuts used to test missions quickly could leave the car frozen, or waiting for a place that was not being loaded. Both were
  reproduced on the PC; no way to reach them in normal play is known. A safety net stays: after 90 s the mission goes on by itself (`thecrew_intro_max`).
- **The right stick bar and the player panel open without a freeze.** The bar built 20 cards for friends that cannot exist offline
  (254 to 282 ms in one frame on the PC, now 18 to 37), and the panel was built each time it opened (241 ms, now 16 at most). The panel
  is prepared while the save loads and hidden instead of destroyed (`thecrew_panel_listo`, `thecrew_tarjetas_amigos`,
  `switch/app/src/peliculas.cpp`). Its three tabs no longer repeat, and there is a picture where a loading circle used to be
  (`herramientas/foto_jugador.py` draws it).
- **An interior camera that stays put.** The game moves the head towards the wheel with the speed (10 cm at 70 km/h, 22 at 100). It
  now keeps one place between the two, and rises about 2 degrees under full throttle instead of 6 to 9 (`thecrew_interior_atras`,
  `thecrew_interior_abajo`, `thecrew_interior_velocidad`, `thecrew_interior_tirones`).
- **Traffic that sounded as if it were drifting.** The traffic AI taps the brake several times a second, and the volume of the brake
  squeal is the brake itself: a passing car was squealing in 65 % of the measurements. Now only real braking does (`thecrew_trafico_suave`,
  `switch/app/src/derrape.cpp`).
- **The phone opens without a freeze** (confirmed on the console). The game built the whole Flash movie of the phone each time (0.8 to
  1 s in one frame on the console) and destroyed it when it was put away. It is now built once, while the HUD loads, and hidden
  instead of destroyed (`thecrew_telefono_listo`). On the PC, from about 200 ms each time to 33 ms at most.
- **No Uplay.** The player panel (right stick click) had an entry that starts another program of the disc; without it the game
  crashed. It now does nothing, and the tabs that only make sense online are gone: awards, statistics and faction stay
  (`thecrew_sin_pestanas_online`).
- **The car board keeps its zoom** when you turn the page.
- **A built-in clock test**, to need less overclock: hold ZL + ZR + D-pad up for 2 s while driving. In three and a half minutes it
  takes turns with 10 combinations of CPU, GPU and memory clocks and writes the FPS of each one in `logs/medida.txt`. It needs
  sys-clk (`switch/app/src/relojes.cpp`). The first try took the whole console down (2011-0102): the clock service allows very few
  sessions and the program kept six open. It now opens one at a time. Not tried again on the console yet.
- **Another try at the frozen power menu** (below): on exit the program stops its other threads and asks the system to close it.
  This one can only be checked on the console.
- **Cars that lost parts, or everything but their lights** (whole on the console now). The game skips what is hidden by comparing each object with the depth
  of an earlier frame, which here arrives 2 or 3 frames late. A moving car was hidden by its own past position. Moving objects
  are now tested again where they were when that depth was made (`thecrew_oclusion_moviles`): in a new career, 198 of 429 hidden
  moving pieces were wrong.
- **Buildings that vanished for half a second.** Same cause with the camera in motion. A large object that was just seen must
  now stay hidden for 5 frames in a row before it is dropped (`thecrew_oclusion_espera`).
- **The interior camera no longer shakes**, needles included (confirmed on the console). It is a bug of the original game: 8274A440 swaps the whole and the
  fractional part of the position of every moving piece, so the GPU rounds it. Two instructions; also in the 360 patches.
- **Traffic lights that popped up close to the car from the inside.** The reduced draw distance no longer counts for anything
  closer than 150 m (`thecrew_distancia_cerca`).
- **A readable car collection.** The board of cars in the tuners is an object of the scene, with 8-pixel letters on the console. It
  now opens in the game's own close view; ZL still moves it away (`thecrew_pizarra_cerca`).
- **No online leaderboard on the results screen** (`thecrew_sin_clasificacion`), and no flicker of windows and doors in the view
  behind it.
- **Green dots on the signs of the skills.** The signs use the same shaders as the map, which had that problem, and now get the
  same treatment. Never reproduced on the PC; gone on the console.
- **Rewards for skills.** The server chose the car part, the experience and the money of each skill, so offline they gave nothing
  and showed an empty card, "level 99". The game still has what it needs: the disc says which part each medal gives, and the game
  works out the experience and money of the zone before it asks the server. They are now delivered: a gold medal in Ohio gave a
  level 4 brake disc, 55 to 82 XP and 220 to 330 Bucks, the player went up to level 2, and all of it was still there after loading the save. A
  part you already have is not given twice (`switch/app/src/piezas.cpp`). Seen on the console.
- **Rewards for missions.** They gave no part, because the mission's points were taken for its medal. The medal now comes from the
  game's own thresholds, in the 105 missions that have one: "Initiation" gives its level 2 ventilation part and the car goes from 11 to 12
  (seen on the console). Silver, gold and platinum also pay 5, 10 and 15 % more.
- **No empty crew panel.** The blue box on the left, always loading, listed a crew that cannot exist offline. It is hidden while
  driving (`thecrew_sin_panel_grupo`). In races it is the ranking, so it stays, without the picture that never loads and with the
  name in `thecrew_nombre`.
- **Flicker when looking back from the inside.** The game keeps the depth of past frames to skip hidden objects, and took the
  roof and the seats of its own car for part of the world. Points closer than 2.5 m now stay fixed to the screen.
- **Draw distance that follows the frame rate.** In the city the CPU is the limit and objects are what it spends its time on. While
  the game does not reach 30 FPS, the draw distance goes down little by little, and back up when there is time to spare
  (`thecrew_distancia_auto`, the lowest it may go). Same place in Detroit: 1,530 objects at full distance, 1,310 at 0.7 and 1,070 at
  0.5; what is missing are lampposts, small trees and a few buildings at the far end of the street.
- **The map no longer rebuilds the HUD.** It did in 4 of 5 closings on the console, 3 to 5 s each, because three pieces that load
  on demand were taken for missing ones. 3 of 3 closings keep it now.
- **Registers in variables.** Another pass over the generated code keeps the game's saved registers out of memory: 6.7 % fewer
  instructions in the functions the game spends most time in. The program is 8 % smaller.
- **Free camera.** The game ships the camera its makers used for photos and videos, and nothing ever creates it. While driving,
  click both sticks to turn it on and off: left stick flies, right stick looks, ZR and ZL go up and down, L and R zoom, the
  bottom button (B) goes faster, D-pad left and right change the time of day, up stops the time, down is slow motion, and the
  right button (A) leaves.
- **Flicker when looking back** (confirmed on the console for the outside cameras). To skip hidden objects the game compared the depth of one frame with the camera of another;
  after a quick turn, things on screen were dropped for a frame. 6 of 7 turns failed before, 0 of 24 now.
- **Looking back from the inside** zoomed in instead of turning (confirmed on the console).
- **A help window that could not be closed** after leaving the headquarters: it opened before its page had loaded.
- **Cheaper depth copies.** Copies took 12.7 of the GPU's 42 ms. Twice a frame the game draws its depth as colour, saves it
  and uses it as depth again: that is now one copy. Depth and stencil are also copied in one pass, as the colour of the same
  bytes, instead of one pass per stencil bit. That needs uncompressed depth, so with `crew_z_compara = 90` the renderer takes
  turns with both forms while driving, measures the GPU and keeps the better one.
- **Sharp HUD.** The HUD and the menus are drawn at 1280x720 on top of the enlarged picture, instead of being enlarged with it.
- **Texts that arrived late.** The renderer looked at the HUD's letter textures every 39 frames, almost 2 s on the console. It
  now looks every frame. This is what kept the HUD waiting after the map.
- **Green or black blocks in the videos.** The game decodes each video into two buffers that take turns and copies them later;
  at a low frame rate it wrote on the one still being copied. It now waits: 0 broken planes of 5,400, from 40 of 2,200.
- **A crash when leaving the headquarters.** On the console the memory had run out: the game's 48 threads had stacks of 16 MB
  each, and use less than 100 KB. They now have 1 MB. The PC showed another one in the same place, a race of the game itself: its
  traffic AI reads objects another thread has just deleted. Those are now skipped, and a read of memory that does not exist
  no longer ends the game.
- **Interior camera.** The game has one and never offers it; the camera button now goes through it (this one works on the console).
- **No co-op or versus entries** in the menus of missions and events, and the Uplay news panel no longer opens by itself when
  a save is loaded.
- **World files in memory.** The console had no room left for three of the files the map reads again every time it is closed
  (about 2,500 reads from the card). Room is now kept for them, out of what the thread stacks took.

- **A crash in the headquarters' help page.** On the console the last version closed twice, at the same instruction, when that
  page opened. The game turns each menu shape into triangles; a point left out of all of them keeps the colour number 0xFFFF,
  and the game looks that number up in the colour list without checking its size, 512 KB past the end. It is harmless while
  that memory is zero. Such points are now skipped (`switch/app/src/formas.cpp`). Confirmed on the console.
- **Bad reads by atomic instructions.** The guard that skips the game's reads of memory that does not exist could not skip the
  exclusive ones (`ldaxr` and `stlxr`). They now run on a scratch buffer. Only the instruction decoder has been tested.

Known problems:

- Short freezes: 102 frames of 0.1 s or more in a 10-minute session, a few of 0.5 s and one of 1.7 s. None compiled a
  shader on the spot (that was the earlier cause; a cache made on the PC with 29,664 shaders fixed it). The longest left are of
  about 1 s and come from the game's Flash menus: entering a tuner runs all their script in one frame (so did the phone, above).
- Closing the map during the prologue of a new career takes 3 to 3.5 s to bring the HUD back; later, 0.1 s.
- The awards and several statistics of the player panel stay at 0.
- In races the CPU is the limit: the GPU waits 14 to 17 ms per frame.
- Some parts of the HUD turned green while the map was open: the renderer reused vertices of an earlier frame. Fixed on the
  PC (22 green frames before, none after, in the same sequence); not confirmed on the console.
- After closing the game, or after the crash above, the console's power menu froze twice and the console had to be forced off.
  It happened again when started from the home menu icon, and not from hbmenu. The cause is not confirmed. On a normal exit the
  program now stops the sound, leaves the GPU idle, closes the screen and takes its threads off the system's core. The first session
  with that closed well; the next one froze the menu again.
- Once, on the PC, the sound engine asked for a thread with a corrupt stack size. There is a guard for it; the cause is
  unknown.

It starts a new career by itself, or goes on with a save made with the
[offline patches](https://github.com/nicogcf2007/thecrew-offline-360) in Xenia or with the
[PC version](https://github.com/nicogcf2007/thecrew-recomp).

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
| `herramientas/` | Disc and executable tools; `pc_*.py`, the Wild Run converter |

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
a 1785 MHz; en la última prueba (24 de diciembre de 2026, partida nueva, 29 minutos seguidos), **27,8 de media**: 30 en el campo,
que es el tope del juego, y de 21 a 24 en la primera carrera. Las habilidades dan su pieza, su experiencia y su dinero, el mapa se abre y se cierra casi al instante y no parpadea
nada al mirar atrás. Botones y textos de Nintendo. Quedan tirones
cortos: el más claro, al entrar en los talleres.

**Coches y misiones de DLC que ya venían en los discos, comprobado solo en el PC:** 20 coches y 200 piezas (`thecrew_packs`; se recogen en un
concesionario y se eligen en el teléfono, en «Garaje móvil»), 16 misiones de facción (`thecrew_misiones_dlc`; empiezan y dan su premio, pero
ninguna se ha corrido entera todavía) y un camión minero gigante que nunca se vendió (`thecrew_coches_extra = "2523014"`). Viene apagado, no
se descarga nada y aquí no hay archivos del juego: solo funciona con lo que traen tus discos. Wild Run no está en los de 360. Además, las
misiones de facción dan su premio sin servidores.

**Wild Run, sacado de tu copia de PC** ([docs/WILDRUN.md](docs/WILDRUN.md)): la versión de 360 nunca lo tuvo. Son 105 vehículos (44 coches, 45
versiones Monster, Drift y Drag y 16 motos con su piloto), 371 misiones y las arenas, rampas y pistas que la expansión puso en el mapa.
Comprobado en el PC, donde cargan todos y se han probado 28 misiones; en la consola, las motos, los Monster y varios coches. Las motos van
sobre la física de un coche muy estrecho, con su propia inclinación, caballitos, derrapes y embrague.

**Lo último, comprobado solo en el PC:** la imagen se parece mucho más a la de PC (comparada con parejas de fotos del mismo coche, sitio y hora): color y
exposición, pintura (lisa y metalizada), cristales, faros y cielo; el suelo mojado refleja la calle; y, sacados de tu copia de PC, el asfalto y las aceras, unos 700.000
árboles y arbustos más y el brillo de molduras y escudos. Falta medirlo en la consola.

**También comprobado solo en el PC:** limpiaparabrisas y gotas en el cristal cuando llueve, sacados de los coches de PC (la 360 no tiene ni lo uno
ni lo otro); el garaje móvil, con pestañas para motos, derrape, monstruo y trucados; las opciones, que sin conexión daban error y no se guardaban, van a un
archivo junto a la partida; la portada va derecha al menú; y el concesionario y los talleres van más sueltos, porque el juego simulaba
las suspensiones de los coches aparcados hasta cuatro veces por cuadro.

**Un poco antes, comprobado solo en el PC:** la barra y el panel del stick derecho se abren y se cierran sin tirones, con sus tres pestañas
sin repetir y una foto donde antes solo había un círculo de carga; la primera persona se queda quieta a cualquier velocidad y sube mucho
menos al acelerar; los coches de la calle ya no chirrían como si derraparan (la IA frena a toquecitos y cada uno sonaba), y la prueba de
relojes (ZL + ZR + cruceta arriba 2 s), que la primera vez colgó la consola entera, ya no abre conexiones de más.

**Antes:** el teléfono se abre sin el segundo de parón (confirmado en la consola); el panel del jugador, sin Uplay, que cerraba el
juego, ni lo que solo servía en línea; la pizarra de coches conserva el zoom al pasar de página, y otro intento con el menú de apagado, que
a veces se queda trabado al cerrar.

**Antes de eso, visto casi todo en la consola:** los coches ya no pierden piezas ni se quedan en las luces (se tapaban con su propia posición de
hace unos cuadros); los edificios no desaparecen medio segundo; la vista interior ya no tiembla (es un fallo del juego original, arreglado
también en los parches de la 360) y los semáforos no salen de golpe; la pizarra de coches de los talleres se abre acercada, para poder
leerla; fuera los puntos verdes de las habilidades y la clasificación en línea de la pantalla final.

**Y antes, visto en la consola:** las misiones ya dan su pieza (se tomaban los puntos por la medalla), y la plata, el oro y el
platino pagan más; fuera el recuadro azul del grupo, siempre cargando; cierre más ordenado, por lo del menú de apagado, y una compilación
optimizada con las medidas tomadas en la consola.

**Antes, visto en la consola:** premios de las habilidades (antes salía una tarjeta vacía de «nivel 99»); sin parpadeo al mirar atrás
desde dentro del coche; la distancia de dibujo se acerca sola cuando el juego no llega a 30; el mapa ya no rehace el HUD al cerrarse, y un
6,7 % menos de instrucciones en lo que más se usa.

**Antes:** visto en la consola, sin parpadeo al mirar atrás en las cámaras de fuera ni con el nitro, mirar atrás desde dentro del coche, salir
de la guarida sin que se cierre, y esperar 15 µs a los candados (de 14,8 a 17,9 FPS). Solo en el PC: cámara libre (los dos sticks a la vez,
conduciendo), la ventana de ayuda que no se cerraba y copias de profundidad más baratas.

**Y antes:** HUD y textos nítidos, a 1280x720; el HUD ya no tarda en
volver tras el mapa por las letras; vídeos sin bloques verdes ni negros; corregidas dos caídas al salir de la guarida; cámara
interior con el botón de cambiar de cámara; menús de eventos sin cooperativo ni jugador contra jugador; el panel de Uplay ya no
se abre solo al cargar la partida; y los archivos del mundo que el mapa relee al cerrarse, en memoria.

Los pasos para compilar están en [docs/BUILD.md](docs/BUILD.md). Está basado en
[FH1-nx](https://github.com/KazekiKitten/fh1-nx) (GPL-3.0), modificado para este juego; no es una versión oficial suya.
