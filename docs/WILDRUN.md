# Wild Run cars from your PC copy

*[Español más abajo](#español)*

The Xbox 360 game never got the Wild Run cars. The PC game did, and both use the same engine. These tools read a PC copy of The Crew that
**you own**, convert the cars and write them into the data of your own 360 copy.

**There are no game files here and none are downloaded.** You need your 360 discs, already installed (see [BUILD.md](BUILD.md)), and your
own PC files, version with Wild Run. Do not share what comes out: it is made of the game's files.

## What works

| | Seen |
|---|---|
| Mazda RX7, Nissan 240Z | Driven on the PC build |
| Corvette C7, Eldorado 57, Mini Countryman, Mercedes 300 SLR and SLR 722, Ruf RT 35, Aston Martin Vanquish, BMW X6 M, Lotus Exige S and Evora GTE | Converted and accepted by the game, which hands them over. Not looked at one by one yet |
| Ducati Monster 1200 S | Driven on the PC build, all cameras |

None of it has been seen on a console yet.

The motorbike is an experiment. The 360 game has no code for two wheels, so the bike runs on the physics of a very narrow car with two of
its four wheels invisible. It accelerates, turns and brakes, but it does not lean, it has no rider, and its power and sound are a car's.
Weather, other Wild Run events and the new graphics are code, not data, and are out of reach.

## Steps

From the root of the repository, with Python 3.11+ and `numpy`:

1. Copy these files of your PC game to `pc-origen/The Crew (Worldwide)/data_win32/`, `.fat` and `.dat` of each: `vehicles*`, `global*`,
   `gui_patch*` and `pc_ww/localization*`.
2. Unpack the two databases (`fat.exe` is built in BUILD.md, step 5):

   ```sh
   D=switch/consola/thecrew/datos/0000000000000000/555308CB/00000002/555308CB00000000/data_xenon
   P="pc-origen/The Crew (Worldwide)/data_win32"
   mkdir -p juego/ext/global_db pc-origen/ext/global_db_patch
   herramientas/fat.exe $D/global_db.fat $D/global_db.dat juego/ext/global_db
   herramientas/fat.exe "$P/global_db_patch.fat" "$P/global_db_patch.dat" pc-origen/ext/global_db_patch
   ```

3. Learn how the 360 writes each field, from the records it stores twice (20 s):

   ```sh
   python -X utf8 herramientas/pc_fichas.py --aprende
   ```

4. Convert the models, textures, materials and collisions of the cars you want (about 10 s each):

   ```sh
   python -X utf8 herramientas/pc_coche.py 'mazda\rx7' 'nissan\240z' salida/coches
   ```

5. Write the database, with the bike and those cars (`maker\car:MODEL:KIT+KIT`, the numbers in hexadecimal). Without the bike, use
   `pc_monta.py` with the same arguments:

   ```sh
   python -X utf8 herramientas/pc_moto.py $D salida/db 'mazda\rx7:78ff059:78ff0e5' 'nissan\240z:79036a1:7911238+7911239+792677d'
   ```

6. Add the files to a **new** `vehicles.fat`:

   ```sh
   V=switch/consola/thecrew/datos/0000000000000000/555308CB/00000002/555308CB00000003/data_xenon
   python -X utf8 herramientas/fat_cambia.py $V/vehicles.fat salida/vehicles.fat salida/coches salida/db/vehiculos --anade
   ```

7. On the card, replace `global_db.*`, `X360_WW/localization.*` and `vehicles.*` with the new ones. **Keep the originals and a copy of
   your save**: a save that has one of these cars has not been tried with the old data.
8. In `thecrew.toml`, turn on `thecrew_packs` and list the kits: `thecrew_coches_extra = "7937ef7,78ff0e5"`. The game hands them over at a
   car dealer; then they are in the phone, under the mobile garage.

The numbers used here:

| Car | Model | Kits |
|---|---|---|
| `mazda\rx7` | 78ff059 | 78ff0e5 |
| `chevrolet\c7` | 79033a7 | 7903421 |
| `cadillac\eldorado_57` | 7902ae4 | 7902ce2 |
| `nissan\240z` | 79036a1 | 7911238, 7911239, 792677d |
| `mini\countryman` | 7926525 | 7926572, 7926573, 7934e04, 7926708, 7934e07 |
| `mercedes\300slr` | 791102b | 791123c, 7934d94, 792c1bd |
| `mercedes\slr722` | 7927764 | 7938e5d, 7938e68 |
| `ruf\rt35` | 7903a3c | 7938f8f, 7938f8d, 793aeff |
| `aston-martin\vanquish` | 7926653 | 7938827, 7938828 |
| `bmw\x6m` | 7926061 | 79390e7, 79390e5 |
| `lotus\exige_s` | 79036a2 | 7939043, 7939041 |
| `lotus\evora_gte` | 7903a3d | 793903c, 793903e |
| Ducati Monster 1200 S (`pc_moto.py`) | 7937fef | 7937ef7 |

## What the tools do

- `pc_a_360.py`, `pc_malla.py`, `pc_pieles.py`, `pc_trozos.py`: `.xbg` models. Same sections in both versions, other byte order; the
  360 has a list of bones per group.
- `pc_havok.py`: `.hkx` collisions, from 64-bit little-endian to 32-bit big-endian.
- `pc_texturas.py`: DDS to the 360's tiled textures, at a quarter of the size. `pc_materiales.py`: drops the parameters the 360 does not know.
- `fcb.py`, `r2up.py`: the two formats of the database. The 360 keeps every record in both, which is how `pc_fichas.py` learns to
  translate. 4x4 matrices are stored transposed between the two.
- `pc_tablas.py`, `pc_monta.py`, `pc_textos.py`: tables of cars and parts, part lists, the lists of models and makers (a car that is not in
  them shows another car's name in the garage) and the names in 12 languages.
- `pc_moto.py`, `pc_rigido.py`: the bike, on the parts of a Nissan 240Z.

---

## Español

La versión de Xbox 360 nunca recibió los coches de Wild Run; la de PC sí, y las dos usan el mismo motor. Estas herramientas leen **tu copia**
de PC, convierten los coches y los meten en los datos de tu copia de 360. Aquí no hay archivos del juego y no se descarga nada. No
compartas lo que sale: está hecho con archivos del juego.

Vistos conduciendo en el PC: Mazda RX7, Nissan 240Z y la moto Ducati Monster 1200 S. Los otros diez están convertidos y el juego los entrega,
pero no se han mirado uno a uno. En la consola todavía no se ha visto nada.

La moto es un experimento: el juego de 360 no sabe de dos ruedas, así que va sobre la física de un coche muy estrecho con dos ruedas
invisibles. Acelera, gira y frena, pero no se inclina, no lleva piloto y suena como un coche.

Los pasos son los de arriba. Guarda los archivos originales y una copia de tu partida antes de cambiar nada en la tarjeta.
