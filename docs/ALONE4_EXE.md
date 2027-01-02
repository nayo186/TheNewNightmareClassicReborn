# Lo que se sabe de alone4.exe y de sus archivos

Primera revisión: 2026-11-22, sobre la instalación de GOG en español (solo lectura).

## El ejecutable

- `alone4.exe`: 1.036.288 bytes, Windows de 32 bits (x86), compilado el **2001-06-01** con **Visual C++ 6.0** (enlazador 6.0, mezcla de C y C++).
- **Sin comprimir ni protegido**: tres secciones normales (`.text` 748 KB de código, `.rdata`, `.data` de 1 MB en memoria). Ghidra lo puede leer directamente.
- Dirección base `0x400000`, entrada en `0x4AEA3E`.
- Rutas de su código que quedaron dentro: `C:\work\alone4\master\PC\DRAW\DRAWTEXT\text.cpp` y `C:\work\alone4\master\PC\SCREEN\GLS\gls.c` (el código de PC estaba en una carpeta `PC\` aparte: la base es común con las consolas).
- Muchos textos de depuración en inglés y francés: nombres de clases (`CStandaloneMapsManager`), estados de los monstruos (`ARACHNOCIDE`, `RATLUX`, `PHOTOSAURE`, `TRICERAPTOR`, `HYBRIDE`, `ROTWEILER`…), `LIFE: %3d PROCS: %d DEPTH: %d` (parece un intérprete de scripts, como el "Life" de los primeros Alone), `CS: Found %d functions` (los archivos de `cs\`), `Get latest version of PsxLevelBuilder`, `PSX - Save name is created based on` (**los niveles se exportaban con la herramienta de PlayStation**: la versión de PC usa los mismos formatos que la de PS1). Esos textos son la mejor guía para poner nombre a las funciones.

### Lo que usa del sistema

| Librería | Para qué |
|---|---|
| OpenGL (cargado a mano con `LoadLibraryA`, no en la tabla de importación; también los controladores de 3dfx Voodoo `3dfxvgl.dll`) | Dibujo 3D. Readme: "tarjeta compatible con OpenGL". Textos `Default OpenGL Driver`, `Bound OpenGL ICD ok`, `Using OpenGL to play videos` |
| `DINPUT8` (DirectInput 8) y `WINMM` (`joyGetPos`) | Teclado, ratón y mando |
| `mss32.dll` (Miles Sound System, 30 funciones `AIL_*`) | Sonido, música (MIDI propio con `midi\`) y voces en streaming |
| `binkw32.dll` (Bink, 15 funciones) | Vídeos de `movies\*.BIK` |
| `ADVAPI32` (registro de Windows) | Opciones |
| `USER32`, `GDI32`, `KERNEL32`, `ole32`, `VERSION` | Ventana, archivos, reloj (`QueryPerformanceCounter`) |

Para la reimplementación: OpenGL, DirectInput, Miles y Bink se reemplazan por lo mismo que en AITD (bgfx, SDL3, SoLoud). Los vídeos Bink 1 necesitarán un decodificador propio o uno libre (FFmpeg lo lee).

## Los archivos

Casi todo está comprimido con **gzip** y relleno con ceros hasta múltiplos de 2048 bytes (sectores de CD). Python lo abre con `zlib.decompressobj(31)` (ignora el relleno).

| Carpeta | Archivos | Qué parece ser |
|---|---|---|
| `levels\<n>\` | 4156 (806 MB), 107 niveles numerados | Por cámara: `view_NN` (empieza por `G3D`: datos de la cámara/escena), `view_NND` y `view_NNS` (empiezan por `LMVR`: imágenes del fondo, la D más grande); `Carnby01`, `Aline01` (empiezan por `DRAM`: datos del nivel para cada personaje). Textos: `/LEVELS/%d/VIEW_%02d%c.` |
| `book\`, `doc\` | `.VRM` | Documentos y libros: al descomprimir miden 1.048.672 bytes = 96 de cabecera + **1024×512×2, una copia de la memoria de vídeo de la PlayStation** |
| `item\IT3D_n` | 159 | Objetos del inventario en 3D (`DRAM`) |
| `cs\` | 75 | Sin comprimir; probablemente los scripts de escenas (`CS: Found %d functions`) |
| `Dialog\` | 1460 `.wav` | Voces |
| `Sound2\` | 958 `.wav` | Efectos |
| `xa\XA01.XA`… | 92 | Música/sonido en streaming (cabecera `AFS`; `Xa.txt` lista su contenido) |
| `midi\` | 138 | Música MIDI propia (`MG102B01` + `.def`) |
| `movies\` | 51 `.BIK` | Vídeos; `MOVIES.TXT` los lista |
| `MAPA\`, `MAPC\` | ~95 cada una | Mapas de Aline (A) y Carnby (C) |
| `int\`, `menu\`, `weapon\`, `lefthand\`, `radio\` | | Interfaz, menús, armas, linterna/mano izquierda, radio |
| Raíz | | `NpcCarac.csv` (datos de los monstruos), `aweap.csv`/`cweap.csv` (armas de cada uno), `Text.csv`, `font8.pvr` (fuente, formato `PVRT`), `viewerobj.DCG`, `aitd4.cfg` (`mode_video pal`), `keys.bin`, `settings.bin`, partidas `_Alone4_*.sav` y `quick.sav` |

## Funciones identificadas

**Las direcciones son del `alone4.exe` de la versión española de GOG** (guardado aparte), el que tiene el proyecto de Ghidra. El de la versión inglesa (la base del proyecto desde el 2026-11-23) es otro y sus direcciones no coinciden.

Sus nombres provisionales están puestos en el proyecto de Ghidra desde `tools/ghidra/functionNames.txt` (al entender una función nueva: añadirla a la lista y volver a ejecutar `tools\ghidra\run.ps1 -Write RenameFunctions.java tools\ghidra\functionNames.txt`).

Nombres provisionales hasta ponerlos en Ghidra. Formatos que leen: `docs/FORMATOS.md`.

| Dirección | Qué hace |
|---|---|
| `0x4041FD` | Lee un archivo de trozos: para cada trozo busca su lector por las 4 letras |
| `0x403FC0` | Registra el lector de unas letras de trozo |
| `0x4165FF` | Registra los lectores de `G3DB` (`0x4166AA`) y `LMVR` (`0x4166BF`) |
| `0x44937E`, `0x46D42B` | Registran los lectores de `HAND` (`0x449395`) y `WEAP` (`0x46D8BB`): los dos leen un bloque con punteros (`0x40410A`) |
| `0x44C0CE` | Carga una cámara: `VIEW_NN`, `VIEW_NND` y `VIEW_NNS`. **Con la lente** (`0x44C1AD`): si la marca `+0x1C` del nivel está puesta (la pone `0x44BD11` con su segundo argumento: 1 solo desde la función 199 de los scripts, 0 desde la 3, la carga del nivel y `0x42FA94`) y la mano izquierda es la 3 (`0x4497AC`, la lente azul), suma 30 al número para leer los tres archivos (escena, fondo a oscuras y fondo iluminado) y luego lo resta (`0x44C3FD`): el nivel la sigue llamando N. `0x44BD11` no hace nada si la cámara pedida ya está cargada, así que ponerse la lente dentro de la cámara no la cambia: hay que volver a entrar. En el nivel 41, `view_40S` es la cámara 10 con el símbolo rojo en la pared de calaveras (2026-12-20). |
| `0x4061B0` | Prepara las dos texturas de una cámara para la linterna: pasa D y S a filas; la de S se queda con la mitad de arriba de D (lo oscuro), la de D se queda solo con la marca 0x80 y recibe, en el sitio de cada polígono de la escena, los píxeles iluminados de S (con `0x406690`); luego se cambian las paletas entre sí |
| `0x406690` | Copia un rectángulo de la imagen iluminada (640×480) a la hoja, guardando la marca 0x80 de cada píxel |
| `0x4166AA` → `0x4213AD` → `0x420C64` | Lector de `G3DB`: lee el número de hueco y el bloque, y sube sus texturas (si tiene) |
| `0x40410A` | Lee un bloque con punteros: tamaño, número de punteros, bloque y lista de dónde hay punteros (que se pasan de desplazamiento a dirección) |
| `0x4060C0` | Pasa los píxeles de orden Z (Morton) a filas |
| `0x419253` | Sube un fondo como textura |
| `0x4ABBC4` | `sprintf` |
| `0x4041FD` → `0x403FF3` → `0x404006` | Lector de `DRAM` (datos del nivel en `CarnbyNN`/`AlineNN`): igual que el bloque con punteros de `G3DB`, pero sin número de hueco |
| `0x44BEBD` | Carga los datos del nivel para el personaje: `\LEVELS\%d\%s%02d` (p. ej. `Carnby01`); comprueba la marca `0xDEADBEEF` y la versión `0x0131554C` |
| `0x4254D0` | Prepara un modelo con esqueleto: guarda en `+0x10c` el objeto del banco, reserva los búferes de trabajo por vértice (`+0xe8` posición 16 B, `+0xec` coordenadas de textura 8 B, `+0xf0` color 4 B, `+0x100` normal y luz 32 B) y por hueso (`+0x14`, 0x128 B), y calcula la caja que lo envuelve |
| `0x426AB0` | Pone el esqueleto en pose: para cada hueso, rotación (3 ángulos) y matriz a partir de la de su padre |
| `0x426830` | Mueve la sombra con el esqueleto; avisa si la sombra y el modelo no tienen los mismos huesos ("pivots") |
| `0x41AA80`, `0x41B100` | Luz que recibe un modelo, vértice a vértice: tres tipos de luz (0 puntual, 2 otra puntual, 1 foco = la linterna, con su cono) |
| `0x425320` | Junta las tiras de triángulos de cada material de un modelo en una lista de triángulos (`+0x110` número de materiales, `+0x114` listas, `+0x118` cuántos triángulos) |
| `0x4896E0` | Dibuja un modelo con OpenGL: para cada material elige la textura, las dos caras y la transparencia, y llama a `glDrawElements(GL_TRIANGLES, ...)` |
| `0x427250`, `0x4279C0` | Reproducen una animación: para cada pista, la posición, el giro y la escala del hueso en ese momento; luego los grupos de pistas que se mezclan con pesos |
| `0x413130`, `0x4132E8`, `0x413528` | Valor de una pista en un momento: posición, ángulos (por el camino más corto) y escala, en línea recta entre llaves |
| `0x425199` | Avanza el tiempo de una animación: hacia delante o hacia atrás, repitiéndola o parándose al final |
| `0x4270F0` | Recoge los eventos de una animación que caen entre el momento anterior y el actual |
| `0x436236` | **Cerebro del personaje** (máquina de estados): lee los botones y cambia de estado (`0x435F50`), y en cada estado pide una animación por su "base". Botones (bits de su parámetro): 0x01 adelante, 0x02 atrás, 0x04 correr, 0x08 girar a la izquierda, 0x10 a la derecha, 0x20 media vuelta, 0x40 arma (apuntar), 0x80 sin saber, 0x100 acción o disparo. Estados y bases (deducidos de los botones y comprobados con las animaciones que dan: quieto, andar, correr, media vuelta de 180°, apuntar y disparar con el revólver; el resto sin comprobar): 0 quieto (base 0), 1 andar (1), 8 correr (2), 4 andar hacia atrás (9), 7 girar (6), 0x13 media vuelta (12), 9 apuntar (4), 10 disparar (5), 3 andar apuntando (7), 2 disparar andando (8), 6 atrás apuntando (10), 5 disparar hacia atrás (11), 0x14 media vuelta apuntando (13), 0xB ¿recargar? (15); 0x10, 0x11 y 0x12 usan números de animación fijos (0x8C, 0x8D, 0x0E) o tablas propias (`0x4C5F00`) |
| `0x43A286`, `0x469FF3` | Eligen la animación de un personaje: `0x43A286` calcula la variación (columna 0 a 9: +1 con la linterna encendida, la marca de `+0x84` byte 10) y `0x469FF3` lee el identificador en la tabla de acciones del arma (bloque `WEAP` + 0x28, fila = base); el identificador se convierte en animación con la tabla del banco (fila × 10 + columna) |
| `0x48A1A0` | Dibuja la sombra de un modelo como volumen de sombra (stencil): triángulos de 3 índices y sus vecinos |
| `0x41806D` | Pone una animación a un modelo por su identificador (tabla del banco) y la hace avanzar el tiempo del fotograma (`DAT_0050570c`); devuelve lo que dice el reloj (1 se repitió, 2 terminó). El cerebro la llama en cada fotograma: si es la misma animación, solo avanza |
| `0x4287D0` | Cambia de animación: si es otra, busca su transición (`0x427030`) y cambia de golpe, la mezcla con la anterior o espera a una ventana (ver `docs/FORMATOS.md`); mientras mezcla, solo avanza la mezcla (`0x4282D0`); luego `0x4285A0` |
| `0x427030` | Busca la transición de una animación a otra y la ventana en la que cae el momento actual; falso si hay ventanas y no cae en ninguna (seguir con la actual) |
| `0x4282D0` | Un fotograma de mezcla: pose = la guardada + (la nueva − la guardada) × tiempo / duración, hueso a hueso desde el 1; mueve al personaje a la velocidad de la transición; al acabar pasa a la nueva |
| `0x4285A0` | Avanza el reloj de la animación (`0x425199`, con el ritmo de la animación) y calcula el **movimiento del personaje** en el fotograma: con la marca 0x04, recto a la velocidad de la animación (tiempo × velocidad × 0,030003); sin ella, lo que cambian la posición y el giro de su primera pista (el hueso 0) desde el fotograma anterior. Lo deja en el modelo (`+0xB4` posición, `+0xCC` giro) |
| `0x4339FE` | Construye el personaje que lleva el jugador (`GE_Hero`; tabla de funciones `0x4BD928`) |
| `0x433BF5` | Prepara al personaje: posición (`+8`), ángulos (`+0x14`, `+0x18`, `+0x1C`), modelo (`+0x44`), choques con el escenario (`+0xE4`), arma (`+0x324`), pesos de las mezclas a 0,25, estado 0 y animación 1 (quieto) |
| `0x438920` | Lee el mando o el teclado (`0x5C4738`) y pone las marcas del personaje: bit 4 adelante (`+0x8B`), 8 atrás (`+0x8C`), 0x20 correr (`+0x8D`), 2 girar a la izquierda (`+0x8E`), 1 a la derecha (`+0x8F`), 0x100 apuntar (`+0x92`), 0x200 el botón 0x80 del cerebro (`+0x91`), otro 0x10 acción (`+0x90`). **Media vuelta**: atrás pulsado, soltado y pulsado otra vez en menos de 300 ms (`+0x95`); atrás solo hace andar hacia atrás tras mantenerlo 300 ms. Otro botón 0x80 enciende o apaga la linterna (`0x435751`). También apunta la linterna con los ejes del mando (`+0x98`, `+0x9C`) y busca a quién apuntar |
| `0x436130` | Convierte esas marcas en los botones del cerebro (0x01 adelante... 0x100 acción) y llama al cerebro (`0x436236`); antes, `0x435FFC` aplica el estado elegido en el fotograma anterior (`+0x34C` → `+0x348`) |
| `0x434802` | Gira y desplaza al personaje: suma el giro de la animación a sus ángulos; con `+0x8E` gira a la izquierda y con `+0x8F` a la derecha **6° por fotograma** (6 × milisegundos / 33; el ángulo se pasa de grados con 2π/360, `0x473C8E`); gira el movimiento de la animación según hacia dónde mira y lo deja en `+0x2AC` |
| `0x434D31` | Aplica ese movimiento a la posición comprobando los choques con el escenario (`+0xE4`) y coloca el modelo (`0x416F9F` posición, `0x417B2A` ángulos) |
| `0x44A39D` | Prepara el nivel con su `DRAM` (`nivel + 0x28`): el mapa de choques (`+0x3E4` → objeto de choques del nivel, `nivel + 0x5C`, `0x401021`), el personaje en su posición de entrada (`+0x3B4`), las listas de objetos (`+0x3B8`...) |
| `0x402813`, `0x40294D`, `0x403638`, `0x4035CC` | Preparan el objeto de choques de alguien: marcas (0x01 contra el escenario, 0x02 contra otros, 0x04 resbalar por las paredes), altura del centro y radio (el personaje: 60 y 20 cm), esfera para los choques entre personajes (radio 40 a 60 cm de altura) y esferas pequeñas del cuerpo |
| `0x4029EE` | Mueve a alguien de un punto a otro con choques: primero contra los demás (esferas), luego contra el escenario (`0x401D4A`); si choca, resbala por la pared (marca 0x04) o se queda donde estaba |
| `0x403249` | ¿Camino libre hasta un punto? Mueve el cuerpo de choques hasta allí sin la marca 2 (solo contra el escenario, `0x4029EE`) y lo devuelve a su sitio: libre si no tocó nada (aunque resbalara). Lo usan los cerebros de los monstruos y el seguimiento de caminos `0x453A6F` (pasar al punto siguiente: a menos de `+0x25E` del actual, en 2D, y libre hasta el siguiente). |
| `0x401D4A` → `0x401C78` → `0x40152B`, `0x401955` | Choque de una esfera que va de A a B contra el mapa: recorre las casillas de la rejilla que toca el movimiento y prueba sus planos sueltos y polígonos (`0x405E13`: corte con el plano a la distancia del radio; `0x40597D`: distancia a un borde) |
| `0x4A31EF`, `0x4A33FB` | El detector de disparadores del personaje (`+0x2E4`): con el mapa de disparadores (`nivel + 0xE8` = `+0x3E8` del `DRAM`), cada vez que se mueve prueba su paso a 1 m de altura contra las paredes de disparo (`0x4A36A7`, `0x405F03`) y las zonas (`0x4A372C`), y avisa al oyente (`+0x2B8`, tabla de métodos `0x4BE0EC`) |
| `0x4A32DB` | El mismo detector cuando el personaje **se pone en un sitio** (función 72 de los scripts, `0x46438C` → `0x434A0E`, el punto marcado N): vacía su lista de zonas sin avisar de ninguna salida y, por cada zona que contiene el punto nuevo (a la altura `+0x1C` + `+0x20`), llama en el momento al método «entrar» del oyente (`[vtable+8]`), sin esperar a que se mueva. En el nivel 144, la zona 6 (fuera, al pie de la escalera del avión) pone al héroe en el punto 2, dentro, que queda a unos 5 cm de la zona 2: no salta hasta que da un paso, y entonces la zona 2 lo baja al agua (punto 3). El motor hace lo mismo (`stepKnown` = falso: la próxima vuelta, «desde fuera de todas») |
| `0x466EE8` | El oyente: al cruzar la pared k, si la cámara actual es la que pide el disparador k (`+0x3AC` del `DRAM`), ejecuta su script de entrar o de salir |
| `0x44BD11` | Pide una cámara (`nivel + 0x14` = hay cambio, `+0x18` = cuál); `0x44B4E1` la carga después con `loadCamera` |
| `0x44B91B` | Entrada al nivel: pide la cámara de la posición de entrada (+0x1A) y ejecuta su script (+0x20) |
| `0x44DF07` → `0x4629A6` → `0x411918` | Ejecuta un script: busca una máquina libre (0x60 bytes cada una) y lo arranca |
| `0x411FC5` | **La máquina de los scripts**: una instrucción por llamada (ver `docs/FORMATOS.md`); `0x412F99`, `0x412FCB`, `0x413025` leen del código un byte, un u16 y un i32; `0x411C06`/`0x411C7E` meten y sacan de la pila |
| `0x4667AC`, `0x47389E` | Dan a cada máquina su tabla de funciones del juego (`0x411F97`): 203 en `0x4C7878`, 72 en `0x4C7EE4` |
| `0x462D39`, `0x4665B4` | Funciones 3 y 199 de los scripts: poner la cámara N (argumento 0 de la pila, `0x411AF8`) |
| `0x436236` (armas) | Apuntar: quieto, andando o andando hacia atrás con el botón 0x40 y un arma en la mano (`0x4696E0`) pasa a 9, 3 o 6; apuntando, 0x100 dispara (el arma, entrada `+0x20` de su tabla, cuando `+0x368` lo permite) y pasa a 10 (o 2 y 5 andando), que juega la animación de la acción 5 hasta el final y vuelve a 9; soltar 0x40 baja el arma. Las armas 2, 6 y 8 disparan seguido (`DAT_00505c04`) |
| `0x49A4DD` | toca un hueco de un banco de sonido como una nota, en el siguiente de 16 canales (cambio de programa MIDI `0xC0 | canal`, `0x49AF2A`); devuelve banco << 16 | canal |
| `0x49A393` | volumen izquierdo y derecho → volumen (I+D)/2 y panorama D·128/(I+D) |
| `0x49A1EA` | lector del trozo `DSND` (banco de sonido de un archivo): lee el banco y llama a `0x49BC7B` |
| `0x49BC7B` | llena los huecos del banco con las muestras de `SOUND2` según las tablas del ejecutable (archivos en `0x4DBF90`, grupos en `0x4E2CD8`) |
| `0x452B31` | el actor atiende los eventos de su animación: 1 golpe al héroe (con la distancia del evento y el daño de su ataque), 2 agarre, 200 sonido... |
| `0x4270F0`, `0x41816B` | juntan los eventos que pasa el reloj de una animación en una cola de 16 (`+0x2C`/`+0x30` del modelo) y los sacan uno a uno |
| `0x435281`, `0x435338` | el héroe recibe un golpe: guarda quién (`+0xD0`), estado 0x11 (herido), resta la vida (estado de la partida `+0xC`); sin vida, estado 0x10 (muerto) Solo si `+0x35C` (se apaga al morir o al ser agarrado, `0x4351AD`; no hay pausa tras un golpe). El daño viene de `0x452B31`: `0x507B64` + clase × 0x40 + `+0x254` × 2, y `+0x254` siempre es 0 (solo lo pone `0x4509C0`): el primer ataque. |
| `0x451853` | cerebro de la clase base de actor (entrada `+0x24`): comportamientos 1 esperar, 2 atacar, 4 perseguir, 5 ir a un sitio, 7/8 herido |
| `0x4982CF` | lee un archivo de `midi\` (`MIDB`): tablas de programas, secuencias en sus huecos (5), bloque de instrumentos |
| `0x4987F2` | el reproductor de secuencias (200 veces por segundo): eventos, secciones (control 98), volumen que se mueve |
| `0x49B5B6` | toca una nota: busca una de 12 muestras libres, volumen, panorama, velocidad = 44100 × frecuencia de la nota × 100 / raíz, bucle si la marca es 3 |
| `0x49C5AE`, `0x49BFD9` | el instrumento de un programa: de la tabla musical (`0x4E2D98`) o de ambiente (`0x4E3798`) según el archivo (`0x49B090`, lista `0x4E7BE8`); carga `Sound2\<nombre>.wav` |
| `0x4992F7`, `0x4998EB`, `0x499B26`, `0x499589`, `0x499624` | tocar una secuencia por su nombre (volumen, sección, veces), cambiar su volumen, moverlo en N segundos, elegir su sección (`0x499589` solo la apunta en `+0xC20` y sus veces en `+0xC22`, si existe; la música va a ella al acabar la sección que suena, y una segunda petición antes de eso pisa a la primera), pararla |
| `0x45CE8F`, `0x43F8CF` | cerebros propios de PHOTOSAURE y de HYBRIDE (hechos, ver `docs/FORMATOS.md`) |
| `0x4524EA` → `0x418AB3` | ¿le da la luz de la linterna al actor? (marca 2 de `+0x15C` de su modelo) |
| `0x45E006` | adónde huye el PHOTOSAURE: 0 atrás, 1 o 2 a un lado si a 120 cm hay sitio (rayo `0x403249`) |
| `0x449662` | cada fotograma coloca la mano izquierda y, si su `HAND` tiene luz (`+0x14`), su foco (`0x418461`: misma posición y giro que la mano) y su luz puntual en un punto del modelo de la mano |
| `0x41A2C0` | luz de los vértices de la malla de la escena (el fondo): la misma fórmula del foco (255 × (1 − d²/cono² − p/alcance) × 2 / 255), atenuada fuera de un rectángulo de la pantalla (× 1/(0,05 × píxeles fuera)) |
| `0x44948D` | carga el `HAND`: `+0x15` bit 1 → ¿haz estrecho? (`0x418689`), bit 2 → alcance largo (`0x505730`: 1875 en vez de 625) |
| `0x419D40` | crea una luz: tipo, color 255, radios² 10000 y 2500; la del foco con focal 160 / tan(1,7921 / 2) = 128 (`+0xD4`) |
| `0x42F4DB` | el actor se gira poco a poco hacia un punto (`+0x54`) |
| `0x452277` | ¿ve el actor al héroe? (distancia menor que `+0x258`) |
| `0x455080` | lee `\NPCCARAC.CSV` (características de los monstruos) a `0x507B60` |
| `0x479CD2` | descifra los `.csv` del juego |
| `0x454B20` | fábrica de actores (lista `0x3B8`): la clase según el tipo (`+8` del registro); luego llama a `+0x20` de su tabla (`0x450C42` en todas: lee el registro) |
| `0x45126C` | el actor atiende su cola de órdenes (`+0x2B6`): aparecer, desaparecer, morir... y cambia su presencia (`+0x2B2`, `0x451251`) |
| `0x46850C` | crea una cosa con modelo del nivel (lista `0x3BC` del DRAM): posición, ángulos, modelo, animación, sombra y piezas según sus marcas |
| `0x438920` (escenas) | **Sin mandos durante las escenas**: con una escena en marcha (`0x44EB0C`: la de `+0x1EBC` del juego) o el héroe llevado por el juego (`+0x344` = 3) no abre el inventario (`0x44D52E` → `+0x1EB4` → `0x441D4F`), ni hace la acción de usar, ni enciende la linterna, ni apunta (`+0x92`, `+0x91`), ni abre el menú de guardar; usar solo sigue con los textos. Con el héroe muerto (`+0x4D`) tampoco |
| `0x468AD8`, `0x468C1B` | mostrar u ocultar una cosa con modelo (`+0x94`), y consultarlo (funciones 38 y 39 de los scripts) |
| `0x468A66`, `0x4689DE`, `0x432249`, `0x432265` | La memoria de las cosas con modelo (marca 0x01 del DRAM): escribe en el byte `+0xB0C + n` del estado de la partida (n = su `+0x1E`) 0x01, más 0x02 si se ve y 0x04 si su brillo se ve; y lo lee al hacer el nivel (`0x46850C`). Se escribe al salir del nivel (`0x468A48`, hueco 3 de la tabla `0x4BE180`) y al guardar (`0x46938F` con 2, hueco 5); se lee al cargar (`0x46938F` con 3). El estado empieza con esos 256 bytes a 0 (`0x431D29`) |
| `0x468C2F`, `0x468CA7` | mostrar u ocultar su sombra (`+0x95`, función 97); ponerle una animación y animarla (`+0x48`, `+0x96`, función 40) |
| `0x476EA9` | matriz de giro por tres ángulos: sobre z, luego y, luego x (`0x47424B` seno, `0x47428A` coseno) |
| `0x46D4E3` | `GE_WeaponManager`: carga la mano derecha: `\weapon\%s\righthd` sin arma, `\weapon\%s\weapon%d` con ella |
| `0x4438E5` | **Abre el inventario**: carga `\INT\INVENT1` o `INVENT2` según el personaje, sus cuatro tablas (tipos, combinaciones, documentos y la 3.ª), elige la pestaña por el tipo del objeto en la mano (`0x448BC0`) y monta la página (tipo `0xB4`) con dos objetos propios (`0x447F90`, `0x448180`, tablas `0x4BDB28`, `0x4BDB48`; sin estudiar) y el menú de `0x4442A8`; fondo gris `0x202020`; el objeto elegido en 3D (`0x456DAD`: carga `\ITEM\IT3D_%d` y lo gira). |
| `0x4442A8` | El menú del inventario: una columna en x 456 desde y 200, cada 40: Weapons (`0x100`), Objects (`0x101`), Notebook (`0x102`), Documents (`0x104`) y, con trucos, Cheat Mode (`0x45F`); la lista de la pestaña elegida la hacen `0x4449E7` (armas), `0x444647` (objetos), `0x44487B` (documentos). |
| `0x444CE5` | Cambia de pantalla del inventario: 0 el menú; 8, 5, 7 las listas de armas, objetos y documentos; 1, 2, 3, 0xF las acciones de un arma, un objeto, un documento, una munición; 9, 10, 0xB, 0xC examinar. Su segundo argumento: 1 suena el hueco 0, 2 el hueco 1. |
| `0x44632B` | **Las teclas del inventario**: arriba y abajo mueven por el menú o las acciones (hueco 3); en una lista, izquierda y derecha de uno en uno y arriba y abajo una fila (5 objetos, 2 armas). Usar sobre una fila: `0x100` armas, `0x101` objetos, `0x102` el cuaderno (`0x447C6B`), `0x104` documentos; sobre un objeto (número + 10000) sus acciones según su tipo; `0x203` Equip (`0x447993`), `0x200` Examine, `0x201` Reload (`0x44766E`), `0x300` Use (`0x4470B1`), `0x301` Examine, `0x302` Combine (y elegir el segundo, `0x4477A2`), `0x205` Split, `0x310` Consult (`0x447CB1`), `0x311` Examine. Si algo no se puede, hueco 2 y un aviso 5 s en (52, 280) (`DAT_00505CFC` 1: "This object cannot be used here."). Atrás (`0x447A88`): un paso atrás con el hueco 4; desde el menú cierra con el 5. Los sonidos son del banco de `menu\ingame2` (el `DSND` del archivo es su banco 2). |
| `0x4449E7`, `0x444647` | Las listas: los objetos que lleva de ese tipo **por su número**, desde (60, 20), a 66 (armas 132) y una fila 66 más abajo pasado x 330; junto a cada uno su cantidad (desde 2; armas: las balas del cargador o "N/A"; munición su caja; el 0x5A en %). |
| `0x442974` | Una fila del menú: el texto (la elegida latiendo y desplazada 16 a la izquierda, volviendo de 2 en 2 por fotograma), la raya `BMP_LINE_SELECTION`/`NOSELECTION` en (x − 10, y − 4) y un degradado de ahí hasta la esquina de abajo a la derecha, de `0x090A0B` a `0xB8C2C4` (la elegida) a la derecha. |
| `0x442CF4` | Un objeto de la lista: su dibujo `ITEM_n` (los no elegidos a 0x64/0x80), su cantidad y, el elegido, unos corchetes (`0x4A5C53` con −6), blancos mientras se eligen sus acciones. |
| `0x447FD0`, `0x4481C0` | El fondo: líneas `0x2B2B33` cada 40 píxeles salvo dentro del marco. La vida: 157 columnas desde x 443 entre y 32 y 89 que se encienden al paso del latido (256 − 4 × la distancia) del color del estado (0 `0xD7BC23` llena, 1 `0x8000`, 2 `0x80FF` bajo 76, 3 `0xFF` bajo 26); avanza 2, 3 o 4 por fotograma y al pasar de 314 vuelve a 0 con el hueco 6 (el corazón). |
| `0x4470B1`, `0x449E10` | Usar un objeto: los botiquines (0x72, 0x1A, 0x97) dan 50 de vida si no está llena (uno menos); el amuleto 0x7E abre la lista de guardar (`0x44202B`); los demás, la zona del nivel en la que está el héroe (`+0xF4`): con la marca 4 acepta cualquiera, si no los 4 de su `+0x18` (`0x44CA60`); con la marca 2 mirando hacia su ángulo; corre su script `+0x10` con el objeto en `+0xF0` (función 60). |
| `0x4477A2` | Combinar: busca la pareja en la tabla 1 del archivo (en cualquier orden), quita las dos, da el resultado y, si el 4.º no es 0xFF, quita ese también. Separar (el mismo dos veces): la fila cuyo resultado es el objeto, lo quita y da las dos partes. |
| `0x447CB1`, `0x4312BE` | Consultar un documento: abre `\BOOK\<archivo>` de la tabla 2 (con la marca, `0x473A1A` con 0: la pantalla de puzle `\BOOK\MGDICTA`, el dictáfono; se sale con su botón de expulsar y vuelve al inventario, `0x4438E5(0x104)`). Las páginas, `0x455AFB`: el cuaderno muestra una nota por página, las anotadas (`+0x150` del estado, función 160), tras `<font hspacing= -1><window left=10 right=10 top=10 bottom=10>`; izquierda y derecha pasan página con el hueco 0. |
| `0x46A0E2`, `0x4696F5` | **El disparo** (el fogonazo es un modelo con la marca de material `0x04`: se dibuja sumado como luz, sin sombrear): muestra el modelo del fogonazo del arma (`+0x0C`, el modelo `+0x04` de su `WEAP`, `0x416EA6`) y deja salir sus sistemas de partículas (`0x41775D` → `0x41F41A`): las parejas de `+0x14` del `WEAP` de tipo 1 (de tipo 2 y 3, otros objetos de su modelo, sin estudiar). |
| `0x4493C7` | `GE_LeftHandManager`: carga la mano izquierda `\lefthand\%s\hand%d`; la eligen el inicio de la partida (1), el cierre del inventario (`0x4433EC`: 1, 3 o 4 según los objetos 0x55, 0x7F y 0x4F) y un suceso de animación (`0x434409`: 2) |
| `0x466F84`, `0x467031` | Métodos 2 y 3 del oyente del personaje: entrar y salir de una zona del mapa de disparadores (scripts de +4 y +8 de la zona, `+0x3B0` del `DRAM`); la zona con acción en la que se está queda en `nivel + 0xEC` (`0x449C9E`) |
| `0x449CB7` | **El botón de acción**: con zona de acción, comprueba si hace falta mirar hacia un lado (marca 0x02) y ejecuta su script (+0xC); sin ella, el script de `+0x1C` del `DRAM` |
| `0x44B3E1` | Elige la posición de entrada al nivel: la obligatoria (+0x1C = 100), la que viene del nivel anterior (+0x18) o, al empezar, la de −1 |
| `0x44DCEF` → `0x44DD12` | Función 4 de los scripts: apunta el nivel pedido; después del fotograma se cambia de nivel (`setupLevelFromDram` con ese número) |
| `0x464E4D` | Función 108: pregunta con un texto del nivel y sus respuestas ("Yes@No"), `0x43CE5F` |
| `0x465A90` | Función 154: muestra un texto del nivel como mensaje, `0x43D661` |
| `0x4A9EF0` → `0x4AA0F8` | Al arrancar (versión española): carga los textos de `Provider\locale` (`0x4AA2D8` lee uno: UTF-16, se queda con el byte bajo) |
| `0x4A9FAF`, `0x4AA047`, `0x4A9FF7` | (Versión española) busca la ruta del archivo de nivel en la tabla de `0x4F8888` y convierte el texto k del nivel en un texto de `locale` |
| `0x40294D` | Da al cuerpo de choques su altura del centro (`+0x64`) y su radio (`+0x68`): el héroe (`0x433E7C`) y los personajes de las escenas (`0x42968B`) 60 y 20; **los actores** (`0x450D8D`, en `0x450C42`) **100 y 20**. |
| `0x4032C2` → `0x401B4F` → `0x4012C0`, `0x401658` | Pega a alguien al suelo: rayo hacia abajo desde la altura del centro, en la casilla del punto, contra las piezas pisables (`0x405BEC`); también dice el tipo de suelo |

El juego dibuja con **OpenGL** (llamadas a través de punteros a funciones como `DAT_00526fd0` = `glDrawElements`). Para encontrar funciones por su código: `tools\ghidra\run.ps1 DecompileByCode.java <patrón>... <salida.c>` (decompila todo, tarda unos minutos; los patrones sin espacios, paréntesis, comas ni punto y coma, porque el `.bat` de Ghidra corta ahí: `\x20`, `\x28`, `\x29`, `\x2b` y `.*` en lugar de `[^;]` o `{0,60}`).

## La luz de los personajes (`0x41AA80`, `0x41B100`)

Cada luz es un objeto con: tipo (+0x00), encendida (+0x08), posición (+0x0C), color (+0x24), radios al cuadrado (+0x44, +0x48) y, para el foco, una matriz de vista (+0x94 a +0xCC) y una distancia focal (+0xD4). La luz se suma, vértice a vértice, al color de cada vértice del modelo (búfer `+0x100` del modelo, 32 bytes por vértice: normal y color). Constantes leídas del ejecutable:

- **Tipo 0 (luz puntual con dos radios):** con la distancia al cuadrado d², fuerza 1 si d² < interior; si no, (exterior − d²) / (exterior − interior); se apaga a partir del exterior (+ 900 de margen). Luego × lo que la cara mira a la luz (normal · dirección), × color.
- **Tipo 2 (luz puntual con un radio):** fuerza (r² − d²) / r², × 2, × normal · dirección, × color.
- **Tipo 1 (el foco de la linterna):** el vértice se pasa a la vista de la linterna (profundidad p y desplazamiento proyectado con la focal). Solo alumbra si 25 < p < alcance y si el desplazamiento² < cono². **Alcance 625** (6,25 m), **1875** si la marca `0x505730` está puesta; **cono² 10000**, **1250** si la marca `0x505731` está puesta (haz estrecho). Fuerza = 2 × (1 − desplazamiento²/cono² − p/alcance); solo en las caras que miran a la linterna, × lo que la miran × 2 × color. `0x41B100` además la atenúa cerca de los bordes de un rectángulo de la pantalla (× 0,05 por píxel fuera).
- Las escenas de cámara traen dos grupos "posición + intensidad + 20" con la posición muy alta (unos 12 m) y compartida por las cámaras de una sala: seguramente la luz de la escena (la luna) para iluminar y dar sombra a los personajes (`docs/FORMATOS.md`).
- Los colores del trozo `HAND` de las manos con linterna (`dcdcff`, `ffffff`, `6464ff`...) podrían ser los de su luz.
- Sin usar aún en el visor: hace falta la lógica del juego (dónde está y adónde apunta la linterna de quien la lleva).
- **La luz de los modelos (2026-12-01):** `0x426070` parte del color ambiente del juego de luces (`+0x7C4` del objeto, que `setupLevelFromDram` pone con `0x418696` desde el `+0x24` o `+0x28` del DRAM) y suma cada luz del juego (`+0x6C0`) con `lightModelVertices` (`0x41AA80`), **por hueso**: la distancia y la dirección se toman desde el hueso (`+0x30` de su matriz) y valen para todos sus vértices; cada vértice suma color × fuerza × (normal · dirección), si es positivo. Tipos (`0x4182CC(tipo, dueño)`, encendida al crearla): **0**, de lleno hasta el radio `+0x44` (al cuadrado) y luego (r2² − d²) / (r2² − r1²) hasta `+0x48`; **2**, 2 × (r² − d²) / r² (`+0x44`, `DAT_004BD65C` = 2); ninguna pasa de r² + 900 (`DAT_004BD658`). **1** es la linterna (foco). Colores 0..255 (`0x4184CD`, en `+0x24`), sitio en `+0x0C` (`0x418417`), radios con `0x418566`/`0x4185CE`. Las luces que hay: **las del nivel** (tipo 0, `0x44FBA2` desde `setupLevelFromDram`, la lista `+0x3CC` del DRAM: color encendido `+0x0C` si el nivel tiene la luz (`isLevelLit`, `0x449A6B`) o el de a oscuras `+0x10`); **la del héroe** (tipo 2, `0x43A3E0`, colocada cada fotograma por `0x43A655`: gris `0x78`, 80 cm, 20 cm por encima de lo que da la función `+0x24` de su clase (`0x42BFA9`/`0x42EAE8`: el hueso 3, el pecho), encendida solo con la linterna, `+0x4D`); la del inventario (`0x457002`, tipo 0, gris `0x80`) y las de las páginas de menú (`0x46EB00`). Por eso con la linterna se iluminan la cara y el pecho y no las piernas. La malla de luz de cada cámara (`0x41BD50`: sus dos luces "muy altas", la luna) es solo la de **las sombras** (`0x489F30` dibuja la plantilla con 255 − su `+0x2C`): no alumbra modelos. La linterna (tipo 1) solo alumbra de 25 cm por delante de su origen (`DAT_004BD638`; alcance `0x4BD644` 625 o `0x4BD648` 1875; cono² `0x4BD63C` 10000 o `0x4BD640` 1250); la coloca `0x449662` con el sitio y los ángulos del objeto de la mano mediante `0x418461`, y `0x41C4A0` la copia en la malla de luz de la cámara (`+0xAC`), que `0x426070` aplica además con `0x41B100`.

## Nombres originales y textos (2026-11-23)

- **Clases del motor** (textos del ejecutable, para usar sus nombres): `GE_Object`, `GE_VisualObject`, `GE_Actor`, `GE_Character`, `GE_Hero`, `GE_Carnby`, `GE_Aline`, `GE_Level`, `GE_LevelManager`, `GE_LevelObject`, `GE_Light`, `GE_DynamicLight`, `GE_ParticleGenerator`, `GE_LeftHandManager` (la mano izquierda: linterna...), `GE_WeaponManager`, armas `GE_BasicWeapon`, `GE_ImmediateWeapon`, `GE_ProjectileWeapon`, `GE_PlasmaWeapon`, `GE_LightningWeapon`, `GE_PulsarWeapon`, proyectiles `GE_Projectile`, `GE_Grenade`, `GE_Missile`, `GE_PulsarMissile`. Y `G3D_ResourceBank` para los bancos `G3DB`.
- **Monstruos** (de sus mensajes de depuración "<NOMBRE> STATE: %d"): `ARACHEUR`, `ARACHNOCIDE`, `HYBRIDE`, `PHOCOMELE`, `PHOTOSAURE`, `RATLUX`, `ROTWEILER`, `TRICERAPTOR`, `NPC STANDARD`, y las transformaciones `OBED_TRANS` y `HOWARD_TRANS`.
- Fecha de compilación: `May 31 2001 16:31:23`.
- **Textos del juego en español**: dentro del propio ejecutable (la versión de GOG es la española), en Latin-1, en `.rdata` (por ejemplo, desde `0x4C6B6C`: "Pulsa INTRO para continuar.", "¡GUARDAR o CARGAR!", "Cargando..."; desde `0x4C7638`: "CONFIGURAR CONTROLES", "ARRIBA", "LINTERNA", "CORRER", "APUNTAR"...). `Text.csv` solo tiene 4 mensajes de consola en inglés (restos de Dreamcast). `Dialog\` son las voces en WAV (`AL_`, `CA_`, `TR_`...); no se han encontrado subtítulos.

## Pendiente de averiguar

- Formato de `G3DB` (salvo la escena de cámara), `LMVR` (segunda paleta), `DRAM`, `VRM`, `AFS`, `cs\` y `.def`.
- Cómo dibuja la linterna: la forma de la luz sobre la malla de la escena (`G3DB`). Ya se sabe que los fondos tienen máscara (bit 0x80) y malla 3D.

## Vídeos (2026-11-24)

| Dirección | Qué hace |
|---|---|
| `0x4811CF` | Toca el vídeo número N de `MOVIES.TXT` (`\MOVIES\<nombre>.BIK`) con unas marcas (`0x40800000` en los que se pueden saltar, 0 en los logos la primera vez, `0x800000` en el final). |
| `0x480EE0` | Lee `MOVIES.TXT`. |
| `0x4798C9` | Bucle principal del programa: al arrancar los vídeos 0 y 56 (con marcas 0 la primera vez; si `DAT_005c494c & 2`, con `0x40800000`), el 3, y el título (`0x480AC6`). Al elegir personaje, el vídeo 5 (Carnby) o 4 (Aline) y la partida en el nivel `0x84 - 0x66` = 30 (Carnby) o `0x84` = 132 (Aline), con `CARNBY`/`ALINE`. Al acabar: el 1 (final) o `\DOC\GAMEOVER`. |
| `0x480AC6` | Título: si se elige Nueva partida (`FUN_00403e00() == 1`) y no está la marca `0x200`, el vídeo 2 (intro) antes de elegir personaje. |
| `0x463908` | Función 42 de los scripts: fundido (`0x418845`), reacción del personaje (`0x43540E`), el vídeo del argumento 0 con las marcas del 4, y vuelve a cargar la cámara. |
| `0x480E32`, `0x480ECB` | Audios de `xa\XA%02d.XA` y si han acabado (sin estudiar). |

## Escenas de radio, voces y resplandor (2026-11-24)

| Dirección | Qué hace |
|---|---|
| `0x465B93` | Función 158 de los scripts: `FUN_0044eaa9` guarda el número de script (`+0x2BEC`), carga `radio\N` en `+0x1FD4` y arranca la escena (`+0x1EBC`). |
| `0x430D7A`, `0x431007` | Empezar una escena y ejecutar un bloque (órdenes con `0x8000`: vigilantes, "out of watchers!"). |
| `0x430DFF` | Un fotograma de la escena: los vigilantes que acaban arrancan su bloque; sin ninguno, acaba. Un vigilante cuya orden no tiene función «¿sigue?» acaba en el fotograma siguiente. |
| `0x431007` | Arranca un bloque: lee cada orden (con vigilante si lleva `0x8000`), llama a su función de empezar y, **si devuelve 1**, vacía la escena con `0x4311F2` (cero vigilantes, se acaba). Solo la orden 37 (`0x4306B7`) devuelve 1. |
| `0x44DA0A` | Paso del juego: al acabar la escena, el script `+0x2BEC`. |
| `0x431D29` | Partida nueva: los primeros 0x98 niveles con la marca 0x20 (se pueden iluminar) y el valor que recibe (1, desde `0x479B03`) en su byte del estado (`+0x274`): el valor elige el archivo del nivel (`Carnby01`), `0x44BEBD`. |
| `0x4320E7` (`isLevelLit`), `0x44BD50` | Un nivel está iluminado con las marcas 0x20 y 0x10. `0x44BD50` (función 35 de los scripts, orden 51 de las escenas y una tecla de depuración de `0x44D73C`) cambia la 0x10 y, si cambia la luz, recolorea sus luces y pide otra vez la cámara: `loadCamera` (`0x44C0CE`) carga `view_NNB` en lugar de `view_NND`. |
| `0x44E12B`, `0x44E256` | Los temporizadores de los scripts (funciones 88 y 89): dos bancos de 8 en el juego (`+0x1E1C` y `+0x1E5C`, milisegundos y script). Cada fotograma bajan y, al pasar de 0, arrancan su script numerado del nivel actual. `0x44E256` los borra: `changeLevel` solo el banco 0; `0x44D29F` los dos. |
| `0x4C5B68` | Tabla de las 54 órdenes (empezar, ¿sigue?). |
| `0x437D10`, `0x436037` | Héroe llevado por el juego (estado 3, botones guardados en `+0x394`) / devuelto al jugador. Funciones 124 y 77 de los scripts. |
| `0x437EBC` | Botones del héroe llevado (función 1). |
| `0x437F7D`, `0x438014`, `0x438147` | Ir a un punto marcado, girarse hacia él (en un tiempo). |
| `0x438759` | Paso del héroe llevado por una escena: si va a un punto marcado (`+0x398`; salida en `+0x39C`, punto en `+0x3A8`), acaba (`+0x399`) cuando (punto − héroe) · (punto − salida) ≤ 0, con vectores **3D** (la altura cuenta). |
| `0x43838F`, `0x438759` | Animación pedida por identificador hasta su final (`setModelAnimation`). |
| `0x435751` | Linterna encendida o apagada (solo con `HAND +0x14`). |
| `0x480E32` | Tocar la voz N: `Xa.txt` → `XA%02d.XA` y hueco. |
| `0x44948D` | Cargar la mano izquierda: modelo, foco y resplandor (`FLARE`, `GLOW`, `LINE`) si `HAND +0x14`. |
| `0x414AF5`, `0x414FA9` | El resplandor: crear y dibujar (96 px; la raya si la fuerza pasa de 0,8984375). |
| `0x43420E` | Paso del héroe: `FUN_00417dcb` (eje +y del hueso 9 en la cámara) da la fuerza del resplandor. |
| `0x452105` | Método `+0x2C` de todas las clases de monstruo (tabla de cada clase): **coloca** al monstruo a esa distancia del héroe (cm, por la línea de uno a otro) y los gira para que se miren. Lo llaman al agarrar: perro 67 (`+0x348`), OPHTALMICIDE 125, ARACHNOCIDE 170, ARRACHEUR 180, HYBRIDE 13, ALAN 60. No toca la vida. |
| `0x4351AD`, `0x436236` (0x12) | **Agarrado**: un momento de código 2 de la animación de un actor (`0x452B31`) llama a `0x4351AD` con el valor: guarda la primera animación (`+0x354`), quién (`+0x358`), los ciclos (`+0x35E`, `NpcCarac` +0xA) y las pulsaciones (`+0x360`, +0xC), apaga `+0x35C` (nadie más le pega) y pasa al estado 0x12. En él: paso 0 la animación, paso 1 la siguiente (cada pulsación nueva de usar, `+0x90` de `FUN_004a45f1`, resta una; cada vuelta resta la vida de +8 con `0x435338` y un ciclo; sin ciclos o sin pulsaciones, `0x452096`), paso 2 la tercera y queda libre. `0x452096`: el actor pierde su +0xE de vida y los disparos vuelven a herirlo. |
| `0x451E79` | Paso de un actor: lo mueve con choques, lo pega al suelo y compara su sitio (en cm enteros, `0x479710`) con el del paso anterior (`+0x230`): igual, cuenta (`+0x248`); distinto, a 0. **Atascado** (`+0x24C`) con más de 10. Los cerebros lo miran en los comportamientos 2 (vuelve a 4), 3 (otro punto) y 4 (rehace el camino). |
| `0x453A6F` | Seguir el camino del mapa de caminos (`+0x284` puntos, `+0x288` sus números): con menos de 2 ya ha llegado; llega al estar a `+0x25E` del último (150 cm, puesto por el constructor del actor `0x4509C0`; solo OBED_TRANSFORME, `0x455EE0`, 50); pasa al siguiente si está cerca y lo ve en línea recta. No va en línea recta a la meta final. |
| `0x4270F0` | Junta los momentos de una animación entre dos instantes: hacia delante de "antes" (incluido) a "ahora" (sin incluir), dando la vuelta si se repite; hacia atrás de "ahora" (sin incluir) a "antes" (incluido). `0x425199` deja el reloj en el final de una que no se repite, así que un momento en el instante final no llega nunca y nada se repite. |
| `0x43420E` (estados) | Tras `readHeroControls`, según el estado del héroe (`+0x344`): 0 el jugador (`FUN_004360f9`), 1 en una línea (`FUN_004379da`), 2 **nada** (`FUN_00437cf8` vacía: quieto, lo pone la función 78 con `FUN_00437ce0`), 3 lo lleva el script (`FUN_00438759`). |
| `0x416A87` | Crea objetos de dibujo por tipo (4 resplandor, 7 partículas...). |
| `0x434409` | Eventos de la animación del héroe: 100 pasos, 0x65 sonidos, **0x66 mano izquierda** (2: guarda la mano y pone la 2, la radio, `0x4497BD`; otro: vuelve la guardada y su luz, `0x4497D4`). |
| `0x435447`, `0x435494` | Función 86 de los scripts: vibración del mando unos fotogramas (no es la boca). |
| `0x438410`, `0x438520` | El héroe toma el modelo de una cosa con modelo durante 2 s (`+0x3D5`, `+0x3D8`). |
| `0x44F450`, `0x44F5B5`, `0x44F695` | Las "cosas" (lista `+0x3C4` del nivel, 0x50 bytes): partículas de tipo 7, visibles `+0x34` ms (función 117, orden 20). |
| `0x41F0B7` | Emisor de partículas (tipo 7): N partículas de 0xC4 bytes, registro de 0x60 bytes del banco. |

## Partículas, lluvia y relámpagos (2026-11-24)

| Dirección | Qué hace |
|---|---|
| `0x41F0B7` | Emisor (objeto de tipo 7) de un sistema: copia sus campos, crea sus partículas. |
| `0x41F480`, `0x41F5EB` | Soltar partículas un tiempo; un fotograma (mueve las vivas; suelta mientras `+0x1C` < `+0x20`). |
| `0x41F41A`, `0x41F42F` | Seguir soltando (lo llama cada fotograma una cosa visible); parar. |
| `0x41E51A`, `0x41E632` | Nacer una partícula (del prototipo en `+0x38`, copiado por `0x420540`: su ángulo `+0x20` es el `+0x58` del emisor, -45° desde `0x41F0B7`; con el sistema de ángulo al azar, otro); moverla y envejecerla. |
| `0x41E6DF` (sprites) | Las esquinas de una partícula de punto: (x − s, y − c), (x + c, y − s), (x − c, y + s), (x + s, y + c), con c y s el coseno y el seno de su ángulo por focal × tamaño / 8192 / profundidad. Con el ángulo de nacimiento (-45°) es un cuadrado derecho de lado ese valor × 1,41, no × 2. |
| `0x42FF0A` | Orden 16 de las escenas (`radio\`, `cs\`): el objeto N del nivel (`0x44D499`) se muestra o se oculta con el segundo valor (`0x468AD8`). La 15 (`0x42FE83`) es coger un objeto con su mensaje. |
| `0x4517E8` | Método `+0x64` de la clase base (irse con su efecto, presencia 4): lo oculta (`+0x30` con 0) y lo deja fuera (presencia 0) en el mismo fotograma; lo que se ve después es la animación de su modelo del grupo 12 (`0x454165`), que lo vuelve a mostrar (el HYBRIDE, 1,2 s desvaneciéndose). |
| `0x41F891` | Gira la matriz del emisor (`+0xFC`) sobre z, y y x, como el hueso de un modelo, y guarda el ángulo z en `+0x58`. Las aceleraciones de tipo 2 y 3 se giran solo con esa matriz (`0x420850`, la matriz actual `0x5056A0`). |
| `0x41FB29` | Los 12 tipos de efecto. `0x420740`, `0x41E080`, `0x41DFD0`, `0x41DF60`, `0x420870`: leer sus claves. |
| `0x41E6DF`, `0x41F6D4` | Dibujar una partícula (punto, plana, raya) y un emisor. |
| `0x4227DF` | Paso de la escena: resplandores, emisores, lluvia. |
| `0x44F5B5`, `0x44F695` | Las cosas del nivel: crear (tipo 7) y su tiempo visible (`+0x34`). |
| `0x44A39D` | Si el nivel tiene la marca `0x02`, crea la lluvia (tipo 9, `0x415CCD`) con el sistema `+0x3F1`. `0x44A179`: lluvia sí/no (función 105). |
| `0x415E9C`, `0x415DD7` | La lluvia: su cuadrado (500 delante de la cámara, 600 de lado, a altura 430) y una gota cada 10 ms en un punto al azar. |
| `0x423059` | Función 174: una luz que llega a toda la escena, fuerza = argumento × 2, 100 ms (relámpago). |
| `0x4891E0` | Los modos de mezcla (alfa 0x7F, 0xFF, 0xFF, 0x3F). |
| `0x417376`, `0x418845` | Orden 12 de las escenas: las bandas negras de cine. |
| `0x47AE93` | La rueda del título; `0x47F633` las fichas de elegir personaje; `0x4802C0` su oscurecido. |
| `0x47AB30` | **La música del título**: carga `\MIDI\CARNBY\INTRO_B1` y toca su secuencia `intro_b1` a 127 por lado, sección 0, para siempre (`0x4718DD` → `0x4992F7`). La pone `0x47ABA0` (estados del título) al abrirlo, salvo si es la pausa del juego (bit `0x1000`); al dejarlo baja el volumen general (`0x49972E`) y la para (`0x499624`). Al aparecer el título suena además el hueco 0 de `menu\menu2.` (`interface\intro\aitd4`, `0x47B7D1`) con la nota 60 (`0x471870`). |
| `0x47A48D` | Dibuja una fila de la rueda del título. Las filas (`0x47AE93`) son 8, una bajo otra: Quit, New Game, Load, Options, Credits, Quit, New Game, Load; la primera y las dos últimas son copias (sin orden, a mitad de gris) para que parezca que gira. Al elegir una (`0x47A464`) toda la columna se desplaza para dejarla en y = 336 y el resplandor vuelve a 0. Cada fotograma cada fila va a la mitad de lo que le falta, nunca a más de una fila de su sitio, y se coloca a menos de 2 píxeles. Brillo: gris `0xB4B4B4` × (1 − distancia / 2 filas)²; la elegida lleva el sprite del resplandor detrás de cada letra, con fuerza que sube 8 por fotograma hasta 64/256 (`0x47B7D1`). Se pasa por todas las opciones, también las que no hacen nada. |
| `0x47B7D1` (sonidos) | Hueco del banco de `menu\menu2.`: **2** al girar la rueda, **1** al volver atrás, **3** al confirmar, 0 al entrar al título. En elegir personaje (`0x47F8B9`, banco `select2`): **1** al cambiar de héroe (y una vez por letra de la ficha, `0x480260`), 0 al volver, 2 y 3 al confirmar. La flecha izquierda (y el ratón en el 10 % izquierdo) elige a **Aline**, la derecha a Carnby. |
| `0x4876E5`, `0x48776D` | Un rectángulo de color de los menús: su modo de mezcla (+0x2C) 1 `GL_ONE_MINUS_SRC_ALPHA`, 2 medio transparente, 3 sumado, **4 `GL_ZERO, GL_ONE_MINUS_SRC_COLOR`** (oscurece lo de debajo: con 200, queda a 55/255). El de elegir personaje (`0x4802C0`) usa el 4 con 200 − 32 × la distancia de la ficha a su sitio. |
| `0x47B7D1` (opciones del título) | Qué hace cada fila al confirmarla (número de la fila − `0x3E9` en el `switch`): **New Game** `0x3E9` → elegir personaje (`0x47E990`); **Load** `0x3EA` → la lista de partidas (`0x47C875`: título "Load Saved Game", 16 filas `0x20000+k`, lista `0x4804FF`; sin partidas, "No savegames were found"); **Options** `0x3EC` → otra rueda (`0x47CC00`); **Credits** `0x3EE` → `0x47B4C2`: para la música del título (salvo en la pausa), toca `Dialog\Copeland.wav` (`0x404FC9`, "copeland") y sube el texto 32 de `menu2` (todos los créditos; objeto `0x47FE20`); **Quit** `0x5DD` → `0x47D2C9`: dos filas, "Confirm Quit" (`0x5DE`, sale del juego, `0x48648B`) y "Continue Playing" (`0x5DF`, vuelve a la rueda con Quit elegido). Sin tocar nada **3600 fotogramas** (2 minutos) en el título, `DAT_00509692` = 1 y el título se cierra devolviéndolo al bucle principal (`0x4798C9`), que pone otra vez el tráiler (vídeo 3, caso 1 de su `switch`, tabla en `0x479C33`) y vuelve al título. Esc en el título (fuera de la pausa) no hace nada. |
| `0x47CC00` | La rueda de **Options**, como la del título: Effects Volume (`0x3F2`, texto 6), Music Volume (`0x3F3`, 7), Dialogue Volume (`0x3F4`, 8), Mono / Stereo L/R / Stereo R/L (`0x3FB`, textos 29-31, cambia al confirmar), Controller Configuration (`0x3F5`, 10); con copias a mitad de gris arriba y abajo. Atrás (`0x3F1`) vuelve al título. Un volumen abre una barra (`0x47E733`, `0x47A81F`); `0x47F060` la mueve: ← −8, → +8, de 0 (por debajo de 10 queda en 0) a 127, y suena el hueco 4 al cambiar. |
| `0x47FE80` | **Los créditos** (objeto `0x47FE20`, tabla `0x4BE478`): el texto 32 de `menu2` cortado en líneas en cada `\n` o `\r` (`0x47AA79`, también las vacías), con la fuente pequeña (la 1), centradas (`0x4A9D68`), una bajo otra a la altura de la fuente; la primera empieza en y 480 (`0x1E000` en 1/256 de píxel) y sube (tiempo del fotograma `DAT_0050570C` × 256 / 21 cada fotograma: un píxel cada 21 ms). Brillo 255 − \|y − 240\| × 255 / 240. Cuando ninguna línea queda por debajo de y 0, acaban (`DAT_00509538` = 2); usar o atrás también (`0x47EBBB`). Al acabar (`0x47EB1A`): para la canción (`0x4A163C`), vuelve al título con Credits elegido y pone su música. |
| `0x47A909` | **La barra de un volumen**: su nombre (etiqueta) y 16 barras desde x (ancho − 160) / 2 = 240, de 8 de ancho y 10 de paso; la k-ésima mide k de alto y acaba 48 por debajo de la fila; encendidas (`0xB4B4B4`) hasta volumen × 16 / 128, las demás `0x080808`. |
| `0x4A6D39` | Dibuja una **etiqueta** (texto de los menús, `0x4A6888`): la elegida con su brillo latiendo (`DAT_005C4904`, sube y baja `DAT_004F5BC4` = 8 por fotograma entre `0x40` y `0xFF`), las demás a la mitad. |
| `0x48D3B6`, `0x48C1BF` | Una tecla nueva para una acción de Configure Controls: Esc e Intro no valen; si otra acción la tenía, se queda con la vieja de esta (cada acción tiene dos: teclado y mando, `DAT_00525CE4`). `0x48C1BF`: las de fábrica (flechas, Espacio, S, A, I, M, R, Mayús, Ctrl). Los nombres de las teclas, en la tabla `0x4C8BD8` por código DirectInput. |
| `0x480470`, `0x4804CB`, `0x480758` | **La lista de partidas** (`0x4804FF`, tabla `0x4BE4E4`): la línea de arriba (0x22 "No savegames were found", 1 "Press ENTER to continue", 5 "Select a savegame", si no el texto n + 0x31 de `menu2`); cada fila (16, la fuente grande en x 80, la elegida en y 200, separadas una línea − 3, con el dibujo de la rueda `0x47A48D`) es "[Quicksave]" (código 12345) o "Carnby/Aline lugar (n)", el lugar es el texto n + 0x61 de `menu2` (98 GREENHOUSE...). |
| `0x48648B` | Salir del juego: deja la resolución de pantalla como estaba y `ExitProcess`. |
| `0x47D64B` | **Configure Controls**: las 12 acciones en dos columnas (nombre a x 100; tecla a x 360, filas `0x5E0`-`0x5EB`, en `DAT_00525CE4`, 8 bytes cada una) y "Restore Defaults" (`0x5EC`, `0x48C1BF`). Confirmar una fila espera la tecla nueva (`0x48D3B6`) y la escribe (`0x47D4F1`, "%s" o "%s,%s"). |
| `0x47B69B` | Gira el modelo de rayos del logo (`G3DB` de `menu2`): un reloj (`DAT_00509530`) baja 20 por fotograma; con él dos ángulos, uno por su seno y otro por su coseno (ciclo de 4096), van al modelo (`0x417B2A`). |
| `0x49B7EA` | Suelta una nota de la música: sin la marca, la corta; con ella, un temporizador de 60 por segundo (`0x49B19D`) le quita 16 de volumen (0..127) cada vez y la corta por debajo de 1 (`0x49B0DB`). |

## Luz de los modelos y sombra (2026-11-24)

| Dirección | Qué hace |
|---|---|
| `0x426070` | Luz de los vértices de un modelo: parte de la luz ambiente del juego de luces de la escena (`+0x6C0 + 0x104`) y suma cada luz (`0x41B100` y otras: tipo 0 puntual con radios interior y exterior, 1 la linterna, 2 la de toda la escena). |
| `0x44A39D` → `0x418696` | La luz ambiente es la de la cabecera del nivel: `+0x24` si el nivel está iluminado (`isLevelLit`), `+0x28` si no. |
| `0x41BD50` | La escena de cámara ("LightMesh", versión `0xE6BE50`): copia sus luces (`+0x20`, `+0x34`). |
| `0x423DC0`, `0x489E00`, `0x48A1A0` | La sombra: extruye la malla de sombra de cada modelo desde la luz de la escena y la dibuja con plantilla. |

## Pantalla de apuntar (2026-11-24)

| Dirección | Qué hace |
|---|---|
| `0x46D920` | Cada fotograma da al objeto de las balas (tipo 0xD) las balas del arma (o su porcentaje en las de chorro) y un valor del arma (`0x469F91`). |
| `0x41619A`, `0x4161ED` | Objeto de las balas: la textura `BALLES` del arma repetida tantas veces como su número, cada una de 2 × su ancho (`+0x10`) píxeles, desde x 32, 59 píxeles sobre el borde de abajo; con ancho 1, además un marco blanco de 200 píxeles (x 30 a 232) con una marca en el medio. |
| `0x46D992` | Las balas de la pantalla de apuntar (`0x416C3E` con el objeto `+0x24` del gestor de armas): las del cargador (`0x448D31` → `0x449150`); si el arma tiene **indicador** (marca 1 de `+0xE` de su tabla, `0x4699D9`: fotopulsador, bengala, plasma y rayo), en centésimas: balas × 100 / lo que cabe (`+4`, `0x4699F1`). |
| `0x43A655` | Paso del héroe: con la tecla de apuntar (`+0x92`) y sin escena, muestra la vida (tipo 10) y las balas. |
| `0x41439B`, `0x414422`, `0x4144C3` | La barra de vida: tramo de color y velocidad por la vida (<26, <76, <100, 100) y un pulso que cruza 146×8 en x = ancho − 198, y = alto − 42. |

## Escenas del juego, objetos animados y textos (2026-12-01)

| Dirección | Qué hace |
|---|---|
| `0x465008` | Función 112 de los scripts: el héroe pasa al estado 3 (`0x435B5E`) y arranca la escena del archivo dado (`\cs\...`) con `0x44EAA9`, sin script al acabar. Las escenas de `cs\` tienen **el mismo formato** que las de `radio\` y usan las mismas órdenes (`0x4C5B68`). |
| `0x42FF65`, `0x42FFB8` | Orden 17 de las escenas: el objeto N con modelo (lista `+0x48` del nivel, 0x9C bytes, de la lista `+0x3BC` del DRAM) hace la animación M (`0x468CA7`: `+0x48` = M, `+0x96` = 1); sigue mientras `+0x96`. La función 40 de los scripts hace lo mismo. |
| `0x468EDE` | Paso de un objeto con modelo: si `+0x96`, `setModelAnimation(modelo, +0x48)` — **el número es un identificador de la tabla del modelo, no la posición de la animación** —; mientras no acaba, mueve el objeto con el desplazamiento de la animación girado como él; al acabar (una que no se repite) `+0x96` = 0 y se queda en su última pose. Eventos: 1 (golpe al héroe si está cerca, `0x435281`), `0xC9` (script numerado `0x7537`). Al crearse (`0x46850C`), con la marca `0x08` empieza con la animación `+0x1C`. |
| `0x468EDE` (momentos) | Los momentos de la animación de un objeto con modelo, mientras se ve (`0x468C1B`): **1** golpea al héroe si está a menos del valor en cm del objeto (`0x435281(héroe, 0, 5)`: sin atacante, 5 de vida y la animación de herido 14, caso 0x11 de `0x436236`); **201** arranca el script numerado **30007** del nivel con el valor (los sonidos de los tentáculos de la planta del nivel 15). |
| `0x417B2A`, `0x426AB0` | Los ángulos de un objeto con modelo pasan al hueso 0 de su modelo (`+0x14 +0xC`), y `poseSkeleton` los aplica en el orden de todos los huesos: primero z, luego y, luego x. La matriz `+0x24` del objeto (`0x476EA9` con z, y, x) es otra y solo sirve para moverlo con su animación. |
| `0x464F4C`, `0x46482C` | Funciones 110 y 92: poner y quitar el **subtítulo** (`+0x1DC0` del juego), un texto del nivel. Las órdenes 0, 1 y 2 de las escenas hacen lo mismo con un archivo de textos (`+0x1DBC`). |
| `0x43D55B` | Dibuja el subtítulo: x = ancho/16, y = alto − 15 − 5 × alto de la letra, ancho − 2x; color `0x808080` en modo 3 y otra vez en modo 4 un píxel abajo a la derecha (sale blanco); una letra más cada fotograma. |
| `0x43D661` | Función 154: el subtítulo, esperando a los botones dados; si se pulsan antes de acabar, salen todas las letras. |
| `0x43CE5F` | **La caja de textos** (funciones 107, 108, 109): fuente de `+0x48` del menú `0x507908` con interlineado 1 (`0x43CC23`); color `0x62686A` modo 3; ancho 3/4 de la pantalla, centrado; arriba en alto − 45 − (2 × línea + 10); dos líneas a la vista; una letra por fotograma (el botón `0x40000000` las saca todas); con más líneas, una flecha (letra `0xA4`) parpadea en el centro y el botón de cerrar pasa de línea; las respuestas repartidas a lo ancho (ancho/(n+1)), la elegida `0x808080` con una luz detrás (`0x43D723`), las otras `0x404040`; con el quinto argumento, una franja oscura (`0x101112`, alfa `0x40`) desde 5 píxeles por encima hasta abajo. 107 con fundido, 109 sin él, 108 (pregunta) cierra con `0x40000000`. |
| `0x44EBDB` | Paso del juego: también la **partida rápida con amuleto** (`DAT_00525BEF`): sin amuleto, "Se necesita un amuleto para guardar"; si no, gasta uno, guarda `quick` y pone el subtítulo "Guardo, quedan N amuletos" (textos del propio ejecutable de cada idioma). |

## Pausa, relámpagos, guardar, coger objetos y su brillo (2026-12-01)

| Dirección | Qué hace |
|---|---|
| `0x4598AD`, `0x45BD1F` | **La pausa** (Esc): pantallas 0 principal, 1 centrar la imagen, 4 Options, 8 ¿salir? (NO/YES), 9 Controller Setup; cambiar de pantalla cierra el panel y lo vuelve a abrir. La música se para (`0x499828`) salvo en la fila de su volumen. |
| `0x45BAAC` | El marco: panel centrado desde y 64 que se abre 128 píxeles por fotograma hasta 576 de ancho, dos mitades en degradado `0x101010`/`0x141414` sumadas al juego y borde `0x404040`; el título del juego (texto 7 de `ingame2`) en y 30, `0x4A5A56`, letra a letra. |
| `0x45B4ED` | Lista centrada ("PAUSE" en y 80, `0x806040`; filas a una línea − 2 píxeles; la elegida 255 − latido, que va de `0x40` a `0xFF` de 8 en 8; las demás `0x50` − 2 × fila); ayuda (texto 9) en y 360. Sonidos de `ingame2`: 3 moverse, 0 aceptar, 2 no se puede, 4 volver. |
| `0x459F51` | Options: volúmenes (efectos, música, voces) con barras de 9 (`0x45AA13`), de 16 en 16, "Controller Setup", "Back". |
| `0x45AC32` | Controller Setup: las 12 acciones a la izquierda (x 48) con sus teclas en verde (`0x408040`, x 368), "Restore Defaults" y "Back" centradas; nombres en el ejecutable de cada idioma justo antes de "%s,%s". |
| `0x45997E` | Aceptar: Resume Game cierra; Quit Game → pregunta; Options → sus volúmenes. |
| `0x44FD3F(N)` | El texto N − 1 de `menu\ingame2` (`0x46FE58` → `levelTextToLocale`). |
| `0x499D8E`, `0x44B6DC` | **Avisos de la música**: el control `0x67` de una secuencia (número y valor) guarda un aviso; cada paso del juego arranca el script numerado 32000 + número con el valor. En el nivel 30 el trueno lanza el 32001, que hace el relámpago (función 174). |
| `0x423059`, `0x4227DF` | El relámpago: una luz de tipo 2 en el origen del mundo, alcance 100 000, fuerza dada, que baja en línea recta durante su tiempo (100 ms). |
| `0x49A1EA`, `0x49A195` | Al cargar el banco de sonidos de un nivel se sueltan las notas del anterior (tras los segundos de carga: el grito de la escalera del nivel 30 suena entero durante la carga del 31). |
| `0x44EBDB` | Partida rápida: **F5** (`DAT_00525BEF`: tecla DirectInput `0x3F`) y **F8** (`0x42`); F5 solo cada 6 s, el mensaje dura 5 s; textos tras "quick" en el ejecutable. |
| `0x4470B1`, `0x44202B` | Usar el talismán (`0x7E`): página de guardado del inventario (título en 0x1A0, 0xA0, rojo `0xBD`; 16 filas desde 0x3C, 0x14; mensajes en 0x20, 0x14C y 0x20, 0x1A0); textos del inventario con número + 0x14. |
| `0x49EBB3`, `0x49EFF7` | El cuadro de guardado: lista de partidas y huecos libres ("-- FREE --"), "Overwrite this file ?" (No/Yes) si está ocupado, "Save completed. OK."; Esc cancela. Al guardar bien, el talismán pierde un uso (`0x44632B`); cada talismán cogido son 5 usos (`0x448833`). Nombre de cada partida: "Carnby"/"Aline" y el lugar (texto nivel + 0x44 del inventario, `0x441D09`) o "[Quicksave]". |
| `0x457002`, `0x45767E` | **Coger un objeto**: su modelo (`\ITEM\IT3D_N`) en una escena propia, con luz gris `0x80` desde la cámara y ambiente `0x20`, se acerca y gira 2° por fotograma; "You take..." (texto 1 de su archivo, singular y plural separados por "\|") en la caja de textos; Usar completa el texto y luego cierra. |
| `0x4155B8`, `0x422CDE`, `0x4157D5` | **BLINK**, el brillo de los objetos que se pueden coger: lo crea `0x46850C` para los objetos con la marca `0x10` (`0x100` la pone); textura "BLINK" del banco del nivel, 80 de tamaño (hasta 35 píxeles de medio lado), gira 5° por milisegundo y late en 1,6 s; con la marca `0x40` solo donde le da la linterna (`0x422E76`) y con esa fuerza, si no siempre a 128. |

| `0x44E938` | Avisos de guardar (2) y cargar (3) a las partes del juego: al cargar vuelve a entrar en el nivel guardado (`changeLevel`) y cada parte restaura lo suyo (`0x44C431` el nivel, `0x46DB6A` la de `+0x1DC4`); la música vuelve desde el estado de la partida. El color de cada punto de un modelo se pasa a byte recortado a 255 (`0x426070`) y se mezcla con la textura con `GL_MODULATE` (sin duplicar). |

## Las funciones y órdenes que faltaban (2026-12-01)

| Dirección | Qué hace |
|---|---|
| `0x4231A5` (y el dibujo de la escena) | **Fundido de la escena** (`+0x7D1` activo, `+0x7D4` tiempo, `+0x7D8` duración, `+0x7DC`/`+0x7E0` de y a, `+0x7E4` modo): cada fotograma un rectángulo de toda la pantalla; modo 1 negro con alfa 255 − valor y mezcla `SRC_ALPHA, SRC_ALPHA` (oscurece según el valor), modo 0 blanco con alfa valor y `SRC_ALPHA, ONE` (suma). Al acabar se deja de dibujar. Tabla de mezclas en `0x5258B8` (`0x4891E0`). |
| `0x419571` | Fundido que **para el juego** mientras dura (N/2 ms, de 0 a 255 en negro): función 16 y orden 42. |
| `0x4227DF`, `0x497756`, `0x497672` | **Temblor**: `+0x800` ms con fuerza `+0x804`; cada fotograma la proyección se mueve al azar ± fuerza/2 (recortado a ±100 y ±40 píxeles). Función 177, orden 44. |
| `0x43C89F`, `0x43C908` | **Bandas de cine** (`+0xA06` de la pantalla de textos): entran o salen 3 píxeles por fotograma hasta 40. Función 61, orden 11. La orden 12 y la función 157 (`0x417376`, `DAT_00505B3C`) solo rehacen la imagen: con 1, `0x418845` pone `DAT_00505718` a 1 cada fotograma, pero **nada más del ejecutable lee ese byte** (buscado byte a byte en todo el exe; resto de la versión de consola); vuelven a poner la cámara con el mismo tamaño de pantalla (`0x413777`, `0x4139F3`) y rehacen el agua (`0x41C2D0`). En PC no se ve nada. |
| `0x437870`, `0x4379DA`, `0x438920` | **Escaleras y cornisas**: el héroe (estado `+0x344` = 1) va por la línea entre dos puntos marcados; con los botones de `+0x380` toca la animación `+0x378` y avanza lo que esta lo mueve, con `+0x384` la `+0x37C` y retrocede, si no la `+0x374`; su giro pasa del de un extremo al del otro. La función 78 lo saca (estado 2). |
| `0x43838F`, `0x438759` | Animación pedida (`+0x3B8`) con dos marcas de `placeHero` (`+0x3BC`, `+0x3BD`): sus movimientos y giros se aplican siempre; la primera elige si las paredes lo frenan (`moveWithCollisions` o `placeCollisionObject`), la segunda cómo se apoya en el suelo (`FUN_00434ea4` o `FUN_00403471`). |
| `0x438014`, `0x438147` | Girarse hacia un punto marcado (o de espaldas, `+0x3D4`) en N ms (`+0x3C4`; pasados `+0x3C0`): cada fotograma, desde donde mira (`+0x1C`) una parte tiempo pasado / total de lo que falta hasta el punto visto desde donde está (`0x473D37`: `a + (b − a) × t`, por el camino corto); acabado el tiempo, justo hacia el punto. Los personajes de las escenas igual (`0x42A36A`: punto `+0x274`, tiempo `+0x26C`/`+0x270`, girando `+0x268`). |
| `0x4346C0` | Al disparar: el mando vibra (`0x80`, 10 fotogramas) y arranca el script numerado `+0x334` (función 155). |
| `0x453878` | Al morir un actor arranca su script `+0x2A8` (función 121). |
| `0x451853` (comportamiento 5) | El actor anda (animación 2) hasta el punto marcado `+0x274` (`0x4539ED`, por el mapa de caminos `+0x3D0`); al llegar (`0x453A6F`, a menos de `+0x25E`) arranca el script `+0x278`, se va (orden 3) y pasa a 0. Funciones 82 y 115, orden 39. |
| `0x452768` | Método `+0x1C` de los actores: su vida (`+0x252`). Función 81. |
| `0x429510`, `0x429855` | **Personajes de las escenas** (lista `+0x3C0`, objeto de 0x2AC): estado `+0x23C`: 0 de pie (animación 1), 1 anda (2), 2 corre (3), 3 animación 4, 4 la animación `+0x60` una vez, 5 oculto, 6 sigue al héroe (anda hasta 200 cm de él, corre a más de 400). Órdenes 30–35 y 45, funciones 168 y 175. Tabla de funciones `0x4BD6E0`; su hueco 5, guardar y cargar (`0x42A60F`), no hace nada: **no se guardan en la partida**. |
| `0x44F99F` | Partículas de la lista `+0x3C8` (objeto de 0x18), encendidas y apagadas (funciones 130, 131; órdenes 21, 22). |
| `0x438410`, `0x438520`, `0x438624` | El héroe con el modelo de un objeto (órdenes 49, 50): los dos se ven 2 s y luego solo el nuevo. |
| `0x46DC93`, `0x46DCC1`, `0x46D4E3` | Guardar el arma de la mano, devolverla, coger otra (órdenes 46–48). |
| `0x4497AC` | La mano izquierda (objeto del juego `+0x1DF0`): `+0x10` es el número de `lefthand\<héroe>\handN`. Función 202. |
| `0x44D344`, `0x479D60` | **Fin de la partida** (función 17): el bucle del juego para y devuelve el código: 0 final (vídeo 1), 1 perdida (`\DOC\GAMEOVER`), 3 al título (también Quit Game de la pausa). |
| `0x463767` | "Inserte el CD N" (función 41): espera el disco. |
| `DAT_004C809C` | Marcas de prueba (valor inicial `0x11`): la pausa de desarrollo las cambia (bit 4 muestra HERO_POS, bit 3 munición infinita...); la función 186 pone el bit 0. |
| `0x473A1A` | **Pantallas de puzle** (`int\MGnnn`, funciones 104 y 113): un bloque `DRAM` con sus propios scripts y una tabla de funciones de interfaz (clase de 0x24C, `0x46FA5F`); hecha (ver abajo). |
| Tabla `0x4C5B68` | Las órdenes de las escenas: 14 sonido, 15 coger objeto y esperar el texto, 18/40 nada, **37 fin de la escena**, 19 apagar cosa, 21/22 partículas, 30–35 y 45 personajes de las escenas, **36 el héroe a un punto marcado** (no la 37), 38/39/41/52/53 actores, 42 fundido que para, 43 relámpago, 44 temblor, 46–48 armas, 49/50 modelo de objeto. |

## Los cerebros de los monstruos (2026-12-01)

La fábrica `0x454B20` hace cada actor de una **clase según su tipo**; cada clase tiene su tabla de métodos con su cerebro (`+0x24`), cómo recibe un disparo (`+0x28`), su colocación frente al héroe al agarrarlo (`+0x2C`, `0x452105`: una distancia, no daño) y sus animaciones de aparecer, irse y morir (`+0x60`, `+0x64`, `+0x68`). Todas preguntan lo mismo: ¿lo ve? (`0x452277`: más cerca que `+0x258`), ¿delante? (`0x45244E`), ¿cara a cara? (`0x4522D6`), ¿ataca ya otro? (`0x452504` con 2: solo uno a la vez), ¿línea libre? (`0x403249`), y van por el **mapa de caminos** (`+0x3D0`: `0x4539ED` busca el camino, `0x453A6F` lo sigue). `setModelAnimation` dice si la animación pedida acabó.

| Tipo | Clase | Constructor, cerebro | Lo principal |
|---|---|---|---|
| 0 PHOTOSAURE | propia | `0x45CCD0`, `0x45CE8F` | tabla `0x4BDEB0`; vista 5000, distancias `+0x344`..`+0x34A` 250, 220, 100, 80; `+0x34C` anda (0) o corre (1, tras huir de la luz); persigue con camino libre, si no por el mapa de caminos (4); huye de la linterna; retrocede con el héroe herido o agarrado; aparece 0x15 (solo con la orden 2), se va 0x17, muere 9 |
| 1 HOWARD_TRANFORME_LASER | | `0x43D7B0`, `0x43D950` | como Howard, anda con `0x14`; muere con 7 |
| 2 ARRACHEUR | | `0x42C010`, `0x42C206` | ve 30 m; golpes a 205–225 (7), 156–176 (6), <129 (8); cara a cara 148–168 agarra (9, golpe 180); aparece con `0xC`, se va con `0xE` |
| 3 ARACHNOCIDE | | `0x42D0C0`, `0x42D25E` | cuelga del techo (`+0x24D` 0) hasta tener al héroe a 40 cm debajo, cae acelerando 500 cm/s²; si cae encima agarra (6, golpe 170); en el suelo anda (4) y golpea a <60 (`0xF`); disparada en el techo cae (`0xE`) |
| 4 OPHTALMICIDE | | `0x457AE0`, `0x457CE5` | ve 50 m; salto a 390–410 (`0xAC`/`0xAD`), mordisco a 100–120 (`0xAB`), ladra <65; cara a cara 100–150 agarra (`0x5A`, golpe 125); aparece con 2, se va con 4, muere con `0xA1` |
| 5 PHOCOMELE | | `0x45BF40`, `0x45C047`, `0x45C8D4`, `0x45CA7F` | Espera **escondido bajo el agua** (1 y 2: su método `+0x30` con 0) 5 segundos (`+0x340`, que empieza en 5000: la primera vez sale enseguida). Luego (0xB) **sale 2 m detrás del héroe** (la posición del héroe menos su vector de delante × `+0x33C` = 200), mirando hacia donde mira él, a la **altura de su registro** (`+0x5C` apunta al registro del actor en el DRAM, `0x450C42`, y `+0x20` es la z de su posición: 103,6 en el nivel 28, por encima del agua), solo si el camino desde el héroe está libre. Al esconderse reinicia su animación (`0x418001`), así que la de salir (1) empieza siempre desde el principio. Se gira hacia él y golpea (0xC: animación 1 y luego 4). El **0x80** de los scripts sale detrás y golpea enseguida (pared 23 del nivel 28). `+0x344` vale 1 mientras golpea o lo hieren. **Salpicaduras** (`0x45CA7F`, su método `+0x48`): hasta 3 huesos a la altura del agua (`0x419136`, como el héroe) con el sistema `+0x3F3` del nivel, cada `rand % (400 × n)` ms; con `+0x344`, el sistema `+0x3F5`, cada 400 × n / 2. |
| 6, 11, 14 TYNDALOS, ROTWEILER(\_ZOMBIE) | | `0x461140`, `0x46137F` | corre (`0x29`); salto 100–120 (`0xB7`), mordisco 50–100 (`0x52`), <50 (`0xB2`); cara a cara 160–182 agarra (`0x5B`, 67); herido de muerte huye y muere (`0xAC`); muere con `0xA3`/`0xAF` |
| 7 HOWARD_TRANFORME | | `0x43AD20`, `0x43AE5D` | golpe lejano 280–300 (`0xD`), cercano <140 (9, luego `0xC`); dos heridas seguidas: `0xE` |
| 8 RATLUX | | `0x460670`, `0x460812` | corre (6), muerde a 45–65 (3) y huye a un punto del mapa; aparece con 7/8, se va con 9 |
| 9 ALAN_TRANSFORME | | `0x42AE40`, `0x42AFCD` | anda (4); cara a cara <120 golpea (5), <140 agarra (8); sin vida cae y se levanta (`0xD`, `0xE`, `0xF`) |
| 10, 15 HYBRIDE(\_2) | | `0x43F710`, `0x43F8CF` | anda con 2 o 27 (al azar); gira en el sitio (`0x1E`); golpea a <70 (10), agarra a 70–100 (6, golpe 13); heridas por delante/detrás `0x11`–`0x14`, dobles `0xB`/`0x19`/`0xC`/`0x1A` |
| 12 OBED_TRANSFORME | | `0x455EE0`, `0x456014` | anda con 2 y 3; golpea a <200 (4); las balas no le hacen daño |
| 13 TRICERAPTOR | | `0x467290`, `0x4673CE` | golpea a <100 (3); dos impactos: carga (8); herido cargando: aturdido (6, 7) ; vuela: su constructor pone `+0x24D` = 0 (`0x451E79` no lo pega al suelo), sin animación de aparecer ni de irse (`+0x60`/`+0x64` las de la clase base) |

Disparos (`+0x28`): la tabla de `NpcCarac.csv` da por arma la distancia del "golpe grande" (`0x507B72` + arma × 4); muchas clases pasan a 8 dentro de ella y a 7 fuera; algunas (ARRACHEUR, OPHTALMICIDE) fuera solo pierden vida. `+0x27D`: mientras está puesto, los disparos no le hacen nada.

## La pantalla de puzle (`0x473A1A`, clase de 0x24C) (2026-12-01)

`0x46FEF9` carga el bloque del archivo `int\MGnnn`: una cabecera con 11 listas (números en `+0x0`, `+0x2`, `+0x4`, `+0x6`, `+0x8`, `+0xA`, `+0xE`, `+0x10`, `+0x12`, `+0x18`, `+0x1C`; sus registros en `+0x20`…`+0x5C`, de 0x1C, 0x20, 0x20, 0x3C, 0x20, 0x4C, 0x20, 0x20, 0x28, 0x2C y 0x20 bytes) y una máquina de scripts propia (`+0x240`, `0x471E2E`). `0x4713F3` lanza los scripts de los botones según los bits pulsados (dos palabras); `0x47149E` los de 8 temporizadores; `0x471722` con 0, 1, 2 entra, sale y dibuja. El valor dado por el nivel va a `+0x230` y vuelve como resultado (`0x471831`; el segundo `+0x234`, función 125); `+0x238` dice que ha terminado.

Hecha el 2026-12-02 (`src/scripts/puzzleScripts`, `src/app/puzzleView`):

- **Scripts**: seis máquinas con pila de 0x1000 que comparten las variables de la pantalla (tamaño en `+0x16`; 0 = 0x400). El script 0 corre al abrir (`0x471579`), el 2 en cada fotograma y el 1 al cerrar. Lista de scripts en `+0x4C` (pares lugar, número).
- **72 funciones** (tabla `0x4C7EE4`): 1/61 un botón pulsado/mantenido lanza un script; 2 lanza uno y lo espera; 3 lo lanza; 4 da el resultado y termina (65: dos resultados); 13/21/44/54 el asa de un texto, imagen, polígono u objeto 3D; 22 color de imagen, 24 posición, 26 qué dibujo, 27 se ve, 28/29 leen x/y; 45 color de una esquina del polígono, 47 posición de una esquina (−1: mueve las esquinas 3..1 respecto a la 0), 48 se ve; 51 temporizador (8, en `+0x1C8`); 52 sonido; 53/66 leen el resultado; **55 pone y 59 suma** la posición de un objeto 3D; **57 pone y 60 suma** sus ángulos (`0x46EEA3`, `0x473E66`); 56/58 los leen; 62–64 textos de depuración (nada); 67/68/69 voz de `xa\` (tocar, ¿suena?, parar); 70/71 la segunda palabra de botones.
- **Botones** (tras la tabla de `0x4A3C6F`): 1 derecha, 2 izquierda, 4 arriba, 8 abajo, 0x10 usar, 0x20 correr, 0x80 linterna, 0x800000 Intro; 0x20000000 cancelar (Esc, inventario, mapa, radio, vista libre, linterna) y 0x40000000 aceptar (usar o Intro). Un script de botón solo se lanza si está en la tabla de "conocidos" (32, `+0x48`).
- **Dibujo** (`0x470B1F` hace la lista, `0x4A834C` la recorre): imágenes y polígonos (y otras dos listas que ningún puzle usa) por su prioridad de menor a mayor, a igualdad en el orden de creación; los textos encima. La imagen (`0x487357`, OpenGL) tiene un **modo de mezcla** en `+0x14` del registro: 0 no se dibuja, 1 normal por su alfa, 2 a medias, 3 sumada, 4 `GL_ZERO, GL_ONE_MINUS_SRC_COLOR` (oscurece lo de debajo: la mira del telescopio). Su color: cada canal × 2 hasta 255 (0x80 = tal cual). El polígono se da como tira 0, 3, 1, 2 (`0x4A5658`).
- **Objetos 3D**: modelos del banco `G3DB` del mismo archivo, no entran en esa lista. Giro como `0x41F891`: primero z, luego y, al final x (x sobre el eje del mundo: las ruedas de `MG200` ruedan sobre él). Cámara (`0x46F0E7`): posición, ángulos y en `+0x1C` un valor del que sale el ángulo de visión 2·atan(240 / (2 × valor)) (`0x4139B4`, constantes `0x4BD5EC` = 240 y `0x4BC4B0` = 2). Luz (`0x46EB00`): posición, color en `+0x10..0x12` (r, g, b) y dos alcances (`+0x14`, `+0x18`).
- **Sonidos**: banco 2; la tabla de bancos del ejecutable no tiene entradas para `MG`, así que suenan los del inventario leídos antes en ese banco (suposición).

## Empezar partida, la vida del inventario y las balas (2026-12-01)

| Dirección | Qué hace |
|---|---|
| `0x47F8B9`, `0x47FC4B` | Al aceptar personaje: suenan los huecos 2 y 3 de `select2` (`aitd4` y `5204_a`), la imagen del otro pasa a ser el resto de la escena del elegido (`0x46E0BF`: Carnby → la imagen de Aline cambia a `BMP_CARNBY2`; Aline → la de Carnby a `BMP_ALINE2`), se ocultan la ficha y el texto, y `DAT_00509508` = 0x80 fotogramas (a 60 por segundo, medido en una grabación) antes del vídeo; los 16 primeros, un destello blanco sumado a toda la pantalla de 16 × (cuenta − 0x70). |
| `0x44D29F` → `0x43CC23` | Al empezar una partida (nueva o cargada; no en los cambios de nivel, que llaman con 0): pantalla negra con el texto 0x28 de `ingame2` ("LOADING...") en 25, 420, gris `0x808080`, que se queda mientras carga el nivel. |
| `0x4481C0` | La vida: cada columna es una **línea** (`0x4A55D9`, de un píxel de pantalla: a alta resolución quedan rayas con huecos) del color del estado oscurecido por la luz, en modo 2; `DAT_00507858` avanza 2, 3 o 4 por fotograma de **60** por segundo (una vuelta cada 2,6 s con la vida llena). En una grabación el latido (`5205_a`, hueco 6 del banco de `INT\invent1`/`invent2`, no del de `ingame2`) suena en cuanto se abre el inventario y luego al empezar cada vuelta. |
| `0x44E466` | Lee `cweap.csv`/`aweap.csv` (9 armas de 0x10 bytes): `+0` disparos por cargador, `+2` disparos por caja, `+6` balas por disparo, `+8` daño, `+0xA` espera, `+0xC` objeto del arma, `+0xD` de su munición, `+0xE` marcas (1 indicador, 2 apunta solo), `+0xF` impacto, y `+4` = `+0` × `+6`: lo que cabe en el arma. El juego **cuenta balas**: el revólver lleno tiene 12 (6 × 2) y una caja trae 24 (12 × 2; `0x448833`); coger un arma la llena (`0x4490D1`, desde `0x448833`): el cargador de cada arma se guarda **dentro del inventario** (`0x448D31` da el de la fila N de la tabla de armas), así que viaja con él a las partidas guardadas. |

## Muertes, impactos y el sonido durante los vídeos (2026-12-01)

| Dirección | Qué hace |
|---|---|
| `0x4612AC` (perros, `+0x68`) | Morir: pone la animación `0xA3` (o `0xAE` y luego `0xAF` si huía) **sin esperar a que acabe** y llama a `0x453878` y a `0x451251` con 2 (presencia 2, muerto). El cuerpo **se queda** con su animación. |
| `0x453878` | Al morir: `+0x4D` = 1, la vida a 0, lanza su script de muerte (`+0x2A8`) y pone el tiempo para quitar el cuerpo (`+0x2AC`): con la marca 2 del registro del actor (`+6`) y su valor `+0xC` (`+0x2AA`) de 1 o más, `+0xE` × 100 ms; si no, −1 (el cuerpo no se quita). |
| `0x4626C3` (perros, `+0x28`) | Recibir un disparo: llama a su `+0x34` con el tipo de impacto del arma y a `0x418001` sobre su modelo (`0x419C30`: `+0x124` = 0 y `0x419CB0` con 1, un efecto en el modelo, sin estudiar), resta la vida... |
| `0x454007` | Los impactos de un actor (su `+0x34`): suelta los sistemas de partículas que lleva en `+0x2D4` (3 por tipo de impacto: 0 los 0–2, 1 los 16–18, 2 los 20–22; `0x41775D`, como el fogonazo de las armas): la sangre o lo que salpique. De dónde salen esos sistemas, sin estudiar. |
| `0x49DC40` | Toca un Bink: guarda cómo estaba el sonido del juego (`0x499885`), lo calla (`0x49972E` con 0) mientras dura el vídeo y lo deja como estaba al acabar: la música y los sonidos del nivel siguen después. |

## El impacto de un disparo en un monstruo (2026-12-01)

| Dirección | Qué hace |
|---|---|
| `0x454007` | Los efectos del impacto (`+0x34` de las clases, desde su `+0x28` al recibir el disparo, con el tipo de impacto del arma: columna "Type d'impact" de `cweap.csv`, 0 las balas, 1 el plasma y los rayos, 2 el fotopulsor, los cohetes y las granadas): acaba lo que estuviera haciendo su modelo y su luz (`0x417844` con 0 → `0x41DA23`) y suelta los efectos de su grupo: partículas (`0x41F41A`) o una animación de propiedades que vuelve a empezar (`0x41D9BE`). |
| `0x4541E2` | Prepara los efectos del actor desde su registro (`+0xA0`, ver `FORMATOS.md`) y su luz (`+0x48`, tipo 3, gris `0xA0`, apagada). |
| `0x448E6D` | **Recargar** un arma (desde `0x44766E`): nada si su cargador (`+4` del arma) está lleno; según su munición (`+0xD`): `0x77` resta 1 a la cuenta (se quita en 0) y llena el arma; `0x5A` es una carga: balas = cuenta × capacidad / 33; lo que sobra vuelve como sobrante × 33 / capacidad, y vacía queda con 0 (no se quita); las demás, balas sueltas, la caja se quita en 0. |
| `0x454472` | Cada fotograma pone sus sistemas de partículas en su **hueso 1** (`0x417D64` con `+0x334` = 1), con su giro, **esté el modelo visible o no** (no mira `+0x27C`: un perro muerto y oculto sigue soltando sus efectos desde su cuerpo). |
| `0x41DA4D`, `0x41DB04` | Avanzan una animación de propiedades (si el juego no está parado, `DAT_005056F0`) y aplican sus pistas. |
| `0x426070`, `drawSkeletonModel` (`0x4896E0`) | Con la marca 4 de `+0x15C`, todos los puntos toman el color del modelo (`+0xD8`); con la 8, el modelo se dibuja mezclado sin escribir profundidad, con la pareja de factores de la tabla de `0x4891E0` según `+0xE4`: 0 (`0x302`, `0x302`) con alfa `0x7F`, **1 (1, 1) sumado**, 2 (0, `0x301`) oscurece, 3 (`0x302`, 1) con alfa `0x3F`. |

El perro herido del nivel 1 (grupo 0: `1:7 1:3 2:5`): sistemas 7 (un resplandor naranja) y 3 (chispas), y la animación 5: plano y sumado en blanco azulado 0,43 s, que se apaga hasta los 0,67 s. Hechos también (revisado el 2026-12-08): las animaciones de la luz del actor (tipo 3, `lightPlayer`, sumada a las luces de la escena) y los grupos 1 a 3 (morir, aparecer e irse: casillas 4, 8 y 12).

- **Las partículas al dibujarse (2026-12-01):** `0x41E6DF` pone el color de cada esquina con el alfa de su manera de mezclar (`DAT_005258A8`: `0x7F`, `0xFF`, `0xFF`, `0x3F`; las rayas, siempre la 3 y gris `0x80`) y `0x48A9F0` las dibuja con la pareja de factores de la tabla de `0x4891E0`, sin escribir profundidad. Los perros (`0x462646`) sueltan sus efectos desde el hueso 3; las demás clases, desde el 1 (`0x4541E2`).

## Luces animadas, apuntar hacia arriba o abajo y recargar (2026-12-01)

| Dirección | Qué hace |
|---|---|
| `0x44F99F` | Hace las cosas de la lista `+0x3C8` del nivel: un soporte (`0x414A7F`, tipo 3) con una **luz de tipo 2** (`0x4182CC(2)`) y una animación de propiedades sobre ella (tipo 8). `0x44FA60` (función 130) la muestra y la vuelve a empezar (`0x4177B4`, `0x41775D`); `0x44FAA5` (131) la apaga. |
| `0x41DB04` (luces) | Pistas de una animación sobre una luz: 0 se ve, 4 color (`0x417511` tipo 3 → `0x4184CD`, sin doblar), 6 su `+0x40` (0: alumbra también los modelos, `0x41B100`; el decorado lo alumbran todas, `0x41C6D0`), 7 y 8 el acumulador `+0x1C` += valor × ms (8 al azar en ±valor); alcance = acumulador >> 12 (`0x418566`: `+0x30` = r, `+0x44` = r²). Empieza en el `+4` del registro (`0x41D9BE`). |
| `0x41C6D0` → `0x419E50` | La malla del decorado de la cámara se alumbra solo con luces de tipo 1 (linterna) y 2: cada punto, color × 2 × (r² − d²) / r² (constantes `0x4BD65C` = 2,0; `0x4BD62C` = 255; `0x4BD668` = 1/255). |
| `0x416F6B` | El modelo está pasando de una animación a otra (bit 1 de `+0x15C`, `0x419CE0`). El cerebro del héroe, apuntando (estado 9), **no cambia de estado mientras tanto**: el brazo vuelve a apuntar antes del siguiente disparo. |
| `0x43A286` | La variante de animación: `+0xDF` sin `+0xE0` suma 2 (en el agua); si no, en una pendiente (`+0xDC`) **cuesta arriba** (`+0xDD`) 4 y **cuesta abajo** (`+0xDE`) 6. `0x434EA4` copia las marcas del suelo (`0x403410`: 0x04, `0x403421`: 0x08, `0x403432`: 0x10) y calcula `+0xDD`/`+0xDE` con el producto de la columna 1 de la matriz del personaje (hacia donde mira, `0x477123` con 1) por la normal del suelo: menor que −0x200/4096 (`0x478847`, "<") es `+0xDD` (el suelo sube por delante), mayor que 0x200/4096 (`0x4787E5`, ">") es `+0xDE` (corregido el 2026-12-03: antes estaban al revés en esta nota). No tiene que ver con apuntar. Hecho en `floorVariation` (`characterBrain`). |
| `0x438920` (blanco) | Con un blanco (`+0xB8`), sin vista libre y con un arma que apunta sola (`0x4699BB`: marca 2 del `+0xE` de su tabla): del héroe (pies + 145 cm, `0x91`) al blanco (pies + su `+0x262`), la dirección; x = (1 + su parte sobre el eje lateral del héroe) / 2 e y = (1 + su parte hacia arriba) / 2, entre 0 y 1 (`+0x98`, `+0x9C`). Sin blanco, 0,5 y 0,5. **Sin apuntar** (`+0x92` = 0) y con el héroe en manos del jugador, pone en `+0x98`, `+0x9C` los ejes de la vista libre (`0x4A436E`, ejes 0 y 1 del mando: 0,5 en el centro) y llama a `0x434B62` cada fotograma: el torso y el brazo de la linterna giran hacia donde se mira y el foco, que sale de la mano, va con ellos (no se gira aparte). Mientras el héroe no es del jugador (escenas, `0x44EB0C`, o `+0x344` = 3), 0,5 y 0,5. |
| `0x434B62` | De x e y, los pesos de las 4 fuentes de las mezclas del modelo (`0x418276`, el `+0x10` de su `+0x6C`): 0 (1−x)·y, 1 x·y, 2 x·(1−y), 3 (1−x)·(1−y). Así el torso y el brazo del héroe se inclinan hacia el blanco (el perro, abajo). |
| `+0x262` de los actores | Altura a la que se les apunta, puesta por el constructor de cada clase: PHOTOSAURE 50, HOWARD (y láser) 120, ARRACHEUR 170, ARACHNOCIDE 20, OPHTALMICIDE 80, PHOCOMELE 50, perros 50, RATLUX 20, ALAN 190, HYBRIDE 160, OBED 180, TRICERAPTOR 100; la clase base (`0x4509C0`) 180. |
| `0x435F50` | Al pasar a un estado de disparo (2, 5, 10, 0xF): si el arma no puede disparar (su `+0x28`) y sí recargar (`+0x18`), pasa a **recargar** (estado 0xB): la animación de la base 15 hasta el final y vuelta a apuntar (9). Sin balas en la caja, dispara en vacío: `0x46A0E2` toca el clic (`+0xF`) y no sale el tiro. No hay tecla de recargar. |
| `0x4626C3` | El perro herido: con vida pasa a 7 (anim. `0x8E`, cae) y luego `0x11` (`0xAB`, se levanta); los valores de "empuje" de `NpcCarac.csv` (`0x507B70` + 4 × arma) no los lee nadie: no hay retroceso. |

## Aparecer, irse y morir con efecto (2026-12-01)

| Dirección | Qué hace |
|---|---|
| `0x45126C` | La **cola de órdenes** de un actor (`+0x2B4` cuántas, `+0x2B6` cada una, i16), que cumple en su turno (`0x451012`, su `+0x10`): 1 aparece; 2 **aparece con su efecto** (`+0x27D` sin daño, su `+0x3C`, estado 3); 3 se va; 4 **se va con su efecto** (su `+0x40`, estado 4); 5 muere (su `+0x38`, estado 5); 6 vuelve a empezar (vida llena, `0x454AB4`, y el comportamiento de `+0x2CC`). Las funciones 192–195 de los scripts ponen 1/2, 3/4, 6 y 5. Todas en el mismo turno: la 2 deja la presencia en 3 hasta que acaba la animación de aparecer (`+0x60` en `0x451012`), así que una 3, 4 o 5 que venga detrás **se pierde** (escaleras del nivel 27). |
| `0x4540BD`, `0x454111`, `0x454165` | Los grupos de efectos del registro (`+0xA0`) al morir (casillas 4–6), al aparecer con efecto (8–10) y al irse con efecto (12–14), como `0x454007` con los impactos. |
| `0x451012` | Con 2 o más **sitios de aparición** en su registro (`+0x12` cuántos, desde `+0x14` 0x1C bytes cada uno: marcas u16, alcance i16, posición 3 float, ángulos 3 float; el sitio 0 es el de salida): fuera, pasado `+0x10` × 100 ms, aparece con efecto en un sitio con el héroe a su alcance (`0x454890`); aquí, si su sitio no tiene la marca 1 y el héroe o él se alejan de su alcance, se va con efecto (`0x454811`); muerto, pasado ese tiempo **vuelve en otro sitio** (`0x454975`). Los OPHTALMICIDE de los niveles 3, 8, 10 y 11 tienen un sitio solo. Los que tienen 2 o más son 21 (PHOTOSAURE, ARRACHEUR, OPHTALMICIDE y TYNDALOS, niveles 79 a 115; lista en `docs/ROADMAP.md`). Hecho (2026-12-08): un sitio vale si el héroe está a su alcance, en 3D (`0x4537CF`, `0x42F27F` con 1); para quedarse también el actor (`0x454A63`); al aparecer, la vida de su tabla y de pie (`0x454AB4`) y el comportamiento 2 (`0x452586`); el reloj `+0x2D0` suma cada fotograma y vuelve a 0 al morir (orden 5) y al irse; al revivir, orden 6 con 2 y orden 2. Órdenes de la cola (`0x45126C`): 1 aparecer, 2 con efecto, 3 irse, 4 con efecto, 5 morir, 6 revivir. No se guardan en la partida ni al cambiar de nivel (sitio 0 y reloj 0 al volver). |
| `0x45CDC8` | El PHOTOSAURE aparece con su animación `0x15` (`0x16` con `+0x2C8`); cuando acaba (`0x41806D` no 0), sin la protección `+0x27D`, `+0x24F` a 1 y presencia 1 (`0x451251`). `+0x2C8` es la marca 4 de `+6` del registro (`0x450C42`, en `0x450F7E`); también la usan el ARRACHEUR (`0x42C13F`: `0xC` o `0xD`) y el OPHTALMICIDE. La tienen los PHOTOSAURE de los niveles 80 y 90 (no los del 85). |
| `0x4287D0` `changeAnimation` | Pide a un modelo una animación: sin ninguna, la pone; si es otra y no hay transición desde la actual (`findAnimationTransition`), **no cambia** y sigue la actual (devuelve si esta acabó); con transición, la mezcla. |
| `0x457C1B`, `0x457C6C`, `0x457CA3` | El OPHTALMICIDE aparece con su animación 2 (3 con `+0x2C8`), se va con la 4 y se esconde, y muere con la `0xA1` y **se esconde** (no queda cuerpo). |
| `0x459268`, `0x459347`, `0x459405` | El OPHTALMICIDE lleva el modelo 5 del banco del nivel (`0x416CC0(2, 5)`) con una animación de propiedades (`+0xAF` del registro si `+0xAE` no es 0). Al morir lo pone en su hueso 1, le reinicia la animación y le hace jugar su animación 0 una vez: **la esfera azul** en la que desaparece. |

## El relámpago (2026-12-01)

| Dirección | Qué hace |
|---|---|
| `0x465F85` | Función 174 de los scripts: `0x4194B5(argumento × 2, 100)`. |
| `0x423059` | El relámpago: guarda su fuerza (0–255, `+0x7F4`) y su tiempo (`+0x7EC`) y crea, si no la hay (`+0x7F8`), una **luz de tipo 2** en (0, 0, 0), con el color igual a su fuerza, un alcance de 100000 cm (`0x47C35000`) y `+0x40` a 0 (alumbra el decorado, como las luces de `+0x3C8`). No hay una capa aparte que ilumine la pantalla. |

## Las otras linternas (2026-12-01)

| Dirección | Qué hace |
|---|---|
| `0x4433EC` | Al cerrar el inventario elige la mano izquierda: la 3 si se tiene el objeto 0x55 (linterna con lente azul) y no el 0x4F (la linterna), si no la 4 si se tiene el 0x7F (linterna con tapa metálica) y no el 0x4F, y si no la 1; con la luz según el interruptor de la linterna (`0x44970B`). |
| `0x44948D` | Al coger una mano con luz: el color del foco es el de `HAND +8`, `0x418689` guarda el bit 1 de `+0x15` en `0x505731` y el bit 2 va a `0x505730`. |
| `0x419E50`, `0x41AE91`, `0x422E76` | El foco usa esas marcas: con `0x505730`, alcance 1875 (`0x4BD648`) en vez de 625 (`0x4BD644`); con `0x505731`, cono 1250 (`0x4BD640`) en vez de 10000 (`0x4BD63C`): luz = 2 × (255 − 255 × desvío² / cono − 255 × profundidad / alcance). |

## Sonidos de los monstruos, tempo de la música y piezas de los objetos (2026-12-01)

| Dirección | Qué hace |
|---|---|
| `0x452B31` | Los momentos de la animación de un actor: 1 golpe, 2 agarre; **200 sus pasos** (`0x42F1B9` → `0x44CBAF`: el hueco `+0x10 + clase × 8 + valor × 2` de la tabla del suelo que pisa, es decir, tras los 8 del héroe, 4 por clase; con 100, los dos primeros por turnos con el contador `+0x60`); 201 sonidos de su clase (valores 0–0x17, y los de azar o por turnos hasta `0x159`, con los contadores `+0x61` a `+0x64`); `0x29A` sin daño (`+0x27D`) mientras su valor no sea 0; `999` la pantalla tiembla (`0x4194CD(5, 25)`: 10 píxeles, porque esa función dobla); `0x309` con valor: el sonido 8 de su tipo **en bucle** (`0x42F16F` con 1, `+0x260`, `+0x2B1`); con 0 lo para y **suelta al héroe** (su método `+0x14` con 20000, `0x435519`: de pie, sin herida ni agarre). Solo lo usa el golpe del TRICERAPTOR (animación 5, identificador 3) del nivel 6 de Carnby. Hecho el 2026-12-08. |
| `0x418C9A` | **El volumen de un sonido hecho en un punto del mundo** (pasos, sonidos de los monstruos...): 127 a cada lado; si se ve en la imagen, el lado contrario baja con la x de la pantalla hasta 60 (`0x418AE7`). Luego la distancia a la cámara (`0x478AA0`, la longitud): **más de 15 m** (`0x4787E5` «mayor que» 1500) → **8 a cada lado**, sin más; si no, cada lado pierde (distancia − 400) × lado × 2 / 3300 (un tercio a los 15 m) y si queda en 10 o menos, 8. Nosotros bajábamos a un tercio también más allá de 15 m (arreglado el 2026-12-20). |
| `0x499C1D` | **Otro tempo** (evento `FF 33` de una secuencia, 3 bytes; también la función 56 de los scripts, `0x463DEE`, que ningún script usa): el paso del reloj (`+0xBEC`, la velocidad de `+10` / 200) pasa a paso × tempo viejo / tempo nuevo, y el tempo (`+0xBFC`, `+6` del `DSEQ`) al nuevo. 42 cambios en las secuencias del juego (`Act_C2` de 90 a 120 por minuto, `inv_c2`...). |
| `0x46850C`, `0x468EDE`, `0x468AD8`, `0x468C2F` | Los objetos con modelo: la marca `0x10` (o `0x100`) es su **destello** (objeto de dibujo de tipo 5), visible solo con el objeto y con su interruptor (`0x20`, función 97). Con `0x80` y modelo, **4 piezas**: un emisor de partículas (tipo 7) del sistema `+0x25 + 0x20k` en el hueso `+0x28 + 0x20k` del modelo, que suelta mientras su tiempo (función 132, `+0x58 + 8k`) no sea 0 (bajando si es positivo); y una animación de propiedades (tipo 8) `+0xA5 + 4k` sobre el modelo, que vuelve a empezar al encenderla (función 133). No tienen choques propios: lo que bloquea son los grupos del mapa de choques. |

## La luz sobre la malla de la escena (estudio en curso, 2026-12-01)

| Dirección | Qué hace |
|---|---|
| `0x41C6D0` | Cada fotograma vacía los colores de los puntos de la malla de la escena (16 grupos, dos listas cada uno) y, por cada luz de tipo 1 o 2 encendida, los ilumina con `0x419E50`. Si `0x505B29`, además: con la luz de la cámara (`+0xAC`) los primeros N puntos de cada grupo (`0x41A2C0`), el resto con `0x419E50`, y otra vez la luz con `0x41A2C0` sobre esos N. |
| `0x41A2C0` | El foco (tipo 1) sobre puntos de la malla: 2 × (255 − 255 × desvío² / cono − 255 × profundidad / alcance) / 255, multiplicado por el color de la luz; **además** recibe dos puntos (`+0xA0 +0xC` del objeto de la escena) que proyecta en la vista del foco, y fuera de la franja entre ellos la luz se divide por max(1, 0,05 × distancia a la franja) (`0x4BD64C`). El tipo 2: color × 2 × (alcance² − distancia²) / alcance². Cada luz **escribe** el color del punto (no suma). Esos dos puntos y `+0xAC` son del **espejo** de la cámara (ver abajo). |

## Los espejos de las cámaras (2026-12-02)

| Dirección | Qué hace |
|---|---|
| `0x41BD50` | Al cargar la escena de una cámara (`LightMesh`), si su `+0xA0` apunta a algo, la cámara tiene un **espejo**: `0x4138B3` toma la matriz de `+0xA0 +0x34` (de mundo a mundo, con determinante −1: un reflejo), `DAT_00505B29` = 1 y el rectángulo del espejo en la imagen de 640 × 480: x `+0x24`, y `+0x28`, ancho `+0x2C`, alto `+0x30` (`DAT_00505B2C..38`). Sin espejo, la matriz es la identidad. 15 cámaras lo tienen (niveles 3, 8, 10, 13, 15 y 125). |
| `0x41C4A0` | Cada fotograma copia la linterna (la primera luz de tipo 1) en `+0xAC` de la escena y la pasa por la matriz del espejo: la linterna vista en el espejo. |
| `0x426070` | Cada modelo sin la marca `0x40` de `+0x15C` se dibuja **dos veces**: la normal y otra con sus puntos pasados por la matriz del espejo, alumbrada por la linterna del espejo (`lightModelVerticesOnScreen` con los dos puntos de `+0xA0 +0xC`: el borde del espejo) y entre `0x489280` y `0x489310`. |
| `0x489280` | `glEnable(GL_SCISSOR_TEST)` y `glScissor` con el rectángulo pasado a la ventana (`y` desde abajo: 480 − y final): el reflejo solo se ve dentro del espejo. `0x489310` lo apaga. |
| `0x41C6D0` | Con espejo, los primeros N puntos de cada grupo de la malla de la escena se alumbran con la linterna del espejo (el mundo reflejado que trae la malla) y el resto con la normal; la luz se debilita fuera de la franja entre los dos puntos del borde. |

Hecho en el motor (`ViewScene::mirror`, `placePieces`, `setMirror` del renderer): la copia reflejada de todos los modelos, recortada al rectángulo, con la linterna reflejada. Faltan: la marca `0x40` (qué modelos no se reflejan), el debilitamiento de la luz fuera del borde, el resplandor de la linterna en el espejo (`0x414FA9` también mira `DAT_00505B29`) y la luz de la malla con la linterna del espejo.

## Las imágenes a pantalla completa y los vídeos de los scripts, sin fundidos (2026-12-02)

| Dirección | Qué hace |
|---|---|
| `0x463010` (función 8) | Para el nivel (`0x44C099`), pone la imagen (`0x487038`: apaga el dibujo de la escena con `0x4187C0(0)` y carga el `VRM`), la presenta y espera en `0x4A456B`; luego la quita (`0x4870AD`), sigue el nivel y pone la cámara pedida. |
| `0x4A456B` | Espera hasta que pasan N ms (`0x4868E7`, reloj en ms con `QueryPerformanceCounter`; N < 0: siempre) o hasta que se pulsa un botón de la máscara **después de haberlos soltado** todos. Los scripts dan N = 1500, 2000, 3000 o **1** (la imagen dura un fotograma) y máscara 16 (usar) o 0. |
| `0x464069` (función 63) | Borra tres valores del héroe y la entrada (`0x43540E`), para el nivel, pone la imagen y **vuelve sin esperar**: la imagen se queda detrás del mensaje que sigue (`0x43CE5F` la quita al cerrarse, igual que `0x43D514`). |
| `0x463908` (función 42) | El vídeo: `0x4187C0(0)` (no dibujar la escena), `0x43540E`, el vídeo, `0x4870AD`. **No hay fundidos** en ninguna de las tres: lo que se creía un fundido (`0x418845`, `0x4187DF`) es el principio y el final de cada fotograma. |

## Cómo dibuja el juego el fondo con la linterna (2026-12-02)

| Dirección | Qué hace |
|---|---|
| `0x42189A` | Cada fotograma, con escena: coloca las luces (`0x41C4A0`), alumbra la malla (`0x41C6D0`), dibuja la malla (`0x41C0A0` → `0x489990`), suma la imagen oscura (`0x41C0C0` → `0x489C50`) y luego los modelos (`0x426070`). |
| `0x4061B0` (al cargar la cámara) | La hoja de `S` se queda con la **imagen oscura** (la mitad de arriba de `D`) y la hoja de `D` con la **imagen iluminada** recortada en los trozos de la malla (cada grupo en sus coordenadas de textura); las paletas se cambian entre sí para que cada hoja tenga la suya. En detalle (2026-12-09): la hoja de `D` se queda solo con su bit `0x80` (fondo o primer plano) y, por cada tira de la malla, `copyLitRectangle` (`0x406690`) copia en ella el **rectángulo entero** que la tira ocupa en la imagen iluminada (el color con `& 0x7F`, conservando el `0x80` de `D`). Así lo que la imagen iluminada tenga dentro de ese rectángulo, también el cielo, se ve donde la malla recibe luz. La segunda paleta tiene alfa 0 en los colores 128-255 (los del bit `0x80`). |
| `0x41C6D0` → `0x419E50` | Pone a 0 el color de todos los puntos de la malla y, por cada luz de tipo 1 o 2 encendida, **suma** a cada punto color × fuerza donde la fuerza es mayor que 0, hasta 255 (`0x4BD62C`). Linterna: 2 × (1 − desvío² / cono − profundidad / alcance), sin recortar a 1 (llega a 2). Tipo 2: 2 × (alcance² − distancia²) / alcance². |
| `0x489990` | Dibuja la malla (16 grupos, dos listas cada uno) con la hoja de la imagen iluminada multiplicada por el color de sus puntos (`glColorPointer`; el color se reparte por el triángulo), sin mezcla, con `glDepthFunc(GL_GEQUAL)` y la prueba de alfa (`glAlphaFunc(GL_GREATER, 0)`) en la primera lista. Con la profundidad encendida (`glEnable(GL_DEPTH_TEST)`) y **escribiéndola** (no hay `glDepthMask(0)`), y `0x42189A` dibuja los modelos después sin borrarla: **la malla de la sala tapa lo que de un modelo queda por debajo o detrás de ella**. Así el agua llega a la cintura: la superficie del agua está en la malla y el suelo que se pisa, más abajo (ver `FORMATOS.md`, mapa de choques). Hecho el 2026-12-03 en el renderer (la malla de la sala en la profundidad antes de los modelos). |
| `0x489C50` | Encima, la imagen oscura en 6 cuadros (256 × 256; el tercero de 128 de ancho) **sumada** (`glBlendFunc(GL_ONE, GL_ONE)`), sin profundidad. |

Resultado: color = oscura + iluminada × luz del punto (sin pasar de 255). La imagen iluminada es solo **lo que añade la luz**: por eso en el nivel 144 la oscura tiene luz de luna que la iluminada no tiene. No hay difuminado: la luz se reparte entre los puntos de la malla.

## La sombra de los modelos: volumen de sombra (2026-12-02)

| Dirección | Qué hace |
|---|---|
| `0x426830` (`moveShadowSkeleton`) | Si el modelo tiene malla de sombra (`+0x38` ≠ 0) y hay plantilla, pasa sus vértices por las matrices de los huesos del modelo (avisa "you've got a shadow with %d pivots" si no tiene los mismos huesos) y llama a `0x423DC0`. Sin plantilla, otra sombra (`0x489320`). |
| `0x423DC0` | La luz es la de la escena (`+0x20`, o `+0x34` con el nivel iluminado). Si la cámara tiene espejo y el modelo no tiene la marca `0x40` (o `DAT_00505B40`), la sombra va **aplastada** en el suelo (z de los pies) y se dibuja con `0x489F30`. Si no: para cada hueso, el largo del volumen = \|(z del hueso − z de los pies + altura de la luz (`+0x30`/`+0x44`, 20)) × distancia / Δz\| hasta la luz, 1000 si el hueso está por encima de la luz o pasa de 1000 (`0x4BD6B8`); cada vértice se empuja desde la luz ese largo en 3 tramos (`0x4BD604` = 3), recortado para no quedar detrás de la cámara. Un triángulo "mira a la luz" según su giro visto desde la luz. |
| `0x489E00` | Plantilla: `glStencilFunc(GL_ALWAYS)`, sin color ni profundidad escrita, `glDepthFunc(GL_GEQUAL)` (el juego usa la profundidad al revés); primero las caras de un lado con `GL_DECR` al pasar la profundidad, luego las del otro con `GL_INCR` (`0x48A1A0`); al final `glStencilFunc(GL_ALWAYS, 0x80)` con `GL_REPLACE`: los modelos que se dibujan luego ponen 0x80. |
| `0x48A1A0` | El volumen: las tapas (los triángulos que miran a la luz, cerca y lejos) y, por cada lado de esos triángulos cuyo vecino no mira a la luz o no existe, el lateral en 3 tramos. Con mallas de caras superpuestas (el arma en la mano) el volumen queda abierto; el motor saca los laterales de los bordes sin pareja por posición, no de la tabla de vecinos. |
| `0x497509` | Al final del fotograma, donde la plantilla quedó por debajo de 0x80 (`glStencilFunc(GL_GREATER, 0x80)`), toda la pantalla multiplicada por gris 0,65 (`glBlendFunc(GL_DST_COLOR, GL_ZERO)`): la sombra. Los modelos no se oscurecen (pusieron 0x80). |

Hecho en el motor (`shadowVolumes` en `main.cpp`, `setShadowVolumes` del renderer): la malla de la escena da la profundidad, los volúmenes cuentan en la plantilla (caras de delante suben, de detrás bajan), los modelos la ponen a 0 y luego se oscurece a 0,65 donde queda algo. Con espejo, la sombra aplastada de antes. La marca `0x40` nunca se pone (ver `0x417283`). El desfase por hueso de `+0x28` (hecho el 2026-12-02): `initSkeletonModel` (`0x4254D0`) le da a cada hueso el lado más ancho de su trozo de la malla de sombra en reposo, y `0x423DC0` lo suma a la z del hueso antes de calcular el largo del volumen.

## Las voces de la versión de PC: `Dialog\` (2026-12-02)

| Dirección | Qué hace |
|---|---|
| `0x480E32` | Tocar la voz N: `Xa.txt` da el archivo y la entrada (`XA%02d`, hueco) y llama a `0x4A1600` → `0x49B9F3`. |
| `0x49B9F3` | Saca el número del nombre ("XAnn") y toma el nombre de la tabla `0x4E7DF8` (español; `0x4E6CA8` en el inglés): 92 archivos, cada uno con 16 punteros a nombres (`CA_ING_12` es el primero). |
| `0x49BA6C` | Abre `%s\DIALOG\%s.wav` (o sin la barra) como flujo de Miles (`AIL_open_stream`) con el volumen de las voces. Los `.xa` de `xa\` no se usan en PC. |

Los 1459 nombres existen en `Dialog\` (WAV IMA ADPCM, 44100 Hz, mono). En el motor: `XaVoices::dialogFile`; si falta, la voz de `xa\` de antes.

## Las armas: el blanco, las clases y el gatillo (2026-12-02)

| Dirección | Qué hace |
|---|---|
| `0x438920` (blanco) | Cada fotograma guarda en `+0xB8` los **3 actores más cercanos** (actor y distancia, 8 bytes cada uno; empiezan a 2000): los que se dibujan (`+0x27C`), se les puede herir (`0x45285F`, sin `+0x27D`), están **más de 15 cm por delante** del héroe (su camino por el suelo · hacia donde mira) y **se ven**: una esfera de 5 cm va de 145 cm sobre los pies del héroe a la altura de apuntar del actor sin chocar con el mapa (`0x403249`). La distancia es de ese punto a ese punto. El primero es el blanco. No hay cono de puntería. **El cuerpo no se gira hacia el blanco**: solo los ejes `+0x98`/`+0x9C` (torso y brazo, `0x434B62`) con un arma que apunta sola. **Blanco nuevo**: si el primero no es el del fotograma anterior (`DAT_00505C10`), suena el sonido general 7 del nivel a todo volumen (`0x42F0F8` con 7, 0x7F, 0x7F). |
| `0x46D4E3` | Carga el arma (`WEAP`) y crea su objeto por su clase (`+8` del `WEAP`): 0 `GE_PlasmaWeapon` (tabla `0x4BE290`), 1 `GE_ImmediateWeapon` (`0x4BE210`), 2 `GE_ProjectileWeapon` (`0x4BE250`), 4 `GE_LightningWeapon` (`0x4BE2D4`), 5 `GE_PulsarWeapon` (`0x4BE314`). `GE_BasicWeapon` (`0x4BE1D0`) es la base. |
| `0x435B8B` | La máquina del gatillo del héroe (`+0x328` estado, `+0x32C` lo pedido con `0x435B5E`): `readHeroControls` pide 0 con usar y apuntar pulsados y el arma con balas, 2 si no; el momento `0x65`/0 de una animación pide 1 (el disparo: `0x4346C0`, que llama a la entrada `+8` del arma, hace vibrar el mando y arranca el script de disparos). En reposo (4) con 0 llama a `+0x30` (empezar a disparar seguido) y pasa a 5; en 5 con 0 llama a `+0x34`, con 2 a `+0x38` (parar) y vuelve a 4. |
| `0x436236` estados 2, 5, 10 | Al entrar, si el arma es la 2, 6 u 8 (`DAT_00505C04`), el estado sigue **mientras el gatillo esté en 5**; andar adelante o atrás pasa a 2 o 5 y quieto a 10. Con las demás, la animación (acción 5 quieto, 8 andando, 11 hacia atrás) hasta su final y vuelta a 9, 3 o 6. Al disparar andando pone a 1 el peso 4 de las mezclas del modelo (`0x418239`) y a 0 al acabar. |
| `0x469AF0` | Cada fotograma de un arma: pone sus sistemas de partículas (`+0x14`) y su fogonazo en el hueso 2 de su modelo (`0x417D64`: su sitio y sus ejes; en las armas, el cañón va por x) y, si el héroe no es Carnby (`0x434197`: el byte `+8` del estado del juego, «Is Carnby» en `0x4A05AF`), gira esos ejes −90° sobre y (las armas de Aline van por −z). El **sitio** es el del hueso 2 (la boca del cañón: el revólver de Carnby en 34, 7, −2 de la muñeca), y el modelo del fogonazo está hecho alrededor de ese punto (el del revólver de 2 a 25 cm por x; el rayo de la pistola lumínica, `weapon8`, de 0 a 240 por z, estirado hasta el actor). |
| `0x42EB60`, `+0x50` | Radio del actor: 45 en la base; lo cambian los constructores de ALAN (50), ARRACHEUR (100), ARACHNOCIDE (15), los HOWARD (80), HYBRIDE (30), OBED (80), OPHTALMICIDE (40), RATLUX y TRICERAPTOR (10); el héroe, 30. Lo usan el plasma (+50, +40), los cohetes (+50 y +200) y la granada (+300). |
| `0x46B1C9` | Plasma, empezar: toca `+0xC` y deja `+0xE` sonando en bucle (`+0x80`). |
| `0x46AD72`, `0x46AEF7` | Plasma, cada fotograma disparando (`+0x40` = 2): suma el tiempo (`+0x78`) y cada `retraso` de la tabla (`+0x38`+10, 250 ms) gasta las balas de un tiro (`0x4490FA`; sin balas, para) y cuenta un tic (`+0x88`). Cada actor vivo y dibujado cuyo punto de apuntar esté a menos de su radio (`+0x50`) + 50 de la boca, o + 40 del chorro (la partícula de 400 ms de su sistema, `0x41F930`), recibe daño × tics (`+0x28` del actor). |
| `0x46BB49` | Rayos: igual con su retraso (100 ms, `+0xC8`/`+0xCC`), y daño × tics a **los 3 blancos** de `+0xB8` que estén a menos de 400 cm, con un rayo (modelo) hasta cada uno. Sin blanco suena `+0x12` en bucle. |
| `0x4194B5` | Destello de pantalla (`0x423059`): fuerza (0–255, `+0x7F4`) y duración en ms (`+0x7EC`); se apaga en línea recta en ese tiempo (`0x4227DF`). |
| `0x46C697` | Fotopulsador, cada fotograma (`+0x40` estado): 1 cargando, suma `+0x94` y pasado 1 s enciende sus huecos de efectos 4 a 7 (`0x41775D`) y hasta 2 s sube su sonido de carga; 2 lanza el pulso (`0x46DA62`, alcance 2000), destello `0x4194B5(200, 1000)`, para el sonido de carga y suena `+0xC`. `0x46C968` empieza la carga: para los 8 huecos (`0x4177B4`), enciende 0 a 3 y suena `+0xE` en bucle (la muestra `0255_a`, que no está en el PC). `0x46CB6C` al soltar: con más de 1 s, estado 2, gasta las balas y apaga 4 a 7; si no, estado 0 y apaga el hueco 1. |

En el motor: `aimedActors` (la lista de 3), `steadyFire` en `main.cpp` (plasma y rayos), `CharacterMover::steadyFire`. Faltan el fotopulsador (sigue como un disparo), los proyectiles que vuelan (cohete, granada, paralizante: hoy dan al momento), los rayos dibujados y el reloj y el peso de los grupos con peso.

## Los proyectiles y el fotopulsador (2026-12-02)

| Dirección | Qué hace |
|---|---|
| `0x46A413` | `GE_ProjectileWeapon` al cargarse crea 4 proyectiles según la munición del arma (`+0xD` de su tabla): `'u'` (117, cohetes) y `'Z'` (90, el fotopulsador) la clase cohete (`0x45F688`, tabla `0x4BDFA4`), `'v'` (118) la granada (`0x45EBA3`, tabla `0x4BDF70`). Les da la descripción del `+0x24` del `WEAP` (`0x45E609`): `+0` modelo del banco del arma, `+8` sonido de la explosión, `+9` el del vuelo (en bucle), `+0xA` el golpe de la granada en una pared, desde `+0x10` ocho parejas (1 sistema de partículas: los 4 primeros mientras vuela, los 4 últimos al explotar; 2 y 3 animaciones de propiedades del modelo o de su luz). Esfera de choque de 10 cm. |
| `0x46A639` | Disparo: gasta las balas, sonido `+0xC`, toma un proyectil libre (`0x46DA62`) y lo lanza desde la boca del arma mirando al primer blanco (a su altura de apuntar), a 1000 (2000 si `'Z'`), con `+0x1C`. Su matriz (`+0x44` del arma, que el proyectil guarda en su `+0x44` para su modelo y sus sistemas): la del cañón; con blanco, `0x475896(0, hacia él, (0,0,1))`: columna 0 hacia él, 2 `normalizar(él × z)`, 1 `columna 2 × columna 0` (producto `0x479829`). `0x417A55` la pasa tal cual a los sistemas de partículas (`0x405626` con 0) y traspuesta a los modelos (`0x417C5C` → `0x405626` con 1). |
| `0x45E893` | Lanzar: estado 1, reloj 0; la esfera va del héroe a la boca del arma: si choca, explota en el acto. |
| `0x45F8A5` | Cohete, cada fotograma: avanza velocidad / 1000 cm por ms con choques; con pared o actor (`0x45EA52`: a menos de su radio + 50 de 80 cm sobre sus pies) explota; también a los 4000 ms. Explotar: sonido `+8`, sus sistemas de explosión y `0x45FE4E`: cada actor vivo a menos de su radio + 200 de su altura de apuntar recibe el daño del arma. Desaparece a los 5500 ms. |
| `0x45EDE3` | Granada: igual, pero contra una pared suena `+0xA` y se queda quieta (reloj a 2000) hasta los 4000; con actor explota; vuela como mucho 2500 ms. Radio de la explosión + 300 (`0x45F4E7`). |
| `0x46C968`, `0x46CB6C`, `0x46C697` | Fotopulsador: al apretar empieza a cargar (`+0x40` a 1, sonido `+0xE` en bucle); al soltar, si cargó más de 1000 ms gasta las balas y en el fotograma siguiente lanza su pulso (un proyectil de clase cohete a 2000) con el sonido `+0xC`; si no, nada. |

En el motor: `throwProjectile`, `stepProjectiles`, `poseProjectiles` y `loadWeaponProjectile`. Las animaciones de propiedades y la luz del proyectil no se hacen; el vuelo es recto, como en el juego.

Sus sistemas de partículas (2026-12-17): en vuelo, los de la estela se ponen donde estaba la granada antes de moverse, con la orientación del disparo (`+0x44`, `0x417A55`) y su velocidad (`0x4170DB`: dirección `+0x248` × velocidad / 1000 por ms; si chocó, lo que avanzó de verdad / ms) y se muestran (`0x41775D`). Pegada a la pared (estado 2) solo reciben velocidad 0: ni se mueven ni se muestran. Al explotar, los de la explosión en su punto con la orientación del disparo. El emisor (`0x41F480`) avanza su punto (`+0x48`) velocidad × intervalo tras cada partícula, y los efectos de tipo 2 y 3 se giran con su matriz (`0x420850`), cuya x es la columna 0 de `+0x44`: la dirección del disparo.

| Dirección | Qué hace (rayos dibujados, 2026-12-02) |
|---|---|
| `0x46B6E7` | El arma de rayos crea 3 copias del modelo `+4` de su `WEAP` (`+0xB0`), cada una con un objeto de tipo `0xC` (`+0xBC`, `0x4224D4` → `0x428FA0`: desde `+0xC`, hasta `+0x18`, ancho `+0x24`, 200 con `0x4174AE`) y sus sistemas de las parejas 4 a 7 (las chispas en el blanco). |
| `0x429028` | Dibujo del tipo `0xC`: el modelo en el punto de salida con su z hacia el destino y estirado en z por distancia / ancho (oculto por debajo de 1 o por encima de 8 × 4096), con su animación. |
| `0x46BB49` | Arma de rayos, cada fotograma con el gatillo: sus sistemas de las parejas 0 a 3 en la boca; a cada uno de los 3 blancos a menos de 400 cm (`0x4353D3`) le pone un rayo y suelta en su punto de apuntar (`0x454626`) los sistemas de las parejas 4 a 7 (las chispas). Sonidos: al empezar a alcanzar a alguien `+0xC` y `+0xE` en bucle; sin nadie, `+0x12` en bucle. Daño: `+8` de su tabla por cada vez del reloj. |
| `0x46A0E2` | Disparo de un arma: sonido `+0xC`, muestra el fogonazo (`+0xC`, `0x416EA6`) y vuelve a empezar sus 7 objetos de las parejas (`0x41775D`): los sistemas (tipo 1) sueltan partículas y las animaciones de propiedades (tipo 2 el modelo, tipo 3 **la luz del arma**, el objeto de tipo 3 que crea en `+0x10`) empiezan de nuevo. Esa luz es la luz naranja del disparo (sus pistas de color y alcance). En el motor: `muzzleLight`, `boltLights`, `lightLook` de los actores; el sitio de la luz es nuestro (la boca del arma; en los actores, su altura de apuntar). |
| `0x414FA9` (espejo) | El resplandor de la linterna se dibuja `DAT_00505B29 + 1` veces: la segunda con la matriz del espejo (`DAT_00505888`) y recortado a su rectángulo (`0x489280`), con su propia fuerza (`+0x3CC + 4`). |
| `0x417283`, `0x4694BE` | La marca `0x40` de un modelo (`+0x15C`: no se refleja, `0x426070`) solo la cambia `0x4694BE` para el modelo de un arma con el bit 4 de `WEAP +0x20`, desde la función 201 de los scripts (`0x466638`), que no le pasa nada útil: en la práctica todo se refleja. |
| `0x4029EE` (con otros) | Con la marca 2, antes de las paredes: si su esfera grande (`+0x1BC`, radio `+0x1B8`) toca la de otro, compara sus esferas pequeñas (`+0x90`, 0x1C cada una: centro `+0x10`, radio `+0xC`) y por cada par que se toca retrocede lo que se meten, alejándose del otro. En el motor el héroe se queda a 40 cm de los pies de cada actor presente y vivo (`CharacterMover::others`). |

| `0x486861` | Ritmo del juego: mide el fotograma (`0x4865E0`, con el contador de alta precisión o `timeGetTime`) y, si duró menos de 15 ms, espera el resto con `Sleep`: como mucho unos 66 fotogramas por segundo (en la práctica 60, con la sincronización de la pantalla). No se limita a 30. El motor avanza todo por milisegundos, así que funciona a cualquier velocidad; la opción propia Video elige el tope (30, 60, 120, 144 o sin límite) y la sincronización vertical. |

- **Ondas y salpicaduras del héroe en el agua (2026-12-03, hecho en `heroSplashes` de `main.cpp`):** `0x43A3E0`/`0x43A4FD` crean sus sistemas de partículas: `+0x70` el del byte `+0x3F9` del nivel; si el nivel tiene la marca 0x08 (`0x44B088`), tres del `+0x3F3` (`+0x60..+0x68`) y uno del `+0x3F7` (`+0x6C`), con `+0x74` = 1. Cada fotograma `0x43A655`: si el nivel no está a oscuras (`+0xFC`), hasta 3 huesos cerca del agua (`0x419136`: |z del hueso − agua| < tamaño del hueso (tabla `+0x28`) × 0,5) reciben una salpicadura, adelantada por el movimiento × 230 / ms del fotograma, que empieza al azar entre 0 y 700 × n ms (150 corriendo); si ninguno y la cadera (hueso 1) está por debajo del agua, el anillo `+0x6C` en la cadera a la altura del agua. Altura del agua: `DAT_00505768` + 2 (`0x4BC4B0`), z del punto que pone `0x4189A1` después de girarlo con una matriz de cuartos de vuelta (sus 3 números de `+0xC` por π/2, `0x4BD628`: sobre x el segundo `0x413B10`, sobre y el primero `0x413BC0`, sobre z el tercero `0x413C70`; el punto por la matriz, `0x403D20`); lo llama `0x44A113`, que es la **función 44 de los scripts** (`0x463A01`): toma la entrada N de la tabla `+0x3D4` del nivel (0x20 bytes cada una para el juego: punto y ángulos; −1 solo apaga una marca, `DAT_0050571C`, que nadie lee). Los scripts de los niveles 28, 42, 82, 140 y 144 la llaman al entrar (el 28 con su punto a z = 86,1: la superficie del agua de sus mallas). **La mirada en el agua** (`readHeroControls`, `0x438920`): el eje de arriba (`+0x9C`) baja 0x6A4 de 4096 y no pasa de 0 (en reposo 0x15C en vez de 0x800), también al apuntar a un blanco.

### El mapa (2026-12-04)

| Dirección | Qué hace |
|---|---|
| `0x4853AA` | Estado del mapa (`DAT_0050a4fe`): 1 abrir, 2 cada fotograma, 3 fundido de salida y cerrar (`0x4851D7`). |
| `0x485418` | **Abre el mapa**: pausa, carga `\INT\MAP1` (Aline) o `MAP2`, tabla 1 (planos del nivel), 2 (el de la cámara), 5 (Carnby), 3 (sin héroe), la flecha `\MAPA\5000`, el plano (`0x485ABA`), la posición del héroe (`+8` de `levelHero`, crudo) y su dirección (eje × 128); centra en el nivel (`0x483090`). |
| `0x485ABA` | El archivo del plano: `\MAP%c\%d` y "b" detrás (`0x4C878C`) si Carnby y plano 0x91 con el bit 0x4EF; Carnby y 0x66 sin 0x463; Aline y 0x66 sin 0x363 (bits de las variables de los scripts, `+0xC24` del estado, `0x432696`); su nombre (texto de la tabla 4). |
| `0x485ECD` | Un fotograma: mapa o radio cierran; apuntar/vista libre (bits 0x100/0x200 de `0x5C4738`) plano siguiente/anterior; usar vuelve (`0x486374`: centra en el héroe si se ve, si no en el nivel; zoom el más cercano con héroe, si no el más lejano; recuadro `+0x64` = 0x100); flechas mueven (paso 0x82 − zoom relativo × 0x40 por fotograma de 33 ms), correr acerca, inventario aleja (2 por fotograma). Teclas en `0x525CE4` (8 bytes por acción, orden de `keys.bin`). |
| `0x485D95` | Dibuja la página, el nombre (se desliza a ancho − 20 − su ancho, en y 440, `0x808080`) y "%d / %d" en (20, 20). |
| `0x48510C` | El héroe (`0x482250`, si está a escala y en su plano: flecha roja que late, disco que crece y recuadro tras usar) y luego el plano (`0x48397F`). |
| `0x48397F` | **Dibuja un plano** por pasadas de tipos (ver `FORMATOS.md`); solo los niveles **visitados** (byte del nivel `+0x274` & 0x40, que pone `enterLevel` con `0x4321A5`); el nivel del héroe parpadea en gris (`0x4812F0`) medio segundo de cada segundo si se ven otros dos. Luego la cuadrícula cada 800 (`0x482A09`). |
| `0x481670` | Una forma: cada punto más oscuro lejos del centro de la pantalla ((512 − distancia)/4, 0 desde 448 píxeles); los lados marcados como líneas (modo 1) y los triángulos rellenos (modo de la forma); se salta los triángulos fuera de la pantalla. |
| `0x4830C6`, `0x48329B` | Color de una puerta: se ve si uno de sus niveles está visitado (y el otro es el del héroe si no); verde abierta, roja cerrada según los dos bits de la tabla 0. |
| `0x487FEB` | Dibuja un triángulo 2D: modo 0 nada, 1 sin mezcla, 2 `SRC_ALPHA, SRC_ALPHA` con alfa 0x7F, 3 y 4 `ONE, ONE`; color con el byte bajo como rojo. |

### La tecla de la radio (2026-12-04)

| Dirección | Qué hace |
|---|---|
| `0x48C828` | Lee el teclado: la radio (acción 9, `0x525D2C`/`0x525D30`) pone `DAT_00525CCD`; el mapa (`0x525D24`/`28`) la marca `0x800`. |
| `0x438920` (`readHeroControls`) | Con la radio pulsada, si el héroe está libre (`+0x35C`), no lo lleva el juego (`+0x344` = 0), ningún actor del nivel está presente o llegando (`0x449A93`: su `+0x2B2` no es 1 ni 3), `+0x340` y su estado (`+0x348`) no es 0xB: `0x44E02C` con 1. El bit `0x40` de los botones (un botón del mando) abre en su lugar `\INT\DCINTERF` (`0x48BC20`, una pantalla con el formato de los puzles, resto de la versión de Dreamcast): su resultado 1 llama por radio, 2 abre el mapa, 3 el inventario. |
| `0x44E02C` | **Llamar por radio**: con 1, primero el script numerado **30000** del nivel (si lo tiene, nada más); si no, el último de la **lista ordenada** del estado (`0x432457`: el de rango más alto; la llenan los scripts con la función 9), que se toca como escena `\radio\N` (`0x44EAA9`) y se marca hecho y se quita (`0x4324EC`); sin mensajes, `0x44E0B5` toca `\radio\` del número de `+0x1EB8`: 103 Carnby, 104 Aline (`0x44D0A3`; la función 19 lo cambia). |

- **Salir de un nivel (2026-12-07):** `0x44BB59` avisa a las listas de cosas del nivel y arranca su script de salida (`+0x18` del `DRAM`) en una máquina libre (`0x4629A6`); luego `0x462A0D` hace dar un paso a todas las máquinas (`0x411A32`: instrucciones hasta que el script espera o acaba). Las variables de los scripts de nivel son las del estado desde `+0xC24` (0x418 bytes, `0x4667AC` → `0x432683`): la variable 104 es `+0xC8C` del estado.

- **Los actores de nivel a nivel (2026-12-07):** al salir del nivel (y al guardar) cada actor guarda 8 bytes en el estado del juego, en `+0x30C + número × 8` (su número en `+0xA` de su registro; método `+0x50`, `0x4555EF`, con `0x4321F3`), y al montar el nivel los recupera (método `+0x4C`, `0x455422`, con `0x43221E`). Primera palabra: bit 0 guardado, bits 1–8 el comportamiento (`+0x268`), 9–18 la vida (`+0x252`), 19 `+0x4D`, 20 visible (`+0x27C`, por su método `+0x30`), 21 `+0x27D`, 22–29 el punto del mapa de caminos al que va (`+0x274`). Segunda: bits 0–7 su punto del camino (`+0x280`), 8–11 `+0x2AA`, 12–13 la presencia (4, yéndose, se guarda como 0 y oculto: `+0x27C` = 0). **No guarda dónde está**: al volver está en su sitio del nivel, con su comportamiento recién empezado (`+0x270` = 1).
- **El camino de los monstruos (2026-12-07):** `0x45393B` (todas las clases) hace el camino por el mapa de caminos desde su punto más cercano al actor hasta el más cercano a la meta, **siempre** (aunque la meta se vea en línea recta); si son el mismo punto no hace camino. `0x453A6F` lo sigue: con menos de 2 puntos ha llegado al momento (y el cerebro se gira hacia el héroe y avanza con su animación); si no, de punto en punto a 150 cm (`+0x25E`).

- **Cuándo se ve la animación de aparecer (2026-12-08):** el método `+0x60` de cada clase (su animación de aparecer) solo lo llama la actualización del actor (`0x451012`) en la presencia 3, la de la orden 2 de los scripts ("aparece con su efecto"). Con la orden 1 el actor pasa a estar presente sin animación.

- **Cuánto dura un disparo (2026-12-08):** `setModelAnimation` devuelve 1 (se repitió) o 2 (acabó) de la animación, y esos valores × 4 (`0x4279C0`, `local_54 << 2`) de sus grupos con reloj propio y mezclas. El estado 10 (disparar de pie) vuelve a apuntar (9) con cualquier valor distinto de 0, y el 2 (disparar andando) con `>> 2`, o sea, al acabar el retroceso del brazo (una mezcla de unos 400 ms en una animación de 1947).

- **El hueso raíz al animar (2026-12-08):** `0x4254D0` reserva la pose de los huesos (`+0x14`, 0x128 bytes por hueso) llena de ceros, y `0x4279C0` solo escribe los huesos distintos del 0 (`if (hueso != 0)`); la pista del hueso 0 la lee `0x4285A0`/`advanceAnimationAndMotion` como desplazamiento del cuerpo. Así la raíz está siempre en 0 mientras el modelo anima, aunque su posición de reposo sea otra.

## Los golpes al héroe y el salto de los perros (2026-12-08)

| Dirección | Qué hace |
|---|---|
| `0x45244E` | ¿Tiene el actor al héroe delante? Dirección actor → héroe sin altura, normalizada, por la **columna 1** de la matriz de giro del actor (`+0x20`, su eje hacia delante: `0x477669` multiplica fila por vector), × 4096 (`0x4BD61C`) ≥ `0xF00`: unos 20° a cada lado. |
| `0x42F1F4` | Vector del actor al héroe; con 1, con altura (la distancia de un golpe es en 3D). |
| `0x43ACDA` | Tras un golpe (`0x435281`): pone el emisor `+0x70` del héroe en su método `+0x40` (`0x42BFA9`/`0x42EAE8`: el sitio del hueso 3) y lo suelta (`0x41775D`): **la sangre**. Los mordiscos agarrado (`0x435338` solo) no sangran. |
| `0x43A3E0` | Al cargar el modelo del héroe crea su emisor `+0x70` (tipo 7) con el sistema del byte `+0x3F9` del nivel. |
| `0x451C79` | El avance de un actor por su animación: suma el giro de la raíz a sus ángulos (`+0x14..`), y gira el avance de la raíz con **los ángulos menos el giro absoluto de la raíz** (`+0xC0`, `0x417F47`): el rumbo con que empezó la animación, porque el sitio de la raíz va en ese marco. El héroe igual (`0x434802`). |
| `0x4285A0` | Avanza la animación del modelo y guarda lo que se movió la raíz (`+0xB4..`) y lo que giró (`+0xCC..`), y su giro absoluto (`+0xC0..`). |

El salto del perro (animación `0xB7`, comportamiento 0xE): avanza unos 68 cm, muerde en el instante 132 ms (momento 1, 120 cm) y luego da media vuelta. Al morder, la raíz va 14 cm a la izquierda y 7° girada a la izquierda: a un héroe quieto al que apuntaba de frente lo deja a unos 23°, fuera de los 20° del golpe. El original funciona como mucho a unos 60 fotogramas por segundo y decide en el mismo instante, así que también falla casi siempre: el salto es una pasada, y el daño de los perros viene sobre todo del agarre.

| `0x438920` (muerte) | Con el héroe tumbado (`+0x4D`, puesto al acabar la animación `0x8C`/`0x8D` del estado 0x10, que guarda en `+0x33C` el reloj del juego `+0x1E14`, `0x44D444`): pasados 5 s (`4999 <` reloj − `+0x33C`) o con el botón de usar (`0x10`), `0x44D344` con 1: partida perdida. El bucle del programa (`0x4798C9`, caso 1) deshace la partida (`0x44D1CF`), carga `\DOC\GAMEOVER` (`0x487038`), lo dibuja una vez y espera **7000 ms sin mirar teclas** (`0x4A44EF` con máscara 0), lo quita (`0x4870AD`) y va al título. Sin música ni fundido propios. El juego no vuelve a empezar el nivel. |
| `0x434409` (muerte) | Las animaciones de muerte de los dos héroes llevan el momento `0x65` con `0x67`: el sonido general 5 del nivel (`0x42F0F8` → la tabla `+0x34` del `DRAM`). Cada archivo trae el suyo: Carnby `0142_b` (un quejido de hombre), Aline `0242_a` (de mujer). No hay más sonido ni música al morir. |
| `0x43540E` (no es una reacción) | **Para la vibración del mando**: borra `+0x310` (fotogramas), `+0x314` (fuerza) y `+0x320` (el otro motor) del héroe, que `0x435444` pone y `0x435494` manda cada fotograma a los dos motores (`0x4A4829` sobre `0x5C4738`). La llaman `loadCamera` (cada cámara), `readHeroControls` al abrir el inventario (0x800), el mapa (0x40) y la pausa, y las funciones 23, 42, 63, 104, 111, 113 y 182 de los scripts. Hecho el 2026-12-08 (`stopPadRumble`). |
| `0x464227` (función 68) | Pone la luz del nivel N; si es el actual, `0x44BE2D` cambia el color de sus luces (`0x44FC8E`) y vuelve a cargar la cámara. Solo la usa el interruptor del nivel 126 de Aline (zona 3: niveles 125, 126 y 127). Lo hace ya el visor tras los scripts de cada fotograma (desde la función 35). |

## Las letras de las fuentes de los menús (2026-12-10)

| Dirección | Qué hace |
|---|---|
| `0x4A8870` | De un código de letra (un byte del texto) al número de letra de la fuente: tres tablas de 256 u16 seguidas (base, +0x200, +0x400), elegidas por un modo. El modo 2 lo usa la caja de textos (`0x43CC23`); el 1, las fuentes de más de 0x5B (91) letras (`0x4A52BF`, `0x4A506F`). En el ejecutable inglés y en el francés la tabla 1 quita los acentos; en el ruso las tres llevan Windows-1251 0xC0..0xFF a las letras 94..157 (las cirílicas). El motor no usa la dirección: busca la última tabla con 0x21..0x7E → 0..93. |

## Repaso de las clases de monstruo (2026-12-10)

Tablas de métodos (`+0x24` cerebro, `+0x28` herida, `+0x2C` colocación, `+0x30` mostrar/esconder (`0x4526FA`: `+0x27C`; antes de mostrar o esconder, `0x418FE6` deja el aspecto de su modelo como nuevo: visible, sin mezcla ni color plano, lo que hubiera dejado un efecto), `+0x34` impactos, `+0x38` efectos al morir, `+0x3C`/`+0x40` al aparecer/irse, `+0x44` preparar efectos, `+0x48` efectos de cada fotograma, `+0x60`/`+0x64`/`+0x68` animaciones de aparecer, irse y morir): Alan `0x4BD704`, Arracheur `0x4BD7C8`, Arachno `0x4BD834`, Howard `0x4BD978`, Howard láser `0x4BD9E4`, Hybride `0x4BDA50`, Obed `0x4BDD5C`, Ophtal `0x4BDDD8`, Phoco `0x4BDE44`, Photo `0x4BDEB0`, Ratlux `0x4BE00C`, perros `0x4BE078`, Triceraptor `0x4BE10C`.

| Dirección | Qué hace |
|---|---|
| `0x452504` | ¿Algún otro actor en el comportamiento N? (el Híbrido mira 0xE y 0x12 para apartarse) |
| `0x43F441` | Herida del Howard láser: **no resta vida**. |
| `0x4568F6` | Herida de Obed: en el comportamiento 2 con `+0x344` = 0 suma `+0x342` y pasa a 0xE; si no, suma `+0x340`. Con 11 o más, al acabar 0xE/0xD arranca el script 30001/30002. |
| `0x4414EE` | Herida del Híbrido: el lado por el producto de su frente y el del héroe (≤ 0, de frente: `+0x34E` = 1, comportamiento 0x14; si no, 0x15); sin vida muere al momento (animación 5 de frente, 0xD por detrás, `0x43F859`). |
| `0x46811C` | Herida del Triceraptor: la primera 7, la segunda le hace cargar (0xC); solo un disparo mientras carga quita vida (× 3) y lo aturde (0xD). Muere al acabar la herida. |
| `0x43AE2B`, `0x43D8C7`, `0x455FF7` | Muerte de Howard, Howard láser y Obed: **no esconden el cuerpo**. Las demás clases llaman a `+0x30(0)` al acabar la animación de morir; los perros (`0x4612AC`) solo el Tyndalos, al momento. |
| `0x42BA44`, `0x456759`, `0x459268`, `0x45E178` | Alan, Obed, Ophtal y Photosaure preparan la **luz al morir**: modelo 6 (Alan, Obed) o 5 del banco del nivel con la animación de propiedades `+0xAF` del registro si `+0xAE` ≠ 0; se muestra al morir (`0x42BB23`) en el hueso 1 y se esconde al acabar su animación (`0x42BBE1`). |
| `0x43C185`/`0x43C356`, `0x43F33B`/`0x43F51C` | Howard y Howard láser: dos sistemas de partículas (tipo 7, el `+0xAF` del registro) en su **hueso 10**, a (−4, 23, 13) y (4, 23, 13) girados con el hueso, soltando cada fotograma mientras se ve: los ojos rojos. |
| `0x441216`/`0x441381` | Híbrido: si el nivel tiene salpicaduras (marca 8), dos sistemas `+0x3F3` del nivel en sus dos primeros huesos que tocan el agua, cada `rand % (700 × n)` ms (como el Phocomele). |
| `0x43D903` | El punto del láser del Howard láser: (0, 100, 37). Lo alcanza a menos de 230 con el héroe en línea (producto > 0xDAC/4096). |
| `0x4673CE` | Cerebro del Triceraptor: solo va por el mapa de caminos; quieto en el punto más cercano al héroe y a menos de 100 cm de él, tras 1,5 s (`DAT_00508270`, compartido por todos) golpea. Para su sonido (`+0x260`, `+0x2B1`) al esperar, ir, recibir o aturdirse; aturdido (0xD) sin paredes, 5 s quieto (0xE) y se levanta. |
| `0x467F03`/`0x468004` | Rayo del Triceraptor: objeto de dibujo de **tipo 0xC** (`0x4224D4`, `0x428FA0`: desde `+0x0C`, hasta `+0x18`, ancho `+0x24` = 200, modelo `+0x28`) con el modelo de efectos 7, del hueso 0x13 + (0, 42, −17) girado con el hueso hasta el héroe + 100 de alto, mientras `+0x2B1`. |
| `0x429028` | Dibujo del tipo 0xC: el modelo con su z a lo largo del rayo (`0x429240`: x = rayo × (0, 0, −1), y = x × rayo), estirado en z por largo / ancho, en el punto de salida; escondido si largo × 4096 / ancho no está entre 1 y 32768. La lista de la escena `+0x630` solo se llena y vacía: nadie la recorre. |
| `0x416CC0` → `0x421C0B` | Los **modelos de efectos** (tipo 2 pedido por número: luces al morir, el rayo) no son el modelo N del banco: el banco tiene en `+0x0C` una tabla de `+0x08` huecos (64) de 4 bytes con el número del modelo de cada uno (−1 ninguno). Los actores (`0x416A87(2)` → `0x421B4E`) sí usan el número directo. El banco elegido es `DAT_00505708` (`0x41672F`, 0 = el del nivel). |
| `0x4539ED` | Hace el camino por el mapa de caminos y responde 1 si el actor no estaba ya en el punto de la meta; con 0, `0x453A6F(1)` va derecho al punto. |
| `0x44C5D2` | `+0xFC` del nivel (el Híbrido no salpica con ella puesta). |

Clases de monstruo en cada nivel (archivos de Carnby; el 60 de Aline): 0 Photosaure 1, 14, 17, 23, 53, 70, 80, 85, 90, 114; 1 Howard láser 60; 2 Arracheur 41, 44, 81, 88, 92, 96, 108, 109; 3 arañas 9, 25, 68, 129; 4 Ophtal 3, 8, 10, 11, 51, 59, 71, 72, 87, 140, 141, 145; 5 Phoco 28, 42, 58, 82; 6 Tyndalos 49, 54, 79, 83, 93, 97, 101, 115, 124, 137; 7 Howard 46, 49, 143; 8 Ratlux 41, 46, 57, 99, 145; 9 Alan 100, 104; 11 Rottweiler 131; 13 Triceraptor 6; 14 Rottweiler zombi 33; 15 Hybride_2 5, 31, 52, 125, 127, 144. Las clases 10 (Hybride) y 12 (Obed) no salen en ningún nivel.
