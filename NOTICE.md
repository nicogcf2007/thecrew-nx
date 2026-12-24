# Notice

thecrew-nx: a Nintendo Switch port of The Crew (Xbox 360), built from the player's own copy of the game.

Copyright (C) 2026 nicogcf2007 and the thecrew-nx contributors, for the parts written here.

This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License
as published by the Free Software Foundation, version 3 (see [LICENSE](LICENSE)). It is distributed in the hope that it
will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE.

**Based on FH1-nx (https://github.com/KazekiKitten/fh1-nx), licensed under the GNU GPL v3.** This is a modified version,
started on 2026-12-23. It is not an official FH1-nx release.

## What comes from FH1-nx

- `switch/motor/` (except `lsfg-deko3d/` and `smaa/`): FH1-nx's `src/renderer` and its deko3d graphics system. The modified
  files are `fh1_dk_cache_dksh`, `fh1_dk_compilador.cpp`, `fh1_dk_destinos.cpp`, `fh1_dk_dibujos.cpp`,
  `fh1_dk_entrada.cpp`, `fh1_dk_geometria`, `fh1_dk_nucleo.h`, `fh1_dk_presentador.cpp`, `fh1_dk_render.h`,
  `fh1_dk_ritmo.h`, `fh1_dk_smaa.cpp`, `fh1_dk_texturas.cpp`, `fh1_nativo_destinos.h`, `fh1_nativo_peticion.h`,
  `fh1_nativo_xenos.h`, `fh1_shader_library.cpp`, `fh1_dk_graphics`, `fh1_dk_apoyo.cpp`.
- `switch/fotograma/`: `tools/switch/replay`, with changes.
- `switch/herramientas/pasadas/` and `loop_barriers.py`, `pch_cold_traps.py`, `pch_no_volatile.py`,
  `tail_calls_plain.py`: FH1-nx's `tools/`. Modified: `loop_locals.py`, `leaf_dead_stores.py`. Written here:
  `comprueba_locales.py`, `instancias.py`, `espera_cuadro.py`, `carga_celdas.py`.
- `sdk/shader-tools.patch` changes its shader tools, and the submodule `referencia/fh1-nx` is the original.

FH1-nx's own notice, kept as it asks, with the additional terms that apply to its material:

> FH1-nx — a native Nintendo Switch port of Forza Horizon, built from the player's own copy of the game.
>
> Copyright (C) 2026 KazekiKitten and the FH1-nx contributors.
>
> FH1-nx is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as
> published by the Free Software Foundation, version 3 (see LICENSE), with the additional terms below. It is distributed
> in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
> FITNESS FOR A PARTICULAR PURPOSE.
>
> Parts that come from other projects keep their own licenses and notices: Pinyon Shift's code in `app/pinyon/` (BSD
> 3-Clause), the vendored code in `thirdparty/` (XenosRecomp: MIT; uam: fincs's license, its `mesa-imported/` folder:
> Mesa's), and the code derived from nfsmw-nx (GPL-3.0). See the credits in README.md.
>
> ### Additional terms (GNU GPL version 3, section 7)
>
> These terms apply to the material the FH1-nx authors added to the work (everything not marked as coming from another
> project), as section 7 of the GPL allows:
>
> 1. **Notices (section 7(b)).** You must keep this file, the copyright notices and the author attributions of FH1-nx
>    (this file, README.md's credits and the notices in the source files) in every copy and every modified version you
>    convey, in source and in object form. A program shown to users (an NRO, an NSP, a forwarder, a package of any kind)
>    must keep, where its documentation, release notes or download page can show it, the line "Based on FH1-nx
>    (https://github.com/KazekiKitten/fh1-nx), licensed under the GNU GPL v3".
> 2. **Origin (section 7(c)).** You must not misrepresent the origin of FH1-nx: a modified version must be marked as
>    modified, in a way a user can see, and must not be presented as an official FH1-nx release. Official releases are
>    only the ones published at https://github.com/KazekiKitten/fh1-nx/releases and through
>    https://kazekikitten.github.io/fh1-nx-installer/.
> 3. **Names (section 7(e)).** This license does not grant any right to use the name "FH1-nx", its logo or the names of its
>    authors to name, brand, advertise or endorse any product, package or distribution. See TRADEMARK.md.

The complete file, with its other sections, and `TRADEMARK.md` are in
[FH1-nx's repository](https://github.com/KazekiKitten/fh1-nx) and in the submodule.

## Other parts

| Part | License |
|---|---|
| `switch/motor/lsfg-deko3d/` | GPL-3.0, PalindromicBreadLoaf (its own `LICENSE` and notices) |
| `switch/motor/smaa/` | MIT, Jimenez, Echevarria, Masia, Navarro and Gutierrez |
| `switch/pc-dk/compat/deko3d.h` | zlib, fincs |
| `switch/pc-dk/compat/glext.h` | MIT, The Khronos Group |
| `sdk/shiftglue-sdk.patch` | BSD 3-Clause, like the SDK it changes (Tom Clay, Xenia and others). `gapfill_scan.h` comes from itsv1eds/watchdogs-nx; the headers in `include/rex/ppc` from renut_nx_ultimate_base (GPL-3.0) |
| `sdk/ffmpeg.patch` | LGPL-2.1, like FFmpeg, from renut_nx_ultimate_base |

## What is not here

No file of the game, no code translated from it, no shader made from its shaders and no program that contains them. The
Crew is a trademark of Ubisoft Entertainment. This project is not affiliated with Ubisoft, Microsoft or Nintendo.
