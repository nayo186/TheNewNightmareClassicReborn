# Errores arreglados

Qué pasó y cómo se resolvió en cada arreglo.

## Colores cambiados en los fondos (2026-11-22)

- **Qué pasaba:** en el visor y en los PNG exportados, el rojo y el azul salían cambiados de sitio: hojas azules en el fondo iluminado y tono amarillento en el fondo a oscuras.
- **Por qué:** la paleta de los `LMVR` guarda cada color como azul, verde, rojo y un byte que no se usa (BGRA), y se leía como si fuera rojo, verde, azul (RGBA).
- **Arreglo:** leer la paleta en orden BGRA en `src/core/viewPicture.cpp` y en `tools/aitd4data.py`, y volver a exportar los PNG. Corregido también en `docs/FORMATOS.md`.
- **Cómo se comprobó:** nivel 1, cámara 1 (invernadero). Ahora el fondo a oscuras se ve azulado, como luz de luna, y el iluminado se ve cálido, con hojas verdes, como en el juego.

## Triángulos sueltos en la escena de la cámara (2026-11-22)

- **Qué pasaba:** al dibujar la malla de la escena (`G3DB`) aparecían triángulos grandes donde no tocaba. La columna de prueba se veía a través de las hojas en forma de triángulos, y `tools/drawViewMeshes.py` dibujaba contornos raros.
- **Por qué:** cada "polígono" de la escena se leía como un polígono convexo y se cortaba en abanico desde su primer punto. En realidad es una **tira de triángulos** (cada punto forma un triángulo con los dos anteriores).
- **Arreglo:** cortar las tiras como tiras en `sceneTriangles` (`src/core/viewScene.cpp`) y en `strip_triangles` (`tools/aitd4data.py`, que ahora usa `drawViewMeshes.py`). Corregido también en `docs/FORMATOS.md`.
- **Cómo se comprobó:** como tira, casi todas tienen sus triángulos del mismo lado (451 de 451 en el nivel 1, cámara 1); como abanico, solo 15. En el visor, el primer plano resaltado (F) ya no tiene huecos en triángulo y la columna se esconde bien detrás de las plantas.

## Cortes en forma de cuadrado en el primer plano (2026-11-22)

- **Qué pasaba:** en el nivel 144, cámara 1 (la avioneta), el primer plano (hierba, arbustos, valla) se veía cortado por líneas rectas, como cuadrados.
- **Por qué:** el color del primer plano se sacaba de las piezas de la hoja D, que están pegadas unas a otras. Al ampliar la imagen, la tarjeta suaviza mezclando cada píxel con sus vecinos, y en el borde de una pieza esos vecinos son de otra pieza. Con cientos de piezas pequeñas, los bordes se notan. En el nivel 1 casi no se veía porque sus piezas son pocas y grandes.
- **Arreglo:** el primer plano toma el color del fondo en el mismo punto de la pantalla (es el mismo color, sin cortes posibles). De la hoja solo usa la máscara (bit 0x80), leída píxel a píxel y sin suavizar (`foregroundMask` en `src/core/viewScene.cpp`, `foreground_ps.sc`). Sobraba la copia iluminada de la hoja que arma el juego, y se quitó.
- **Cómo se comprobó:** capturas del visor con `--level 144 --camera 1`. Las líneas ya no están, y la columna de prueba sigue escondiéndose detrás de la valla y los arbustos. El nivel 1 sigue igual.

## La linterna oscurecía partes del nivel 144 (2026-11-22)

- **Qué pasaba:** en el nivel 144, cámara 1 (la avioneta), al alumbrar la loma de hierba de abajo se oscurecía en vez de aclararse. La avioneta sí se iluminaba bien.
- **Por qué:** los colores se leían bien; es cosa de los datos. En esa escena la imagen "a oscuras" tiene luz de luna, y la "iluminada" parece tener solo la luz de la linterna. En el 14% de sus píxeles (24% en la cámara 2) la iluminada es más oscura: la hierba, el cielo bajo la avioneta, los arbustos y el agua. En el nivel 1 solo pasa en el 2%. La linterna del visor cambiaba una imagen por la otra, así que restaba la luna.
- **Arreglo (provisional):** donde alumbra la linterna, cada píxel toma el más claro de los dos (`flashlightColour` en `src/platform/shaders/flashlight.sh`). La luz ya nunca oscurece. Falta la fórmula real del juego, y ver la luz completa (luna y demás luces) cuando el motor esté más avanzado.
- **Cómo se comprobó:** captura del visor con `--level 144 --camera 1` y la linterna sobre la hierba: ya no se oscurece.

## Los scripts de Ghidra no estaban en Git (2026-11-23)

- **Qué pasaba:** `tools/ghidra/` (`run.ps1`, `DecompileByString.java`, `CountFunctions.java`) nunca entró en los commits.
- **Por qué:** la línea `ghidra/` de `.gitignore`, pensada para el proyecto de Ghidra de la raíz, también ocultaba `tools/ghidra/`.
- **Arreglo:** `/ghidra/` (solo la carpeta de la raíz).
- **Cómo se comprobó:** `git check-ignore` ya no los marca y aparecen como archivos nuevos.

## La media vuelta movía el cuerpo dentro del modelo (2026-11-23)

- **Qué pasaba:** en el visor, la animación de media vuelta (116) giraba y retrocedía el cuerpo entero dentro del modelo; si además se movía al personaje con esa animación, el giro se contaba dos veces.
- **Por qué:** al armar la pose se usaban todas las pistas, también las del hueso 0 (la raíz). El juego se las salta (`FUN_004279c0`, `if (bone != 0)`): esas pistas no son parte de la pose, sino el movimiento del personaje entero, que `FUN_004285a0` lee aparte.
- **Arreglo:** `poseSkeleton` (`src/core/skeletonModel.cpp`) y `pose_skeleton` (`tools/aitd4data.py`) dejan fuera el hueso 0; su movimiento se lee con `rootMotion` y lo aplica el cerebro del personaje (`src/core/characterBrain.cpp`).
- **Cómo se comprobó:** en el visor, con dos toques de ↓, Carnby da la media vuelta y queda mirando al lado contrario (180°, no 360°), sin deslizarse dentro de su sitio.

## La mano derecha vacía, abierta y rígida (2026-11-23)

