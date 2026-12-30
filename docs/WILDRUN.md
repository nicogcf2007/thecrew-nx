# Wild Run cars and missions from your PC copy

*[Español más abajo](#español)*

The Xbox 360 game never got the Wild Run cars. The PC game did, and both use the same engine. These tools read a PC copy of The Crew that
**you own**, convert the cars and write them into the data of your own 360 copy.

**There are no game files here and none are downloaded.** You need your 360 discs, already installed (see [BUILD.md](BUILD.md)), and your
own PC files, version with Wild Run. Do not share what comes out: it is made of the game's files.

## What works

Everything below has been seen on the PC build. On a console, the motorbikes, the monster trucks, drift cars and several of the new cars have been driven;
the rest has not been tried there yet.

| | |
|---|---|
| **105 vehicles** | 44 cars the 360 does not have, 45 Monster, Drift and Drag versions and 16 motorbikes. All of them load and drive |
| **16 motorbikes** | With their riders and all the cameras |
| **371 missions** | Converted. 28 have been tried, at least one of each kind: time trials, stunts, drift, drag, speed traps, races and the four monster truck arenas. They start, finish and pay, most of them won with a test shortcut and not raced to the end. The police ones of Calling All Units have no starting point on the map, and two have no script in the 360's vocabulary |
| **The map** | The arenas, ramps, tracks and scenery that Wild Run added: 1,512 map sectors |

What to expect:

- **Specs.** The 360 has no Monster, Drift and Drag specs. Each one comes as a separate car, with its own name.
- **Drift and air points.** The 360 does not count them. `retos.cpp` does, and it also handles the tokens of the arenas.
- **Motorbikes** run on the physics of a very narrow car with two of its four wheels invisible. `moto.cpp`, `manejo.cpp` and `piloto.cpp` add the
  lean, the wheelies, the slides, the clutch of a bike and a rider that moves. Their sounds are the PC ones.
- **Monster trucks**: the 360 has no collision for a tyre that sticks out of the body, so `gomas.inc` adds it. **Drift**: `drift.inc` adds the PC's
  steering aid for these cars, and `pc_humo.py` more tyre smoke (halfway to PC, which would be too much for the console).
- **Windscreen wipers** do not exist in the 360 game. `pc_limpia.py` takes them from the PC cars (173 bodies) and the renderer moves them when it
  rains, wiping the drops off the glass.
- **Some script blocks do not exist on the 360** and were replaced by the closest ones (`pc_guiones.py`), so a few missions may play a little
  differently. The Summit is online and is not here.
- Most of the new graphics are code, not data: rain, wet roads that reflect the street, the exposure and the colour of each hour are written again in
  `switch/motor`, and the light of cars, glass and sky in `switch/shaders/pasos/luz_pc.py`. Close to the PC, but not the same.
- Roads, trees and trims do come from your PC copy (steps 8 to 10). Buildings stay as they are on the 360.

## Steps

From the root of the repository, with Python 3.11+ and `numpy`. The whole run takes about half an hour, and 10 GB of disk.

1. Copy these files of your PC game to `pc-origen/The Crew (Worldwide)/data_win32/`, `.fat` and `.dat` of each: everything except voices, videos and
   music. The map also needs the `zone_*` files **from before Wild Run**, to know what the expansion added (`pc_base.py` keeps only the part that
   matters). Without them, leave out `--mapa` and `pc_junta.py`.
2. Unpack the two databases (`fat.exe` is built in BUILD.md, step 5):

   ```sh
   D=switch/consola/thecrew/datos/0000000000000000/555308CB/00000002
   P="pc-origen/The Crew (Worldwide)/data_win32"
   mkdir -p juego/ext/global_db pc-origen/ext/global_db_patch
   herramientas/fat.exe $D/555308CB00000000/data_xenon/global_db.fat $D/555308CB00000000/data_xenon/global_db.dat juego/ext/global_db
   herramientas/fat.exe "$P/global_db_patch.fat" "$P/global_db_patch.dat" pc-origen/ext/global_db_patch
   ```

3. Learn how the 360 writes each field, from the records it stores twice (20 s), and the block names it knows:

   ```sh
   python -X utf8 herramientas/pc_fichas.py --aprende
   python -X utf8 herramientas/clases.py
   ```

4. Vehicles. Writes the database, the texts, the models and `coches.txt`, the list of models and kits:

   ```sh
   python -X utf8 herramientas/pc_todo.py $D/555308CB00000000/data_xenon salida/coches
   ```

5. Missions and map. `BASE` is a copy of the content folder (`00000002`, hard links are enough) with the database of step 4 in it:

   ```sh
   python -X utf8 herramientas/pc_misiones.py BASE salida/misiones --todas --mapa
   python -X utf8 herramientas/pc_junta.py BASE salida/misiones salida/final
   ```

6. Finish the database. Each of these reads `ORIGIN/global_db.fat` and writes `TARGET/global_db.fat`, in this order: `pc_biblios.py` (missing libraries),
   `pc_monster.py`, `pc_duenos.py`, `pc_garaje.py`, `pc_herencia.py` (what a record inherits), `pc_aero.py`, `pc_graficos_ambiente.py` (light and sky),
   `pc_pintura.py` (only once: colours, and the solid paint the console does not have), `pc_choques.py` (dents) and `pc_humo.py` (smoke). Then `pc_limpia.py BASE.fat limpia.bin`, which goes in the `datos`
   folder, next to `0000000000000000`. The first lines of each tool say how to call it.

7. Add the models to a **new** `vehicles.fat`:

   ```sh
   python -X utf8 herramientas/fat_cambia.py $D/555308CB00000003/data_xenon/vehicles.fat salida/vehicles.fat salida/coches/vehiculos --anade
   ```

8. How much trims, badges, grilles and exhausts shine, for the cars of both versions:

   ```sh
   python -X utf8 herramientas/pc_cromados.py salida/vehicles.fat salida/cromados/vehicles.fat
   ```

9. Roads and pavements. The file goes next to the program, with `texturas_pc.bin`:

   ```sh
   python -X utf8 herramientas/pc_calles.py salida/texturas_calles.bin
   ```

10. Trees and bushes near the roads. `BASE` is the content folder with the map of step 5; it writes 4 GB of zone packages:

   ```sh
   python -X utf8 herramientas/pc_arboles.py BASE salida/arboles --lejos 50 --tope 200
   ```

11. On the card, replace what is in `salida/final`, `salida/arboles` and `vehicles.*`. **Keep the originals and a copy of your save**: a save that has one of these
   cars has not been tried with the old data.
12. In `thecrew.toml`, turn on `thecrew_packs` and `thecrew_misiones_dlc`, and put the second column of `coches.txt` in
   `thecrew_coches_extra = "7937ef7,78ff0e5,..."`. They are handed over while you drive; then they are in the phone, under the mobile garage, which has its
   own tabs for bikes, drift, monster and drag.

## What the tools do

- `pc_a_360.py`, `pc_malla.py`, `pc_pieles.py`, `pc_trozos.py`: `.xbg` models. Same sections in both versions, other byte order; the
  360 has a list of bones per group.
- `pc_havok.py`: `.hkx` collisions, from 64-bit little-endian to 32-bit big-endian.
- `pc_texturas.py`: DDS to the 360's tiled textures, at a quarter of the size. `pc_materiales.py`: drops the parameters the 360 does not know.
- `fcb.py`, `r2up.py`: the two formats of the database. The 360 keeps every record in both, which is how `pc_fichas.py` learns to
  translate. 4x4 matrices are stored transposed between the two.
- `pc_tablas.py`, `pc_monta.py`, `pc_textos.py`: tables of cars and parts, part lists, the lists of models and makers (a car that is not in
  them shows another car's name in the garage) and the names in 12 languages.
- `pc_moto.py`, `pc_rigido.py`, `pc_piloto.py`: the bike, on the parts of a Nissan 240Z, and its rider: the PC mesh posed with its skeleton
  and frozen, because the 360's character shaders do not draw a mesh without bones.
- `pc_misiones.py`, `pc_guiones.py`: the place of a mission on the map, its script, route, rivals and objects; and the script blocks the 360
  does not have, rewritten with the ones it has.
- `pc_mapa.py`, `pc_sectores.py`, `pc_junta.py`: the map. The PC map with and without Wild Run are compared piece by piece, and the difference goes
  into the 360's sectors, which have fewer trees. A piece may use a material that the 360 only opens in another region: those are copied where
  they are always found, because with one missing the mission never finishes loading.
- `choques.py`: how far each body dents. In some cars of the 360 game (the C63 AMG, for one) it is a few centimetres and a crash barely shows;
  this stretches them to what most cars have. `pc_monta.py` applies it.

---

## Español

La versión de Xbox 360 nunca recibió Wild Run; la de PC sí, y las dos usan el mismo motor. Estas herramientas leen **tu copia** de PC,
convierten los vehículos, las misiones y el mapa y los meten en los datos de tu copia de 360. Aquí no hay archivos del juego y no se descarga
nada. No compartas lo que sale: está hecho con archivos del juego.

Todo se ha visto en la versión de PC. En la consola se han conducido las motos, los Monster, coches de Drift y varios de los nuevos; lo demás está sin probar allí.

- **105 vehículos:** 44 coches que la 360 no tiene, 45 versiones Monster, Drift y Drag y 16 motos. Cargan y se conducen todos.
- **371 misiones** convertidas. Probadas 28, al menos una de cada clase: contrarreloj, acrobacias, derrapes, aceleración, radares, carreras y las cuatro arenas de monster truck. Empiezan, acaban y pagan; casi todas ganadas con un atajo de pruebas, sin correrlas enteras. Las de policía de Calling All Units no tienen salida en el mapa.
- **El mapa:** las arenas, rampas, pistas y decorados que añadió Wild Run (1.512 sectores).
- Las motos van sobre la física de un coche muy estrecho con dos ruedas invisibles; el programa añade la inclinación, los caballitos, los derrapes y un piloto que se mueve.
- Limpiaparabrisas (la 360 no los tiene) sacados de los coches de PC, que quitan las gotas del cristal; más humo al derrapar; y ruedas de Monster que chocan.
- Las preparaciones Monster, Drift y Drag no existen en la 360: cada una entra como un coche aparte.
- Los gráficos nuevos son código, no datos: la lluvia, el suelo mojado y el color de cada hora están escritos de nuevo, parecidos a los de PC pero no iguales. El Summit era en línea y tampoco está.

Los pasos son los de arriba. Guarda los archivos originales y una copia de tu partida antes de cambiar nada en la tarjeta.
