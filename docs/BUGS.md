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