- **Qué pasaba:** sin arma, la mano derecha (sobre todo la de Aline, que va sin abrigo) se veía abierta en horizontal, con los dedos rígidos, quieta, corriendo o andando.
- **Por qué:** para la mano vacía hay dos modelos en `weapon\<personaje>\`: `righthand` (la mano abierta, para algún gesto) y `righthd` (la que cuelga, la que lleva la tabla de acciones de "sin arma"). El visor ponía la primera.
- **Arreglo:** la mano vacía por defecto es `righthd` (`loadCharacter` en `src/app/main.cpp`); `righthand` sigue en la lista de G.
- **Cómo se comprobó:** capturas de Aline en el nivel 144 con las dos manos: con `righthd` la mano cuelga natural.

## No se oía nada (2026-11-23)

- **Qué pasaba:** con el sonido hecho, no se oía nada por los altavoces.
- **Por qué:** dos cosas. La salida por defecto de Windows era la tele por HDMI (SAMSUNG), no los altavoces, y el visor usaba siempre la de por defecto. Además, al probar, los scripts del nivel 1 solo tocan efectos en momentos concretos, así que andando no sonaba nada.
- **Arreglo:** **F4** cambia de salida (la de por defecto y luego cada dispositivo) y la elegida se guarda en `UserData\soundOutput.txt`, junto al ejecutable, para la próxima vez; el título dice por cuál suena. **P** toca el siguiente sonido del banco del nivel, para comprobarlo cuando se quiera. El volumen general va siempre al 100 % (`SDL_SetAudioStreamGain`).
- **Cómo se comprobó:** grabando a la vez la salida de los tres dispositivos (captura *loopback* con el paquete `soundcard` de Python) mientras el visor tocaba sonidos con P: con la salida por defecto sonaba solo por la tele; con Altavoces, por los altavoces (picos de 0,6 a 0,8); y al abrir de nuevo, sigue en Altavoces.

## La luz de la linterna dejaba trozos grandes sin iluminar (2026-11-23)

**Qué pasaba:** con la linterna encendida solo se iluminaban manchas sueltas (los objetos del primer plano) y el resto del haz no se veía donde debía.

**Por qué:** el haz salía en la dirección hacia donde mira el personaje con una inclinación puesta a ojo, no hacia donde apunta la linterna. Casi horizontal y desde la cadera, el cono pasaba por encima de lo que se ve y solo tocaba paredes y objetos sueltos. Para encontrarlo se pintó en colores la fuerza de la luz y la profundidad en el haz de cada punto de la malla.

**Arreglo:** como el juego (`0x449662` → `0x418461`), el foco se pone en la muñeca izquierda con el giro de la mano, y alumbra a lo largo del eje +y de la mano (la profundidad de la vista del foco en `0x41A2C0`). Así sigue al brazo en cada animación.

## La linterna iluminaba polígonos grandes fuera del haz (2026-11-23)

**Qué pasaba:** con la linterna, algunas zonas se iluminaban como polígonos grandes de bordes rectos, fuera de donde debía llegar la luz (por ejemplo, un rectángulo alrededor del globo en el nivel 14).

**Por qué:** la malla de cada cámara tiene la habitación (grupo 0) y, para los objetos del primer plano, piezas planas grandes ("cartones") que tapan mucho más que el objeto; la máscara del fondo (bit 0x80) dice qué parte es el objeto de verdad. La pasada de luz dibujaba los cartones enteros sin mirar la máscara: si un cartón caía en el haz, se iluminaba todo su polígono, también lo que en la imagen es pared o suelo detrás.

**Arreglo:** la malla se separa en triángulos de la habitación y de los objetos (`sceneTriangles` los da en ese orden); en la pasada de luz la habitación se dibuja entera y los objetos solo donde la máscara dice que hay objeto (allí detrás sigue la habitación, con su propia luz).

## El sonido no seguía la salida predeterminada de Windows (2026-11-23)

**Qué pasaba:** desde el arreglo anterior, la salida elegida con F4 ("Altavoces") quedaba guardada en `UserData\soundOutput.txt` y se usaba siempre, aunque en Windows se pusieran por defecto los auriculares o el HDMI.

**Arreglo:** el motor ya no elige ni guarda salida: abre siempre la predeterminada de Windows (`SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK`, que SDL cambia sola si la predeterminada cambia con el juego abierto), con el volumen general al 100 %. Se quitaron F4 y el archivo. Lo que el usuario quiere es que el sonido salga siempre por donde Windows diga; el volumen lo bajará él cuando haya opciones.

## Los monstruos del susto del nivel 12 salían con colores raros (2026-11-23)

**Qué pasaba:** en el nivel 12, cámara 1, al pasar por cierto sitio con la luz encendida aparecen de golpe seis monstruos (el script de la zona 7 los muestra y oculta varias veces). Salían con la textura convertida en ruido de colores.

**Por qué:** su textura tiene la marca `0x04` (la de las demás es `0x1003` o `0x1012`): el juego la sube con el formato 0x300, que `FUN_0048e037` descomprime antes; es el **VQ de Dreamcast** (un libro de 256 bloques de 2×2 píxeles y un byte por bloque de la imagen, ambos en orden Z). El motor la leía como píxeles sueltos.

**Arreglo:** `readTexture` (`src/core/skeletonModel.cpp`) y `read_texture` (`tools/aitd4data.py`) descomprimen las texturas con la marca 0x04.

## La partida de Carnby empezaba en el sitio equivocado (2026-11-24)

**Qué pasaba:** Carnby empezaba en el jardín del nivel 1, sin vídeos antes.
**Por qué:** el nivel de comienzo se había deducido mirando los datos, no el ejecutable.
**Arreglo:** el bucle principal del juego (`0x4798C9`) calcula el nivel como `0x84 - 0x66` = **30** para Carnby (el bosque donde cae en paracaídas) y `0x84` = 132 para Aline, después de su vídeo (`select_c`, `select_a`). Ahora se hace igual, con los vídeos del arranque y la intro en su orden.

## Saltos en las animaciones de la escena de radio (2026-11-24)

**Qué pasaba:** en la conversación por radio Carnby volvía de golpe a la postura de reposo y saltaba a la animación siguiente.
**Por qué:** se daba por acabada una animación pedida por la escena en cuanto daba la vuelta; las de hablar (400, 402, 404) se repiten en bucle. Antes, además, se daba por acabada cuando la que sonaba aún era la anterior, esperando la ventana de su transición.
**Arreglo:** como `0x438759`, solo acaba la pedida, cuando suena ella misma y llega a su final (las que se repiten siguen hasta que se pide otra). Comprobado con un registro de cada fotograma: ahora todas las del diálogo pasan mezclándose.

## La linterna en la mano durante la radio, y su resplandor con otros colores (2026-11-24)

**Qué pasaba:** hablando por radio Carnby seguía con la linterna en la mano; el resplandor era demasiado fuerte y su raya salía roja y de golpe.
**Por qué:** faltaba el evento 0x66 de las animaciones (`0x434409`): la de sacar la radio (401) lo lleva con 2 al empezar y la de guardarla (403) con 1 al final; con 2 el juego guarda la mano y pone la 2 (la radio), si no vuelve a la guardada. En el resplandor se leyeron los colores al revés y sin las fuerzas del juego.
**Arreglo:** el evento 0x66 cambia la mano como el juego. El resplandor sigue el ensamblador de `0x414FA9`: `FLARE` a 0,5 × lo que apunta a la cámara, `GLOW` a eso al cuadrado y la raya (azul en `hand1`) con (fuerza − 0,898) × 9,846; los bytes de los colores son rojo, verde y azul.

## La luz de la linterna cortada en recuadros (2026-11-24)

**Qué pasaba:** en el bosque (nivel 30, cámara 15) la luz caía sobre una pieza del primer plano (un tocón) y se cortaba en seco con un borde recto, dejando un recuadro oscuro al lado; en el suelo apenas se notaba.
**Por qué:** la luz se calculaba en cada píxel con la profundidad de cada pieza, y las piezas del primer plano son planos con su máscara: la luz terminaba justo en sus bordes. El juego ilumina los vértices de la malla y reparte la luz entre ellos (`0x41A2C0`), con su imagen iluminada preparada por rectángulos (`0x4061B0`): otra manera de dibujar que no se ha copiado.
**Arreglo (propio):** la luz se dibuja primero en una imagen aparte (cuánto alumbra la linterna cada punto de la malla), se difumina unos píxeles (dos pasadas, horizontal y vertical) y con ella se iluminan el fondo y el primer plano; además, donde la imagen iluminada del juego casi no cambia, el haz aclara un poco la oscura con un tono cálido, para que se vea siempre. Direct3D 11, 12 y Vulkan.

## El título y la elección de personaje no eran como los del juego (2026-11-24)

**Qué pasaba:** el título enseñaba las cuatro opciones a la vez; al elegir personaje, Carnby estaba a la izquierda y su ficha se escribía sobre él mismo.
**Por qué:** la disposición era propia; se había leído mal `FUN_0047f633` (la ficha de Carnby va a la izquierda, pero su imagen, puesta por los datos de `select2`, a la derecha) y el oscurecido estaba al revés.
**Arreglo:** comparado con un vídeo del original: el título es una rueda de tres filas (`FUN_0047ae93`) y la elección de personaje sigue la página de `select2` (ver `docs/FORMATOS.md`, páginas de los menús).

## El disparo sonaba como un clic (2026-11-24)

**Qué pasaba:** al disparar se oía un clic débil en vez del estallido.
**Por qué:** se tomó `FUN_00469cd4` (hueco `+0xF` del arma) por el sonido del disparo; es el del gatillo en vacío. El disparo de verdad lo toca la función de disparo de cada clase de arma (`FUN_0046a0e2`) con el hueco `+0xC` (en la pistola, `0160_a`: un estallido de 0,7 s; `0165_a` es un clic de 0,1 s).
**Arreglo:** el disparo toca `+0xC`. Comprobado decodificando las muestras (IMA ADPCM) y midiendo su fuerza en el tiempo.

## El título sin música y sin los haces de su logo (2026-11-24)

**Qué pasaba:** en el título del original, tras el sonido del principio, sigue una música en bucle y del logo salen haces de luz azulados que se balancean; el nuestro se quedaba en silencio y tenía siete rayos planos inventados.
**Por qué:** no se había buscado qué hace el título al abrirse: `0x47AB30` pone la música `intro_b1` de `midi\carnby\intro_b1`, y `0x47B69B` mueve un modelo 3D del logo que está en el `G3DB` de `menu2`.
**Arreglo:** el título toca `intro_b1` en bucle (no en la pausa del juego) y la para al salir; los haces son ese modelo, proyectado y sumado como luz entre el fondo negro y el logo. Comprobado grabando la salida de sonido del programa y comparándola con el vídeo del original (es la misma música, empezando a la vez). Las notas soltadas bajan ahora como en el juego (16 de 127, 60 veces por segundo).

## La rueda del título, sus sonidos, la elección de personaje y el relámpago delante del héroe (2026-12-01)

**Qué pasaba:** comparado con un vídeo del original: la rueda del título saltaba de golpe y sonaba distinto al moverla; se saltaba Options y Credits; en elegir personaje las flechas y el ratón elegían al contrario y la mitad del no elegido apenas se oscurecía; el logo del título seguía encima del vídeo de la intro; y el relámpago lejano salía por delante del personaje.
**Por qué:** se hicieron a ojo en vez de leerlos en el ejecutable: los huecos de sonido se asignaron por orden (el 1 al mover y el 2 al volver: están al revés), el lado de cada flecha por el orden de los héroes y no por dónde está su imagen, el valor 200 del oscurecido se tomó como lo que queda de brillo cuando es lo que se quita (modo de mezcla 4). Los brillos (partículas, logo) se dibujaban sin profundidad y no se borraban al empezar un vídeo.
**Arreglo:** la rueda como `0x47A48D` (8 filas, deslizamiento a la mitad por fotograma, brillo por distancia, resplandor por letra que crece), los sonidos de `0x47B7D1` y `0x47F8B9`, izquierda = Aline, el oscurecido a 55/255. Las partículas llevan su profundidad y se dibujan con la prueba de profundidad (el primer plano la escribe ahora también): las tapan el héroe y el primer plano que tengan delante. Al empezar un vídeo se borran los brillos.

## Las opciones del título no hacían nada (2026-12-01)

**Qué pasaba:** en el título solo funcionaba New Game; Quit salía sin preguntar, Load cargaba la partida rápida sin lista y Options y Credits no hacían nada.
**Por qué:** solo se había hecho la rueda; lo que abre cada fila no se había leído en el ejecutable.
**Arreglo:** leído `0x47B7D1` (qué hace cada fila) y sus pantallas: la pregunta de Quit (`0x47D2C9`), Options como otra rueda con los tres volúmenes (barra `0x47A909`), mono/estéreo y Configure Controls (`0x47D64B`), los créditos (`0x47FE80`, con `Dialog\Copeland.wav`), la lista de partidas (`0x47C875`) y el tráiler tras 2 minutos sin tocar nada (`0x4798C9`). Las opciones se guardan en `UserData\settings.ini`.

## El inventario era inventado y los créditos se cortaban (2026-12-01)

**Qué pasaba:** el inventario era una lista de texto propia sobre el juego oscurecido; el del juego es una pantalla con dibujos, menú y acciones. Al probarlo, la sombra del héroe salía encima del inventario. Los créditos (y cualquier texto largo de un menú) se cortaban a las 256 letras.
**Por qué:** el inventario se hizo provisional sin leer el ejecutable. La sombra: el inventario se abre a mitad de un fotograma del juego, que vuelve a poner la sombra después. Los textos: el lector de menús leía como mucho 256 letras de cada texto.
**Arreglo:** el inventario como `0x4438E5` y siguientes, con su archivo (`INT\invent1`/`invent2`), sus tablas, sus sonidos y sus acciones; los libros y el cuaderno con su marcado; la sombra se borra en cada fotograma del inventario; los textos se leen enteros.

## El programa no arrancaba solo y las letras de los libros salían toscas (2026-12-01)

**Qué pasaba:** abriendo el ejecutable directamente había que darle `--data` con la carpeta del juego. Las letras del cuaderno y de los libros se veían gruesas y dentadas. El fogonazo del disparo no se veía.
**Por qué:** sin `--data` se buscaba el juego en la carpeta actual. Las fuentes del juego guardan el suavizado de sus bordes en el gris de cada píxel (todos opacos) y el juego las resta del papel (`blitmode=sub`); dibujándolas en negro opaco, cada píxel gris del borde salía negro. El fogonazo es un modelo de brillo (material `0x04`) y se sombreaba como uno normal.
**Arreglo:** la carpeta del juego se busca sola (la guardada en `UserData\settings.ini`, la del programa, la de GOG en el registro) y si no, se pide una vez con la ventana de Windows; se guarda. Las letras de los libros, con su gris como transparencia. Las partes con material `0x04` se dibujan sumadas como luz, sin luz de la escena.

## El héroe demasiado claro a oscuras y sin luz en la cara con la linterna (2026-12-01)

**Qué pasaba:** comparado con un vídeo del original en el bosque (nivel 30): sin linterna, el original apenas se ve y el nuestro salía bastante claro; con la linterna, al original se le iluminan la cara y el pecho y al nuestro no.
**Por qué:** los modelos se alumbraban con la luz de la escena de la cámara (la luna) a toda su fuerza, pero esa luz es solo la de las sombras. Faltaban las luces que de verdad alumbran los modelos: las del propio nivel (una lista del DRAM sin leer) y una luz pequeña que el héroe lleva sobre el pecho mientras la linterna está encendida.
**Arreglo:** leída la luz de los modelos (`0x41AA80`): la luz ambiente del nivel más sus luces (`+0x3CC` del DRAM, con dos radios y color según el nivel tenga la luz o no) y la del héroe (gris, 80 cm, 20 cm sobre el pecho), calculadas por hueso como el juego; la luna ya no alumbra los modelos.

## La escena del herido no salía y luego salía mal (2026-12-01)

**Qué pasaba:** en el nivel 31, al entrar en la sala del herido, el original pone una escena (primeros planos, conversación, el herido muere); la nuestra no la ponía y el herido se movía raro. Tras arrancarla, el herido aparecía de pie, hacía movimientos que no tocaban y la escena no terminaba nunca.
**Por qué:** faltaba la función 112 de los scripts, que arranca la escena (`cs\c201_008`, del mismo formato que las de la radio), y su orden 17 (animar un objeto con modelo). Después, el número de animación que piden los scripts y las escenas a un objeto se usaba como la posición de la animación en el modelo, y es un **identificador** de su tabla (como en el héroe): el 1 es la animación 10, el 11 la 0... La escena esperaba una animación que no existía.
**Arreglo:** la función 112 y la orden 17; los objetos juegan su animación como `0x468EDE` (traducida por la tabla, una vez, moviéndose con ella y quedándose en la última pose). Comprobado comparando la escena entera, una imagen por segundo y el volumen del sonido, con el vídeo del original.

## El "Blood..." de la escalera no salía y los mensajes iban en una caja inventada (2026-12-01)

**Qué pasaba:** en el nivel 30, junto a la escalera, el original para un momento a Carnby y escribe "Blood..." abajo a la izquierda; el nuestro no. Los mensajes del juego salían en una caja oscura con marco que el original no tiene.
**Por qué:** las funciones 110 y 92 (poner y quitar el subtítulo) no estaban hechas, y la caja de textos se hizo provisional sin leer `0x43CE5F`; las funciones 107, 109 y 154 se habían tomado por iguales.
**Arreglo:** el subtítulo (`0x43D55B`) y la caja de textos (`0x43CE5F`) como en el juego, letra a letra; 107/109 en la caja, 154 como subtítulo que espera; usar primero muestra todas las letras, luego pasa de línea y luego cierra.

## El relámpago no iluminaba, el grito se cortaba, el herido se movía a saltos (2026-12-01)

**Qué pasaba:** en el exterior del nivel 30 el relámpago no iluminaba nada; al subir la escalera el grito se cortaba; los movimientos del herido del nivel 31 eran toscos.
**Por qué:** el relámpago lo manda la música (un aviso dentro de la secuencia del trueno que arranca el script 32001), y el secuenciador ignoraba esos avisos. El grito (`9000_a` en la nota 54, 3,8 s) se cortaba porque al cambiar de nivel parábamos todos los sonidos al instante, y el juego los suelta solo cuando ha cargado el nivel nuevo, segundos después. Los objetos animados saltaban de una animación a otra sin la transición del juego y sin el ritmo de cada animación (algunas al 80 %).
**Arreglo:** los avisos de la música arrancan su script; el relámpago ilumina fondo y personajes bajando en 100 ms; los sonidos siguen al cambiar de nivel; los objetos animados usan el mismo movimiento que los personajes (`moveBody`: transiciones y ritmo).

## La pausa, el guardado y coger objetos eran inventados o faltaban (2026-12-01)

**Qué pasaba:** Esc volvía al título; F5 guardaba sin más; usar el talismán guardaba directamente en la partida rápida; al coger un objeto solo salía el texto; no había brillo en los objetos.
**Por qué:** se habían hecho provisionales sin leer el ejecutable, y los textos de PC (`Provider\*.txt`) no se conocían.
**Arreglo:** la pausa del juego (`0x45BD1F` y las suyas), la partida rápida con amuletos, la página de guardado del talismán con huecos, el objeto cogido girando delante de la cámara y el BLINK, como en el ejecutable; los textos de menú cambiados por los de `Provider`.

## Al cargar no volvía la música (ni los relámpagos), los objetos examinados salían oscuros y se abría una consola (2026-12-01)

**Qué pasaba:** al cargar una partida desde el título, el lugar era el correcto pero sin la música de fondo ni los relámpagos; en el inventario, los objetos examinados se veían muy oscuros; con la compilación Debug se abría una ventana de consola vacía.
**Por qué:** el juego guarda en su estado de partida qué secuencias de música suenan en cada canal (`+0x1090`) y las vuelve a poner al cargar (`0x44E938`, modo 3); nosotros no las guardábamos, y los relámpagos los manda esa música. Los objetos del inventario se alumbraban con la luz de la escena, que se quitó al hacer la luz de los modelos como el juego, y no tenían la suya (`0x457002`: ambiente `0x20` y una luz gris `0x80` desde la cámara; el juego mezcla con `GL_MODULATE`, sin duplicar). La consola era la de Debug, que se dejó a propósito y no hace falta.
**Arreglo:** las partidas guardan los archivos de música cargados y lo que suena en cada canal, y al cargar se vuelven a poner antes del script del nivel; el inventario alumbra sus modelos con la luz del juego; ninguna compilación abre consola.

## Faltaban funciones de los scripts y órdenes de las escenas (2026-12-01)

**Qué pasaba:** cada sitio nuevo tenía algo raro (un fundido que no salía, un personaje secundario quieto, un objeto que no se movía), y parecía que había que arreglar cada escena una por una.
**Por qué:** el juego mueve todo con piezas comunes (203 funciones de los scripts y 54 órdenes de las escenas); faltaban 55 funciones y 26 órdenes, y se iban descubriendo al llegar a cada sitio. La orden 36 (poner al héroe en un punto) se había tomado por la 37, que no hace nada.
**Arreglo:** se contaron todas las que usa el juego entero (los 155 archivos de nivel de Carnby y de Aline, las 224 escenas de `cs\` y `radio\`) y se hicieron todas desde el ejecutable: las escenas quedan completas y en los niveles solo faltan las pantallas de puzle (104, 113, 125), que son un sistema aparte.

## La sombra del personaje salía sobre un vídeo del juego (2026-12-01)

**Qué pasaba:** en un vídeo lanzado por un script (nivel 131) se veía la sombra de Carnby (y podía verse el primer plano de la cámara) encima del vídeo.
**Por qué:** al empezar un vídeo solo se quitaban los brillos (el arreglo del logo del título); la sombra, los modelos, el primer plano y las bandas seguían dibujándose.
**Arreglo:** mientras suena un vídeo se quita todo lo de la escena; al acabar, la cámara vuelve a ponerse entera.

## Los monstruos se quedaban quietos (2026-12-01)

**Qué pasaba:** en el nivel 33 el perro aparecía y no hacía nada; lo mismo pasaba con casi todos los monstruos.
**Por qué:** en el juego cada tipo de monstruo tiene su propia clase con su propio cerebro, sus animaciones (por ejemplo `0x29` correr en los perros) y sus distancias. Solo estaba hecho el del PHOTOSAURE; los demás usaban un cerebro genérico que pedía las animaciones 1 a 5, que esos modelos no tienen o usan para otra cosa. Además, sin el mapa de caminos del nivel, un monstruo que iba en línea recta hacia el héroe se quedaba pegado a la primera pared.
**Arreglo:** los cerebros de las 12 clases que faltaban, leídos del ejecutable (`core/monsterBrains`), con sus animaciones de aparecer y morir, su forma de recibir disparos y la búsqueda del camino por el mapa de caminos del nivel (`+0x3D0`).

## Elegir personaje, la vida del inventario y las balas iniciales (2026-12-01)

**Qué pasaba:** al elegir personaje salía "LOADING..." en el centro antes del vídeo; en el inventario la vida era un bloque de color que iba a la mitad de velocidad y el latido no sonaba; Carnby empezaba con 6 balas en el revólver y 72 en la caja (en GOG, 12 y 24).
**Por qué:** el "LOADING..." era nuestro (el juego cambia la imagen del otro personaje, da un destello y espera 128 fotogramas; su "LOADING..." sale después del vídeo, abajo a la izquierda, al cargar la partida); el inventario se contaba a 30 fotogramas por segundo en vez de 60, las columnas eran rectángulos en vez de líneas de un píxel, y el latido se pedía al banco de `ingame2`, que no tiene el hueco 6 (está en el de `INT\invent`); la tabla de armas se leía como disparos por cargador × disparos por caja, cuando el juego cuenta balas (disparos × balas por disparo).
**Arreglo:** la transición y la pantalla de carga como `0x47FC4B` y `0x43CC23`; la vida con líneas finas a 60 por segundo y el latido del banco del inventario, también al abrirlo; las balas como `0x44E466`.

## Monstruos que desaparecían al morir, el sonido tras los vídeos y la vida fuera del marco (2026-12-01)

**Qué pasaba:** un perro muerto desaparecía (y cualquier monstruo); tras un vídeo de una escena se acababan la música, la lluvia y los truenos; las rayas de la vida asomaban por las esquinas redondeadas de su marco.
**Por qué:** al acabar la animación de muerte escondíamos el cuerpo, y el juego lo deja (presencia 2) salvo que el nivel le dé un tiempo; al empezar cualquier vídeo parábamos toda la música y todos los sonidos, y el juego solo los calla y los deja seguir al acabar; las rayas iban de y 32 a 89 en todas las columnas, también donde el marco se curva.
**Arreglo:** el cuerpo se queda tumbado en su última postura (o se va tras el tiempo de su registro, `0x453878`); en los vídeos de las escenas el mezclador se pausa y sigue después (`pauseVoices`); cada raya se recorta a la forma del marco (`BMP_LIFEBAR`).

## Los disparos no hacían nada visible en los monstruos (2026-12-01)

**Qué pasaba:** al dar a un perro solo bajaba su vida; en el original se ilumina y salpica.
**Por qué:** faltaban sus efectos: cada monstruo trae en su registro (`+0xA0`) qué partículas y qué animaciones de su modelo saltan con cada tipo de impacto, y no se leían.
**Arreglo:** se leen esa tabla y las animaciones de propiedades del banco del nivel (`core/propertyAnimations`); al acertar (`hurtActor` ahora dice si el disparo cuenta) saltan las del grupo del impacto del arma: las partículas salen de su hueso 1 y el modelo se dibuja con el color plano y la mezcla que dice la animación (`ModelPart::flat` y `blend`, `u_look` en el shader).

## Cierre al pulsar usar tras cambiar de nivel o cargar (2026-12-01)

**Qué pasaba:** el programa se cerraba (índice fuera de la lista de zonas en `doAction`).
**Por qué:** la zona donde estaba el héroe (para el botón de acción) quedaba guardada del nivel anterior al volver a leer el nivel (cambio de nivel, cargar partida, empezar de nuevo tras morir) y apuntaba fuera de la lista nueva.
**Arreglo:** al leer el nivel se olvidan las zonas, las zonas empiezan de nuevo si su número no coincide con el del nivel, y cada uso comprueba el índice.

## La sangre de los perros salía como luz naranja (2026-12-01)

**Qué pasaba:** al herir a un perro salía un resplandor naranja; en el original, manchas de sangre rojas que cubren lo de detrás.
**Por qué:** todas las partículas se dibujaban sumadas como luz; el juego tiene cuatro maneras de mezclarlas (efecto 9, la misma tabla que los modelos: 0 media, 1 sumada, 2 oscurece lo de detrás según su color, 3 sumada a un cuarto). Las manchas de los perros usan la 2 (su textura es la inversa: deja solo el rojo de lo de detrás) y las gotas la 0.
**Arreglo:** cada partícula lleva su manera (`GlowQuad::blend`) y se dibuja con la pareja de factores del juego y el alfa de su tabla. Además los perros sueltan sus efectos desde el hueso 3 (`FUN_00462646`), los demás desde el 1.

## Faltaba el resplandor del cuarto del fondo con los disparos (2026-12-01)

**Qué pasaba:** en el nivel 30, cámara 10, con los disparos de la escena el interior del cuarto del fondo se ilumina de naranja en el juego; aquí no pasaba nada.
**Por qué:** la lista `+0x3C8` del nivel se leía como partículas, pero son luces de tipo 2 con una animación de propiedades (color, alcance), y esas luces alumbran también la malla del decorado de la cámara.
**Arreglo:** las cosas de `+0x3C8` son luces animadas (`PropertyPlayer` sobre un `LightLook`); la función 130 las enciende y reinicia; el haz de la linterna se dibuja ahora en color y suma esas luces en cada punto del decorado con la fórmula del juego.

## La mano temblaba al disparar seguido (2026-12-01)

**Qué pasaba:** con el botón de disparo pulsado, el brazo saltaba entre disparar y apuntar sin terminar de volver ("como con párkinson").
**Por qué:** tras un disparo, el estado de apuntar volvía a disparar en el mismo fotograma en que empezaba a mezclar hacia la pose de apuntar; las mezclas se cortaban una a otra.
**Arreglo:** como el juego (`0x416F6B`), apuntando no se cambia de estado mientras el modelo está pasando de una animación a otra.

## No se apuntaba hacia abajo al perro ni había recarga (2026-12-01)

**Qué pasaba:** el héroe siempre apuntaba al frente, también a un perro en el suelo; el cargador se llenaba solo al vaciarse.
**Arreglo:** los pesos de las mezclas de las animaciones de apuntar salen de la dirección al blanco (`0x438920`, `0x434B62`) con la altura de cada clase de monstruo (`+0x262`). Con el cargador vacío y balas en la caja, el disparo se cambia por la animación de recargar y al acabar pasan las balas de la caja al cargador; sin balas, clic de vacío.

## Un rayo dibujaba un anillo duro alrededor de la linterna (2026-12-01)

**Qué pasaba:** con un relámpago, el borde del haz de la linterna se veía como un recorte con un contorno brillante.
**Por qué:** el relámpago se pintaba como una capa aparte que mostraba el fondo iluminado en todas partes, y el haz de la linterna se pinta en su propia imagen, difuminada; donde se juntaban las dos quedaba un borde (en los exteriores, nivel 30). Un primer arreglo en el shader (limitar la mezcla de colores) no bastó.
**Arreglo:** como el juego (`0x423059`), el relámpago es una luz de tipo 2 más, en el origen del mundo y con 100000 cm de alcance, que alumbra la malla del decorado en la misma imagen que la linterna; las dos se juntan sin borde.

## Los OPHTALMICIDE no desaparecían en su destello azul (2026-12-01)

**Qué pasaba:** en el juego, el monstruo pálido de los jardines muere o se va en una esfera de luz azul; aquí quedaba el cuerpo y no salía nada.
**Por qué:** de los efectos de cada actor solo se lanzaban los de los impactos; faltaban los grupos de morir, aparecer e irse, la animación de irse y el modelo 5 que el OPHTALMICIDE deja al morir.
**Arreglo:** los grupos 4–6, 8–10 y 12–14 salen al morir y con las órdenes de aparecer o irse con efecto (funciones 192 y 193); irse con efecto juega la animación de la clase; el OPHTALMICIDE se esconde al acabar de morir y deja su esfera.

## El brazo saltaba varias veces en cada disparo del revólver (2026-12-01)

**Qué pasaba:** al disparar con el revólver (la primera arma de Carnby), el brazo subía y bajaba varias veces seguidas en vez de un solo retroceso.
**Por qué:** la animación de disparar dura 1947 ms, pero su retroceso es una mezcla de 462 ms **sin** la marca de repetir (0x01); se repetía de todas formas, cuatro veces por disparo.
**Arreglo:** las mezclas y los grupos con reloj propio solo se repiten con la marca 0x01; sin ella se juegan una vez y se quedan en su final.

## Algunas músicas no cambiaban de ritmo (2026-12-01)

**Qué pasaba:** piezas como `Act_C2` o `inv_c2` van acelerando en el original (de 90 a 120 por minuto); aquí sonaban siempre al mismo ritmo.
**Por qué:** el evento `FF 33` (otro tempo) se saltaba sin aplicarlo.
**Arreglo:** como `0x499C1D`, el paso del reloj de la secuencia se multiplica por tempo viejo / tempo nuevo.

## Los monstruos no hacían ruido al andar (2026-12-01)

**Qué pasaba:** los pasos del monstruo pálido (nivel 3) no sonaban.
**Por qué:** solo se atendían los momentos 201 de sus animaciones; los pasos son el 200 y suenan según el suelo que pisan.
**Arreglo:** el 200 toca el hueco de su clase en la tabla del suelo (tras los 8 del héroe, 4 por clase); y se completaron los sonidos de azar y por turnos del 201, el momento sin daño (`0x29A`) y el temblor (`999`).

## El brillo de un objeto se veía aunque su interruptor estuviera apagado (2026-12-01)

**Qué pasaba:** un objeto del nivel 41 brillaba desde el principio.
**Por qué:** el brillo se mostraba solo con el objeto visible; el original pide además su marca `0x20` (función 97).
**Arreglo:** el brillo necesita las dos cosas, como `0x468C2F`.

## Las pantallas de puzle no se abrían (2026-12-02)

**Qué pasaba:** al usar un teclado, una cerradura de ruedas o el telescopio, no pasaba nada: la función 104 de los scripts no estaba hecha y el nivel seguía como si se hubiera dejado.
**Por qué:** cada pantalla de puzle (`int\MGnnn`) es un pequeño motor aparte, con su propio bloque de scripts y 72 funciones.
**Arreglo:** se hizo ese motor como el del ejecutable (`0x473A1A`): sus scripts, botones y temporizadores, el dibujo de imágenes (con sus cuatro modos de mezcla), polígonos y textos, y los objetos 3D con su cámara y su luz. Por el camino: las funciones 59 y 60 **suman** a la posición y los ángulos (las 55 y 57 los ponen), y el modo 4 de mezcla oscurece con el contrario de la imagen; con el modo al revés la mira del telescopio salía negra por dentro.

## Los espejos no reflejaban nada (2026-12-02)

**Qué pasaba:** en las habitaciones con espejo (el espejo de pie del nivel 3, por ejemplo) el héroe y los monstruos no se reflejaban.
**Por qué:** la escena de esas cámaras trae un registro de espejo (una matriz de reflejo y el rectángulo del espejo en la imagen) que no se leía; el juego dibuja cada modelo una segunda vez con esa matriz.
**Arreglo:** como `0x426070`: cada modelo se dibuja otra vez reflejado, recortado al rectángulo del espejo (`glScissor` en el original, `setScissor` aquí) y alumbrado por la linterna reflejada.

## La imagen y su texto salían uno detrás de otro (2026-12-02)

**Qué pasaba:** al examinar algunas cosas (el ataúd del nivel 2), primero salía la imagen y había que pulsar para quitarla; luego salía el texto ("The casket is empty.") sobre la cámara.
**Por qué:** la función 63 se hizo como "imagen hasta una tecla"; en el original pone la imagen y el script sigue: el mensaje siguiente sale encima y al cerrarlo se va la imagen. Además la función 8 se cerraba con cualquier tecla tras 300 ms, y el original usa los botones que da el script (y solo después de soltarlos) y su tiempo exacto.
**Arreglo:** la 63 deja la imagen detrás del mensaje y la quita con él; la 8 espera su tiempo y sus botones como `0x4A456B`.

## La luz de la linterna sobre el fondo no era la del juego (2026-12-02)

**Qué pasaba:** la linterna se calculaba en cada píxel de la malla, se difuminaba y mezclaba la imagen oscura con la iluminada tomando la más clara, con un tono cálido añadido donde la iluminada apenas era más clara.
**Por qué:** se hizo antes de saber cómo dibuja el juego: en el original la luz se calcula en los puntos de la malla, las luces se suman, y la imagen iluminada (que es solo lo que añade la luz) se multiplica por esa luz y se suma a la oscura.
**Arreglo:** la luz por puntos en el shader de vértices (`beam_vs`), sumada y recortada a 1; el color, oscura + iluminada × luz; fuera el difuminado (`blur_vs`, `blur_ps`) y el tono cálido.

## La sombra de los personajes era aplastada y solo en el suelo (2026-12-02)

**Qué pasaba:** la sombra era el modelo entero aplastado en el suelo bajo los pies; no caía sobre paredes ni escalones.
**Por qué:** era una solución propia hasta estudiar la del juego. El juego usa un volumen de sombra (plantilla) hecho con una malla de sombra sencilla que trae cada modelo.
**Arreglo:** se lee la malla de sombra (`+0x38` del modelo) y se arma el volumen como `0x423DC0`; el renderer lo cuenta en la plantilla contra la malla de la escena y oscurece a 0,65, sin tocar los modelos. La sombra aplastada queda para las cámaras con espejo, como en el juego.

## Las voces salían de `xa\` y no de `Dialog\` (2026-12-02)

**Qué pasaba:** las voces de las radios y escenas se leían de los archivos de consola de `xa\` (ADX), que no cambian con el idioma.
**Por qué:** el juego de PC no los usa: una tabla del ejecutable lleva cada archivo y entrada de `Xa.txt` a un `.wav` de `Dialog\` (los que cambian con el idioma de la instalación).
**Arreglo:** la tabla se lee del `alone4.exe` del jugador (buscada por su primer nombre) y se toca `Dialog\<nombre>.wav`; `xa\` queda solo si falta.

## Los objetos del nivel, las manos y las armas no tenían sombra (2026-12-02)

**Qué pasaba:** solo el héroe y los actores proyectaban sombra.
**Por qué:** el juego recorre todos los modelos de la escena (`0x426830`): cada uno con malla de sombra la proyecta. Los objetos con modelo (lista `0x3BC`), las manos (`lefthand\`) y las armas (`weapon\`) la traen.
**Arreglo:** sus mallas de sombra se colocan con sus huesos (las manos y armas, con los suyos en reposo pegados a la muñeca) y entran en el volumen.

## Las armas no apuntaban ni disparaban como en el juego (2026-12-02)

**Qué pasaba:** el blanco era el actor más cercano dentro de un cono de ±30° y 20 m, aunque hubiera una pared en medio; disparar andando ponía la animación de andar apuntando; la pistola de plasma y el arma de rayos daban un solo tiro por pulsación.
**Por qué:** el cono y el alcance eran nuestros, provisionales; la acción de disparar andando (8, y 11 hacia atrás) estaba confundida con la de andar apuntando (7 y 10); y las armas que disparan seguido no estaban hechas.
**Arreglo:** el blanco como `0x438920` (por delante, a la vista con una esfera por el mapa, los 3 más cercanos); las acciones 8 y 11, y el estado dura lo que el brazo que dispara (su grupo con peso); el plasma y los rayos disparan mientras se mantiene el botón, gastan balas con su reloj y hacen daño como el juego.

## Los cohetes, las granadas y el fotopulsador daban al momento (2026-12-02)

**Qué pasaba:** estas armas herían al blanco en el acto, como un revólver.
**Por qué:** los proyectiles no estaban hechos.
**Arreglo:** como el juego: el arma lanza un proyectil con su modelo y su humo que vuela recto, choca con paredes y monstruos y explota hiriendo a todos los de alrededor (la granada se queda en el suelo si da en una pared y explota luego); el fotopulsador se carga mientras se mantiene y lanza su pulso al soltarlo.

## Al disparar no se iluminaba nada (2026-12-02)

**Qué pasaba:** el fogonazo se veía, pero ni el héroe ni el fondo recibían la luz del disparo.
**Por qué:** las parejas de tipo 3 del `WEAP` (y de los efectos de los monstruos) no se leían: son animaciones de la luz del arma.
**Arreglo:** se leen las animaciones de propiedades del banco del arma y, al disparar, la luz del arma toma su color y alcance de ellas, como el juego (`0x46A0E2`).

## Un modelo cerca de la cámara se salía a las bandas negras (2026-12-02)

**Qué pasaba:** en pantalla completa, un personaje muy cerca de la cámara (en una escena, Carnby de espaldas) se dibujaba también sobre la banda negra de la izquierda, fuera de la imagen 4:3.
**Por qué:** las vistas del dibujo ocupan toda la ventana y solo el fondo está limitado a la imagen; en el juego la pantalla es solo de 640 × 480 y nada puede salirse.
**Arreglo:** las vistas del fondo y de los modelos se recortan al rectángulo de la imagen (`bgfx::setViewScissor`); el recorte del espejo se cruza con él.

## Compilar desde cero fallaba por un shader borrado (2026-12-02)

**Qué pasaba:** al armar el paquete en una carpeta de compilación nueva, faltaba `dx11/blur_vs.sc.bin.h`.
**Por qué:** el shader `blur` se quitó (la linterna ya no se desenfoca), pero `embeddedShaders.cpp` lo seguía incluyendo; en la carpeta de siempre quedaba el archivo viejo y no se notaba.
**Arreglo:** quitado de `embeddedShaders.cpp`. Compilar el paquete en su propia carpeta (`build\release`) lo descubre.

## El launcher no abría el juego (2026-12-02)

**Qué pasaba:** al pulsar Jugar salía "No se pudo abrir NewNightmare.exe".
**Por qué:** `SDL_CreateProcess` da al programa nuevo la entrada y salida del que lo abre; el launcher es de ventana, sin consola, y esas no existen (`DuplicateHandle` falla).
**Arreglo:** el juego se abre con `SDL_CreateProcessWithProperties` y su entrada y salida a nada (`SDL_PROCESS_STDIO_NULL`).

## La comprobación del launcher se veía cada vez (2026-12-02)

**Qué pasaba:** al abrir el launcher salía cada vez la barra de comprobación.
**Arreglo:** la barra solo sale si hay que leer archivos que no se conocían (los ya leídos se toman de `UserData\fileCheck.cfg` por tamaño y fecha, sin la barra); y si se cierra a medias, lo leído se guarda igual.

## Esc no cerraba la pausa (2026-12-02)

**Qué pasaba:** en la primera pantalla de la pausa, Esc solo sonaba; para volver al juego había que elegir Resume Game.
**Por qué:** así lo hace el juego (`0x45B4ED`: en la pantalla principal, Esc da el sonido 2).
**Arreglo (propio):** Esc retrocede un paso en las subpantallas y, en la primera, vuelve al juego como Resume Game.

## Cambiar el tamaño sacaba de la pantalla completa (2026-12-02)

**Qué pasaba:** en pantalla completa, elegir otro tamaño volvía a modo ventana; y no había tamaños de 1080 ni 4K.
**Por qué:** el tamaño era solo el de la ventana.
**Arreglo:** una sola opción, Resolution, que cada modo recuerda: en ventana elige el tamaño de la ventana (4:3, sin bandas; ya no se estira con el ratón) y en pantalla completa la altura a la que se dibuja todo (480, 720, 1080, 1440 o 2160, 4K) antes de escalarlo a la pantalla.

## Durante las escenas se podía abrir el inventario y usar (2026-12-02)

**Qué pasaba:** en las secuencias automáticas (la radio, el héroe llevado por el juego) se podía abrir el inventario, hacer la acción de usar o encender la linterna.
**Por qué:** las teclas del juego no miraban si había una escena; el juego sí (`0x438920`).
**Arreglo:** como el juego: con una escena en marcha o el héroe llevado, no se abren el inventario, ni la acción, ni la linterna; usar solo sigue con los textos.

## Los objetos cogidos volvían al cargar o al volver al nivel (2026-12-02)

**Qué pasaba:** se cogía una llave, se guardaba y al cargar la llave estaba otra vez en el suelo; cogida de nuevo, había dos.
**Por qué:** el juego recuerda si se ven las cosas con la marca 0x01 (en el estado de la partida, `+0xB0C`, en el sitio que dice su `+0x1E`) al salir del nivel y al guardar, y lo lee al entrar y al cargar. Eso no estaba hecho.
**Arreglo:** igual que el juego, y la partida guarda esa memoria (línea `objects`). Las partidas guardadas antes no la tienen: hay que guardar otra vez.

## El talismán recuperaba su uso al cargar (2026-12-02)

**Qué pasaba:** con 5 usos se guardaba y quedaban 4, pero al cargar esa partida volvía a tener 5.
**Por qué:** el uso se quitaba al cerrar la página de guardar, después de escribir la partida.
**Arreglo:** el uso se quita antes de escribirla (se devuelve si no se pudo guardar), como ya hacía el guardado rápido.

## El título de la ventana mostraba nivel, cámara y animación (2026-12-02)

**Qué pasaba:** al jugar, la barra de la ventana decía "level 31, camera 4 ... animation 250 ...".
**Por qué:** era la información del modo de desarrollo, que salía siempre.
**Arreglo:** solo sale al arrancar con `--level` (para probar); jugando desde el título, la ventana dice solo el nombre del juego.

## La primera escena de la radio se quedaba trabada (2026-12-02)

**Qué pasaba:** en el bosque (nivel 30), Carnby se quedaba parado con las bandas de cine y nunca sacaba la radio para hablar con Aline.
**Por qué:** al añadir el choque del héroe con los monstruos se metieron líneas tras un `else if` sin llaves; el movimiento normal se ejecutaba todos los fotogramas y pisaba la animación que pide la escena (sacar la radio, la 401), que así nunca terminaba.
**Arreglo:** las llaves que faltaban. Se encontró con un registro temporal de lo que espera cada orden de la escena.

## El launcher daba dos archivos faltantes con el GOG español (2026-12-02)

**Qué pasaba:** con la versión española recién instalada de GOG, el launcher iba a decir que faltaban `alone_cd1.dat` y `alone_cd2.dat`.
**Por qué:** son marcas vacías de los dos CD; la instalación inglesa con la que se hizo la tabla las tenía, la española de GOG no. El motor no las usa.
**Arreglo:** fuera de la tabla (`tools/makeKnownFiles.py` las salta). Con eso, los 8107 archivos de la española coinciden en tamaño y CRC, el launcher dice "GOG · Español · todos los archivos bien" y el juego abre con esos datos (vídeos, nivel 1; las tablas que se leen del `alone4.exe` español están).

## Examinar abría un selector de carpetas incómodo (2026-12-02)

**Qué pasaba:** el botón Examinar del launcher abría el selector de carpetas en árbol de Windows (el de SDL), sin barra de dirección: llegar a la carpeta de GOG costaba.
**Por qué:** se usó `SDL_ShowOpenFolderDialog` en vez del diálogo del launcher de Alone.
**Arreglo:** `launcher/folderDialog` abre el explorador de Windows (`IFileOpenDialog` con `FOS_PICKFOLDERS`), como en Alone: barra de dirección para pegar la ruta, acceso rápido y búsqueda; empieza en la carpeta actual del juego. Fuera de Windows sigue el de SDL.

## Con el GOG español, los menús y textos salían en inglés (2026-12-02)

**Qué pasaba:** con la versión española, el título, la pausa, el inventario y los mensajes salían en inglés (las voces y los vídeos sí en español).
**Por qué:** el motor leía los textos ingleses de cada archivo; la versión española los cambia por los de `Provider\locale` con una tabla de su ejecutable. Además el título buscaba sus textos por su contenido en inglés, y los textos propios del ejecutable (Quit, Confirm Quit...) y los nuestros (Video) estaban escritos en inglés en el código.
**Arreglo:** `core/gameTexts` aplica `locale` como el juego (solo si el ejecutable lo usa) al leer menús, objetos, libros y niveles, y lee los textos del ejecutable del jugador por su posición; el título pide los textos por número; lo nuestro (Video y sus opciones, "Resume Game") va en `app/ownTexts` en inglés, español y francés. De paso: la resolución del menú Video salía vacía porque se rellenaba antes de cargar el menú, que la borraba.

## La vista libre movía la luz pero no la linterna (2026-12-02)

**Qué pasaba:** con el stick derecho (o Q + W A S D, o el ratón) la luz se movía, pero el brazo y la linterna de la mano se quedaban quietos.
**Por qué:** el motor giraba solo el haz, sumándole el ángulo de la vista libre; el juego no gira el haz: mueve el cuerpo y el brazo con las mezclas de 4 poses de la animación (las mismas de apuntar), con los ejes de la vista libre en `+0x98`, `+0x9C` (`0x438920` → `0x434B62`), y el foco sale de la mano.
**Arreglo:** sin blanco al que apuntar, los pesos de las mezclas salen de la vista libre (0,5 y 0,5 al centro) y el haz ya no se gira aparte: sigue a la muñeca.

## Los perros de la cadena no pasaban corriendo junto a Carnby (2026-12-03)

**Qué pasaba:** en el jardín (nivel 131, disparador de paso 4), tras el vídeo de la cadena rota, la toma de detrás de Carnby salía con sus bandas pero sin los perros pasando a su lado; después un perro se quedaba dando vueltas pegado a Carnby.
**Por qué:** las funciones 82 y 115 (y la orden 39 de las escenas) mandan al actor a un punto **del mapa de caminos** (`+0x3D0`): `FUN_004539ed` y `FUN_00453a6f` leen `+0x274` ahí. El motor lo buscaba en la lista de puntos marcados (`+0x3D8`): el 7 no existía y el 3 era justo donde el script pone a Carnby. Además, al empezar el comportamiento 5 no se calculaba el camino por el mapa (iba en línea recta contra las paredes).
**Arreglo:** el destino es el punto del mapa de caminos y, al empezar, se calcula el camino hasta él, como el original.

## Carnby no se giraba al pasar los perros (2026-12-03)

**Qué pasaba:** en la misma secuencia, en GOG Carnby se da la vuelta (la animación 426 que pide el script con la función 126) mientras los perros pasan; en el motor se quedaba mirando al frente.
**Por qué:** el motor creía que el valor 0 de la función 126 (y 149, y la orden 10 de las escenas) quitaba el giro y el avance de la animación. En `placeHero` (`0x434D31`) esas marcas solo eligen si las paredes lo frenan (`moveWithCollisions` o no) y cómo se apoya en el suelo: el giro y el avance de la animación se aplican siempre.
**Arreglo:** la animación pedida siempre mueve y gira al héroe; la marca solo decide si choca con las paredes.

## La pregunta de la válvula se repetía sin poder contestarla (2026-12-03)

**Qué pasaba:** en el nivel 140, al usar la válvula sale su imagen (`\doc\205_50_B`, función 63) con la pregunta "¿Quieres activar esta válvula?" (función 108). Al contestar, la pregunta volvía a escribirse desde el principio, una y otra vez, y no se podía salir.
**Por qué:** una pregunta contestada seguía contando como "en pantalla" hasta que el script recogiera la respuesta. Pero mientras se ve la imagen de la función 63 el juego está parado y los scripts no corren: nadie recogía la respuesta, la imagen no se cerraba y la caja de texto volvía a empezar.
**Arreglo:** una pregunta contestada deja de mostrarse en el acto. Así la imagen se cierra, el script sigue y, con "Sí", sale el vídeo del estanque vaciándose, como en el original.

## Se podía mover a Carnby durante el ataque de los perros antes de la última escalera (2026-12-03)

**Qué pasaba:** en el nivel 33 (disparador de paso 8, antes de las escaleras que llevan al nivel 141) salen las bandas y los perros atacan; en GOG Carnby no se puede mover, en el motor seguía andando con las teclas.
**Por qué:** ese script no usa la función 124 (el juego lleva al héroe) sino la **78**, que pone al héroe en su estado 2 (`FUN_00437ce0`). El motor la tenía como "sale de la línea" (escaleras de mano) y devolvía el control al jugador. En el original, `FUN_0043420e` actualiza al héroe según su estado y el 2 no hace nada (`FUN_00437cf8` está vacía): ni teclas ni movimiento hasta la función 77.
**Arreglo:** la función 78 deja al héroe quieto (su animación sigue, pero nada lo desplaza) hasta la 77, la 124 o la 76.
**Cómo se encontró:** con el registro nuevo (`UserData\play.log`), que dijo el nivel, la cámara y la pared cruzada: "bands" sin "led".

## El dibujo de apuntar salía con una imagen o una pregunta en pantalla (2026-12-03)

**Qué pasaba:** con la imagen de la válvula y su pregunta, al pulsar apuntar salían las balas, la vida y la barra verde.
**Por qué:** ese dibujo miraba solo si la tecla de apuntar estaba pulsada.
**Arreglo:** sale solo si el héroe está apuntando de verdad (su estado de apuntar) y no hay imagen, pregunta, mensaje ni secuencia.

## Un golpe al final de una animación quitaba vida en cada fotograma (2026-12-03)

**Qué pasaba:** un "momento" de una animación puesto justo en su último instante (por ejemplo una mordida) se contaba otra vez en cada fotograma mientras el personaje se quedaba en esa última pose: un golpe podía quitar vida varias veces.
**Por qué:** al juntar los momentos de una animación que no se repite, el motor contaba también los del instante final cuando la animación acababa, y como el reloj se queda en el final, la cuenta se repetía cada fotograma.
**Arreglo:** como el original (`FUN_00425199` deja el reloj en el final; `FUN_004270f0` cuenta de "antes" incluido a "ahora" sin incluir): los momentos se cuentan una sola vez y uno en el instante final no llega nunca. Las animaciones hacia atrás también cuentan como el original ("ahora" no incluido, "antes" incluido).
**Comprobado:** el daño de una mordida es el primer ataque de su clase en `NpcCarac.csv` (el índice de ataque `+0x254` del actor se pone a 0 y nada lo cambia) y se resta una vez por momento de golpe, sin pausa de invulnerabilidad (`+0x35C` solo se apaga al morir o al ser agarrado). El registro de juego apunta cada golpe ("blow of actor kind N: -daño, life X").

## Un perro que agarraba a Carnby le quitaba 67 de vida de golpe (2026-12-03)

**Qué pasaba:** en el ataque de los perros del nivel 33, algunos golpes quitaban 67 de vida de una vez (el registro: "blow of actor kind 14: -67").
**Por qué:** el método `+0x2C` de las clases de monstruo (`FUN_00452105`, el mismo para todas) se había leído como "su golpe propio al héroe", y su número como daño. En realidad **coloca** al monstruo a esa distancia del héroe (67 cm el perro, 125 el OPHTALMICIDE, 170 el ARACHNOCIDE, 180 el ARRACHEUR, 13 el HYBRIDE, 60 ALAN), cara a cara, cuando lo agarra. El agarre en sí (estado 0x12 del héroe) no estaba hecho.
**Arreglo:** ese número coloca al monstruo y gira a los dos para mirarse; un momento de **código 2** de la animación del monstruo agarra al héroe con sus tres animaciones (el valor del momento y los dos siguientes: perros 200, OPHTALMICIDE 180, ARRACHEUR 150, ARACHNOCIDE 160, HYBRIDE 498 y 502, ALAN 505). Agarrado, cada vuelta de forcejeo le quita el daño por ciclo de `NpcCarac.csv`; se suelta al acabar los ciclos o al pulsar usar las veces de la tabla (cada pulsación nueva), y entonces el monstruo pierde su "daño mientras agarra". Mientras lo agarran, nadie más le pega ni lo agarra.

## El perro se apartaba antes de que Carnby le diera el golpe para soltarse (2026-12-03)

**Qué pasaba:** al agarrar, el perro hacía su animación de sujetar una sola vez y saltaba hacia atrás por su cuenta; el puñetazo de Carnby llegaba después, con el perro ya en el suelo.
**Por qué:** en el estado de sujetar (9 del perro y del OPHTALMICIDE, ARACHNOCIDE, ARRACHEUR y ALAN; 0xD del HYBRIDE), mientras dura la marca de "recién empezado" (`+0x270`) el original repite la animación de sujetar **sin** quitar la marca; la quita `FUN_00452096`, justo cuando el héroe se suelta, y solo entonces el monstruo hace la de apartarse. El motor quitaba la marca al acabar la animación de sujetar. Además ALAN tenía las dos animaciones al revés y el HYBRIDE esperaba a acabar la de soltar para volver a ponerla.
**Arreglo:** los seis sujetan hasta que el héroe se suelta (al soltarse, el motor quita la marca del que lo sujetaba), y entonces el puñetazo de Carnby y el salto atrás del monstruo van a la vez. El daño ya era el de `NpcCarac.csv` (el ROTWEILER_ZOMBIE: 3 por ciclo, 3 ciclos, 3 pulsaciones para soltarse y 0 de daño para él).

## Los perros se quedaban empujando una pared (2026-12-03)

**Qué pasaba:** algunos perros caminaban contra una pared o daban vueltas sin acercarse a Carnby.
**Por qué:** el original marca a un monstruo como **atascado** (`+0x24C`, `FUN_00451e79`) cuando su sitio, en centímetros enteros, no cambia durante más de 10 fotogramas del juego (`+0x248`). Con esa marca, atacando (2) vuelve a perseguir (4), deambulando (3) elige otro punto y persiguiendo (4) rehace el camino al héroe. El motor no tenía la marca: un perro contra una pared seguía empujándola hasta rendirse a los 20 segundos.
**Arreglo:** la marca se calcula tras cada paso del monstruo (10 fotogramas de 30 por segundo, sea cual sea la velocidad del motor) y la usan los cerebros en los mismos sitios que el original. El registro de juego apunta ahora cada cambio de comportamiento de cada monstruo (dónde está, el punto del mapa de caminos y su meta).

## Carnby no se metía en el agua (2026-12-03)

- **Qué pasaba:** en las alcantarillas (nivel 28) el original muestra a Carnby con el agua hasta la cintura y andando como quien vadea. En el motor andaba por encima del agua, entero y con el paso normal. En el agua menos honda tampoco se le tapaban las piernas.
- **Por qué:** dos cosas que hace el original y no hacíamos:
  1. El suelo de choque en el agua está **por debajo** de la superficie que se ve. El original dibuja la malla de la cámara escribiendo profundidad y luego los modelos sin borrarla (`0x489990`, `0x42189A`), así que el agua tapa todo lo que queda por debajo. El motor borraba la profundidad antes de los modelos.
  2. Las marcas del suelo (0x04 pendiente, 0x08 agua, 0x10 anula el agua) eligen otra columna de la tabla de acciones (`0x43A286`): +2 en el agua, +4 cuesta arriba, +6 cuesta abajo. El motor solo usaba la de la linterna.
- **Arreglo:** el renderer pone la malla de la sala en la profundidad antes de los modelos; `floorBelow` devuelve la pieza del suelo, `standOnFloor` guarda sus marcas y su normal, y `floorVariation` suma la columna como el original. Vale para todas las zonas con esas marcas (pendientes en 25 niveles, agua en 28, 42, 140 y 144).
- **Después (el mismo día):** faltaban las ondas alrededor de la cintura, las salpicaduras de los pies y la linterna más baja en el agua. Las ondas y las salpicaduras son sistemas de partículas del héroe (`0x43A655`) a la altura del agua que pone la **función 44 de los scripts** al entrar en el nivel. La teníamos como "no hace nada" porque creíamos que nadie leía ese punto. Hecho en `heroSplashes` (`main.cpp`), con el intervalo de cada emisor al azar como el juego (`setInterval`), y la mirada 0x6A4 más baja en el agua (`lockOn`).
- **Y luego:** el anillo de ondas se veía entero por delante de Carnby, cruzándole el pecho. Las partículas tumbadas (las ondas) se dibujaban con una sola profundidad para sus cuatro esquinas, así que el anillo entero contaba como "delante". Ahora cada esquina lleva la suya (`cornerDepth` de `GlowQuad`) y la mitad de atrás del anillo queda tapada por el cuerpo.
- **Cómo se comprobó:** nivel 28, cámara 12. Carnby queda con el agua a la cintura, como en la captura del original, y anda con las animaciones de vadear (433/434 parado, 442/443 andando). En una sala seca (nivel 1, cámara 1) se le ven los pies enteros.

## El PHOCOMELE no salía del agua para atacar (2026-12-03)

- **Qué pasaba:** en las alcantarillas (nivel 28, cámara 4), al cruzar la pared de disparo 23, Carnby aparecía de golpe unos metros atrás, sin ninguna animación. El script de esa pared pone al PHOCOMELE en el comportamiento 0x80, espera 400 ms y devuelve a Carnby al punto marcado 1. Nuestro PHOCOMELE daba el golpe donde estaba, lejos y fuera de la vista.
- **Cómo se resolvió:** el cerebro del PHOCOMELE, hecho entero como el del exe (`0x45C047`). Espera escondido bajo el agua, sale 2 m detrás del héroe mirando hacia donde mira él y golpea. Con 0x80 lo hace enseguida. Además, sus salpicaduras donde sus huesos tocan el agua (`0x45CA7F`), más fuertes mientras golpea o lo hieren (el sistema `+0x3F5` del nivel). La búsqueda de huesos en el agua es la misma que la del héroe (`bonesAtWater`).
- **Después:** salía casi entero bajo el agua y no se le podía disparar. El exe lo pone a la z de su registro del nivel (103,6, por encima del agua) y nosotros usábamos la del suelo de choques, en el fondo (−23). Ahora se queda a esa altura, sin bajar al suelo. Además, la animación de salir empieza siempre desde el principio, así que se queda erguido el mismo tiempo antes de saltar (unos 2,8 s), y se le puede herir mientras tanto. Comparado con un vídeo del original.
- **Cómo se comprobó:** nivel 28, cámara 4, andando hasta la pared 23. El PHOCOMELE sale detrás de Carnby y le golpea; Carnby se hunde arrastrado, con salpicaduras alrededor, y el script lo devuelve atrás.

## Las escaleras de mano: Carnby aparecía arriba y resbalaba (2026-12-03)

- **Qué pasaba:** en las escaleras verticales (función 76 de los scripts; por ejemplo la del nivel 28, cámara 9, zona 7), Carnby aparecía de golpe en lo alto de la escalera (z 308 en vez de 31) y, al bajar, iba deslizándose casi 3 m con una animación que no cuadraba.
- **Por qué:** el último número de la función 76 (300 en ese nivel) no son centímetros: el exe lo divide entre 4096 (`FUN_0047846a`) y lo multiplica por la longitud de la línea (`FUN_00437870`, `+0x38C`). Es la fracción de la escalera donde empieza: 300 es el 7 %, al pie. Nosotros lo tomábamos como 300 cm. En todos los niveles ese número es menor que 4096 (300, 450, 650, 800, 1000, 1200, 1800, 2000, 3500).
- **Cómo se resolvió:** el punto de partida como fracción de la línea; el avance de cada fotograma es lo que la animación mueve hacia delante (la y de su movimiento, con su signo, como `FUN_004379da` con `+0xB4`), no la distancia; y la animación empieza desde el principio al subirse (`FUN_00418001`).
- **Después:** arriba se quedaba trepando sin fin en el mismo sitio. El script de la pared 4 lo pone en lo alto y le devuelve el control (función 77), pero nuestra 77 no le quitaba la línea y volvía a ella. En el exe el héroe tiene un solo estado (`+0x344`): las funciones 77 y 124 lo sacan de la línea. Y los pasos de la escalera sonaban a agua: el exe, en el primer fotograma de la línea (`FUN_00434ea4`), busca el suelo bajo el punto de partida y usa sus sonidos toda la subida (sin suelo, el tipo 0); nosotros seguíamos con el suelo de antes (el agua, tipo 2). Ahora es el de la escalera (tipo 4).
- **Cómo se comprobó:** nivel 28, cámara 9, en (2861, 1672): usar la zona, aceptar y mantener W. Carnby empieza abajo (z 31), sube por la escalera y al llegar a la pared de disparo 4 (z 177) pasa a la cámara 11, arriba, y sigue andando por las cámaras 11, 10 y 7. El registro dio el suelo de la escalera: tipo 4 (antes, el agua: tipo 2).

## La ventana salía en blanco al arrancar (2026-12-03)

- **Qué pasaba:** al arrancar se veía una ventana vacía con su marco blanco mientras el juego cargaba, y luego pasaba a pantalla completa.
- **Por qué:** la ventana se creaba visible a 1280 × 960 antes de cargar las opciones, el sonido, los menús y los personajes, y solo después se ponía en su modo; Windows la enseñaba sin pintar.
- **Cómo se resolvió:** la ventana se crea oculta y se muestra (`showWindow`) tras dibujar el primer fotograma, ya en su modo. Los mensajes de error no se cuelgan de ella mientras está oculta.

## Trepar a un bloque: el personaje lo atravesaba (2026-12-03)

- **Qué pasaba:** en el nivel 28 (cámara 7, zona 0) al pulsar acción junto al bloque, Carnby lo atravesaba andando en vez de trepar.
- **Por qué (dos fallos):** el script hace 124 (llevar al héroe), 149 (animación 310), espera con 127 y acaba con 77. Nosotros guardábamos la 124 en una cola y la aplicábamos al final del fotograma: al aplicarla borraba la animación que la 149 acababa de pedir, la espera terminaba al momento y el bloque, con su grupo de choques apagado por el script, se cruzaba andando. Además, la 149 dice por separado si las paredes paran al héroe (argumento 8) y si se pega al suelo (12); nosotros lo pegábamos siempre al suelo y tirábamos la subida de la animación (310 sube 100 cm, 311 baja 100).
- **Cómo se resolvió:** las funciones 124, 77 y 1 (y la 112) actúan al momento, en el orden del script, como en el exe. La 149 lleva sus dos marcas; sin suelo, el héroe sube y baja lo que mueve la animación (`moveBody` con `onFloor`). Afectaba a 13 niveles con los dos personajes (las animaciones pedidas justo tras la 124).
- **Cómo se comprobó:** nivel 28, cámara 7, en (4152, 1663, 331): acción en la zona 0; Carnby trepa (z de 331 a 432) y sigue arriba. Las escaleras de mano, también con Aline (nivel 1, zona 6): sube desde abajo.

## Al apuntar, el cuerpo giraba solo hacia el monstruo (2026-12-03)

- **Qué pasaba:** al apuntar, Carnby se giraba entero hacia el enemigo, una ayuda que el original no tiene.
- **Por qué:** era un añadido nuestro. El exe (`0x438920`) solo mueve los ejes de la mirada (`+0x98`, `+0x9C`): con un arma que apunta sola, el torso y el brazo se giran y suben o bajan hacia el blanco, pero no el cuerpo. El disparo sí da al blanco (el más cercano por delante que se vea), como en el original.
- **Cómo se resolvió:** quitado el giro del cuerpo. Añadido el sonido del exe al fijar un blanco nuevo (sonido general 7).

## El cursor del ratón se quedaba en pantalla jugando con mando (2026-12-03)

- **Cómo se resolvió:** el cursor se oculta al usar el mando (un botón, o un stick o un gatillo más allá de un tercio) y vuelve al mover o pulsar el ratón o una tecla (`cursorFollowsInput` en `window.cpp`). Es propio del motor, no del original.

## Una escena de radio sin sentido al llegar al nivel 2 (2026-12-03)

- **Qué pasaba:** al salir de las alcantarillas (nivel 28) por la escalera, en el nivel 2 arrancaba la escena `radio\28`: cámaras de otros sitios del nivel y, al acabar, una cámara donde no estaba el héroe, sin poder volver.
- **Por qué:** el nivel 28 pone un temporizador (función 88, banco 0) para su script número 0. Al cambiar de nivel lo dejábamos corriendo y, al cumplirse, lanzaba el script 0 **del nivel 2**, que es esa escena. El exe borra los temporizadores del banco 0 al cambiar de nivel (`changeLevel` → `0x44E256` con 1, 0); los del banco 1 siguen.
- **Cómo se resolvió:** `LevelScripts::setLevel` borra los temporizadores del banco 0. Al cargar una partida, su estado se pone después y conserva los suyos.

## La estatua del nivel 3 salía con las texturas de Carnby (2026-12-03)

- **Qué pasaba:** al llegar al nivel 3 desde el nivel 2, durante la escena de la radio, la estatua de la sala se pintaba con trozos de Carnby (su cara, su ropa).
- **Por qué:** el renderizador tiene las texturas de todos los modelos en una lista seguida (personaje, manos, arma, modelos del nivel) y cada modelo sabe dónde empiezan las suyas contándolas. La animación de sacar la radio cambia la mano izquierda (evento 0x66), que tiene otro número de texturas, y no se volvían a enviar: los modelos de detrás tomaban las del vecino. Lo mismo con las armas que cambian las escenas (órdenes 46-48).
- **Cómo se resolvió:** `refreshViewerTextures` compara cada fotograma la lista de modelos con la enviada y, si cambió, las envía otra vez.

## La sala del nivel 3 a oscuras con la luz encendida (2026-12-03)

- **Qué pasaba:** al llegar al nivel 3, el script enciende la luz del nivel (función 35 la primera vez), pero la sala seguía a oscuras.
- **Por qué (dos fallos):** en una partida nueva el exe deja todos los niveles con la marca 0x20 ("se puede iluminar", `0x431D29`) y nosotros sin ella; y un nivel iluminado usa otro fondo, `view_NNB` (la sala con las lámparas encendidas), que no cargábamos.
- **Cómo se resolvió:** el estado nuevo trae la marca 0x20 (y las partidas guardadas antes la reciben al cargarse); un nivel está iluminado con 0x20 y 0x10, como `isLevelLit`; la cámara carga `view_NNB` con el nivel iluminado y se vuelve a cargar cuando la luz cambia. Lo tienen 29 niveles.
- **Cómo se comprobó:** del nivel 2 (cámara 23, zona 2) al nivel 3: la sala sale con las lámparas encendidas y la estatua bien; tras la radio, al salir de la zona 21 su script vuelve a llamar a la función 35, la luz se apaga y sale el portal con el monstruo, igual que en un vídeo de la versión de GOG. Antes el apagado también pasaba, pero no se veía porque la sala nunca se mostraba encendida.

## El proyecto no compilaba desde una copia nueva del repositorio, y los ejecutables llevaban rutas de la carpeta de compilación (2026-12-03)

- **Qué pasaba:** al clonar el repositorio público en una carpeta vacía y compilar, CMake fallaba al configurar SDL: faltaba `ThirdParty/SDL/cmake/sdltargets.cmake`. Además, los ejecutables publicados llevaban dentro la ruta completa de la carpeta donde se compiló (`...\ThirdParty\...`) (los `__FILE__` de los mensajes de SDL y bgfx).
- **Por qué:** el `.gitignore` de SDL tiene la regla `*Targets.cmake`, pensada para sus propias compilaciones, y escondía ese archivo, que sí es parte del código. Las rutas las pone el compilador con la carpeta completa de cada archivo.
- **Cómo se resolvió:** el archivo se añadió a Git a la fuerza (`git add -f`); con MSVC, `/d1trimfile:<carpeta del proyecto>` quita esa parte de las rutas, que quedan como `\ThirdParty\SDL\...`.
- **Cómo se comprobó:** clon nuevo del repositorio público, `getFFmpeg.py` y `makeRelease.py`: compila y arma el paquete; en sus ejecutables ya no sale la carpeta donde se compiló.

## La voz "Alone in the Dark" de elegir personaje se cortaba (2026-12-03)

- **Qué pasaba:** al aceptar el personaje suena una voz que dice "Alone in the Dark" (`5204_a`, 5,7 s), y se cortaba a la mitad.
- **Por qué:** el vídeo del personaje empieza 128 fotogramas (2,1 s) después y, al empezar un vídeo de los menús, nosotros apagábamos todos los sonidos. El exe solo apaga la música y los sonidos que se repiten en bucle (`FUN_0049dc40` → `FUN_0049bbdd`); los demás siguen sonando encima del vídeo.
- **Cómo se resolvió:** `stopLoopingVoices` apaga solo los sonidos en bucle al empezar los vídeos de los menús.

## Aline empezaba con la ropa de otra parte del juego (2026-12-03)

- **Qué pasaba:** al empezar con Aline salía con la ropa que lleva en otros niveles.
- **Por qué:** el modelo del héroe se cargaba una vez, del archivo `Aline01` del nivel 1 (el modelo más grande). En el exe, cada archivo de nivel trae su propio modelo del héroe: `loadLevelData` (`0x44BEBD`) le pasa a `initHero` el número de modelo de `+0x38C` de la cabecera del `DRAM`. Aline tiene dos ropas: una en 86 archivos y otra en 13 (entre ellos `Aline01` del nivel 132, donde empieza). Carnby lleva el mismo modelo en todos.
- **Cómo se resolvió:** al cargar un nivel, si el archivo es el del héroe, su modelo pasa a ser el de `+0x38C` de ese archivo (si tiene el mismo esqueleto).

## Aline salía cortada en la radio del tejado (radio 98) (2026-12-03)

- **Qué pasaba:** en la escena de radio del principio de Aline (nivel 132), con la cámara 6 (la ventana de cerca) solo se le veía el brazo, en el borde derecho; en el original sale entera.
- **Por qué:** la orden 8 de las escenas (ir a un punto marcado) acaba cuando el camino que queda apunta en contra del recorrido desde la salida (`FUN_00438759`: producto escalar ≤ 0). El exe lo calcula en **3D**, con la altura; nosotros en el plano. El punto 1 está 87 cm por encima del suelo, así que en el exe Aline sigue unos 35 cm más allá del punto (y ≈ -955; en el vídeo del original, y ≈ -950) y nosotros la parábamos en y = -989: con una cámara tan cerca, esos 40 cm la sacaban de la imagen. Afecta a todas las escenas (radio y `cs\`) de los dos personajes que usan esa orden.
- **Cómo se resolvió:** la prueba de llegada usa las tres coordenadas, como el exe.
- **Cómo se encontró:** el registro de juego apunta ahora dónde se dibuja al héroe en la imagen de 640 × 480 tras cada cambio de cámara; con esa posición en dos cámaras del vídeo original se calculó dónde estaba Aline en el original.

## La revista del nivel 21 no se podía coger (2026-12-03)

- **Qué pasaba:** en el cuarto de la anciana (nivel 21, con Aline), al usar la mesa sonaba algo pero no se cogía la revista ni se leía; en el original se coge y se lee.
- **Por qué (dos fallos):** el script de la zona 4 da el objeto 143 y abre el libro con la función 111 pasando la ruta entera (`\book\LECT044`); nuestro lector de libros le añadía otra vez `book/` y buscaba `book/book/LECT044`: no lo encontraba y sonaba "no se puede". Afectaba a todos los libros que abren los scripts. Y al abrirse a mitad de un fotograma del juego, los modelos de la escena quedaban pintados encima de las páginas.
- **Después, al probarla, dos fallos más:** al cerrarla se cerraba el juego entero, porque el motor ponía de fondo una imagen vacía (nula) antes de volver a la cámara; ahora vuelve directamente a la cámara y el dibujo ignora las imágenes nulas. Y la página con la foto no mostraba el pie de foto: las páginas con imagen propia solo dibujaban la imagen; ahora llevan encima el texto de su recuadro (`<window>`), como el exe.
- **Cómo se resolvió:** como el exe, el lector recibe la ruta completa (`FUN_004312be`); el inventario la arma con `\BOOK\%s` (`FUN_00447cb1`) y los scripts la dan entera. Mientras se lee, cada fotograma quita la escena (`hideScene`). El registro dice ahora por qué no se abre un libro y si un script no pudo empezar por estar ocupados los 16.

## La linterna con el stick derecho no se paraba (2026-12-03)

- **Qué pasaba:** con el stick derecho un poco inclinado, la linterna seguía girando hasta el tope.
- **Por qué:** el stick se usaba como una velocidad, igual que las teclas.
- **Cómo se resolvió (propio, solo con mando):** la inclinación del stick es la posición de la linterna: un poco, un poco; al tope, el límite. Llega a ella a la misma velocidad que con las teclas.

## El monstruo del nivel 21 salía cortado en trozos (2026-12-03)

- **Qué pasaba:** en el cuarto de la anciana (nivel 21, Aline), la criatura del script (objeto 4, modelo 4, la que muere con la linterna) se veía en la cámara 1 como trozos naranjas cortados por las columnas y los muebles del primer plano, con los bordes dentados de la máscara. En el original se ve entera, algo transparente, por encima de esos muebles.
- **Por qué:** se dibuja con mezcla (transparente), y un modelo así no escribe su profundidad (`0x426070`/`0x4896E0`, marca 8 de `+0x15C`). El exe dibuja antes toda la malla de la escena, también los objetos del primer plano, y después los modelos (`0x489990`, `0x42189A`), así que lo transparente queda encima de lo que tiene detrás. Nuestro motor dibujaba el primer plano después de los modelos: sin la profundidad del monstruo, el primer plano lo pintaba encima. Pasaba con todo lo transparente o brillante de los modelos.
- **Cómo se resolvió:** los trozos sólidos de los modelos se dibujan antes del primer plano y los transparentes y brillantes después, probados contra su profundidad. Su sitio y su tamaño (pegado a la lente en la cámara 1) ya eran los del juego: se comprobó dibujándolo con `tools/aitd4data.py` y con el recorte a 10 cm del exe. El registro apunta ahora los objetos con modelo (cuándo se muestran, su animación y su sitio) y la animación de los actores.

## El monstruo del nivel 21 era siempre transparente y brillante (2026-12-03)

- **Qué pasaba:** la criatura se veía siempre naranja brillante y transparente; en el original solo destella (transparente y azulada, 0,67 s) cuando la alumbra la linterna, y si no tiene su color normal.
- **Por qué:** su material lleva la marca `0x04`. El motor la trataba como un brillo (la textura tal cual, a plena luz, sumada), una regla propia que se puso para el fogonazo de las armas. El exe (`0x4896E0`) suma ese material sin escribir profundidad (la `0x02`, a medias), pero **iluminado como el resto del modelo**; solo los modelos con la marca `0x20` de `+0x15C` salen a plena luz (`0x426070`: el color de sus puntos a 255). El destello al alumbrarla es la pieza 1 del objeto (función 133 del script), que pone su animación de propiedades 0 (mezclada, color plano, 666 ms); eso ya funcionaba.
- **Cómo se resolvió:** los materiales `0x02`/`0x04` se dibujan mezclados (manera 0 y 1 del juego) con la luz del modelo; el brillo a plena luz queda solo para los efectos de las armas (fogonazo, rayos y proyectiles: `PosedPiece::fullBright`, la marca `0x20`). El registro apunta ahora cuándo se enciende una pieza de un objeto y cómo cambia su aspecto.

## La pausa no paraba las voces y una conversación seguía en otra partida (2026-12-04)

**Qué pasaba:** con Esc en medio de una conversación, la frase seguía sonando hasta acabar y solo entonces se paraba la escena. Y si desde la pausa se salía al título y se cargaba otra partida, la conversación de antes seguía en la nueva.

**Por qué:** la pausa detenía el juego (los scripts y la escena de radio esperan), pero no el sonido ya lanzado. Y la escena de radio (`v.radio`) solo se terminaba al cambiar de nivel por un script (`goToLevel`); cargar una partida, empezar una nueva y volver al título no la paraban, así que seguía pidiendo sus voces en la otra partida.

**Arreglo:** `holdVoices` en `audio.cpp` congela los sonidos que suenan al abrir la pausa (los nuevos, los del menú, sí suenan) y los suelta al volver al juego (`showMenuScreen` con `Playing`). `endScenes` (escena de radio, héroe llevado por la escena, voz y subtítulo) se llama al cargar, al empezar partida y al volver al título, junto con parar todos los sonidos y los efectos de pantalla.

## La linterna se quedaba apagada después de la radio (2026-12-04)

**Qué pasaba:** con la linterna encendida, la tecla de la radio la apagaba (normal: el personaje cambia la linterna por la radio), pero al terminar seguía apagada.

**Por qué:** las escenas de `radio\` empiezan con la orden 28 (linterna apagada) y no la vuelven a encender; el exe hace lo mismo (`0x435751` cambia el interruptor y nadie guarda cómo estaba: al devolver la mano, `0x4497D4`, la luz sigue el interruptor).

**Arreglo (nuestro):** al empezar una escena de `radio\` se guarda si la linterna estaba encendida y al acabar se vuelve a encender si lo estaba. Las escenas de `cs\` no se tocan (pueden querer la linterna apagada).

## Un tirón al cambiar de cámara con fondos propios grandes (2026-12-05)

**Qué pasaba:** con fondos propios de 2560 × 1920 (JPG) y máscaras de 4096 × 4096 (PNG), el juego se paraba un momento en cada cambio de cámara; con los del juego, no.

**Por qué:** los tres archivos de la cámara (fondo oscuro, fondo de linterna y máscara) se leían uno detrás de otro en el hilo del juego, y la máscara se descomprimía como imagen de color (4 bytes por píxel, 64 MB) para quedarse luego con un solo byte. Medido: unos 160 ms por cambio en la versión optimizada (98 de ellos la máscara) y unos 640 ms en Debug. Además el archivo se leía byte a byte (`istreambuf_iterator`), muy lento en Debug.

**Arreglo:** `loadCustomCamera` lee los tres a la vez, cada uno en su hilo (`std::async`); la máscara se descomprime directamente en gris (`stbi_load_from_memory` con 1 canal) y los archivos se leen de una vez. Ahora unos 50 ms en la versión optimizada y unos 120 ms en Debug.

## Al abrir una puerta, cada pulsación de usar la volvía a abrir (2026-12-05)

**Qué pasaba:** al usar una puerta que cambia de escena (la de la cámara 14 del nivel 2, al nivel 28), si se seguía pulsando usar durante el fundido a negro, la puerta sonaba una y otra vez: cada pulsación volvía a arrancar su script.

**Por qué:** el script de la puerta toca sus sonidos, hace el fundido de la función 16 y cambia de nivel. En el exe esa función (`0x419571`) es un bucle que solo dibuja el fundido: el juego entero se para hasta que acaba, sin leer botones. El nuestro dejaba el juego en marcha y el script esperaba en otro hilo de scripts libre, así que el botón de acción podía arrancar el mismo script de la zona otra vez. Además quedaba un fotograma entre el final del fundido y el siguiente paso del script en el que una pulsación sí contaba.

**Arreglo:** la función 16 (y la orden 42 de las escenas de radio, que usa la misma función del exe) pide al mundo `fadeOutWaiting`: mientras dura, el bucle principal solo dibuja el fundido (nada se mueve, ningún botón cuenta, la música sigue), y en el fotograma siguiente no cuenta ningún botón hasta que los scripts siguieron. Comprobado pulsando usar cada 50, 100 y 150 ms en esa puerta: el script se arranca una sola vez.

## El candado sin código: había que salir con Esc (2026-12-05)

**Qué pasaba:** en la verja del nivel 30 (cámara 3), sin el código, salía a la vez la pantalla del candado inactivo y, escondido detrás, el mensaje "La verja está cerrada con un candado de combinación". Usar no parecía hacer nada; había que salir con Esc. En el original sale primero el candado con el mensaje y, tras usar, el candado inactivo con "No tengo el código"; usar lo cierra.

**Por qué:** las funciones de mensaje 107, 109 (la caja de textos, `0x43CE5F`) y 154 (subtítulo, `0x43D661`) son en el exe bucles propios: el script espera ahí hasta que se cierra el mensaje. Las nuestras ponían el mensaje y el script seguía, así que abría la pantalla de puzle `int\Mg200_02` (función 104) encima, y la pulsación de usar se la quedaba el mensaje escondido.

**Arreglo:** 107, 109 y 154 dejan el script esperando (`Retry`) hasta que el mensaje se cierra. Dentro del candado inactivo, usar ya va a su script 1008, que toca un sonido y cierra la pantalla con un temporizador de 2,5 s (script 2003), como en el original.

## Máscaras propias con el borde en escalones (2026-12-06)

**Qué pasaba:** con las máscaras propias grandes (`UserData\Masks`, 4096 × 4096), lo que tapa al personaje (barandillas, sillas) tenía el borde en dientes de sierra.

**Por qué:** el motor lee la máscara píxel a píxel y corta en "tapa o no tapa" (como el juego, cuyas máscaras son duras), así que el borde suave del PNG se perdía y el corte salía en escalones a la resolución de la ventana; el antialiasing no suaviza un `discard`.

**Arreglo:** solo con las máscaras del jugador: la máscara se lee suavizada (filtro lineal) y en el sombreador del primer plano su borde se mezcla sobre lo de detrás (transparencia), de uno o dos píxeles de la ventana de ancho (`fwidth`), centrado un poco por debajo de la mitad para que donde se juntan dos objetos no se vea lo de detrás. Las máscaras del juego siguen igual que en el original.

**También:** lo que solo sale en la versión iluminada del fondo (el sarcófago de la cripta, nivel 2, cámaras 2 y 11) se muestra donde llega la luz, y la imagen de la luz se calcula a 640 × 480 como en el juego: con los fondos propios su borde salía en escalones de un píxel del juego. Con las máscaras propias esa imagen se hace 4 veces más grande (2560 × 1920).

## No se podían empujar los muebles (2026-12-06)

**Qué pasaba:** en el nivel 3, cámara 14, al ponerse junto al armario y usar, no pasaba nada; en el original Carnby lo empuja, el armario se desliza y deja ver una puerta.

**Por qué:** dos fallos. (1) El script de la zona (zona 3, acción) solo empuja si la función 79 dice que **adelante está mantenido**; la teníamos al revés (con 1 dábamos los botones recién pulsados, y el ejecutable da los mantenidos, `FUN_004a4613`, los mismos con los que anda el héroe). (2) El armario (modelo 3 del banco del nivel) tiene una tabla de identificadores de animación más corta que una fila (4 números en vez de 10) y el lector descartaba esa fila: la animación 2 (deslizarse) no se encontraba y el armario no se movía.

**Arreglo:** la función 79 como el ejecutable (0 recién pulsados, 1 mantenidos) y el lector de identificadores lee también la última fila aunque esté a medias (el resto, ninguno). Sirve para todas las zonas que empujan: nivel 1 (zonas 0, 2 y 3) y nivel 3 (zonas 0, 3 y 11). Se empuja como en el original: andando hacia el mueble (adelante mantenido) y pulsando usar.

## El reflejo del espejo se salía por encima del marco (2026-12-06; también en GOG)

**Qué pasaba:** en el espejo del vestíbulo (nivel 3, cámaras 1 y 19), el reflejo de Carnby y el de la estatua se dibujaban por encima del marco. Pasa igual en el juego original.

**Por qué:** el juego recorta el reflejo con un **rectángulo** (`glScissor`, `0x489280`, el `+0x24` del espejo de la escena), pero el espejo se ve en perspectiva y torcido: el rectángulo que lo rodea incluye trozos del marco y de la pared.

**Arreglo (propio):** la malla de la escena de la cámara tiene un **agujero justo donde está el cristal** (los polígonos de la pared lo rodean). Al cargar la cámara se dibujan los triángulos de la malla en una máscara del rectángulo, 4 veces más fina que la imagen de 640 × 480. Lo que queda sin cubrir (el trozo más grande) es el cristal, y el sombreador de los modelos descarta los puntos del reflejo que caen fuera (`s_glass`, `u_glass`). Sirve para 13 de los 15 espejos; en dos (nivel 10, cámara 12, y nivel 13, cámara 2) la malla no tiene agujero y queda el rectángulo del juego. En el espejo del vestíbulo el agujero incluye además la franja de arriba del marco, y se recorta a mano (tabla de `mirrorGlass`: 22 píxeles en la cámara 1 y 4 en la 19).

**Movimiento de labios: quién habla, y caras que faltaban** (2026-12-06):
- *La héroe de la torre no movía la boca*: su línea de la boca está 1 mm más arriba que en el resto del juego. Se aceptan 2,5 mm de diferencia al reconocerla.
- *La anciana y otras personas sin labios*: eran objetos del nivel, no personajes de la escena. Se revisaron las cabezas de todos los modelos y los objetos ya pueden hablar.
- *El anciano solo estiraba la mandíbula*: el labio de abajo se buscaba desde 1 cm bajo la boca y su labio está más cerca. Ahora se busca desde 1,5 mm; las demás caras quedan igual.
- *El tono de cada cara estaba cambiado de fila* (al anciano le tocaba el de la anciana): se ordenaron.
- *Con el herido se confundía quién hablaba*: los dos hombres tienen voces del mismo tono (de 92 a 183 Hz), así que adivinar por el tono no sirve. Las escenas de la PS2 sí dicen quién habla (órdenes 55-60), y ahora una tabla propia con esos números decide en las 1350 frases; solo se adivina si una frase no está en la tabla. En las escenas de radio se corrige con el tono un descuido de la PS2 (en la torre abre la boca de la héroe una frase antes de tiempo).
- *La boca de Aline era demasiado ancha*: ahora se abre en óvalo y las comisuras se cierran 1,1 cm.

**Arma recién cogida: vacía en el inventario, llena al apuntar** (2026-12-07):
- *Qué pasaba*: al coger la escopeta de tres cañones (nivel 2, cámara 7), el inventario la mostraba con 0 balas, pero al apuntar salía llena. Con una partida cargada, también el revólver salía con 0.
- *Por qué*: el motor guardaba las balas del cargador aparte, en el visor, y no las llenaba al coger el arma. Si un arma no tenía cuenta, el inventario suponía 0 y la mira y el disparo suponían lleno. Tampoco se guardaban en las partidas.
- *Arreglo (como el juego)*: el cargador va dentro del inventario, como en el ejecutable (`0x448D31`). Coger un arma la llena (`0x4490D1`), y el inventario, la mira y el disparo leen la misma cuenta. Las partidas guardan los cargadores (línea `clips`); las anteriores, que no los tienen, cargan sus armas llenas, como se veían al apuntar.

**Los perros del nivel 131 desaparecían a la vista** (2026-12-07):
- *Qué pasaba*: tras el vídeo de los perros, Carnby se da la vuelta y cambia la cámara; los perros, que corren a su punto del mapa de caminos y se van al llegar, seguían a la vista en la cámara nueva y se esfumaban.
- *Por qué*: el motor los daba por llegados a 50 cm de su punto; el juego, a 150 cm (`+0x25E`, del constructor del actor `0x4509C0`; solo Obed transformado usa 50). Además, un camino de menos de dos puntos cuenta como llegado al instante (`0x453A6F`), y eso no se hacía.
- *Arreglo (como el juego)*: la distancia de llegada de cada clase y la regla del camino corto. Llegan antes y ya no se les ve irse (el usuario lo dio por bueno; la décima de segundo que aún queda parece cosa de la versión de GOG).

**La música de tensión del primer vídeo del nivel 131 a veces no sonaba** (2026-12-07; también pasa en la versión de GOG):
- *Qué pasaba*: al empezar el vídeo de los perros, el script pide la sección 4 de la música (tensión); al acabar, 1,8 s después, como ya no hay perros, pide la 6. La música solo cambia de sección al llegar al final de la que suena, y el juego (`0x499589`) guarda una sola sección pedida: si la 4 aún no había llegado a sonar, la 6 la sustituía y la tensión se perdía. Dependía de en qué punto de su sección iba la música.
- *Arreglo (propio)*: el reproductor recuerda qué sección suena (`sectionPlaying`); una sección pedida mientras otra pedida aún espera su turno se pone en cola y suena al acabar esa (`chooseSection`). La tensión suena una vez entera y después la música tranquila. El registro apunta cada sección pedida (`music channel N section S`) y cada una que empieza a sonar (`plays section S`).
- *Y además, el volumen*: esa música (`intro_c1`, canal 3) la arranca el nivel 30 a volumen 0; su script numerado 6 la sube a 80 en 4 s y pone un reloj de 2 minutos que lanza el 5, que la baja a 0 en 15 s. El nivel 131 no toca su volumen: si se tardaba más de 2 minutos en llegar al vídeo, la tensión sonaba a volumen 0 (y las partidas guardadas así la conservan). Arreglo (propio): una sección elegida por un script en un canal que se quedó en silencio lo devuelve en 4 s a su último volumen oído (guardado en las partidas como `musicheard`; sin él, 80, el del nivel 30). El registro lo apunta (`silent: back to`).
- *De paso*: los actores mandados por los scripts a un punto recorren el camino como el juego (`0x453A6F`): de punto en punto, al siguiente solo a 150 cm del actual y si lo ven; antes iban directos a la meta en cuanto la veían y llegaban antes.

**El monstruo que persigue a Carnby no salía detrás de la reja del nivel 140** (2026-12-07):
- *Qué pasaba*: en el nivel 141 un OPHTALMICIDE persigue al héroe; al abrir la reja se pasa al nivel 140, y en GOG el monstruo se queda al otro lado de los barrotes atacando. Aquí no salía.
- *Por qué*: el monstruo de detrás de la reja es otro, el actor 0 del nivel 140, que su script del nivel saca solo con la marca 104:11. Esa marca la pone el **script de salida** del nivel 141 (`+0x18` del `DRAM`, si su actor 0 no ha muerto), y el motor no ejecutaba los scripts de salida de ningún nivel (37 los tienen).
- *Arreglo (como el juego)*: al ir a otro nivel, primero su script de salida, cumplido al momento con los actores aún presentes (`0x44BB59`, `0x462A0D`). `tools/listScripts.py` los muestra ("leave level script").
- *De paso*: el registro apuntaba la misma sección de música en cada fotograma (un script del nivel 141 la pide sin parar); ahora solo los cambios.

**Los monstruos no se acordaban de nada al volver a un nivel, y el de detrás de la reja no se acercaba** (2026-12-07):
- *Qué pasaba*: al volver al nivel 141, el OPHTALMICIDE que perseguía a Carnby no estaba (en GOG está en su sitio, mordiendo el cuerpo del perro, y al ver al héroe vuelve a atacar). Y en el nivel 140 el de detrás de la reja se iba a un lado en vez de acercarse a Carnby por detrás de los barrotes.
- *Por qué*: el motor no guardaba el estado de los actores al salir de un nivel (el juego guarda 8 bytes por actor: presencia, comportamiento, vida...; `0x4555EF`/`0x455422`). Y hacía el camino de los monstruos a su manera: con un solo punto del mapa de caminos iba a ese punto, y si veía la meta iba directo; el juego, con un solo punto, no hace camino y va hacia el héroe.
- *Arreglo (como el juego)*: `rememberActors`/`recallActors` al salir y entrar de un nivel y en las partidas (clave `actors`); `goTo` y `followWay` de los cerebros como `0x45393B` y `0x453A6F`, para todas las clases.

**Video: la resolución cambiaba al pasar de pantalla completa a ventana, y salía dos veces 1080** (2026-12-07):
- *Qué pasaba*: el menú guardaba dos resoluciones, el ancho de la ventana y la altura de dibujo de la pantalla completa, y al cambiar de modo mostraba la del otro. "Pantalla (1920 × 1080)" y "1920 × 1080" aparecían juntas en un monitor de 1080.
- *Arreglo (propio)*: una sola resolución, una altura, para los dos modos. En pantalla completa se dibuja a esa altura con la forma de la pantalla; en ventana, la ventana es 4:3 a esa altura (la más grande que quepa si no cabe, sin perder la elección) y también se dibuja a esa altura. La altura igual a la del monitor ya no se ofrece aparte de "Pantalla". El valor `window=` de `settings.ini` desaparece.

**El PHOTOSAURE se atascaba contra las paredes al perseguir** (2026-12-08):
- *Qué pasaba*: en el nivel 17 un PHOTOSAURE pasaba más de 10 segundos "persiguiendo" a Carnby sin moverse, empujando una pared.
- *Por qué*: su cerebro se hizo a mano al principio, antes de copiar los de las demás clases, y se quedó a medias: perseguir (2) iba siempre en línea recta hacia el héroe, sin mirar si había pared, y no usaba el mapa de caminos del nivel. Además: con el héroe herido no retrocedía, y su animación de aparecer se veía también con la orden 1 de los scripts (unos 5 s quieto), y el empujón que separa al monstruo del héroe podía meterlo dentro de una pared.
- *Arreglo (como el juego)*: su cerebro (`0x45CE8F`) copiado entero en `core/monsterBrains`, con las demás clases: con pared en medio pasa a 4 y llega por el mapa de caminos; deambula (3) por puntos al azar; retrocede por el mapa (0x11); huye de la linterna; con el héroe herido o agarrado se aparta. La animación de aparecer, solo con la orden 2 (para todas las clases, `0x451012`). El empujón entre los dos cuerpos se para en las paredes.

**Tras cada disparo el héroe se quedaba unos 2 s apuntando, sin poder correr** (2026-12-08):
- *Qué pasaba*: con algunas armas (de Aline y de Carnby), después de cada disparo el héroe seguía en el estado de disparar unos 2 segundos aunque se soltara el gatillo; no se podía correr ni huir.
- *Por qué*: el disparo de pie esperaba a que acabara la animación entera (1947 ms). En el juego, `setModelAnimation` avisa aparte (valores 4 y 8, `0x4279C0`) cuando acaba un grupo con reloj propio o una mezcla, y el estado de disparar (10 en `0x436236`) sale con cualquier aviso: el retroceso del brazo es una mezcla de unos 400 ms. Andando ya se hacía, pero mirando los grupos fijos, que estas armas no tienen.
- *Arreglo (como el juego)*: el disparo, de pie y andando, dura lo que el más corto de sus grupos con reloj y sus mezclas (si no tiene, su primer grupo fijo), o la animación si acaba antes.

**El hombre de la bata del nivel 5 flotaba en la escena con Aline** (2026-12-08):
- *Qué pasaba*: en la escena de radio `cs\a104_001` (nivel 5, cámara 5) el personaje de la escena se veía unos 58 cm por encima del suelo.
- *Por qué*: su modelo tiene la raíz (hueso 0) a 58,8 cm en reposo, y sus animaciones dan la cadera (hueso 1) a 100 cm contando desde el suelo. El juego llena de ceros la pose de los huesos al preparar el modelo (`0x4254D0`) y al animar nunca escribe el hueso 0 (`0x4279C0`: su pista solo mueve el cuerpo), así que la raíz queda en 0. Nosotros le dejábamos su altura de reposo y se sumaba.
- *Arreglo (como el juego)*: mientras anima, la raíz va en 0 para todos los modelos. En los héroes no cambia nada (su raíz ya está en 0).

**Al abrir F1 se pulsaba solo el botón que estaba bajo el ratón** (2026-12-08):
- *Qué pasaba*: si al pulsar F1 el ratón estaba encima de un botón del menú de herramientas, ese botón se activaba (por ejemplo, se apagaba una opción) sin hacer clic.
- *Por qué*: al abrir el menú se daba el botón del ratón por "pulsado", así que en la imagen siguiente, al verlo suelto, contaba como un clic.
- *Arreglo*: al abrir se toma el estado real del botón; un clic solo cuenta si se pulsa y se suelta dentro del menú. Además, en las pruebas (`--test-steps`) se ignora la posición del ratón del usuario.

**Partida nueva con Aline sin la escena de radio del tejado** (2026-12-08):
- *Qué pasaba*: tras cargar una partida de Aline, salir al título y empezar una nueva con Aline, en el tejado del nivel 132 no salía la radio (`\radio\98`) al entrar en la zona 0.
- *Por qué*: la zona 0 lanza la escena solo si el bit 12 de la variable 4 de los scripts está a 0, y luego lo pone a 1. Las variables de los scripts de la partida (0x418 bytes) no se borraban al empezar partida nueva (solo el estado de la partida), así que venían de la partida cargada antes, donde Aline ya la había oído.
- *Arreglo*: `startNewGame` pone a 0 también las variables de los scripts. Cerrar y abrir el juego también lo evitaba (al arrancar, todo empieza a cero).
**"DOCUMENTOS" cortado en el inventario** (2026-12-08):
- *Qué pasaba*: en español, la última pestaña del inventario se salía por el borde derecho de la pantalla ("DOCUMENT...").
- *Por qué*: el juego pone los nombres de las pestañas siempre en la misma columna (x = 0x1C8 de 640, `FUN_004442a8`) sin mirar su ancho; en inglés "DOCUMENTS" cabe por poco, en español no.
- *Arreglo (propio)*: si un nombre no cabe hasta el borde, se estrecha a lo ancho lo justo para que quepa, con la misma altura que los demás.

## Los golpes al héroe no hacían sangre y el avance de las animaciones con giro se torcía (2026-12-08)

**Qué pasaba:** con los perros (nivel 33) el usuario veía que se lanzaban sin hacer daño salvo al agarrar el brazo, y que un golpe no tenía animación ni sangre.

**Por qué:** el golpe del salto del perro se calcula como en el original y falla igual: muerde cuando el perro ya ha girado y la heroína le queda a unos 23° (el original pide menos de 20°; ver `docs/ALONE4_EXE.md`). La animación de herido ya salía con los golpes que acertaban, pero la sangre no existía: el juego suelta el sistema de partículas del byte `+0x3F9` del nivel en el hueso 3 del héroe (`0x43ACDA`). Además, el avance de una animación que gira se giraba con el rumbo actual, y el juego lo gira con el rumbo con que empezó la animación (`0x451C79`), porque el sitio de la raíz va en ese marco.

**Arreglo:** la sangre del héroe en cada golpe que acierta (no en los mordiscos estando agarrado, como el juego), y el avance de la raíz girado con el rumbo del principio de la animación, para el héroe y los actores.

## Al morir, el nivel volvía a empezar en vez de acabar la partida (2026-12-08)

**Qué pasaba:** al morir con los perros del nivel 33, a los pocos segundos el juego ponía a la heroína en la entrada del nivel con la vida llena y los perros en sus sitios de salida.

**Por qué:** era un apaño provisional nuestro (volver a leer el nivel a los 3 s). El juego, cuando el héroe ya está tumbado (`+0x4D`, la hora guardada en `+0x33C`), espera 5 s o la tecla de usar y acaba la partida como perdida (`readHeroControls` → `0x44D344` con 1): la imagen `\DOC\GAMEOVER` y luego el título, desde donde se carga una partida.

**Arreglo:** como el juego: 5 s después de caer (o al pulsar usar), la música y los sonidos del nivel se paran, GAME OVER se ve 7 s justos (las teclas no lo saltan, `0x4A44EF` con 7000 y sin botones; antes lo cerraba cualquier tecla) y luego el título. El juego no tiene música propia de GAME OVER ni fundido.

## El dictáfono no se podía consultar y "DOCUMENTOS" seguía cortado en su título (2026-12-08)

- **Qué pasaba:** con Carnby, consultar el dictáfono en los documentos del inventario no abría nada. Y al entrar en los documentos, el título rojo salía cortado ("DOCUMENTO").
- **Por qué:** en la tabla de documentos del inventario, el dictáfono (objeto 27) lleva una marca que dice que no es un libro: el exe (`0x447CB1`) abre con ella la **pantalla de puzle** `\BOOK\MGDICTA` (`0x473A1A`, con valor 0). Nosotros lo abríamos siempre como libro, y ese archivo no lo es. El título rojo de la parte usa otra columna (`0x1C0`) que las pestañas, y el arreglo anterior solo había estrechado las pestañas.
- **Cómo se resolvió:** con la marca, el inventario se oculta y se abre la pantalla de puzle del dictáfono (play reproduce la grabación de Fiske; expulsar la cierra y se vuelve al inventario donde estaba, como el exe). El título rojo se estrecha igual que las pestañas si no cabe. El registro de juego apunta ahora también los libros que se abren (antes solo los que fallaban).
- **Comprobado:** los 30 libros y revistas que abren los scripts de todos los niveles (Carnby y Aline) existen en `book\`, y las tablas de documentos de los dos inventarios están completas (38 cada una).

## Los monstruos no aparecían, ni se iban, ni volvían por sí solos (2026-12-08)

- **Qué pasaba:** 21 monstruos (PHOTOSAURE, ARRACHEUR, OPHTALMICIDE y perros TYNDALOS, en los niveles 79 a 115, con Carnby y con Aline) no salían nunca, o no se iban, o muertos no volvían; solo aparecían si los llamaba un script.
- **Por qué:** en el original, un monstruo con 2 o más **sitios de aparición** en su registro (`0x451012`) aparece solo con su efecto cuando el héroe se acerca a uno, se va si el héroe o él se alejan (salvo los sitios con la marca 1) y, muerto, vuelve en **otro** sitio pasado su tiempo. Estaba estudiado, pero sin hacer y fuera del plan.
- **Cómo se resolvió:** se leen los sitios del registro y `actorPlaces` (`core/actorBrain`) hace cada fotograma lo mismo que el exe, con su reloj y sus órdenes; la cola de órdenes de los actores pasó de los scripts al motor para usarla los dos. De paso, la orden 6 (revivir) devuelve la vida, como el exe. El registro de juego apunta cuándo aparece, se va o vuelve cada uno y en qué sitio.
- **Comprobado:** en el nivel 87 (Carnby) los dos OPHTALMICIDE aparecen en su sitio con el destello azul, se van si el héroe se aleja, y uno muerto vuelve en el otro sitio al llegar el héroe.

## El ruido del golpe del TRICERAPTOR y la vibración que seguía (2026-12-08)

- **Qué pasaba:** el golpe del TRICERAPTOR (nivel 6, Carnby) no tenía su ruido en bucle ni soltaba al héroe al acabar; y la vibración del mando seguía al abrir el inventario, el mapa, la pausa, al cambiar de cámara o al coger un objeto.
- **Por qué:** el momento `0x309` de las animaciones de los monstruos no se atendía. Y `0x43540E`, que el exe llama en todos esos sitios, se había apuntado como "el personaje reacciona" sin mirarla: en realidad para los motores de vibración.
- **Cómo se resolvió:** `0x309` con valor arranca el sonido 8 del tipo en bucle; con 0 lo para y suelta al héroe, como `0x435519` con 20000. `stopPadRumble` para la vibración en los mismos sitios que el exe. Revisados también los otros tres "sin hacer" de la lista: estaban hechos y sus comentarios eran viejos.

## El monstruo que se quedaba congelado al cargar la partida (2026-12-08)

- **Qué pasaba:** en el nivel 141 (Carnby, la terraza), si se guardaba mientras el OPHTALMICIDE desaparecía con su haz de luz, al cargar se quedaba quieto y dibujado, sin moverse ni atacar.
- **Por qué:** al guardar, un actor que se va (presencia 4) se apuntaba como ausente pero seguía marcado como visible. Un actor ausente no piensa, pero se dibujaba en su primera postura.
- **Cómo se resolvió:** como el exe (`0x4555EF`: presencia 4 → 0 y `+0x27C` = 0), al guardar se apunta ausente y oculto. Las partidas guardadas antes con el fallo se arreglan al cargar: un actor ausente nunca se dibuja.

## Debug se cerraba al cambiar de API gráfica (2026-12-09)

- **Qué pasaba:** en la versión Debug, elegir otra API en Vídeo (o F2) cerraba el juego con "abort() has been called". En RelWithDebInfo funcionaba.
- **Por qué:** para tener bgfx en el hilo del programa se llamaba a `bgfx::renderFrame()` antes de `bgfx::init`. Tras un `bgfx::shutdown`, bgfx deja su marca de hilo a 0, pero recuerda que `renderFrame` ya se llamó; la segunda llamada falla su comprobación de "hilo de dibujo", que solo existe en Debug, y bgfx aborta.
- **Arreglo:** bgfx se compila sin hilo de dibujo propio (`BGFX_CONFIG_MULTITHREADED` apagado en `CMakeLists.txt`), que es como ya funcionaba, y se quita la llamada a `renderFrame`.
- **Cómo se comprobó:** Debug, nivel 21, pausa → Opciones → Vídeo: Direct3D 11 → 12 → Vulkan → 11 y vuelta al juego, sin cierres y con el fondo y los menús bien.

## El relámpago iluminaba el aire alrededor de la torre (2026-12-09)

- **Qué pasaba:** en el tejado del nivel 132 (cámaras 3 y 4), con cada relámpago se iluminaba, además de la torre del fondo, un trapecio de cielo alrededor de su aguja. Con los relámpagos débiles parecía un halo fijo.
- **Por qué:** el juego pone el relámpago como una luz que alumbra **la malla de la escena**, igual en todos sus puntos, y donde la malla recibe luz suma la imagen iluminada. La malla de la torre es un cono tosco, más ancho que la aguja, y la imagen iluminada del juego tiene el cielo más claro que la oscura (unos 40 frente a 5). Dentro del cono se veía ese cielo claro con la forma de la malla. El original hace lo mismo (`0x4061B0` copia la imagen iluminada en el rectángulo entero de cada trozo de la malla, `0x406690`): no lo causaban los fondos HD. Pasa en cualquier cámara de exterior donde la malla no coincida con el dibujo; con la linterna casi no se nota, porque la malla acaba donde su luz se apaga.
- **Arreglo (propio):** el relámpago ya no alumbra la malla: es un destello de toda la imagen con la misma fuerza que el juego da a la malla (2 × su color, hasta 1), el cielo incluido, así que no puede dibujar la forma de ningún trozo de malla (`setFlash` del renderer, `u_light.x` en `litColour`). A los personajes y monstruos los sigue alumbrando como antes. Se probó antes otra vía, buscar el cielo desde el borde de arriba y quitarle la luz: en el tejado acertaba, pero en las salas con paredes lisas se comía paredes enteras (323 de 1206 cámaras tocadas), así que se descartó.
- **Cómo se comprobó:** nivel 132, cámara 3, capturas seguidas durante la tormenta: el destello ilumina el tejado, la torre y el cielo a la vez, sin el trapecio.

## La música se paraba un momento al cambiar de cámara (2026-12-09)

- **Qué pasaba:** con la música de tensión sonando, al cambiar de cámara se notaba un pequeño parón, y la música se quedaba quieta lo que duraba y luego seguía.
- **Por qué:** nuestro reproductor avanzaba la música en cada fotograma. Cambiar de cámara hace un fotograma lento (cargar el fondo HD: unos 170 ms en Debug), y durante él no sonaba ninguna nota nueva; además, el paso siguiente se recortaba a 100 ms, así que se perdía ese tiempo. El juego no lo hace así: su secuenciador es un temporizador, 200 veces por segundo, aparte de los fotogramas (`0x4987F2`).
- **Arreglo:** la música tiene su propio reloj en un hilo (`MusicPlayer::clockLoop`, cada 2 ms, por el tiempo real). El juego solo dice en qué fotogramas la deja sonar (`run`, donde antes la avanzaba) y, al empezar cada uno, si el anterior no la dejó (la pausa, los vídeos...), se para (`frameStart`). Lo que el reloj toca a la vez que el juego va protegido: el reproductor con un cerrojo, la lista de sonidos cargados (`sampleNamed`), la lista de muestras del mezclador (`playSound`) y el registro (`playLogLine`).
- **Cómo se comprobó:** con registros temporales de cada nota y de cada fotograma lento: en un fotograma de 120 ms sonaron dos notas durante el parón (antes, ninguna podía). La pausa la sigue parando y el juego se cierra bien.

## Versión de Linux: lo que fallaba al llevar el motor (2026-12-09)

- **Los shaders no compilaban en Linux** ("#include syntax error"): los `.sc` y `.sh` tenían finales de línea de Windows (CRLF), y el preprocesador de `shaderc` en Linux no acepta el `\r` en un `#include`. Arreglo: `.gitattributes` los deja siempre con LF (`*.sc`, `*.sh text eol=lf`).
- **No enlazaba**: usaba las bibliotecas de FFmpeg de Windows (`.lib`). Arreglo: `tools/getFFmpeg.py --linux` baja las de Linux (las mismas de BtbN, versión 8.1, LGPL) a `ThirdParty/ffmpeg-linux`; sus `.so` van junto al programa y este las busca ahí (`RPATH $ORIGIN`), como las DLL en Windows.
- **El juego se cerraba sin dibujar nada**: a bgfx solo se le daba la ventana de Windows. Arreglo: `nativeWindow()` da en Linux la de Wayland (pantalla y superficie) o la de X11 (pantalla y número de ventana); SDL prueba primero Wayland, como Alone (en escritorios Wayland, algunas libX11 fallan dentro de SDL).
- **Los archivos del juego no se encontraban**: el juego los nombra como Windows (`\menu\menu2`, mayúsculas cualquiera) y Linux necesita `/` y las mayúsculas exactas. Arreglo: `util/gamePath` cambia `\` por `/` y busca cada carpeta y archivo sin mirar mayúsculas; se usa donde se abren los archivos del juego (`readDataFile`, voces, vídeos, la comprobación del launcher).
- **OpenGL: el primer plano salía dado la vuelta** (y la luz de la linterna y las sombras suaves también, aunque se notaba menos). OpenGL guarda las imágenes que dibuja el motor (la de la luz, las de las sombras) con la fila de abajo primero, y su `gl_FragCoord` cuenta desde abajo. Arreglo: `drawnImagePlace` (shaders/drawnImage.sh) les da la vuelta al leerlas solo en OpenGL, y el rectángulo de la imagen y el del cristal del espejo se pasan contados desde abajo (`originBottomLeft`). Y bgfx pide OpenGL 3.3 con shaders GLSL 1.50 (`BGFX_OPENGL_VERSION 33`), en vez del 2.1 que en Alone daba cuadros negros.

## El código público no compilaba al clonarlo (2026-12-10)

- **Qué pasaba**: en un clon nuevo del repositorio público, CMake se paraba en `ThirdParty/SDL/CMakeLists.txt:74`: no encontraba `cmake/sdltargets.cmake`. Se vio al compilar la versión de Mac en GitHub.
- **Por qué**: el `.gitignore` de SDL esconde `*Targets.cmake`. En este repositorio el archivo se añadió a mano (`git add -f`, desde public-11), pero al llevar los cambios al público con `git apply` + `git add -A`, el `add` se lo saltaba en silencio. En los PC donde se compila ya estaba, así que no se notaba.
- **Arreglo**: añadido con `git add -f` también en el repositorio público. Comparando la lista de archivos de los dos (`git ls-tree -r --name-only main`), era el único que faltaba (aparte de las notas de trabajo, que no se publican).

## Versión de Android: lo que fallaba al llevar el motor (2026-12-10)

- **Dos copias de `stb_image` en una sola biblioteca**: en Android el juego y el launcher van juntos en `libmain.so`, y los dos traían la implementación de `stb_image` (`pictureFile.cpp` y el launcher). Arreglo: la del launcher es privada de su archivo (`STB_IMAGE_STATIC`), como la del juego.
- **Dos `GameLanguage`** (el del launcher y el de `core/gameTexts.h`) chocaban en la misma biblioteca. Arreglo: el del launcher se llama `EditionLanguage`.
- **No enlazaba**: faltaban las bibliotecas de Android que usa bgfx para OpenGL ES (`EGL`, `GLESv3`) y las de la ventana y el registro (`android`, `log`). Arreglo: se añaden en `src/CMakeLists.txt` solo para Android.
- **El móvil rechazaba la instalación por cable** (`INSTALL_FAILED_USER_RESTRICTED`, en un Xiaomi con "Instalar vía USB" encendido): el aviso de confirmación sale en la pantalla del móvil y, si está bloqueada o no se ve a tiempo, el sistema cancela solo. Con la pantalla encendida, `adb install` funcionó. Desde Git Bash, las rutas del móvil (`/sdcard/...`, `/data/local/tmp/...`) se convierten en rutas de Windows: hay que usar `MSYS_NO_PATHCONV=1`.
- **Los vídeos casi no se podían saltar** y el mando táctil solo salía al jugar: el toque era un clic que se leía preguntando a SDL si el botón estaba pulsado en ese fotograma, y un toque rápido empezaba y acababa entre dos fotogramas. Arreglo: el mando táctil se ve desde el arranque (vídeos y menús también; A o Pausa saltan los vídeos) y el "ratón" del dedo lo lleva `touchControls`: un toque cuenta como pulsado al menos en el fotograma en que llegó, y un toque sobre un botón del mando nunca llega como clic al menú de debajo.

## El menú de herramientas (F1): el escritorio detrás, demasiado grande y sin mando (2026-12-10)

- **Se veía el fondo de Windows al abrirlo** (pantalla completa con Vulkan): la capa de nuestros menús escribía también la transparencia (`BGFX_STATE_WRITE_A` con mezcla), y el oscurecido semitransparente detrás del panel dejaba la imagen final con transparencia menor que 1, así que la ventana se veía medio transparente. Arreglo: esa capa solo escribe color (`drawUiLayer`).
- **Era más alto que la pantalla**: sus medidas estaban pensadas para una ventana de 720 y, con 9 botones, ocupaba un 120 % del alto. Arreglo: medidas propias (referencia 960), botones más bajos y menos espacio; las notas largas se parten en líneas.
- **El mando no movía la elección**: la cruceta y el stick sí llegaban (lo mostró `play.log`, con una línea nueva "tools menu: ..."), pero el ratón quieto encima de un botón volvía a elegirlo en cada fotograma. Arreglo: el ratón solo elige cuando se mueve o hace clic.
- **Back abre el menú y RB el mapa** (antes al revés), como en Alone; el mando táctil de Android sigue igual para el jugador.

## Controller Setup de la pausa: la línea de ayuda encima de las filas (2026-12-10)

- "ENTER to accept – ESCAPE to go back" se dibujaba en y 360 también en Controller Setup, sobre la fila FREELOOK. El original (FUN_0045ac32) no dibuja ninguna línea de ayuda en esa pantalla, solo la cabecera en y 70 y las filas. Arreglo: quitada en las dos páginas (teclado y mando). La cabecera también tapaba la primera fila (en español, con "CONFIGURAR CONTROLES < TECLADO >", sobre "W,Up"): el original centra las 14 filas en la pantalla y en 640 × 480 la primera cae a la altura de la cabecera. Arreglo propio: las acciones empiezan debajo de la cabecera y van un poco más juntas hasta "Restaurar", que queda donde el juego. En la página del mando, letra algo menor para que "BACK HERRAMIENTAS" no toque el borde.

## B (o Esc) al cerrar el menú F1 abría la pausa (2026-12-10)

- Con el menú de herramientas abierto durante el juego, B lo cerraba, pero esa misma pulsación seguía hasta el juego y abría la pausa (y en un menú, retrocedía una pantalla). `toolsFrame` devolvía "no es mío" al cerrarse. Arreglo: la tecla que lo cierra se gasta ahí.

## Paquetes de Windows y Linux cinco veces más grandes que los de Android y Mac; el apk sin licencias (2026-12-10)

- **Qué pasaba**: Windows y Linux llevaban el FFmpeg completo de BtbN (todos los formatos: unos 110 MB de DLL o .so; el zip pesaba 58 MB), mientras que Mac y Android llevaban el pequeño, hecho por nosotros solo con lo de los vídeos Bink (menos de 1 MB). Además el apk de Android no llevaba los textos de licencia que sí van en los otros paquetes (el proyecto, FFmpeg, SDL, bgfx, Dear ImGui, zlib y la letra Inter).
- **Arreglo**: `tools/getFFmpeg.py --windows` compila el FFmpeg pequeño para Windows en WSL con MinGW-w64 (las DLL solo dependen de Windows: libgcc dentro, hilos propios de FFmpeg; las bibliotecas de importación para Visual Studio salen de los .def de FFmpeg con dlltool) y `--linux` lo compila para Linux con gcc. El completo sigue disponible con `--full`. `makeRelease.py --android` copia las licencias en `assets/licenses` del apk.

## Restos de otras texturas en las franjas negras con Vulkan y Direct3D 12 (2026-12-10)

- **Qué pasaba**: en pantalla ancha, con antialiasing o con una resolución menor que la pantalla, en las franjas negras de los lados se veían trozos de otras imágenes (chispas, fuego, el cristal de las partículas), como una "minipantalla". También salía como ruido gris sin antialiasing. Con Direct3D 11 no.
- **Por qué**: la vista del fondo tiene un recorte (scissor) al rectángulo 4:3 del juego, para que nada se salga a las franjas. Vulkan y Direct3D 12 hacen el borrado de la vista solo dentro de ese recorte (Direct3D 11 borra la imagen entera), así que las franjas nunca se borraban y mostraban lo que hubiera antes en esa memoria.
- **Arreglo**: una vista nueva (`kClearView`), sin recorte, que solo borra la imagen entera (color, profundidad y plantilla) justo antes de la del fondo.

## Edición francesa de GOG: la ayuda de la pausa sin teclas y el launcher sin conocerla (2026-12-10)

- **Qué pasaba**: con la edición francesa, la línea de ayuda de la pausa y de las opciones decía "Bouton ' pour accepter - Bouton   pour annuler", sin la tecla. El launcher no reconocía la edición (la daba por desconocida y solo revisaba los archivos comunes), y sin GOG el juego la tomaba por inglesa.
- **Por qué**: la edición inglesa trae en `Provider\` los textos de PC de los menús ("ENTER to accept"), que el motor pone en lugar de los de consola; la francesa no trae esa carpeta, y sus textos llevan los códigos de los botones de la consola (`\xB2`, `\xB9`), que la fuente no dibuja. La tabla de archivos del launcher solo tenía las ediciones inglesa y española.
- **Arreglo**: `namePcKeys` (core/menuFile) cambia esas frases por "ENTREE pour accepter - ECHAP pour annuler" cuando no hay textos de `Provider`. `tools/makeKnownFiles.py` lee también la instalación francesa entera: la tabla tiene `kFrench` (1.896 archivos propios; los de `Provider`, solo inglés y español), y el launcher y el juego reconocen su `alone4.exe` (1.011.712 bytes).

## Al examinar varios objetos seguidos, el segundo salía con las texturas del primero (2026-12-10)

- **Qué pasaba**: en el inventario, al examinar un objeto y luego otro (por ejemplo, documentos seguidos), el segundo se dibujaba con las texturas del primero (el plano de Shadow Island con trozos de otra imagen). Pasaba sobre todo sin arma en la mano; venía de siempre.
- **Por qué**: la pantalla del inventario solo volvía a dar las texturas al dibujo si cambiaba la **dirección en memoria** del modelo. El modelo examinado se guarda siempre en el mismo sitio (`examinedShown`), así que un objeto nuevo tenía la misma dirección y se quedaban las texturas viejas. Con un arma en la mano se arreglaba solo, porque su modelo (en otro sitio) se dibujaba entre medias.
- **Arreglo**: `showItemModel` olvida las texturas dadas a ese sitio cuando carga otro modelo en él (y lo mismo con el objeto que se recoge).

## Con una pregunta en pantalla (¿coger el objeto?), los monstruos seguían atacando (2026-12-10)

- **Qué pasaba**: al encontrar un objeto, mientras el juego preguntaba si cogerlo, el personaje se quedaba quieto pero los monstruos seguían moviéndose y podían herirlo hasta matarlo.
- **Por qué**: nuestro motor solo dejaba al personaje sin teclas mientras había una pregunta o un mensaje; el resto del nivel (scripts, monstruos, efectos) seguía avanzando. El juego original pregunta dentro de su propio bucle (`0x43CE5F`, desde las funciones 107, 108 y 109 de los scripts): dibuja la escena y lee las teclas, pero no hace avanzar nada del nivel hasta que se responde o se cierra.
- **Arreglo**: `levelWaits` (app/main.cpp): mientras la caja de textos espera (pregunta, mensaje o el objeto recogido), `stepLevel` y `updateActors` no avanzan; solo gira el objeto recogido. Los subtítulos de las escenas de radio no paran nada.

## Escena de Alan Morton (nivel 5, Aline): tras caer al suelo, Aline volvía a estar de pie (2026-12-10)

- **Qué pasaba**: en la escena `cs\a104_001`, Alan dispara a Aline con su pistola hipodérmica: ella se tambalea (animación 532), se queda mareada de pie (533), cae al suelo (140) y la pantalla funde a negro antes de ir al nivel 13. En nuestro motor, al acabar el fundido el negro se quitaba y Aline aparecía de pie en la habitación un segundo y medio antes del nivel 13.
- **Por qué**: la orden 42 de las escenas funde a negro dentro de su propio bucle (`0x430809` → `0x419571`): el juego solo dibuja el fundido y, al acabar, la escena sigue en ese mismo momento; el juego avanza la escena antes que al héroe y el dibujo de cada fotograma (`0x44DA0A`), así que la escena termina, su script (el 3: ir al nivel 13) actúa y la habitación no se vuelve a ver. El nuestro, después del fundido (que ya paraba el juego), aún esperaba otro tanto antes de seguir con la escena, y mientras tanto el héroe, sin animación pedida, volvía a estar quieto de pie y la habitación se dibujaba.
- **Arreglo**: la escena sigue en su siguiente paso tras el fundido (`RadioScene`), y `sceneFadeHold` deja la pantalla en negro y al héroe como quedó hasta ese paso, y un fotograma más si la escena acaba en él, para que su script cambie de nivel. `--radio` acepta ahora el script de después: `--radio cs\a104_001,3`.
- **El sonido del disparo** está bien: la escena toca el hueco 3 del banco del nivel, que en la tabla del ejecutable es `armes\PHypodrm\0160_a` (la pistola hipodérmica); esa muestra es la misma que la del disparo del revólver. `play.log` dice ahora los sonidos y las animaciones del héroe que pide cada escena (`scene: sound slot 3 0160_a`, `scene: hero animation 532 (...)`).

## Los tentáculos de la planta (nivel 15, Carnby) no hacían daño ni ruido (2026-12-10)

- **Qué pasaba**: tras el vídeo de la planta que rompe el suelo (pared de paso 11 del nivel 15), sus tres tentáculos (objetos 1, 3 y 4) se movían al entrar el héroe en sus zonas, pero en silencio y sin tocarle.
- **Por qué**: las animaciones de los objetos con modelo tienen momentos (como las de los monstruos) que nuestro motor no leía. El paso de esos objetos en el ejecutable (`0x468EDE`) atiende dos: el **1** golpea al héroe si está a menos de esos cm (300 en los tentáculos; 5 de vida, animación de herido 14) y el **201** arranca el script numerado 30007 del nivel con su valor, que toca el sonido de cada tentáculo.
- **Arreglo**: `objectMoments` en `main.cpp` hace los dos mientras el objeto se ve. Se encontró al revisar, con un recuento de todos los códigos de momentos de todos los bancos, qué atiende cada función del ejecutable que los lee (héroe `0x434409`, monstruos `0x452B31`, objetos `0x468EDE`).
- **La orden 12 de las escenas** (la que sale mientras Aline está mareada en `cs\a104_001`) se revisó también: en PC no hace nada visible (enciende un byte que nada más del ejecutable lee).

## Las escaleras del nivel 27 (Aline): una luz de monstruo y ningún monstruo (2026-12-10)

- **Qué pasaba**: la primera vez que Aline sube por la escalera y cruza la pared de paso 0, la pantalla tiembla y sale el brillo de un monstruo que aparece, pero no aparecía ninguno.
- **Por qué**: el script manda a los dos monstruos aparecer con su efecto (función 192 con 1: orden 2) y, enseguida, irse sin efecto (función 193 con 0: orden 3). En el ejecutable (`0x45126C`) la orden 2 deja al monstruo en presencia 3 ("llegando") durante su animación de aparecer, y las órdenes 3, 4 y 5 solo se cumplen en presencia 1 ("aquí"): la orden de irse **se pierde** y los dos monstruos suben a por Aline. El nuestro los ponía "aquí" al momento, así que se iban.
- **Arreglo**: `orderActor` (`actorBrain.cpp`) no cumple irse ni morir mientras el actor llega (`comingIn` o `appearing`).

## El espíritu del espejo del ático (nivel 19) salía del espejo (2026-12-10)

- **Qué pasaba**: el espíritu que habla desde el espejo estaba inclinado hacia delante y su mano salía por fuera del marco; su luz se veía rara.
- **Por qué**: es un objeto del nivel girado en los tres ejes. El juego le da sus ángulos al hueso 0 de su modelo (`0x417B2A`) y `poseSkeleton` (`0x426AB0`) gira primero en z, luego en y, luego en x. Nosotros lo girábamos en el orden contrario (el de la matriz `0x476EA9`, que el juego usa para mover el objeto con su animación). Con un giro solo en z, como casi todos los objetos, da lo mismo.
- **Arreglo**: `turnLikeBone` en `main.cpp` para dibujar los objetos con modelo y soltar sus partículas.

## Las arañas (ARACHNOCIDE) no morían por muchas balas que recibieran (2026-12-10)

- **Qué pasaba**: en el nivel 9, una araña recibía disparo tras disparo del arma más fuerte y seguía viva; `play.log` decía siempre "its life -4".
- **Por qué**: la araña tiene **1 punto de vida** (`NpcCarac.csv`) y una bala la deja por debajo de 0. No muere en el momento del disparo: su cerebro (`0x42E5FB` y el comportamiento 7/8) la mata al acabar la animación de herida. Pero nuestro motor usaba la vida −1 (cualquier vida negativa) como "aún sin dar", y en cada turno del actor (y en cada disparo) le volvía a dar su vida entera: 1 − 5 = −4, una y otra vez, y el cerebro nunca la veía por debajo de 1.
- **Arreglo**: una marca aparte, `lifeGiven` (`levelLogic.h`), dice si ya tiene su vida; la vida negativa es solo vida. Las partidas la siguen guardando como 0x3FF ("sin dar").
- **Daño que hace la araña** (tabla del juego): 5 por mordisco; agarrado, 5 por ciclo durante 3 ciclos como mucho, y se suelta con 1 pulsación de acción. El ejecutable usa siempre el daño del primer ataque (`+0x254` solo se pone a 0, `0x450B32`).

## Repaso de todos los monstruos contra el ejecutable (2026-12-10)

- **Qué pasaba**: tras lo de la araña, se compararon uno a uno los cerebros, las heridas, las muertes y los efectos de las 13 clases de monstruo con el ejecutable. Faltaban o estaban mal:
  - **HOWARD**: corría cerca y andaba lejos (al revés), y elegía el golpe siguiente por la distancia en vez de por si el golpe anterior había dado (`+0x250`). Sin las partículas rojas de los ojos.
  - **HOWARD con láser** (nivel 60, Aline): perdía vida con los disparos (su método de herida `0x43F441` no la resta) y faltaba toda su lógica del punto del láser (comportamientos 0xF a 0x13, los scripts 30003/30004).
  - **HYBRIDE**: faltaba casi todo (girar en el sitio, agarrar de frente y por detrás, apartarse, las heridas según el lado del disparo, el aparecer y morir de los scripts) y sus salpicaduras en el agua.
  - **TRICERAPTOR**: no iba por el mapa de caminos, golpeaba sin esperar, no paraba su sonido, moría en el momento del disparo y no al acabar la herida, le faltaba el 0 y el 0xF y el aturdido de 5 s.
  - **OBED**: sus contadores y los scripts 30001/30002 (no sale en ningún nivel).
  - **PHOCOMELE**: el comportamiento 3 (volver a esperar).
  - **Cuerpos**: solo el Ophtalmicide escondía su cuerpo al acabar de morir; casi todos lo hacen (no Howard, el Howard láser ni Obed; de los perros solo el Tyndalos, al momento).
  - **Luz al morir**: solo la tenía el Ophtalmicide; Alan, Obed y el Photosaure tienen la misma (modelo 6 o 5 del nivel en su hueso 1).
- **Arreglo**: cada cosa copiada del ejecutable en `monsterBrains.cpp` (`howardBrain`, `howardLaserBrain`, `hybrideBrain`, `triceraptorBrain`, `obedBrain`, `classHidesBody`), `actorBrain.cpp` (esconder el cuerpo), `levelLogic` (`deathFlashModel`, `eyeSystem`, `startsScript`, `othersLetGo`, `heroHeadingSeen`) y `main.cpp` (los scripts que arranca un cerebro, la luz al morir por modelo, `actorEyes` y las salpicaduras del Híbrido). En modo de desarrollo, G carga además las armas (50 balas) para poder probar los disparos.
- **El rayo del Triceraptor** (`0x468004`, `0x429028`): mientras suena su sonido, el modelo de efectos 7 del nivel estirado de su hueso 0x13 al héroe. Hecho en `actorRay` y en el dibujo de `main.cpp`.
- **La luz del Ophtalmicide usaba un modelo equivocado**: los modelos de efectos no son el modelo N del banco, sino el que dice la tabla `+0x0C` del banco (`0x421C0B`); en el nivel 3 el 5 es el modelo 0 del banco (una luz pequeña) y nosotros dibujábamos el modelo 5 (otro objeto del nivel). Ahora `loadEffectModels` lee esa tabla y `effectModel` la usa para la luz al morir y el rayo.

## La edición rusa en CD: letras cambiadas y archivos dentro de imágenes (2026-12-10)

- **Qué pasaba**: con los datos de la edición rusa (tres CD de Akella), los menús salían con letras equivocadas o descolocadas. Además, quien solo tenga las imágenes de sus CD (`.iso`, o `.bin` con su `.cue`) no podía jugar: los archivos están dentro de las imágenes, y la mayoría dentro del instalador comprimido del CD1.
- **Por qué**: las letras de las fuentes se colocaban suponiendo Latin-1, pero el código de cada letra lo dice una tabla del `alone4.exe` de cada edición (`0x4A8870`), y la rusa usa Windows-1251. Las letras de cada fila se cortaban buscando un "siguiente" de 0, y las fuentes rusas marcan el final de la fila con un 1.
- **Arreglo**: `core/menuFile` lee la tabla del ejecutable del jugador (`executableFontTable`) y corta las filas cuando la letra siguiente vuelve a la izquierda. `core/gameTexts` reconoce el ejecutable ruso por sus textos (mismo tamaño que el inglés). Las imágenes de los CD se leen sin extraer nada: `util/cdImage` (ISO 9660 en `.iso`, `.bin` MODE1 y MODE2, `.cue`), `util/installShieldCab` (InstallShield 5) y `util/discSet` (los tres CD como una carpeta, la primera copia de cada archivo gana), conectados donde se leen los archivos del juego (`readDataFile`, los vídeos, las listas de niveles y cámaras, `hasGame`). El launcher dice «Imágenes de CD · Ruso».
- **La ficha de cada personaje salía vacía** (con el nombre en inglés) al elegir personaje: nuestro menú buscaba en `select2` el texto que empieza por «EDWARD CARNBY», y en ruso empieza por «ЭДВАРД КАРНБИ». Ahora se toma por su lugar, como «Elegir personaje» (texto 2): el 0 es la de Aline y el 1 la de Carnby, igual en todas las ediciones.
- **El ruso en lo nuestro**: el launcher tiene ruso (y lo elige solo si Windows está en ruso), con las letras cirílicas de Inter; los textos que añadimos al juego (Video, F1, Controller Setup) también, en Windows-1251 para las fuentes del juego y en UTF-8 para el menú F1.
- **Paquete de idioma ruso**: `tools/makeLanguagePack.py` solo metía archivos de versiones que estuvieran en la tabla de GOG; ahora mete también los de una edición que no está (todo lo que no sea la versión común a todas). `Russian.language`, hecho de los archivos reunidos de los CD, pone el ruso encima de cualquier edición de GOG (comprobado encima de la francesa: título, ficha, pausa e inventario).
- **Cómo se comprobó**: con la carpeta de las tres ISO, el juego arranca con los vídeos (del CD y del instalador) y el título en ruso; el nivel 1 con la pausa y el inventario en cirílico. Con el CD1 convertido en `.bin` MODE1 y el CD2 en `.bin` MODE2 (con sus `.cue`), el nivel 18 (solo en el CD2) carga y la pausa sale en ruso. Los menús de la edición inglesa siguen igual.

## La versión de Steam salía en rojo en el launcher (2026-12-11)

- **Qué pasaba**: con la carpeta de la versión de Steam, el juego funcionaba entero, pero el launcher decía «Copia · Inglés · faltan 1 archivos, 1 archivos distintos a los de GOG» y avisaba al pulsar Jugar. Además, no la encontraba solo: el jugador de Steam tenía que buscarla con «Examinar…».
- **Por qué**: la tabla de archivos solo conocía las ediciones de GOG; la de Steam es la inglesa de GOG sin el arreglo de GOG en `alone4.exe` (17 bytes) y sin `Provider\locale`.
- **Arreglo**: `tools/makeKnownFiles.py` añade la carpeta de Steam como otra edición (`kSteam` en `knownFiles.inc`, con su `alone4.exe`); el launcher reconoce una instalación de Steam (por su `259190c_install.vdf` o por estar en `steamapps\common`), la compara con esa edición y dice «Steam». `steamGameFolder` (`platform/gameFolder`) la busca sola después de la de GOG, en el launcher y en el juego: la entrada de desinstalación de Steam y, si no, las bibliotecas de Steam y el `appmanifest_259190.acf`. «Examinar…» sigue sirviendo si no la encuentra.
- **Cómo se comprobó**: el juego entero con la carpeta de Steam (vídeos, título, elegir personaje, el comienzo y la pausa); el launcher con ella: «Steam · Inglés · todos los archivos bien»; la búsqueda por las bibliotecas, aparte (sin la entrada de desinstalación), da la carpeta. La tabla nueva es igual a la anterior más lo de Steam.

## Los CD españoles no se reconocían como juego (2026-12-11)

- **Qué pasaba**: con la carpeta de las imágenes de los CD españoles (CloneCD: `.img`, `.ccd`, `.cue`, `.sub`), el juego decía que no estaba el juego.
- **Por qué**: el CD1 español no trae un instalador comprimido como el ruso, sino el juego suelto en `SETUP\`, que el lector de CD no tomaba como la carpeta del juego; y los nombres del ISO 9660 vienen recortados a 8 letras (`VIE_001F.DCG` en lugar de `viewerobj.DCG`).
- **Arreglo**: `util/cdImage` lee la lista Joliet (los nombres largos) cuando el CD la tiene; `util/discSet` toma `SETUP\` del CD1 como la raíz del juego y acepta también `.img` (CloneCD) y `.mdf` (Alcohol) sin `.cue`.
- **Cómo se comprobó**: con la carpeta de las tres imágenes, el juego entero en español (vídeos, título, ficha de Carnby, el comienzo y la pausa); el launcher dice «Imágenes de CD · Español · todos los archivos bien». Comparados uno a uno, los archivos son los de la edición española de GOG salvo 3 bytes del ejecutable.

## Las pruebas automáticas abrían ventanas de error (2026-12-11)

- **Qué pasaba**: si una prueba con `--test-steps` daba un error (por ejemplo, el juego no encontrado), salía una ventana de Windows encima de lo que estuviera haciendo el usuario y la prueba se quedaba esperando a que alguien la cerrara.
- **Arreglo**: en el modo de pruebas, `showErrorMessage` escribe el error en `play.log` (`error: ...`) y no abre ninguna ventana.
- **Cómo se comprobó**: con una carpeta vacía, la prueba termina al momento sin ventana y `play.log` dice `error: The game was not found in: ...`.

## La edición portuguesa en CD (2026-12-11)

- **Qué faltaba**: las imágenes de los CD portugueses (Alcohol 120%, `.mdf`) se leían, pero el launcher la tomaba por la española (mismo tamaño de `alone4.exe`) y nuestros textos (launcher, Vídeo, F1) no tenían portugués.
- **Arreglo**: la edición se reconoce por el primer texto de su ejecutable (`Sair`); el launcher y nuestros textos del juego tienen portugués (de Brasil); la tabla de archivos del launcher tiene la edición portuguesa (`kPortuguese`), con sus voces de nombres propios. En una edición desconocida, el launcher solo comprueba que estén los archivos de la inglesa (no los nombres propios de las voces portuguesas).
- **Cómo se comprobó**: con la carpeta de las tres imágenes, el juego entero en portugués (título, ficha, pausa, Opções → Vídeo y F1 «Ferramentas»); el launcher en portugués dice «Imagens de CD · Português · todos os arquivos OK». La tabla nueva es la de antes más la edición portuguesa.

## Pantalla ancha 16:9: lo que falló al hacerla (2026-12-11)

- **Qué pasó**: en las primeras pruebas, (1) con el héroe cerca de la cámara (invernadero del nivel 1) se le cortaba la cabeza arriba, porque la franja solo seguía su centro con una zona tranquila; (2) en el inventario y el mapa los lados borrosos no salían (negro), porque el borrado de color de la vista de la imagen ignora el recorte y los tapaba; (3) en Video, con la fila nueva «Aspect», «BACK» quedaba encima de la línea de ayuda.
- **Arreglo**: (1) se proyectan la cabeza y los pies y la franja nunca los deja fuera (con un margen); (2) con lados borrosos, esa vista no borra el color; (3) las filas de Video empiezan una fila más arriba.
- **Cómo se comprobó**: capturas en 1280 × 720 del nivel 1 (Carnby, andando, con la linterna mirando arriba y abajo), del comienzo de una partida nueva, del nivel 30 con Aline, del inventario, del mapa, de la pausa, de Video y de los vídeos y menús del título.

## La música: una parte pedida otra vez tocaba antes otra (2026-12-12)

- **Qué pasaba**: en el nivel 131 (cámara 23, al aparecer los monstruos) el juego pide la parte 5 de la música y, una décima de segundo después, otra vez la 6, la que ya sonaba. El nuestro guardaba la 6 a la espera y tocaba antes una vuelta entera de la 5; el juego original se queda en la 6 (la última petición pisa a la anterior).
- **Arreglo**: pedir la parte que ya suena anula lo que esperaba (`chooseSection`). La espera propia (que no se pierda una parte pedida antes de llegar a la anterior) sigue para las partes de verdad distintas.
- **Cómo se comprobó**: comparando con el reproductor del ejecutable (`FUN_004987f2`, `FUN_00499589`, decompilados de nuevo); el resto de sus reglas (saltos, repeticiones, tamaños de cada evento, reloj) coincidía.

## Música de Dreamcast: una octava arriba (2026-12-12, antes de publicarla)

- **Qué pasaba**: la primera versión tocaba cada nota como está escrita sobre la nota base de cada zona; toda la música sonaba una octava más aguda. Además se tomó por curva de fuerza un byte que es un número de orden (0, 1, 2... en cada archivo).
- **Arreglo**: la nota − 12, como en el PC (comprobado con las muestras de ambiente, que son las mismas grabaciones en las dos versiones); la fuerza siempre recta.
- **Cómo se comprobó**: duración de las muestras de `Sound2` frente a las de Dreamcast y la nota en que cada versión las toca a su velocidad propia; grabando la música con `--record-music` (altura y agudos medidos).

## El borde de los personajes en escalones contra el haz de la linterna (2026-12-12)

- **Qué pasaba**: con la linterna mejorada, el contorno de Carnby se veía en escalones donde el haz en el aire pasaba detrás de él (en el bosque, contra el árbol iluminado).
- **Por qué**: el haz en el aire se calculaba en una imagen de 640 × 480 y se agrandaba a la pantalla; el haz es suave y no se nota, pero su corte contra el personaje (sacado de la profundidad) quedaba con los escalones de esa rejilla, tres píxeles a 1080.
- **Arreglo**: con la linterna mejorada, el haz se calcula al doble (1280 × 960) leyendo la profundidad de la imagen grande de la luz, que ya existía. Con eso solo mejoró pero seguía dentado (el jugador tiene antialiasing 8x: el modelo tiene su borde suave y el haz lo cortaba de golpe); además, cada píxel del haz lee cuatro profundidades y cada paso de su recorrido cuenta solo la parte del píxel que ve hasta ahí: en el borde queda haz a medias, como el borde del modelo, sin más pasos.
- **Cómo se comprobó**: capturas del nivel 30 antes y después; la prueba final, en el sitio de la captura del jugador.

## El launcher decía que faltaba un archivo en una instalación inglesa nueva y en la rusa (2026-12-15)

- **Qué pasaba**: con una instalación inglesa de GOG recién hecha, o con los archivos de la edición rusa, la comprobación del launcher avisaba de que faltaba `Provider/locale`, aunque el juego funcionaba bien.
- **Por qué**: la carpeta inglesa usada para hacer la lista de archivos (`tools/makeKnownFiles.py`) venía de una instalación española pasada a inglés, y GOG le había dejado el `locale` español. La lista lo tomó por un archivo inglés, y la rusa (que se comprueba con los archivos ingleses) también lo pedía. El `alone4.exe` inglés no lee ese archivo, y la lista de archivos que instala GOG (`goggame-galaxyFileList.ini`) no lo incluye.
- **Arreglo**: `Provider/locale` solo en la edición española; la herramienta lo aparta sola de la carpeta inglesa.
- **Cómo se comprobó**: la comprobación del launcher simulada con la lista vieja y la nueva en una instalación inglesa nueva de GOG, en los archivos rusos y en los portugueses: antes faltaba uno en las dos primeras; ahora, ninguno.

## En ruso, Controles con palabras montadas unas sobre otras (2026-12-15)

- **Qué pasaba**: en la edición rusa, en Controles, "КАРТА" (mapa) y "ПРИЦЕЛ" (apuntar) salían una línea más abajo, encima de otras filas (en la página del teclado y en la del mando), y en la del mando "BACK ИНСТРУМЕНТЫ" y "D-PAD ХОДЬБА/ПОВОРОТ" se salían del recuadro por la izquierda.
- **Por qué**: la traducción rusa escribe esas dos acciones con un solo carácter ('ї' y 'ѕ'), y su fuente tiene dibujada la palabra entera en ese hueco (los dibujos 158 y 159, en una fila nueva de la hoja; la tabla del ejecutable lleva a ellos). Detrás va otra palabra, el 164, en la fila de arriba. Nuestro lector cerraba una fila solo cuando el siguiente dibujo volvía a la izquierda, así que juntaba los tres y alineaba las dos palabras con la altura de la fila de arriba. Los textos largos del mando son nuestros y en ruso no cabían.
- **Arreglo**: un dibujo que no comparte altura con su fila empieza otra (`core/menuFile.cpp`); en la página del mando, el lado cuyo texto más largo no cabe dentro del recuadro se dibuja algo más pequeño.
- **Cómo se comprobó**: capturas de las dos páginas de Controles en ruso (ya sin nada montado) y en inglés (igual que antes).

## "Restaurar configuración predeterminada" cortado en Controles del título (2026-12-15)

- **Qué pasaba**: en español, en Controles del menú del título, la fila de restaurar se salía de la pantalla por la derecha y por abajo ("RESTAURAR CONFIGURACIÓN PRE...").
- **Por qué**: el juego la dibuja con la letra grande en x 160; en inglés ("Restore Defaults") cabe, el texto español es casi tres veces más largo.
- **Arreglo**: si no cabe, se achica lo justo y se centra (también su zona para el ratón); si cabe, como en el juego.
- **Cómo se comprobó**: capturas de las dos páginas en español (entero) y en inglés (igual que antes).

## El haz de la linterna mejorada salía de la mano, no de la lente (2026-12-16)

- **Qué pasaba**: con la linterna mejorada, el haz que se ve en el aire nacía en el puño del personaje y no en la boca de la linterna (lo avisó un jugador con una captura).
- **Por qué**: el juego coloca su foco (la luz sobre el escenario) en la muñeca; nuestro haz en el aire usaba ese mismo punto como vértice del cono. El destello del juego, en cambio, va en la bombilla: el hueso 2 del modelo de la mano.
- **Arreglo**: el haz en el aire nace en la bombilla (el punto del destello); la luz sobre el escenario sigue saliendo de la muñeca, como el juego.
- **Cómo se comprobó**: capturas antes y después en el bosque (nivel 30, cámara 4) con Carnby de perfil: el haz ya sale de la punta de la linterna.

## La escopeta de tres cañones (nivel 2) salía metida detrás del armario (2026-12-16)

- **Qué pasaba**: en el trastero del nivel 2 (cámaras 6 y 7), la escopeta de tres cañones salía casi de pie y medio tapada por el armario, como si fuera parte del fondo; un jugador pasó sin verla y tuvo que reiniciar la partida horas después (issue 5). En el juego de GOG está entera, tumbada en diagonal delante del armario.
- **Por qué**: el juego pone el hueso 0 del modelo de un objeto en el sitio del objeto (`0x416F9F`) y lo gira alrededor de ese hueso (`0x417B2A`, `poseSkeleton` `0x426AB0`, que quita a los puntos el sitio de reposo del hueso). Nosotros poníamos en ese sitio el origen del modelo. Casi todos los modelos tienen el hueso 0 en su origen y da lo mismo, pero el de la escopeta lo tiene en su centro, a 37 cm de la culata: la nuestra quedaba desplazada y girada alrededor de la culata.
- **Arreglo (como el juego)**: `objectModelPlace` en `main.cpp` coloca el modelo de cada objeto por su hueso 0, también al soltar sus partículas. Cambian la escopeta (nivel 2 y nivel 27 con Aline) y unos pocos objetos más con el hueso 0 fuera del origen (niveles 10, 12, 33, 34, 55, 56, 60); en los que se miraron, nada se ve distinto salvo la escopeta.

## El dictáfono solo decía la primera frase (2026-12-16)

- **Qué pasaba**: en el dormitorio de Alan Morton, el dictáfono decía la frase de Edenshaw y luego se callaba; el monólogo que sigue no sonaba (issue 7, lo encontró un jugador leyendo nuestro código; pasa en todos los idiomas).
- **Por qué**: el script del dictáfono (`book\MGDICTA`, script 1008) toca la voz 1205 y pregunta una y otra vez con la función 68 si sigue sonando; al acabar, toca la 1131 (el monólogo). El juego (`0x4737A4`) responde y sigue, y su máquina corre el script sin límite de instrucciones (`0x411A32`), así que esperaba ahí. La nuestra corta un script que pasa de 200.000 instrucciones en un fotograma: el script moría antes de pedir la segunda voz.
- **Arreglo**: mientras suena una voz, la función 68 deja acabar el fotograma (`Yield`) y el script vuelve a preguntar en el siguiente; al callarse la primera voz, empieza la segunda. La pantalla sigue dibujándose mientras espera.

## A veces el juego no se ponía delante al abrirlo desde el launcher (2026-12-17)

- **Qué pasaba**: al pulsar Jugar, a veces la ventana del juego (en pantalla completa) quedaba sin foco y el mando no hacía nada hasta hacer clic en ella.
- **Por qué**: Windows solo deja ponerse delante a un programa que ha abierto el que está delante. El launcher abre el juego y se cierra enseguida; el juego muestra su ventana unos segundos después, y para entonces Windows puede negarse. SDL no pasa el mando a una ventana sin foco.
- **Arreglo**: el launcher le pasa al juego su permiso para ponerse delante (`AllowSetForegroundWindow`) y el juego, la primera vez que muestra su ventana, se pone delante a la fuerza (`SDL_HINT_FORCE_RAISEWINDOW` de SDL, solo en ese momento: luego Alt+Tab no se toca; nunca en las pruebas con `--test-steps`). El mando sigue sin funcionar con la ventana sin foco, a propósito.
- **Volvió a pasar (2026-12-20)**: abriendo con F5 desde Visual Studio (Visual Studio → launcher → juego), el mando se abrió bien (`pad opened` en `play.log`), pero no hizo nada hasta hacer Alt+Tab y volver. Un solo intento de ponerse delante no basta: Windows puede negarse. **Arreglo**: si la ventana sigue sin foco, el juego lo intenta otra vez cada medio segundo durante 5 segundos, hasta que lo tiene una vez (después, Alt+Tab no se toca). `play.log` apunta "window focus gained/lost" y cada nuevo intento ("window raised again: no focus"), para saber si fue esto.

## La foto de la vitrina se veía con trozos blancos al examinarla (2026-12-17)

- **Qué pasaba**: en el inventario, al examinar la fotografía de la vitrina (Documents → Examine), trozos triangulares blancos tapaban la foto; abierta como documento se veía bien.
- **Por qué**: el objeto es una lámina con dos caras pegadas, la foto delante y el reverso blanco detrás. El juego (`drawSkeletonModel`, `0x4896E0`) solo dibuja la cara que mira a la cámara (`GL_CULL_FACE`, `glCullFace(GL_BACK)`) salvo en los materiales con la marca 0x01 (las dos caras). El motor dibujaba siempre las dos, y la de atrás, a la misma distancia, se colaba a trozos.
- **Arreglo (como el juego)**: cada parte de un modelo sabe si su material pide las dos caras (`ModelPart::bothSides`); si no, el renderizador quita la de atrás (la copia del espejo, dada la vuelta, quita la otra). Vale para la escena, el objeto examinado y los objetos 3D de los puzles. Comprobado con capturas: la foto entera, las armas del inventario, Carnby y el reflejo del espejo del nivel 3 como antes.

## Algunas arañas del nivel 129 no se podían apuntar ni herir (2026-12-17)

- **Qué pasaba**: después de la escena de radio del nivel 129 (pared de disparo 3), algunas arañas atacaban pero la mira no las tomaba nunca y los disparos iban al vacío.
- **Por qué**: en la escena, el script manda a las arañas a puntos del mapa (comportamiento 5, durante el que no se las puede herir, `+0x27D`); al acabar, la escena las recoloca con el comportamiento 1 (orden 38) y a cuatro de ellas les llega antes de llegar a su punto. El juego, al cambiarles el comportamiento (`0x452586` y `0x452623`), les quita esa protección si venían del 5 (y la función 66 de los scripts, siempre); el motor no lo hacía y se quedaban sin poder ser heridas para siempre, y la mira las saltaba.
- **Arreglo (como el juego)**: `giveActorBehaviour` (`core/actorBrain`) da el comportamiento de la función 66 y de la orden 38 con esas reglas. El registro dice ahora `unhurt` en las líneas de un actor que no se puede herir. Comprobado repitiendo la escena: las arañas recolocadas salen sin `unhurt`.

## El reflejo del espejo del pasillo del segundo piso salía cortado (2026-12-17)

- **Qué pasaba**: en el espejo del pasillo del nivel 8 (cámaras 11 y 6), el reflejo de Carnby solo se veía en una franja estrecha del cristal: cortado por la cintura y por un lado, con el resto del cristal vacío. Desde la cámara 6 se salía además sobre el lado derecho del marco.
- **Por qué**: el reflejo se recorta con la forma del cristal, que el motor saca del agujero de la malla de la escena (ver "El reflejo del espejo se salía por encima del marco"). En este espejo el agujero de la malla no coincide con el cristal dibujado en el fondo: es más estrecho, y desde la cámara 6 está corrido a la derecha.
- **Arreglo (propio)**: para los espejos cuyo agujero no sirve, una tabla de `mirrorGlass` (`core/viewScene.cpp`) guarda las cuatro esquinas del cristal medidas sobre el fondo (en la cámara 11, con los bordes de arriba y de abajo inclinados por la perspectiva, marcados por el jugador). Se revisaron los 15 espejos pintando su cristal sobre el fondo: los demás coinciden.
- **Igual que el original**: la hoja tallada de la esquina de abajo del marco tapa un poco el reflejo, porque está en el primer plano del juego. Desde la cámara 4 el espejo se ve de canto y no tiene reflejo (los datos solo le dan espejo a las cámaras 6 y 11).

## La granada del lanzagranadas parecía quedarse quieta en el aire y explotar más abajo (2026-12-17)

- **Qué pasaba**: al disparar el lanzagranadas, la granada se paraba en el aire y luego la explosión salía como más abajo.
- **Qué es del original**: la granada vuela recta (sin caer); si choca con una pared se queda pegada donde chocó, a la altura a la que iba, y explota 2 segundos después en ese punto (`0x45EDE3`). Vista desde arriba parece quieta en el aire. La luz naranja de la explosión alumbra la pared de arriba abajo.
- **Lo que hacía mal el motor**: los sistemas de partículas de la granada no recibían la orientación del disparo ni la velocidad: el humo y el fuego de la explosión se abrían hacia un lado fijo del mundo; la estela salía a tirones desde un solo punto, y seguía echando humo con la granada pegada a la pared.
- **Arreglo (como el juego)**: cada emisor tiene sus ejes (`ParticleEmitter::frame`, la matriz que el juego le pone con `0x417A55`/`0x41F81B`: su x es la dirección del disparo) que giran los efectos de tipo 2 y 3, y una velocidad (`ParticleEmitter::velocity`, `0x4170DB`) con la que avanza entre partícula y partícula (`0x41F480`). La estela sale desde donde estaba la granada con la velocidad de lo que avanzó en el fotograma; pegada a la pared, velocidad 0 y deja de echar humo; la explosión, con los ejes del disparo.

## Después del vídeo de la cama el héroe volvía a salir un momento junto a la cama (2026-12-17)

- **Qué pasaba**: en el nivel 15, al acercarse a la cama sale el vídeo del monstruo que lanza al héroe al otro lado de la habitación. Al acabar, salía un fotograma muy claro de la cámara sin el héroe y luego, durante medio segundo, el héroe de pie junto a la cama oscureciéndose, antes de verlo al otro lado.
- **Por qué**: el fotograma claro era nuestro: el último fotograma del vídeo ya mostraba el fondo de la cámara pero se seguía dibujando como un vídeo (toda la luz, sin modelos). Lo otro es del original: el script de la pared de disparo 11 toca el vídeo (función 42, que al acabar vuelve a dibujar la escena con `0x4870AD`), oscurece la pantalla en 600 ms (función 16, que dibuja la escena mientras tanto, `0x419571`) y solo después pone al héroe en su punto (función 72) y cambia de cámara.
- **Arreglo**: el fotograma con que acaba el vídeo de un script se dibuja negro. Además (propio), la pantalla sigue en negro unos fotogramas hasta que el script continúa (si no, se colaba un fotograma de la escena de antes del vídeo), y si entonces el script oscurece la pantalla, se queda en negro en vez de enseñar esa escena (`Viewer::blackAfterMovie`). Vale para todos los vídeos de los scripts (función 42), no para los del título ni la presentación. Comprobado con capturas seguidas: negro y luego la cámara 2 con el héroe ya al otro lado.

## La nota en espejo del nivel 7 salía negra y luego partida en "2/3" (2026-12-17)

- **Qué pasaba**: en el nivel 7 (cámara 3), al usar la estantería sale la nota escrita en espejo (`book\LECT049`, "la clave de los retratos es la fecha en que nacieron los que en ellos aparecen"). En español, la primera página salía negra; con la flecha derecha salía "2/3" con la frase cortada y salida por la derecha del papel.
- **Por qué (dos fallos)**:
  - **La página negra**: el script abre el libro en mitad de un fotograma del juego, y después en ese mismo fotograma la capa de textos del juego (`showQuestion`) borraba la página. Solo se volvía a dibujar al pasar de página.
  - **Las páginas de más**: el texto español coloca cada línea en su propia ventana (`<window left=46 ... top=86 bottom=137>`, alineadas a la derecha para el espejo). En el juego (`0x4A8CE5`), cada `<window>` lleva la pluma a la esquina de arriba a la izquierda de la ventana, y `0x4A9321` solo pasa de página al bajar a una línea que no cabe: la primera línea de una ventana se escribe arriba aunque la ventana sea más baja que la letra. Nuestro lector seguía escribiendo debajo de lo anterior, juntaba las palabras de una ventana con las de la siguiente y, como la segunda ventana es más baja que una línea, abría otra página.
- **Arreglo (como el juego)**: mientras se lee, la página se vuelve a poner en cada fotograma (como el inventario). Cada `<window>` deja las palabras anteriores en su sitio y lleva la pluma arriba de la ventana nueva, en la misma página; la página solo cambia al bajar a una línea que no cabe. Los libros ingleses no ponen ninguna ventana después de texto en la misma página: no cambian. Comprobado con capturas en español (una página con las tres líneas) y en inglés.

## El monstruo volador de la biblioteca pasaba bajo, a ras del suelo (2026-12-17)

- **Qué pasaba**: en el nivel 6 de Carnby (cámara 24), al cruzar la pared de disparo 12 aparece por primera vez el TRICERAPTOR, el monstruo con alas. En el original entra arriba junto a la escalera, cruza volando por delante del héroe a la altura de su cabeza y se va arriba a la izquierda. En el nuestro salía abajo, a la altura del suelo de la galería, y se iba bajo por la izquierda.
- **Por qué**: el constructor de su clase (`0x467290`) pone `+0x24D` a 0, y `0x451E79` solo pega el actor al suelo con esa marca puesta: el TRICERAPTOR **vuela** a la altura que le da el nivel (z 1107 y 1012, unos 3 m sobre el suelo). Nuestro motor pegaba al suelo a todos los monstruos al moverlos.
- **Arreglo (como el juego)**: `classKeepsToFloor` (`monsterBrains`) dice qué clases van pegadas al suelo (todas menos el TRICERAPTOR), y el movimiento del actor (`moveBody`, sin `onFloor`) sigue chocando con las paredes pero no lo baja al suelo. Comprobado con capturas seguidas: entra arriba a la derecha, pasa por encima del héroe y se va arriba a la izquierda, como en el vídeo del original.

## Al cambiar el zoom del telescopio se veía un momento la escena (2026-12-17)

- **Qué pasaba**: en el nivel 29, mirando por el telescopio, al cambiar de zoom salían uno o dos fotogramas de la cámara (el héroe junto al telescopio) en vez del círculo del telescopio con el negro alrededor.
- **Por qué**: cada zoom es otra pantalla de puzle (`int\MG128_00` la vista general, `MG128_01`, `_02`, `_05`... las de cerca). El script de la zona 1 las abre una tras otra con la función 104, según dónde se miraba al salir de la anterior. En el juego, la función 104 vuelve al script y este abre la siguiente pantalla en seguida (`0x473A1A`), sin dibujar la escena. En el motor el script solo seguía en el fotograma siguiente del juego, y entre una pantalla y otra se volvía a la cámara.
- **Arreglo (como el juego)**: al cerrarse una pantalla de puzle abierta por un script, el script sigue en ese mismo momento (`runFrame(0)`). Si abre otra pantalla, esa sale a continuación, sin ningún fotograma de la cámara. El registro de juego apunta ahora cada pantalla de puzle que se abre. Comprobado con el registro: antes "vuelta a la cámara" entre cada pantalla; ahora pasan de una a otra, y al salir del telescopio se vuelve al juego.

## Tras el telescopio, el héroe se quedaba andando contra la pared (2026-12-17)

- **Qué pasaba**: en el nivel 29, después de resolver el telescopio, al salir corriendo de su zona empieza la escena de radio `radio\75`. El héroe se quedaba andando contra la pared para siempre, con las bandas negras, y el mando no hacía nada.
- **Por qué**: la escena gira al héroe hacia el punto marcado 1 (junto al telescopio) en 2 s (orden 9) y luego lo hace andar hasta pasarlo (orden 8). El héroe venía corriendo y seguía deslizándose un momento cuando la escena lo tomó: acababa ya pasado el punto. Nuestro giro terminaba en la dirección calculada al empezar, desde donde estaba antes, así que quedaba de espaldas al punto. Andaba alejándose y nunca lo "pasaba". En el juego, al acabar el giro (`0x438147`) se vuelve a apuntar al punto desde donde está el héroe en ese momento.
- **Arreglo (como el juego)**: al terminar un giro hacia un punto marcado (o de espaldas a él), el héroe mira al punto desde donde está entonces (`turnEndHeading`). Comprobado con tres salidas corriendo: con el giro de antes, en una el héroe se iba contra la pared y la escena no acababa; con el arreglo, en las tres llega al punto y sigue la conversación por radio.

## Para salir de un puzle había que pulsar la linterna (X), no B (2026-12-17)

- **Qué pasaba**: en las pantallas de puzle (el telescopio, cerraduras...) solo se salía con el botón de la linterna: X en el mando, F en el teclado. B del mando y Esc no hacían nada, aunque en nuestros menús B y Esc sirven para volver.
- **Por qué**: es como el juego: las 45 pantallas de puzle de `int\` (y el dictáfono) salen con el botón de la linterna (`0x80`) y ninguna lee el de correr, que es B en nuestro mando.
- **Arreglo (propio)**: en las pantallas de puzle, Esc y B del mando cuentan también como el botón de la linterna, como "volver" en nuestros menús. En el telescopio, igual que la linterna: desde la vista de cerca vuelve a la general, y desde la general sale al juego, sin abrir la pausa.

## El mando desconectado y vuelto a conectar no se reconocía hasta reiniciar (2026-12-17)

- **Qué pasaba**: al desconectar el mando durante el juego y volver a conectarlo, el juego ya no le hacía caso hasta reiniciarlo.
- **Por qué**: el mando solo se volvía a abrir con los avisos de conexión y desconexión de SDL. Si el juego se perdía uno de esos avisos, se quedaba con un mando ya desconectado o sin ninguno, y nada lo corregía.
- **Arreglo**: además de los avisos, una vez por segundo el juego comprueba el mando: si el que usa ya no está conectado lo cierra, y si no tiene ninguno abre el primero que esté conectado. `play.log` apunta cada mando que se abre o se cierra (con su nombre), para saber qué pasó si vuelve a fallar.

## La música de la biblioteca (nivel 6) se acababa y no volvía (2026-12-18)

- **Qué pasaba**: en la biblioteca la música de fondo dejaba de oírse y todo quedaba en silencio para siempre.
- **Por qué**: la música va por "canales" que reparten los scripts (función 94, 8 en el nuestro). Nunca los soltábamos al cambiar de música: los de las músicas de los niveles anteriores (`intro_c1`, `eau_c`, `brume_b1`, `goutte`...) seguían ocupados y además se guardaban en la partida. Con los 8 ocupados, la música de la biblioteca (`bibli_a1`) no tenía canal (`-1` en la variable 408) y no sonaba. El juego carga un solo archivo de `midi\` en cada uno de sus dos bancos (el byte 4 del archivo `MIDB`). Al cargar otro en un banco (función 93, `FUN_00432f63` → `FUN_00433086`), suelta los canales de las músicas de ese banco.
- **Arreglo (como el juego)**: cada canal recuerda el banco del archivo de su música; al cargar un archivo se sueltan los canales de su banco. La partida guarda solo el último archivo de cada banco. Al cargar una partida vuelven solo los canales cuya música sigue en un archivo cargado, así que las partidas guardadas antes también se arreglan. `play.log` apunta cada archivo de música cargado con su banco. Comprobado con la partida del jugador: ir al nivel 7 y volver a la biblioteca le da a `bibli_a1` el canal 3, y la música no se corta en 110 s.

## El monstruo volador de la biblioteca temblaba y casi no atacaba (2026-12-18)

- **Qué pasaba**: en el balcón de la biblioteca (nivel 6, cámara 19) el TRICERAPTOR se quedaba fuera de la barandilla, temblando sin parar, y casi nunca atacaba.
- **Por qué**: su cerebro (`FUN_004673ce`) va al punto del mapa de caminos más cercano al héroe (el 8, a 524 cm de altura). Al estar a menos de 100 cm **en 3D**, espera 1,5 s y ataca (0xB); si no, vuelve a ir hacia el punto (4). El 4 lo da por llegado mirando solo el plano (150 cm). El monstruo volaba a 629 cm, 105 por encima del punto, así que pasaba de 2 a 4 y de vuelta en cada fotograma: cambiaba de animación cada vez (el temblor) y nunca llegaba a atacar. El juego, cuando va derecho al punto (`FUN_00453a6f` con 1), pone antes al actor a la altura del punto (su `+8`); nosotros no.
- **Arreglo (como el juego)**: al ir derecho al punto, el monstruo toma la altura del punto. Comprobado en el balcón: baja a la barandilla (524), deja de temblar y ataca cada 3,4 s (la vida del héroe baja de 100 a 30 en la prueba).
- **Nota**: el mapa de caminos de la biblioteca tiene dos pisos sin unión (1043 y 524 cm). Un volador del piso alto no encuentra camino al balcón y pasa de 2 a 4 como en el juego. Además, la espera de 1,5 s es común a todos los de su clase (`DAT_00508270`), así que mientras tanto ninguno ataca. Solo pasa si aparecen todos a la vez (la tecla J de pruebas).

## El monstruo volador desaparecía de golpe al morir y salía despedido (2026-12-18)

- **Qué pasaba**: al matar al TRICERAPTOR de la biblioteca, desaparecía al instante, sin su animación de muerte ni su destello. Ya arreglado eso, la animación de muerte lo arrastraba unos 3 m; en el juego original muere en su sitio (vídeo del jugador).
- **Por qué**: (1) muere justo cuando termina su animación de herido (comportamiento 7), y nuestro código tomó ese final como el de la animación de muerte: lo dio por muerto y lo escondió en el mismo fotograma. (2) Su función de muerte (`FUN_0046738f`, su `+0x68`) solo pone la animación 5; no llama a la que mueve al monstruo con su animación (`FUN_0042f4db`), y nosotros sí lo movíamos. (3) El script numerado de su muerte (`FUN_00453878`) lo llaman las funciones de muerte del exe **al acabar** la animación; nosotros lo arrancábamos al empezar a morir.
- **Arreglo**: la muerte solo acaba con el final de su propia animación (`dyingBefore` en `actorBrain.cpp`); el volador muere sin moverse; el script de la muerte empieza cuando el monstruo ya está muerto (presencia 2). Comprobado: hace su animación de muerte en el sitio, con el destello azul, y luego desaparece.

## Ningún monstruo se mueve al morir (2026-12-18)

- **Qué pasaba**: al arreglar la muerte del volador se vio que nuestro motor movía al monstruo con su animación de muerte. Repasados los demás monstruos especiales: sus reglas de daño (Howard `FUN_0043c263`, Howard láser `FUN_0043f441`, Alan `FUN_0042bcad`, Obed `FUN_004568f6`) son las del exe, pero las 13 funciones de muerte del exe (`+0x68` de cada clase: `FUN_0043ae2b`, `FUN_0043d8c7`, `FUN_00455ff7`, `FUN_004612ac`, `FUN_0045c01d`...) solo ponen la animación y ninguna llama a `FUN_0042f4db`, la que mueve al monstruo con su animación.
- **Arreglo**: todos los monstruos mueren en su sitio (las clases con cerebro propio y las demás).

## En el inventario, la novena arma se salía del cuadro (2026-12-20)

- **Qué pasaba**: con 9 cosas en la pestaña de armas (5 armas y 4 cajas de munición), la novena se dibujaba debajo del cuadro. Es lo que hace el original: `FUN_004449e7` y `FUN_00444647` ponen cada cosa a la derecha de la anterior y bajan de fila sin límite, sin páginas ni desplazamiento; caben 4 filas (8 armas o 20 objetos).
- **Arreglo** (mejora propia): se ven 4 filas; al elegir una cosa de más abajo la lista sube una fila, y al volver arriba baja. Una barra fina a la derecha del cuadro, en los colores del juego (el carril del color de la cuadrícula y la parte que se ve del gris de los textos), avisa de que hay más (`inventoryScreen.cpp`, `firstRow`).

## Los niveles no cambiaban de monstruos al avanzar la historia (2026-12-20)

- **Qué pasaba**: al volver a sitios ya visitados salían los monstruos del principio (en el nivel 33, perros zombi en vez de OPHTALMICIDE). Cada nivel tiene un valor en el estado de la partida (`+0x274 + nivel`, 4 bits bajos) y el juego abre el archivo `\LEVELS\<nivel>\<Carnby o Aline><valor con 2 cifras>` (`0x44BEBD`, `levelValue` `0x432076`). Una partida nueva pone 1 en todos los niveles (`0x431D29`, llamada con 1 desde `0x479B03`) y la función 31 de los scripts lo cambia (niveles 8, 33, 42, 63, 68 y 126). Nosotros cargábamos siempre `Carnby01` y una partida nueva ponía 0.
- **Arreglo**: el nivel se carga con el archivo de su valor (y `01` si faltara); la partida nueva pone 1 y las partidas guardadas con 0 pasan a 1 (ningún script pone 0); al cargar una partida, su estado se pone antes de leer el nivel. El registro de juego dice qué archivo se cargó (`level file Carnby02`).
- Los cambios van en cadena y muchos los hacen los scripts de las versiones `02`: el nivel 141 pasa el 33 a la 2, el 33 (versión 2) pasa el 131 a la 2 y el 131 (versión 2) el 30, donde esperan 5 híbridos. Con Aline cambian los niveles 5, 8, 11, 17, 18, 21, 23, 25, 53, 59, 125 a 129 y 132.

## Un amuleto de guardado en el suelo que no se podía coger (2026-12-20)

- **Qué pasaba**: en el nivel 145 (el jardín), el amuleto de guardado del suelo no hacía nada al usarlo. No es un error nuestro: el juego hace lo mismo. Cada amuleto del suelo se coge solo si su bit de la historia (funciones 179 y 180, `+0x1080`) está apagado, y cada uno tiene el suyo (20 en los niveles de Carnby), salvo los del nivel 3 (zona 4, cosa con memoria 131) y del nivel 145 (zona 12, memoria 66), que comparten el bit 3: cogido uno, el otro se sigue viendo pero no se puede coger nunca.
- **Arreglo (propio)**: al hacer el nivel (`recallObjects`), con Carnby y el bit 3 encendido, el amuleto de esos dos niveles no se muestra. Si no se ha cogido ninguno, los dos se ven y se puede coger cualquiera. El registro de juego lo dice ("charm already taken elsewhere: not shown").

## En el pantano, las ondas del agua salían en el cielo (2026-12-20)

- **Qué pasaba**: en el nivel 144 (el pantano junto al avión), al andar por el agua los anillos de las ondas salían arriba, sobre el avión, y no a los pies de Carnby.
- **Por qué**: la altura del agua sale del punto que elige la función 44, pero el juego no usa su z tal cual: antes lo gira con los tres números que lo acompañan, cuartos de vuelta (`0x4189A1`). Nosotros los leíamos como ángulos sin usar y tomábamos la z. El punto 1 del nivel 144 tiene z = 0 y un cuarto de vuelta sobre x: su altura es su y, −204,6 (36 cm por encima de los pies de Carnby, a −239). Con z = 0, el agua quedaba 2,4 m por encima y el anillo, que va en la cadera si está bajo el agua, salía a esa altura.
- **Arreglo**: los puntos del agua se guardan girados como en el juego (`turnedWaterPoint` en `levelLogic.cpp`). Cambian cuatro puntos de todos los niveles: el 1 del 144, el 1 del 140 (`Carnby01` y `Carnby04`) y el 0 del 15 de Aline; los demás son (0, 0, 1) y no cambian.

## El viento de la costa se cortaba en cada vuelta de su bucle (2026-12-20)

- **Qué pasaba**: en el nivel 41 (la costa, cámara 10), el viento de fondo (la secuencia `vent_c` de `jardinc0`, en el canal de música 2) se notaba al repetirse: un pequeño corte en cada vuelta.
- **Por qué**: sus notas no se sueltan nunca y sus muestras (`Indus10C` cada 0,83 s, `Bass07C` cada 1,39 s) se repiten enteras. Las muestras de `Sound2` están comprimidas (IMA ADPCM) y el último bloque de cada una se rellena con silencio: de 18 a 35 ms. El largo de verdad lo dice el bloque `fact` del WAV, y Miles lo usa (`Mss32.dll`, en el archivo `0x27712`: con él calcula cuántas muestras salen al descomprimir). SDL, en cambio, lo ignora si no se le pide: cada vuelta repetía también el silencio del relleno.
- **Arreglo**: `loadSound` (`audio.cpp`) pide a SDL que corte cada sonido donde dice su `fact` (`SDL_HINT_WAVE_FACT_CHUNK` = `truncate`). Comprobado: las tres muestras del viento se cargan con 35.654, 60.361 y 57.624 muestras, las de su `fact`. Vale para todos los sonidos de `Sound2`.
- **Probado y quitado**: una mejora propia para que las vueltas de los bucles de las secuencias se notaran menos (las notas que aún suenan, apagadas en 0,8 s en vez de 0,13 s). No se oía ninguna diferencia: el corte era el de las muestras.

## Los sonidos lejanos sonaban más fuerte que en el juego (2026-12-20)

- **Qué pasaba**: buscando el viento se vio que los pasos de las ratas del nivel 41, a unos 22 m y un piso más abajo, se oían a un cuarto del volumen, unas 4 veces por segundo.
- **Por qué**: el volumen de un sonido hecho en un punto del mundo (`0x418C9A`) baja con la distancia a la cámara entre 4 y 15 m, hasta un tercio; **más allá de 15 m el juego lo deja en el mínimo, 8 de 127 a cada lado**. Nosotros seguíamos en un tercio también más lejos: los sonidos lejanos sonaban unas 4 veces más fuerte que en el juego.
- **Arreglo**: `playSampleAt` (`main.cpp`) hace lo mismo que el exe: más de 15 m, 8 a cada lado; si no, la cuenta del exe con números enteros, y 10 o menos pasa a 8.

## La lente azul no revelaba el símbolo de la pared (2026-12-20)

- **Qué pasaba**: en el nivel 41 (la cámara 10, la cueva de las calaveras), con la lente azul en la linterna la pared se veía como siempre; en GOG aparece un símbolo rojo donde alumbra la linterna.
- **Por qué**: la lente no cambia nada en el dibujo de la luz. Lo hace la carga de la cámara: los scripts entran en esa cámara con la función 199, que es «poner la cámara» con una marca del nivel; con esa marca y la mano izquierda 3 (la lente), el juego lee los archivos de la cámara N + 30 (`view_40`, `view_40D`, `view_40S`), cuyo fondo iluminado trae el símbolo (`0x44C1AD`). Nosotros tratábamos la 199 como la 3.
- **Arreglo**: la 199 pide la cámara con la marca (`requestCamera(camera, true)`); `showCameraNumber` la guarda (nivel y cámara) solo si la cámara cambia, como `0x44BD11`; `showCamera` lee los archivos de N + 30 si la marca es de esa cámara y la mano izquierda es la 3. Como en el juego, hay que entrar en la cámara con la lente ya puesta. El registro de juego lo dice (`camera 10 with the blue lens: files of 40`). Los fondos HD no traen esas cámaras: se ve el fondo del juego.

## Al cargar una partida volvía un monstruo muerto (2026-12-20)

- **Qué pasaba**: al cargar una partida guardada en el nivel 41 (la costa), aparecía el híbrido que se había matado mucho antes.
- **Por qué**: no era un fallo de la partida (guardaba al híbrido muerto: presencia 2, sin vida). El script de entrada del nivel cuenta las entradas (variable 752, hasta 7) y en la quinta hace volver al híbrido (funciones 194 y 192). El juego, al cargar, vuelve a entrar en el nivel (`0x44E938` aviso 3 → `0x44DCEF`, `0x44DD12`) y su script corre como en cualquier entrada: la partida, guardada con la cuenta en 4, la subía a 5 y el híbrido volvía cada vez que se cargaba. El original hace lo mismo.
- **Arreglo (propio)**: cargar no cuenta como entrar. El script del nivel sigue arrancando (la música, lo que vigila después), pero tras su primera pasada (`runFrame` en el momento, en `loadGame`) se devuelven las variables de los scripts, los actores y los objetos a como estaban al guardar. El registro de juego lo dice ("game loaded: the level's entry undone (ours)"). Tras esa pasada también se descarta lo que el script pidió a la música y la tabla de canales de los scripts vuelve a la de la partida: en la primera versión, las ratas que esa pasada sacaba hacían sonar la música de tensión (`act_b1`, script numerado 0, que pone el bit 44/26); al devolver las variables el bit volvía a 0 y el script ya no la paraba nunca.
- **Además (propio)**: la partida guarda si su cámara se pidió con la marca de la lente (función 199; línea `lenscamera 1`). Al cargar, el juego pide la cámara sin ella (`0x44BD11` con 0) y lo que revela la lente no se veía hasta volver a entrar; ahora se ve al momento.

## Un monstruo invisible atacaba en el laberinto (2027-01-01)

- **Qué pasaba**: en el laberinto del nivel 63 (Carnby02) un HYBRIDE agarraba y mordía a Carnby sin que se viera nunca.
- **Por qué**: los scripts lo hacen aparecer al cruzar ciertos pasos (función 192, orden 1) y a los 3 segundos lo mandan irse con su efecto (función 193, orden 4). Ese efecto (el grupo 12 de sus efectos, una animación de propiedades) deja su modelo oculto. Al volver a aparecer, el juego lo deja como nuevo: su método `+0x30` (`0x4526FA`) llama antes a `0x418FE6`, que pone el aspecto del modelo a su estado normal y visible. Nosotros solo lo marcábamos presente: seguía oculto del efecto anterior, pero atacaba.
- **Arreglo**: cada vez que un actor pasa de oculto a visible, su aspecto vuelve a ser el normal y la animación de propiedades que tuviera se para (`stepActorEffects`). El registro de juego lo dice cuando el aspecto estaba oculto (`actor N shown again: its look, hidden by an effect, anew`). Que Carnby siga agarrado y mordido un rato aunque el monstruo se haya ido es del original (`0x4375CD`: el mordisco sale de su estado de agarrado, no del monstruo).

## El rayo entre los dos aparatos salía torcido y demasiado largo (2027-01-01)

- **Qué pasaba**: en el nivel 63 (Carnby02, cámara 10) el arco eléctrico entre los dos aparatos de la mesa subía inclinado unos 45°, era más largo que la distancia entre sus puntas y se veía borroso; en GOG va justo de punta a punta.
- **Por qué**: es una sola partícula de punto (un sprite con una imagen de 4 fotogramas del rayo, horizontales). El juego pone sus esquinas en (x − s, y − c), (x + c, y − s), (x − c, y + s), (x + s, y + c) (`0x41E6DF`), con c y s el coseno y el seno de su ángulo por focal × tamaño / 8192 / profundidad; con el ángulo de nacimiento de -45° (`0x41F0B7`) eso es un cuadrado derecho de lado ese valor × 1,41. Nosotros girábamos la imagen con ese ángulo y la hacíamos de lado × 2: girada 45° y 1,41 veces más grande.
- **Arreglo**: los sprites de partículas se dibujan como el juego: derechos con el ángulo de nacimiento y de lado × 1,41 (todos miden ahora un 30 % menos que antes, como en el original). Además el emisor de cada sistema del nivel lleva su matriz con sus tres ángulos (`turnLikeBone`, `0x41F891`) para sus aceleraciones, no solo el de z.
- **Queda**: la imagen del rayo mide 64 píxeles y a 1080 líneas se agranda mucho más que a 640 × 480, así que se ve algo más suave que en GOG; el halo azul es el de la imagen, sumado como en el juego (modo 1: ONE, ONE).

## Los monstruos desaparecían de golpe en vez de desvanecerse (2027-01-01)

- **Qué pasaba**: cuando los scripts mandan irse a un HYBRIDE «con su efecto» (orden 4), en nuestra versión desaparecía al instante; en GOG se desvanece.
- **Por qué**: su método de irse (`+0x64`, `0x4517E8`) lo oculta en el mismo fotograma, pero su efecto de irse (grupo 12, `0x454165`) arranca en su modelo una animación de propiedades de 1,2 s que lo vuelve a mostrar: visible, y desde el medio segundo mezclado en un color plano blanco que se apaga hasta negro, con un destello de luz. El juego dibuja el modelo por su propia marca de visible (`0x416EA6`), que esa animación cambia. Nosotros no dibujábamos un actor oculto aunque su animación lo mostrara.
- **Arreglo**: al ocultarse un actor, su aspecto vuelve a empezar oculto, pero la animación que tenga sigue y se vuelven a aplicar las claves que ya pasaron (`PropertyPlayer::replay`: si la ocultación llega un fotograma después, el «visible» de la clave 0 no se pierde); mientras esa animación lo muestre, se dibuja (`poseLevelActors`).

## La última palanca del laberinto daba una llave y no abría la reja (2027-01-01)

- **Qué pasaba**: en el nivel 63 (Carnby02), al bajar la última palanca, la escena que sigue (`radio\140`) no abría la reja y salía que Carnby había cogido una llave, que en el original no aparece.
- **Por qué**: la orden 16 de las escenas no es «coger un objeto»: su función (`0x42FF0A`) toma el objeto N del nivel y lo muestra u oculta (`0x468AD8`, como la función 38 de los scripts). La escena oculta el objeto 5, la reja. Nosotros dábamos el objeto con el número del segundo valor (0, la visibilidad). Coger un objeto con su mensaje es la orden 15 (`0x42FE83`). Otras diez escenas usan la orden 16 (`cs\a112_000`, `a114_091`, `a125_097`, `a409_094`, `a826_159`, `c826_159`, `c838_60`...): todas daban en silencio el objeto 0 o el 1 en vez de mostrar u ocultar su objeto.
- **Arreglo**: la orden 16 muestra u oculta el objeto del nivel (`showObject`).

## El lanzallamas (la «plasma gun») no quemaba a los monstruos (2027-01-01)

- **Qué pasaba**: el chorro salía como una bola pegada a la boca del arma y casi nunca hería a nadie.
- **Por qué**: dos fallos. (1) Las partículas del chorro aceleran por el eje x de su emisor, y el juego pone ese emisor con los ejes del hueso 2 del arma, que va a lo largo del cañón (`0x469AF0`, `0x417D64`; a las armas de Aline, hechas a lo largo de −z, las gira 90° sobre y, porque el juego pregunta si el héroe es Carnby, `0x434197`). Nosotros solo lo girábamos con el rumbo del héroe: el chorro iba hacia su costado. (2) El chorro quema a quien tenga su punto de apuntar a menos de **su radio** + 50 de la boca o + 40 del punto del chorro (`0x46AEF7`); el radio es el de cada clase (`+0x50`: 45 la base, 100 el ARRACHEUR, 15 las arañas...) y nosotros usábamos 20 para todos. El arma no apunta sola (columna «Autolock» 0 de `cweap.csv`, como en el original): hay que tener al monstruo delante y a poco más de metro y medio.
- **Arreglo**: los sistemas del arma salen con los ejes de su cañón (`findMuzzle`, `muzzleFrame`); el radio de cada clase (`classRadius`), también para los cohetes y las granadas, que lo usan igual (`0x45EA52`, `0x45FE4E`, `0x45F4E7`). El registro dice cuándo el chorro alcanza a un actor.

## Los giros de las escenas automáticas eran lentos, como de robot (2027-01-01)

- **Qué pasaba**: en las escenas que llevan al héroe o a sus acompañantes (por ejemplo, la del nivel 73), cuando se giraban hacia un punto lo hacían despacio y a velocidad fija, y se veían robóticos.
- **Por qué**: la escena da un tiempo para el giro (por ejemplo, 800 ms). Nosotros repartíamos el giro a partes iguales en todo ese tiempo. El juego (`0x438147` para el héroe, `0x42A36A` para los personajes de las escenas) en cada fotograma gira desde donde mira ahora una parte de lo que le falta, y esa parte es el tiempo pasado entre el tiempo total (`0x473D37`, por el camino corto). Así gira rápido al principio, frena al final y mira al punto mucho antes de que acabe el tiempo; al final mira justo al punto desde donde esté.
- **Arreglo**: `turnTowards` en `src/app/main.cpp`, para el héroe y para los personajes de las escenas (que ahora guardan el punto, `turnPoint`, y lo miran desde donde estén, como el juego). Como nuestro juego va a los fotogramas de la pantalla, se calcula como lo haría el juego a 30 fotogramas por segundo, igual con cualquier pantalla.
- **Cómo se comprobó**: escena del nivel 73 (`cs\c610_000`): un giro de 21° de 800 ms queda casi hecho a los 450 ms y termina suave.

## Aline desaparecía al cargar una partida guardada mientras seguía a Carnby (2027-01-01)

- **Qué pasaba**: con Aline siguiendo a Carnby en la cueva de los Abkanis (nivel 73), al cargar la partida Aline ya no estaba. Volvía a aparecer al salir al nivel 75.
- **Por qué**: **el original hace lo mismo**. Los personajes de las escenas (lista `+0x3C0`) no se guardan: su parte de guardar y cargar (`0x42A60F`, hueco 5 de su tabla `0x4BD6E0`) no hace nada. Al cargar, el nivel se arma de nuevo y Aline empieza escondida (marca 0x01 apagada en el nivel 73); solo la sacan las escenas, que ya se habían visto. El script de entrada del nivel 75 la saca siempre y la pone a seguir al héroe (funciones 166, 168 y 175); el del 73 no.
- **Arreglo (propio)**: la partida guarda a cada personaje de las escenas (línea `movers`: número, estado, posición y rumbo; el que hacía una animación una vez queda de pie) y al cargar vuelven tal cual. Las partidas anteriores no tienen esa línea y cargan como antes.
- **Cómo se comprobó**: nivel 75 con Aline siguiendo: guardar con F5 y cargar con F8; el registro dice `1 characters of the scenes put back` y Aline sigue junto a Carnby.

## La última escena del nivel 77 no acababa y el anciano no estaba en el suelo

- **Qué pasaba**: en la escena final del nivel 77 (`cs\c703_131`) el enemigo se quedaba mirando al cielo, moviéndose sin fin, y no pasaba nada más (no salía el vídeo ni se iba al nivel 78). Antes, cuando Aline se arrodillaba a atender al anciano que acababa de caer, el anciano no estaba.
- **Por qué (el final)**: la orden 37 de las escenas la teníamos como «nada», pero su función (`0x4306B7`) devuelve 1, y con eso el exe (`0x431007`) vacía los vigilantes de la escena (`0x4311F2`) y la escena se acaba. Sin ella, quedaba esperando la animación del enemigo, que se repite sin fin.
- **Arreglo (el final)**: la orden 37 vacía los vigilantes y ningún bloque vuelve a empezar; la escena acaba, corre su script 0 (vídeo 36 y nivel 78).
- **Por qué (el anciano)**: el bloque 6 de la escena manda al anciano (personaje 0) a la marca 0, el escondite fuera de la vista donde luego van también Carnby y Aline, justo cuando empieza la toma en que Aline camina hacia él. El archivo es igual en todas las ediciones y, por lo que se leyó del exe, lo hace. La escena de PS2 lo esconde después de la toma (su bloque 7), y en el juego de GOG se le ve en el suelo.
- **Arreglo (propio)**: en esa escena se deja fuera esa única orden; el anciano sigue en el suelo mientras Aline lo atiende.
- **Cómo se comprobó**: `--level 77` con capturas: Aline se arrodilla sobre el anciano, la escena acaba a los 135 s, sale el vídeo 36 y a los 156 s se está en el nivel 78.

## El rayo de la pistola lumínica salía lejos de la pistola

- **Qué pasaba**: con la pistola lumínica de Carnby (la de rayo, `weapon8`), el rayo nacía bastante por debajo y a un lado de la pistola, así que parecía ir en otra dirección, aunque los monstruos morían igual.
- **Por qué**: tomábamos la boca del arma como el centro de los puntos de su fogonazo. El fogonazo de esta arma es el propio rayo, un modelo de 2,4 m de largo, y su centro queda lejos de la mano. El exe (`0x469AF0`) pone la boca, el fogonazo y los sistemas de partículas en el **hueso 2** del modelo del arma (`0x417D64`). En las demás armas el fallo era pequeño: su fogonazo salía unos centímetros hacia dentro del cañón.
- **Arreglo**: la boca es el hueso 2 del arma, y el fogonazo se dibuja ahí con los ejes de la muñeca (girado 90° para Aline, como el exe).
- **Cómo se comprobó**: la partida del jugador en el nivel 79 con la pistola lumínica: el rayo sale de la punta y llega al monstruo; el revólver de Carnby (nivel 79) y el de Aline (nivel 27) con el fogonazo en la boca del cañón.

## Un perro atacaba desde debajo del suelo

- **Qué pasaba**: en el nivel 79, un perro que volvía a aparecer tras morir lo hacía casi un metro por debajo del suelo. Desde ahí mordía al héroe, pero no se le podía disparar.
- **Por qué**: su sitio de aparecer (el 4) está a z = −92, y el suelo de ese punto a −3. El exe pone al actor en el sitio tal cual (`0x454975`) y en su paso (`0x451E79` → `0x4032C2`) lo pega al suelo buscándolo hacia abajo desde **100 cm** por encima de sus pies (`0x40294D` con 100 para los actores; 60 para el héroe). Nosotros usábamos 60 para todos: desde −32 no había suelo debajo y el perro se quedaba a −92.
- **Arreglo**: cada cuerpo lleva su altura del centro; la de los actores es 100, como el exe.
- **Cómo se comprobó**: nivel 79, el perro puesto en su sitio 4 (−92) sube al suelo (−3) en el primer paso y se le ve correr hacia el héroe.

## La barra de munición de algunas armas no bajaba

- **Qué pasaba**: apuntando con la pistola lumínica, abajo a la izquierda salía una barra larga que no bajaba al disparar.
- **Por qué**: dibujábamos un trocito por cada disparo del cargador, hasta 40. La pistola lumínica tiene 125, así que la barra se veía llena hasta bajar de 40. Esa arma (y el fotopulsador, la bengala y el arma de plasma) tiene en su tabla la marca de **indicador**: el exe (`0x46D992`) no cuenta balas, sino las centésimas que quedan del cargador (balas × 100 / lo que cabe), de 2 píxeles cada una, dentro de un marco de 200 píxeles con una marca en el medio (`0x4161ED`).
- **Arreglo**: como el exe; sin el tope de 40.
- **Cómo se comprobó**: nivel 79 con la pistola lumínica de la partida del jugador: la barra empieza llena y baja al 80 % y al 60 % al disparar, dentro de su marco.

## Las luces de un monstruo muerto flotaban a un metro del suelo

- **Qué pasaba**: al matar un perro, su nube de luz azul se quedaba flotando a media altura, lejos del cuerpo tendido en el suelo.
- **Por qué**: las partículas de un actor salen de un hueso de su modelo (el 3 en los perros). Si el cuerpo estaba oculto, usábamos en su lugar un punto un metro sobre sus pies. Al acabar de morir el perro se oculta, pero sus partículas siguen saliendo un rato.
- **Arreglo**: como el exe (`0x454472`), las partículas salen siempre del hueso del modelo, esté el cuerpo oculto o no.
- **Cómo se comprobó**: nivel 79 con la pistola lumínica. Antes, al morir el perro, la nube pasaba de 31 cm a 96 cm de altura; ahora se queda en el suelo, donde muere.


## El cargador de la pistola lumínica desaparecía al vaciarse

- **Qué pasaba**: al recargar la pistola lumínica hasta vaciar su cargador de reserva, este desaparecía del inventario y los cristales que se recogían después no servían para nada: el arma ya no se podía recargar.
- **Por qué**: tratábamos todas las municiones como cajas de balas que se quitan al vaciarse. El exe (`0x448E6D`) tiene tres clases: el cargador `0x5A` (90, el de la pistola lumínica y el fotopulsador) es una carga en tercios (33 = un cargador del arma; los cristales, el objeto `0x7C`, suman 33 hasta 100) que **se queda vacío en el inventario**; la munición `0x77` (119, la del cañón de plasma) cuenta cargadores: cada recarga gasta uno y llena el arma; las demás son balas sueltas y la caja se quita al vaciarse. Con el cañón de plasma, tres cargadores daban tres disparos.
- **Arreglo**: la recarga como el exe, con sus tres clases; sin recarga si el arma ya está llena.
- **Cómo se comprobó**: nivel 79. Pistola lumínica con la reserva al 40 %: la primera recarga la llena (125) y deja 6 %; la segunda pone 22 y deja 0 %, con el cargador aún en el inventario. Cañón de plasma con 3 cargadores: queda lleno (100) y con 2.

## El fotopulsador no avisaba al cargarse

- **Qué pasaba**: manteniendo el disparo del fotopulsador no se veía ni se oía nada hasta soltarlo; no había forma de saber cuándo estaba listo. El destello azul del arma salía al soltar.
- **Por qué**: no copiábamos sus efectos de carga. El exe (`0x46C968`, `0x46C697`, `0x46CB6C`), al empezar a cargar, para todos los efectos del arma y enciende los de sus huecos 0 a 3 (su luz y sus partículas en la boca del arma); pasado un segundo enciende sin parar los de los huecos 4 a 7 (el aviso de «listo») hasta soltar. Al soltar cargado los apaga, lanza el pulso y hace un destello de pantalla de fuerza 200 que se apaga en un segundo (`0x4194B5`); soltado antes, apaga el hueco 1. Además, nuestro destello de pantalla duraba siempre 100 ms, sin mirar la duración pedida.
- **El sonido de carga**: es la muestra `0255_a` (y el clic sin munición, `0265_b`), que no existe en ninguna edición de PC (GOG, Steam, rusa, portuguesa): el juego original tampoco la suena.
- **Arreglo**: los efectos de carga y de «listo» como el exe, y el destello con su duración.
- **Cómo se comprobó**: partida del jugador (nivel 146, fotopulsador): al pulsar sale el destello azul del arma; pasado el segundo, chispas continuas; al soltar, el pulso y el destello blanco que se apaga en un segundo.

## Los monstruos planta aparecían de golpe y tardaban en atacar

- **Qué pasaba**: los PHOTOSAURE no se veían casi nada al aparecer y luego salían de golpe; se quedaban quietos 4,7 s.
- **Por qué (dos fallos)**:
  - Su efecto de aparición enciende también una luz gris que crece durante 5 s (grupo 8, la animación de luz 2), con su `+0x40` a 1. Creíamos que eso era «no alumbra el decorado», pero en el exe la malla del decorado se alumbra con **todas** las luces de tipo 2 encendidas (`0x41C6D0`, sin mirar `+0x40`), y `+0x40` solo quita la luz a los **modelos** (`0x41B100`, `lightModelVerticesOnScreen`: solo con `+0x40` a 0). Sin esa luz en el suelo, la silueta oscura del monstruo (solo oscurece lo de detrás: mezcla `0`, `0x301`, color plano × textura, `GL_MODULATE`) no se distinguía.
  - Su método de aparición (`0x45CDC8`) pide la animación `0x15` o, con la marca 4 de `+6` de su registro (`0x450C42` → `+0x2C8`), la `0x16`. Usábamos siempre la `0x15` (4,7 s). Los de los niveles 80 y 90 tienen la marca, y su `0x16` dura un fotograma: actúan mientras aún son sombra (los del 85 no la tienen).
- **Primer intento**: poner solo la marca, sin la luz: atacaban sin verse nada. Se deshizo y, al arreglar la luz, se volvió a poner: el jugador confirmó en GOG que no esperan a verse enteros.
- **Arreglo**: el decorado se alumbra con todas las luces animadas encendidas; los modelos, solo con las de `+0x40` a 0 (también las de la lista `+0x3C8`). Y la marca se lee del registro: el PHOTOSAURE, el OPHTALMICIDE (`0x457C1B`: 2 o 3) y el ARRACHEUR (`0x42C13F`: `0xC` o `0xD`) eligen su animación con ella.
- **Sin explicar**: en GOG se quedan quietos un momento al principio; aquí echan a andar a los 0,2 s. `changeAnimation` (`0x4287D0`) no cambia de animación si no hay transición desde la actual, pero el monstruo empieza sin ninguna (`0x417EEA` no hace nada).
- **Cómo se comprobó**: nivel 90, cámara 5: crece un resplandor en el suelo bajo cada uno, su silueta avanza oscura sobre él y ataca antes de verse entera (2,6 s).

## Una sombra en el aire durante la radio del nivel 91

- **Qué pasaba**: en la escena de radio del nivel 91 (cámara 1, ante la puerta), una franja oscura fina salía de la mano derecha del héroe (con el arma) y cruzaba en diagonal el hueco oscuro de la puerta hasta el suelo.
- **Por qué**: el volumen de sombra del arma quedaba abierto. Como el exe (`0x48A1A0`), poníamos un lateral en cada borde de un triángulo que mira a la luz si su vecino (la tabla `+0x58` de la malla de sombra) no mira a la luz o no existe. La malla de sombra del arma tiene caras superpuestas, con bordes en los mismos sitios: el mismo lateral salía tres veces en un sentido y una en el otro, y esa franja sobrante contaba en la plantilla.
- **Cómo se encontró**: cargando el `quick.sav` del jugador en ese momento; quitando la sombra de cada pieza (desaparecía sin la mano derecha); volcando los triángulos de los volúmenes de un fotograma y comprobando con Python que cada borde tuviera pareja (el cuerpo y la otra mano, sí; el arma, 8 bordes sin pareja). Dos ideas descartadas por las pruebas: el alargamiento del volumen (1000 cm, igual en todas las piezas) y el recorte junto a la cámara (nada se acercaba a menos de 3,6 m).
- **Arreglo (propio)**: los bordes de los triángulos que miran a la luz se juntan por la posición de sus extremos, se anulan un sentido contra el otro y solo lleva lateral cada borde que sobra. El volumen queda siempre cerrado; donde la tabla de vecinos era buena, el resultado es el mismo. La tabla ya no se lee.
- **Cómo se comprobó**: la partida del jugador, con sombras suaves y originales: sin la franja; la sombra del héroe en el suelo del nivel 90, igual que antes.

## El rayo del fotopulsador salía vertical

- **Qué pasaba**: al soltar el fotopulsador cargado, el haz del pulso salía recto hacia arriba desde el arma en vez de ir hacia donde apunta el héroe.
- **Por qué**: el modelo del haz es largo a lo largo de su eje z (fino en 0, ancho hacia los 180 cm: la cola y la cabeza), y lo girábamos con el z hacia arriba.
- **Intentos fallidos**: (1) copiar sin más la matriz del exe (`+0x44`: x hacia delante, y arriba, z a un lado) dejó el haz de lado, perpendicular al vuelo, y parecía no salir del arma: el exe da esa matriz tal cual a las partículas pero **traspuesta** a los modelos (`0x417C5C` → `0x405626` con 1). (2) Sin blanco, la matriz de nuestro cañón (sacada de la muñeca del héroe, no del hueso 2 del arma que usa el exe, `0x469AF0`) va inclinada: el haz salía en diagonal.
- **Arreglo**: cada proyectil guarda al salir su dirección (hacia el blanco o hacia donde vuela); el modelo pone su z en esa dirección con la cola en el punto del proyectil, como ya hacían los rayos del arma lumínica; las partículas siguen con x hacia delante y z arriba.
- **Cómo se comprobó**: partida del jugador (nivel 88, cámara 3), disparando hacia seis direcciones: la cola sale del cañón, la cabeza ancha va delante y el haz sigue la línea del disparo.

## Un ARRACHEUR se quedaba dando vueltas en el nivel 88 y no atacaba

- **Qué pasaba**: en el nivel 88, el ARRACHEUR que persigue al héroe por el mapa de caminos (puntos 7 → 8 → 9 → 10 → 11 → 0 → 1) llegaba al punto 11 y se quedaba girando allí (en un círculo de unos 20 cm), sin seguir ni atacar.
- **Por qué**: para pasar al punto siguiente hay que estar a menos de 150 cm del actual y ver el siguiente en línea recta (`0x453A6F`: el cuerpo del actor movido hasta allí contra el escenario, `0x403249`). Entre el 11 y el 0 el túnel hace una curva y la línea recta roza su pared por pocos centímetros: solo se ve desde una pequeña zona al noreste del 11, y el monstruo llega por el noroeste. Nuestras reglas son las del exe (misma prueba, esfera de 20 cm, `0x401955`, `0x405E13`); no encontramos la diferencia, seguramente unos centímetros en el camino de llegada.
- **También**: la prueba de línea libre de los monstruos se hacía con la esfera a 60 cm del suelo; el cuerpo de los actores la tiene a 100 (`0x450D8D`). Ahora usa 100, como el exe (no bastaba para este caso).
- **Arreglo (propio)**: si pasa más de 2 s dando vueltas junto a su punto sin ver el siguiente, pasa al siguiente igualmente; al andar resbala por las paredes y sigue el túnel.
- **Cómo se comprobó**: partida del jugador (save14, nivel 88): el monstruo pasa el punto 11 a los 2 s, ve al héroe desde el punto 0 y va a atacarlo.
