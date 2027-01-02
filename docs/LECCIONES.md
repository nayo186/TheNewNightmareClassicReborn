# Lecciones para otros proyectos

Lo aprendido al rehacer el motor de *Alone in the Dark: The New Nightmare* que puede servir para otros juegos: qué técnica funcionó, cuál no y por qué. Los detalles de este juego están en `FORMATOS.md` y `ALONE4_EXE.md`; aquí va lo que se puede llevar a otro proyecto.

## Cómo investigar el ejecutable

- **Funciona: Ghidra sin ventana con scripts propios** (`tools/ghidra/`). Hay dos búsquedas que resuelven casi todo:
  - **por texto o dirección** (`DecompileByString.java`): las funciones que usan un mensaje del juego ("Loading VIEW_VRAM") o una dirección concreta;
  - **por patrón de código** (`DecompileByCode.java`): decompila todo el ejecutable (unos minutos) y se queda con las funciones cuyo C contiene un patrón.

  Sirve para encontrar quién lee un campo de una estructura, aunque la función no tenga ningún texto.
- **Funciona: buscar por el desplazamiento del campo, no por el valor.** La velocidad de las animaciones no apareció buscando "un float en +0 de una animación de 0x30 bytes". Apareció al ver que el reproductor guarda la animación actual en `+0x124` y buscar `float **` junto a `0x124`. Primero hay que saber **dónde guarda el juego el puntero** y luego buscar quién lo lee.
- **No funciona: escribir los patrones tal cual.** El `.bat` de Ghidra (`analyzeHeadless.bat`) parte los argumentos en espacios, paréntesis, comas, punto y coma, `|` y `%`. Hay que escribir `\x20`, `\x28`, `\x29` y `\x2b`, y usar `.*` en lugar de `[^;]` o `{0,60}`. El error ("Unclosed character class", "Unclosed counted closure") no dice que la culpa es del `.bat`.
- **Funciona: mirar primero los datos con un script y confirmar después en el código.** Volcar la cabecera de varias animaciones conocidas (quieto, andar, correr) y compararlas enseñó en segundos que el float de `+0` era 0 / 4,44 / 11,94: la velocidad. Ghidra lo confirmó después. Al revés (leer el código sin una idea previa) cuesta mucho más.
- **Funciona: leer las constantes del ejecutable.** Un lector mínimo de PE (cabecera, secciones, dirección → posición en el archivo) da el valor de cada `DAT_...`. `0.030003` = 1/33,33 reveló que las velocidades van en "por fotograma de 30 por segundo", y `6.2831855 / 360` que los ángulos se dan en grados.
- **Funciona: nombres en un archivo de texto** (`functionNames.txt`) que un script aplica al proyecto de Ghidra. Es reproducible, se puede revisar en Git y sobrevive a rehacer el proyecto de Ghidra. Conviene una copia del proyecto antes de la primera escritura.
- **Funciona: abrir el juego original** cuando el código no basta para decidir algo (qué botón es cuál, cómo se ve una luz). Siempre sobre una copia de los datos, nunca sobre la instalación.

- **Funciona: buscar estructuras por la forma de sus punteros.** Los bloques con lista de punteros (como `DRAM`) dicen dónde hay un puntero. Una estructura con punteros en +0x20, +0x24, +0x2C y +0x34 se encuentra recorriendo el bloque, aunque no se sepa dónde empieza. Sirvió para encontrar el mapa de choques: se reconoció porque su caja dividida entre 16 daba justo el tamaño de casilla guardado al lado.
- **Pero no te quedes con el "se parece".** Para leerlo en el motor hay que saber de dónde lo saca el juego. Buscar quién usa el bloque (`nivel + 0x28`) junto con el objeto de destino (`+0x5C`) llevó a la función que lee la **cabecera fija** del `DRAM` (`+0x3E4` el mapa, `+0x3B4` las entradas al nivel...). Los 33 archivos donde la casilla estaba vacía eran de una versión vieja que el juego rechaza: sin la función, se habría pensado que el formato varía.

- **Funciona: buscar quién apunta a una función, no solo quién la llama.** Los métodos de objetos y las funciones de los scripts se usan a través de tablas de punteros, y la búsqueda en el código decompilado no los encuentra. `ReferencesTo.java` lista también los datos que apuntan a una dirección y qué función usa esa tabla. Así se encontró el detector de disparadores del personaje, y desde él el mapa de disparadores.
- **Si una orden del juego tiene la forma "función(intérprete)" y lee sus argumentos de una pila, hay un lenguaje de scripts.** Encontrar su bucle (la función más larga entre sus vecinas, con un `switch` por byte) y su tabla de funciones da la llave de toda la lógica de los niveles. Con dos instrucciones entendidas ("meter número" y "llamar a la función k") ya se pueden buscar en los datos sus usos, como `04 N 12 03 00` = "pon la cámara N".
- **No adivines qué decide algo: busca dónde se pide.** El cambio de cámara se pensaba "por zonas de cada cámara". Siguiendo quién llama a `loadCamera` → quién pide la cámara → quién usa esas funciones, salió que lo hacen scripts lanzados al cruzar paredes invisibles.

## Animaciones (transiciones)

- **Los cambios suaves entre animaciones suelen venir en los datos, no en el código.** Aquí cada animación trae su lista de transiciones: duración, velocidad mientras dura y "ventanas" (en qué momentos se permite el cambio y en qué momento empieza la nueva). Copiarlas da exactamente el ritmo del juego, mejor que una mezcla fija igual para todo.
- **Mezcla los valores de los huesos (posición, ángulos, escala), no las matrices.** Por eso conviene separar "qué dice la animación de cada hueso" de "montar el esqueleto": así se pueden mezclar dos poses, y los ángulos por el camino corto.
- **Lee el orden de los campos en el código antes de interpretar los bytes.** La primera lectura de la tabla de transiciones salió llena de basura por suponer el orden; el código decía +4 duración, +6 ventanas, +8 destino, +0xC lista.

## Archivos que sobran

- **Que un archivo esté en los datos no quiere decir que el juego lo use.** Había dos manos derechas vacías (`righthand` y `righthd`); se eligió la que no era, y se veía rara. Buscar en el ejecutable los textos de las rutas (`\weapon\%s\righthd`) dijo cuál carga el juego, y que la otra no aparece en ningún sitio. Antes de elegir entre archivos parecidos, mira qué rutas construye el ejecutable.

## Objetos del nivel

- **Lee primero la función del ejecutable que crea el objeto a partir del registro**: dice qué campo es cada cosa y, sobre todo, qué marca activa cada parte (modelo, sombra, piezas). Al volcar los registros a ojo se leyeron las marcas dos bytes antes de su sitio, y parecía que casi ningún objeto tenía modelo.
- **Para saber qué cámara ve cada objeto, proyecta su posición con cada cámara** en un script, en vez de recorrer las cámaras a mano: así se eligen bien las capturas de prueba.
- **Un solo modelo para todo** (personaje, manos, objetos), con cada pieza llevando su giro, su posición y dónde empiezan sus texturas: añadir objetos no obliga a tocar el dibujo.

- **Si los scripts dejan órdenes en una cola en vez de cambiar el objeto, mira qué hace cada orden según el estado** (`FUN_0045126c`): con eso se pueden atender al momento mientras no existan los cerebros, terminando de golpe los pasos que el objeto haría solo (aparecer, morir), sin que los scripts que esperan esos estados se queden colgados.
- **Una tecla de depuración que muestre todo lo que está oculto al empezar** (J en el visor) ahorra tener que jugar hasta el momento en que un script lo haga aparecer.

- **Los archivos de texto del juego pueden estar cifrados**: `NpcCarac.csv` parecía basura. Buscar su nombre en el ejecutable (en mayúsculas: `\NPCCARAC.CSV`) llevó a la función que lo carga, y la primera función que esta llama con los datos y el tamaño era el descifrado (5 líneas).
- **Para un sistema grande (más de 30 estados por clase), empieza por la clase base**: suele ser corta y da el esqueleto común (esperar, perseguir, atacar, morir). Con eso todas las clases ya funcionan, y luego se afina cada una.
- **Reutiliza el cuerpo del personaje para los actores**: separar de su cerebro la parte que reproduce la animación y mueve el cuerpo (`moveBody`) dio a los monstruos transiciones, movimiento por animación y choques con las paredes sin escribirlo dos veces.

- **Los comentarios de los diseñadores dentro de las tablas valen oro**: `NpcCarac.csv` dice en una celda "2 tiros de escopeta (10 de revólver)" para un monstruo de 10 de vida; con eso se comprobó que el daño de `cweap.csv` es por tiro y no por bala.

- **Los golpes no se calculan por distancia en el cerebro: van marcados en la animación** (eventos con momento, código y valor). Leerlos permitió que cada ataque golpee en su instante y con su alcance, sin inventar tiempos.
- **Antes de suponer que todas las clases usan las mismas animaciones, vuelca los eventos de las animaciones de cada modelo**: el ataque "3" de la clase base no golpeaba a nadie en el HYBRIDE; el volcado enseñó en qué identificador estaba el golpe de cada monstruo.

## Sonido

- **Si una tabla del juego está dentro del ejecutable, encuéntrala por su contenido y léela del ejecutable del jugador**: sus direcciones cambian entre versiones (inglés y español) y no se puede copiar al código (son datos del juego). Un texto único de la tabla (`a_action`, `book\docplate.`) y los punteros a él la sitúan en cualquier versión.
- **Un juego con Miles Sound System puede usar el sintetizador para los efectos**: el sonido se pide como cambio de programa y nota en un canal. Entender eso (nota 60 = altura original, volumen izquierdo y derecho) basta para tocar las muestras con un mezclador sencillo, sin emular el sintetizador.
- **Para probar el sonido sin oírlo, graba la salida de Windows** (*loopback*: `pip install soundcard`, una grabación por dispositivo a la vez) y mira los picos: dice si suena y por qué dispositivo. Así se vio que todo salía por la tele HDMI, que era la salida por defecto.
- **Deja elegir la salida de sonido y recuérdala**: la salida por defecto del sistema no siempre es la que el jugador escucha.
- **Antes de suponer que un juego usa el sintetizador de su biblioteca de sonido, mira qué funciones importa**: este importa de Miles solo las de muestras sueltas, así que su música va con un sintetizador propio y hay que estudiar su formato de instrumentos.
- **SDL3 ya lee los `.wav` en IMA ADPCM** y convierte el formato (`SDL_LoadWAV`, `SDL_ConvertAudioSamples`): no hace falta escribir el decodificador.

## Controles

- **Lee los controles del juego desde el principio**: el juego tiene su menú de controles y guarda la elección del jugador (`keys.bin`). Pero si sus teclas son las de su época, repartidas por el teclado (aquí S linterna, A correr), conviene dar por defecto unas actuales (W A S D, Mayús correr, E usar, clic derecho apuntar) y dejar las del juego como opción.
- **Dos teclas por acción** (W o ↑, E o Espacio, Tab o I): quien viene del juego original y quien viene de juegos actuales encuentran la suya sin configurar nada. Los botones del ratón, como un código más por encima de los del teclado.
- **Las herramientas de prueba solo en la compilación de desarrollo** (opción de CMake, aquí `NEWNIGHTMARE_DEV_TOOLS`, como `CLASSIC_REBORN_DEV_TOOLS` en Alone): cambiar de cámara, de nivel, de arma o de mano no debe estar al alcance del jugador. Las teclas de depuración, en las que el juego no use (F2, F3, F4, Re Pág...).
- **Guarda las teclas como las guarda el juego** (aquí códigos DirectInput) y traduce en la capa de la ventana: así el archivo del jugador vale tal cual.

## Textos e idiomas

- **Un valor de la cabecera puede ser un puntero a la estructura, no la estructura.** Los textos del nivel salían vacíos por leer la lista directamente en `+0x374`; ahí hay un puntero a ella. En los bloques con lista de punteros se ve rápido: si esa casilla está en la lista de punteros, es un puntero.
- **En las fuentes de mapa de bits, mira si las letras están por su código o empezando por el espacio.** Aquí cada letra está en el lugar de su código ASCII y las dos primeras filas van vacías; al suponer que empezaban por el espacio, todo salía corrido dos filas ("$0" en vez de "Do").
- **Un cambio de idioma de GOG cambia archivos que parecían comunes.** Comparar las dos instalaciones archivo a archivo dijo exactamente qué depende del idioma (voces, vídeos, ejecutable) y qué no (niveles, fuente, `locale`), y que la versión inglesa ni siquiera usa el archivo de textos de la española.
- **Los textos que hay en los datos de un nivel pueden no ser los que se ven.** Aquí los niveles traen textos en inglés de partida, y los de verdad salen de un archivo de idioma aparte (`Provider\locale`), unidos por una tabla del ejecutable. Buscar la frase traducida en todos los archivos no sirvió (estaba en UTF-16); seguir el código de "dame el texto k" sí.
- **Apunta desde el principio lo que dependa del idioma** (direcciones del ejecutable, número de textos, juego de letras, fuente), aunque solo se tenga una versión: cuando llegue otra, se sabrá qué comparar.

## La máquina de scripts

- **Hazla entera desde el principio, con las funciones del juego vacías.** Las instrucciones son pocas (unas 70) y salen de un solo `switch`; las funciones del juego son muchas (203). Con la máquina completa y solo las funciones necesarias hechas, los scripts de verdad (con condiciones, como el de entrada del nivel 144) ya funcionan, y las funciones que faltan se van haciendo según los scripts las piden (el visor cuenta cuántas).
- **Mira cómo devuelven sus resultados las funciones antes de saltarte ninguna.** Aquí el script deja un hueco para el resultado y quita los argumentos él mismo; por eso saltarse una función no descoloca la pila. Si las funciones metieran el resultado en la pila, saltarlas lo rompería todo.
- **Un desensamblador en Python** (`listScripts.py`) es la mejor forma de comprobar la máquina y de decidir qué función hacer después: muestra qué llama cada script y cuántas veces.
- **Ojo con el relleno de las estructuras:** un i16 seguido de un puntero suele llevar 2 bytes de relleno en medio. Al leerlo en Python, `struct` con `<` no rellena (`<hxxII`, no `<hII`): el desensamblador se equivocó así la primera vez.

- **Para un lenguaje con cientos de funciones, decompílalas todas de una vez y resúmelas con un script** (argumentos que leen, dónde escriben el resultado, a qué llaman). Con eso se ven las familias (sonido, textos, objetos) sin leer 4000 líneas, y se elige qué hacer por cuánto se usa cada una en los datos.
- **Si las funciones devuelven punteros a objetos del juego, usa fichas** (un tipo y un número) en su lugar: los scripts solo las pasan de una función a otra, y así cada función sabe a qué objeto se refiere sin que exista la memoria del juego original.
- **Mide las esperas con el tiempo real, no con fotogramas**: el juego contaba fotogramas de 60 por segundo; en una pantalla de 144 Hz las esperas durarían menos de la mitad.

## Coordenadas y choques

- **Para decidir entre dos conversiones posibles, cruza dos fuentes de datos independientes.** Las cámaras admitían dos orientaciones (una de ellas en espejo) y las dos dejaban el suelo horizontal. El mapa de choques, que está en coordenadas del mundo, lo decidió: con la buena, las paredes de las mallas de las cámaras caen sobre las del mapa, y con la otra se salen del nivel.
  - **Ojo con lo que no distingue:** al contar también el suelo, las dos empataban, porque un suelo plano es igual en el espejo. Hay que medir solo lo que cambia entre las dos (las paredes).
- **Un plano visto desde arriba** (mapa en rojo y verde, mallas de las cámaras en azul, cámaras y entrada) aclara en un vistazo lo que los números solo insinúan. Se guarda como herramienta (`drawCollisionMap.py`) porque servirá en cada nivel.
- **Para comprobar los choques, dibuja el recorrido.** Desde la cámara del juego no se distingue "resbala por la pared" de "la atraviesa". Apuntar la posición en cada fotograma (algo temporal, que luego se quita) y dibujar el recorrido sobre el plano lo dejó claro: va pegado a la pared a la distancia del radio.
- **El personaje en coordenadas del mundo, no de la cámara.** Así entra donde lo pone el juego y sigue en su sitio al cambiar de cámara; cada cámara solo decide desde dónde se mira.

## Fondos prerenderizados

- **Colores cambiados** (rojo por azul): la paleta estaba en BGRA. Antes de buscar errores raros, prueba los órdenes de canal.
- **Los "polígonos" de la malla de escena eran tiras de triángulos, no polígonos convexos.** Cortarlos en abanico daba triángulos sueltos. Para distinguirlo hay una prueba objetiva: en una tira bien leída casi todos los triángulos quedan del mismo lado (451 de 451), y en abanico solo 15.
- **Primer plano (lo que tapa al personaje):** el juego lo marca con un bit de la paleta (0x80), y además hay una malla 3D para la profundidad.
  - **No funcionó** tomar el color de las piezas del atlas con filtrado bilineal: al ampliar, cada pieza se mezcla con su vecina y se ven cortes cuadrados.
  - **Funcionó** sacar el color de la imagen completa en el mismo punto de la pantalla, y del atlas solo la máscara, sin filtrar.
- **El suelo:** la malla de la escena está incompleta (solo lo que tapa), así que un rayo contra la malla falla a menudo. Funciona un **plano de suelo** cuya altura es la moda (ponderada por área) de los triángulos horizontales.
- **Luz con dos imágenes** (a oscuras e iluminada): cambiar una por otra donde alumbra la linterna oscurecía algunas escenas. Allí la imagen "a oscuras" tiene luz propia (luna) que la iluminada no tiene. Tomar el más claro de los dos evita el problema hasta tener la fórmula real.

## Modelos y animaciones

- **No adivinar cómo se forman los triángulos.** Se probaron lista y tira única, y las dos fallaron. Lo que funcionó fue buscar la llamada de dibujo: `glDrawElements` con el modo 0x1405 y la función que corta tiras por material. La tabla que parecía de "posiciones" era la de tiras.
- **Orden de los giros y de las matrices:** el juego gira sobre z, luego y, luego x, con matrices para puntos en fila (hijo × padre). Con otro orden las posturas salen casi bien, pero no del todo: hay que copiar el orden del código.
- **Movimiento desde la raíz:**
  - las animaciones de andar y correr se quedan **en el sitio**, y la velocidad va en la cabecera de la animación (con una marca);
  - las que no la tienen (la media vuelta) mueven el **hueso 0**, y ese movimiento se aplica al personaje, no a la pose.

  **Fallo nuestro:** usar las pistas del hueso 0 en la pose hacía que el cuerpo se deslizara dentro del modelo y que el giro se contara dos veces. El juego se salta el hueso 0 al armar la pose (`if (bone != 0)`): busca esa condición en el bucle de pistas.
- **Animaciones que mezclan varias poses** (apuntar arriba, abajo, a los lados): sin los pesos, los brazos salen en cruz. El juego los pone a 0,25 cada uno al crear el modelo (apuntar al frente).
- **Las animaciones se piden por varios pasos:** acción del cerebro → tabla del arma en la mano → identificador → tabla del banco → animación. Si una tabla "no tiene sentido" (filas vacías justo donde se esperaban datos), lo normal es que falte un paso intermedio, en este caso el arma.
- **El cerebro del personaje** es una máquina de estados con botones en bits. Copiar sus estados y transiciones tal cual, con sus números, hace fácil compararlo con el original. Los detalles de los controles (media vuelta con dos toques de atrás en 300 ms, atrás que solo anda tras mantenerlo) están en la función que lee el mando, no en el cerebro.

## Shaders

- **`point` es palabra reservada en HLSL** (geometría): un parámetro con ese nombre en un `.sh` común rompe al compilar para Direct3D con un error poco claro ("')' : Expected" en una línea que no es la del archivo). Usar otros nombres (`at`).
- **Luz sobre un fondo prerenderizado:** si el juego trae una malla de la escena alineada con el fondo, basta con dibujar esa malla entera encima del fondo, tomar el color del fondo en el mismo píxel de la ventana (oscuro o iluminado) y mezclar según la luz calculada en el punto 3D de la malla. Con una vista aparte (su propia profundidad) gana siempre lo más cercano, y los modelos se dibujan después en otra vista que borra la profundidad.

- **Pintar en colores lo que calcula un shader** (rojo la fuerza de la luz, verde y azul la profundidad delante o detrás del foco) encuentra en una captura lo que no se ve mirando la imagen final: aquí, que el haz estaba bien calculado pero apuntaba mal.
- **Al restaurar un shader copiándolo, la copia conserva su fecha** y la compilación no lo vuelve a generar: hay que tocar la fecha del archivo o el programa sigue con el shader de prueba.
- **Antes de ajustar a ojo lo claro u oscuro de un personaje, buscar todas las luces que lo alumbran:** seguir quién llama a la función que crea luces (con el tipo de luz como argumento) dio aquí las luces propias de cada nivel y una luz pequeña que el héroe lleva encima con la linterna. Una luz que parecía la principal (la de la escena de la cámara) era solo para las sombras: quitándola sin poner las otras, el personaje salía negro.
- **Los juegos de la época alumbran por hueso, no por vértice:** la distancia y la dirección a una luz se toman desde el hueso y valen para todo lo que mueve. Hacerlo por vértice da manchas de luz distintas a las del original.
- **Antes de dar algo por hecho, repasar el vídeo entero**, no solo la parte del fallo pedido: en un mismo vídeo había relámpagos, un grito cortado, un menú de pausa y un guardado distintos.
- **Un efecto que "no pasa nunca" puede depender de otro sistema**: el relámpago lo dispara la música (un aviso escrito en la secuencia del trueno), no un temporizador. Buscar quién arranca el script que lo hace.
- **Un sonido que se corta al cambiar de sala** puede ser una diferencia de tiempos: el original lo suelta tras sus segundos de carga; con una carga instantánea hay que dejarlo terminar.
- **Textos que no aparecen en ningún archivo** ("ENTER to accept"): buscar archivos de texto sueltos del juego (aquí `Provider\*.txt`, elegidos por una suma de los textos originales).
- **Para probar con teclas simuladas**, traer la ventana al frente con el truco de Alt; si una tecla no llega nunca, puede tenerla reservada otro programa (los grabadores usan F5).
- **Un "comportamiento genérico" puede esconder una clase por tipo**: si los enemigos se crean con una fábrica según su tipo, mirar la tabla de métodos de cada clase; aquí todas tenían su propio cerebro y el genérico solo valía para tipos que el juego no usa.
- **Comparar tablas de métodos entre clases** (qué entradas cambian respecto a la base) dice enseguida qué hay que leer de cada una.
- **Analizar el sonido de una grabación sin oírlo**: convertir las muestras del juego y la grabación a la misma frecuencia y comparar sus espectros a lo largo del tiempo (correlación normalizada) dice qué sonido suena y en qué segundo; así se vio que el latido del inventario suena al abrirlo y cada 2,6 s.
- **Medir velocidades en la grabación del original** (cuántos fotogramas dura un destello, cada cuánto vuelve un barrido) antes de suponer 30 o 60 por segundo: aquí cada pantalla iba a su ritmo.
- **Una línea del juego no es un rectángulo de un píxel del 640 × 480**: dibujada con `GL_LINES` mide un píxel de la pantalla, y a alta resolución deja huecos que forman parte del aspecto.
- **Contar antes de arreglar**: un recuento de qué piezas (funciones, órdenes) usa el juego entero y cuáles faltan dice cuánto queda y evita ir descubriendo los fallos sitio por sitio con cada prueba del jugador.
- **Fiarse de la tabla del ejecutable, no del número que "parece"**: una orden asignada por su efecto en una escena era en realidad la de al lado; leer la tabla de funciones por su índice lo aclara.
- **Un archivo incluido por los shaders no se vigila solo**: con bgfx y CMake, cambiar un `.sh` incluido no recompila los `.sc` que lo usan. Arreglado declarando la dependencia: `add_custom_command(OUTPUT <cabecera del shader> APPEND DEPENDS <los .sh>)` para cada salida de `bgfx_compile_shaders`. Sin eso, un cambio en el `.sh` parece no hacer nada y se pierde tiempo buscando el fallo donde no está.
- **Lo que parece una función suelta puede ser otro motor**: las pantallas de puzle son bloques `DRAM` con sus propios scripts; conviene verlo antes de prometerlas como "una función más".
- **Guardar una partida es guardar también lo que suena**: si la música (y lo que ella dispara) la ponen scripts de entrada o temporizadores, al cargar no vuelve sola; hay que guardar qué secuencia suena en cada canal y ponerla otra vez.
- **Antes de subir el brillo "a ojo", mirar cómo mezcla el original textura y luz** (aquí OpenGL con `GL_MODULATE`, sin multiplicar por dos): una luz de `0x80` es media luz de verdad.
- **Una escena no está bien porque arranque:** compararla entera con un vídeo del original (una imagen por segundo de las dos, en hojas de contacto, y el volumen del sonido segundo a segundo) encuentra lo que una captura suelta no: posturas de partida, tomas que faltan, una escena que no acaba.
- **Un número de animación pedido por un script puede ser un identificador, no una posición:** si un script pide una animación que el modelo no tiene (la 11 de un modelo de 11), es la pista de que pasa por una tabla.
- **Para probar un suceso de un sitio concreto, una opción de arranque que ponga al personaje en un punto del mundo** (y calcular un punto dentro de la zona proyectando sobre sus planos) ahorra llegar andando; capturar desde que se abre la ventana, porque el suceso puede ocurrir en el primer fotograma.
- **Las luces de un juego antiguo suelen ir atadas a un hueso:** antes de inventar hacia dónde apunta una linterna, buscar quién coloca la luz cada fotograma; aquí copia la posición y el giro de la mano.

- **Comprobar un formato por su tamaño exacto:** al leer `DR2D` con alineado a 32, el final de la última imagen cae justo en el tamaño del trozo. Si hubiera un byte de más o de menos, el alineado estaría mal.
- **Colores raros pero formas bien = formato de píxel equivocado:** fondo rojo oscuro donde debería haber negro opaco delataba 1-5-5-5 (bit de opacidad arriba) leído como 5-6-5.
- **El orden de las letras de una fuente** se puede sacar mirando su imagen: aquí siguen los códigos Latin-1 saltando los que no dibujan, y contar (170 = 161 comunes + los propios) confirma la lista.
- **Para saber dónde empieza la partida**, si el código no lo dice a la primera: buscar en los datos la entrada que no viene de ningún nivel y mirar su fondo (el tejado con las cuerdas del paracaídas de Aline).

- **No arrancar el juego original para mirarlo** si va a pantalla completa: cambia la resolución de todo el escritorio, no la devuelve al matarlo y la captura de su ventana sale negra. Si pasa, `ChangeDisplaySettings(NULL, 0)` devuelve el modo guardado de Windows.
- **Un menú que se elige al pasar el ratón** debe contar solo el ratón que se mueve desde que se muestra: si no, el puntero que ya estaba encima de "Salir" lo elige solo y la primera tecla de confirmar cierra el programa.

- **Antes de inventar una lista de nombres, buscar el texto que ya los dice:** los objetos no traen su nombre aparte, pero sí el mensaje "You take a Small Steel Key.", de donde sale.
- **Una herramienta que lista solo parte de los scripts engaña:** buscar quién llama a una función en los scripts del nivel, la entrada y las paredes no la encontraba; estaba en los scripts de las zonas de acción. Listar todos los sitios donde hay scripts.
- **Un atajo de prueba con variable de entorno** (dar objetos al empezar) permite probar una pantalla sin recorrer el nivel; se quita antes del commit.

- **El ratón "se mueve" solo al abrir la ventana:** SDL no sabe dónde está el puntero hasta su primer evento, y cuando se entera parece un movimiento. Para saber si el jugador lo movió de verdad, comparar la posición en el escritorio (`SDL_GetGlobalMouseState`, se sabe siempre) con un margen de unos píxeles, y que cualquier tecla le quite el control al ratón.
- **Probar con el usuario delante:** su ratón quieto encima de la ventana cambia lo que se elige en las pruebas automáticas; mirar dónde está el puntero (`Cursor.Position`) cuando una prueba de menú da resultados raros.
- **Una partida guardada en texto "clave valor"** se lee a ojo, se puede comparar entre versiones y una versión nueva puede saltar las claves que no conoce.

- **En fondos prerenderizados con malla, los objetos del primer plano son "cartones":** piezas planas mucho mayores que el objeto, recortadas por una máscara. Todo lo que se haga con esa malla (luz, profundidad, colisión con la vista) tiene que respetar la máscara o aparecen polígonos donde no hay nada.
- **Las fichas de un menú pueden ser un solo texto con saltos de línea:** buscar el texto por su comienzo y partirlo, en vez de esperar una línea por texto.

- **Para saber cómo se mueve una pantalla, leer las funciones virtuales de sus objetos:** la tabla de métodos de la clase del texto (`0x4BE4BC`) dijo de golpe la animación (entra deslizándose, se oscurece su mitad, letra a letra con un clic); mirando solo qué carga la pantalla no se ve.
- **Los bancos de sonido de los menús dicen qué suena** (`menu\select2.`: `5201_d`, `intro\bip`, `intro\aitd4`, `5204_a`) y las llamadas `FUN_00471870(página, N)` dicen cuándo.

- **Los textos que pasan los scripts pueden traer caracteres de control** (un salto de línea delante de `\doc\101_51_A`): limpiar antes de usarlos como nombre de archivo. Un registro de una línea con el nombre entre corchetes lo descubrió.
- **Arrancar a mano el script de una zona** (con un atajo temporal) prueba una función de los scripts sin llevar al personaje hasta allí.

- **Lo que Ghidra no enseña está en el ensamblador:** las cuentas en coma flotante (x87) desaparecen en el C de Ghidra; con `capstone` en Python se leen las instrucciones alrededor de `__ftol` y sale la fórmula exacta (velocidad = 44100 × frecuencia × 100 / raíz).
- **Un valor que no cuadra puede ser de otro tamaño:** `DAT_004cdc00` parecía 3277000, pero el código lo lee como i16 (`movsx word`): 200, la frecuencia del temporizador.
- **Antes de inventar un sintetizador, mirar de dónde saca el juego las muestras:** los "instrumentos dentro del archivo" no se usaban; las notas tocan muestras de `Sound2` por nombre desde tablas del ejecutable.
- **Los textos de una máquina de scripts pueden llevar su longitud delante:** el "salto de línea" de un nombre era el byte de longitud (13). Leer el formato de la máquina antes de limpiar caracteres raros.
- **Comprobar qué hace el juego aunque parezca un error:** toca cada nota una octava más baja (resta 12) y no lo compensa; así está hecha su música, y así se copia.

- **Una textura que sale como ruido de colores suele estar comprimida:** mirar las marcas de su cabecera frente a las de las demás y seguir en el ejecutable qué hace el juego con esa marca (aquí, el VQ de Dreamcast: libro de bloques 2×2 + índices).
- **Un susto o una escena puede depender de una condición** (aquí, la luz del nivel encendida): leer el principio del script antes de concluir que algo no funciona.

## Probar sin estar delante

- **Un registro temporal a un archivo** (activado con una variable de entorno, quitado antes del commit) dice lo que las capturas no: en qué comportamiento está cada monstruo, dónde y si la luz le da. Con él se vio en segundos que el PHOTOSAURE del nivel 1 se atasca contra una pared y que en el nivel 14 hace todo el ciclo.
- **Elegir el nivel de prueba con los datos:** una lista de qué niveles tienen ese monstruo y a qué distancia de la entrada evita probar donde no se ve nada.

- **Abrir directamente donde interesa** (`--level N --camera N`): si no, las teclas enviadas desde fuera acaban en el nivel 1.
- **Capturas solo de la ventana** (`PrintWindow`), nunca de la pantalla entera.
- **Teclas mantenidas:** `SendKeys` solo pulsa y suelta; para andar hace falta `keybd_event` con la tecla abajo durante un tiempo. Las flechas y Re Pág/Av Pág necesitan la marca de tecla extendida.
- **Ratón:** moverlo en pasos pequeños, no de golpe, para que el programa vea el recorrido.

## Organización

- **`.gitignore` con `ghidra/` también ignora `tools/ghidra/`.** Los scripts no entraron en Git durante días. Hay que usar `/ghidra/` (solo la raíz) y comprobarlo con `git check-ignore`.
- **Al generar scripts desde la consola, las barras invertidas pueden perderse** (`\r`, `\f` dentro de rutas de Windows se convierten en caracteres de control). Es mejor escribir los scripts en un archivo y buscar caracteres de control en lo que cambian.
- **Una rama por tarea, encadenadas.** Si se trabaja muchas horas sin probar, cada rama sale de la anterior; la última lo contiene todo y basta con probar esa.

## Vídeos

- **Bink 1 se lee con FFmpeg** (decodificador `binkvideo` y `binkaudio_rdft`/`dct`): no hace falta la `binkw32.dll` del juego, que además es de 32 bits y no se puede cargar desde un programa de 64. Basta la compilación LGPL en DLL (avcodec, avformat, avutil, swresample, swscale); sus cabeceras dan avisos con `/W4`, que se callan solo alrededor de los `#include` con `#pragma warning(push, 0)`.
- **Sincronizar sin hilos:** cada fotograma se decodifica por delante lo justo (dos imágenes en cola); el sonido se manda a su propio flujo de SDL según sale y la imagen se elige por su marca de tiempo frente al reloj desde que empezó. Para vídeos cortos y a 30 imágenes por segundo no se nota desfase.
- **El orden de los vídeos y dónde empieza la partida están en el bucle principal del ejecutable**, no en los datos: deducirlo de los datos llevó a empezar en el nivel equivocado.

## Escenas y voces

- **Mirar qué órdenes usan de verdad los archivos** antes de hacer un intérprete entero: el motor de escenas tiene 54 órdenes, pero las radios solo usan 16; un lector en Python que cuenta las órdenes de todos los archivos dijo cuáles hacer primero.
- **Las órdenes que "esperan" algo hay que comprobarlas por su objetivo**, no por el estado general: al pedir una animación, la anterior puede seguir hasta una ventana de su transición; si se da por acabada la pedida porque la anterior dio la vuelta, la escena se salta animaciones.
- **CRI ADX se decodifica en pocas líneas** (tramas de 18 bytes, predicción con dos muestras y coeficientes de la frecuencia de corte). Para comprobarlo sin oírlo: la fuerza por décimas de segundo sube y baja con pausas, sin saturar, y cruza el cero pocas veces (voz, no ruido).
- **Texturas con nombre**: cuando los píxeles salen con rayas o ruido, probar todas las combinaciones (orden Z o lineal, 5-6-5, 1-5-5-5, 4-4-4-4) en una sola imagen de muestra; aquí además el lugar de los píxeles estaba desplazado 16 bytes (el bloque de datos empezaba en otro sitio).
- **Al añadir animaciones nuevas, revisar sus eventos y quién los trata en el ejecutable.** Las órdenes de una escena no lo dicen todo: la radio aparece en la mano por un evento de la propia animación (0x66 en `0x434409`), y se pasó por alto por mirar solo las órdenes.
- **Varias texturas en una imagen se pisan al suavizar**: el borde de una toma una fila de la vecina (salía una raya finísima bajo el resplandor). Dejar un margen negro entre ellas.
- **Luz que se corta en bordes duros sobre una escena de planos**: calcularla en una imagen aparte y difuminarla antes de usarla da una caída suave parecida a la luz por vértices de los juegos de la época, sin tocar la geometría.
- **Al probar con un punto colocado a mano, comprobar dónde ha caído el personaje**: elegir el suelo bajo un punto de la imagen puede dejarlo detrás del primer plano y parecer un fallo de dibujo.

## Menús

- **Comparar con un vídeo del original a 10 fotogramas por segundo** recortando solo la zona del menú: así se ve cómo se mueve (aquí, filas que se deslizan en unas décimas de segundo) lo que a ojo parece un simple cambio.
- **Los números de un rectángulo no dicen cómo se mezcla**: buscar su modo de mezcla en el ejecutable (aquí, OpenGL `GL_ZERO, GL_ONE_MINUS_SRC_COLOR`: el valor es lo que se quita, no lo que queda). Medir el brillo de la misma zona en el vídeo con y sin el efecto lo confirma.
- **Los huecos de sonido, los lados de las flechas y del ratón se leen en el ejecutable**, nunca se ponen por orden o por intuición: aquí estaban cruzados.

- **Un mismo dibujo de menú sirve para varias pantallas**: en el ejecutable, las filas de la rueda del título, de Options y de la lista de partidas usan la misma función de dibujo (`0x47A48D`) con otros valores (dónde va la elegida, el paso entre filas, sobre cuántas filas se apaga). Copiarlo una vez con esos valores como parámetros ahorra rehacer cada pantalla.
- **Las tablas de funciones (vtables) dicen dónde está el dibujo de cada objeto**: si el constructor guarda un puntero a una tabla, leer sus entradas en el `.exe` (sin Ghidra, con un pequeño lector de PE) da las funciones de dibujar, avanzar, etc. Para los `switch` que Ghidra no entiende, desensamblar a mano (capstone) y leer su tabla de saltos.
- **Probar menús con teclas simuladas**: las letras (W, S, E) sí llegan a una ventana SDL con `SendKeys`, las flechas no. Cuidado con el propio script: en PowerShell `-like` no distingue mayúsculas, así que una tecla "w" se tomaba como la orden "W1000" (esperar); usar `-clike`. Y el ratón, al moverse hasta el punto de la captura, pasa por encima de los menús y elige lo que toca.
- **Lo que guarda una prueba es del jugador**: probar las opciones escribe `UserData\settings.ini`; borrarlo al acabar para no dejarle cambiado el sonido (aquí quedó el estéreo al revés).

- **Los menús de un juego suelen guardar sus posiciones en sus propios archivos**: los registros del `DRAM` del inventario (imagen, x, y, color) dieron el sitio exacto del marco, el retrato y la vida, sin medir capturas. Un vídeo del original sirve luego para confirmar el orden y el aspecto.
- **Probar con una partida guardada propia, y devolver la del jugador**: para ver el inventario lleno hizo falta una partida con objetos; se copia la del jugador antes y se devuelve igual al acabar.
- **Un menú que se abre a mitad del fotograma del juego**: lo que el juego pone después (la sombra, la luz) aparece encima. Borrarlo en cada fotograma del menú, no solo al abrirlo.
- **Una imagen que junta dibujos debe caberlos todos**: al empaquetar se saltaba en silencio la fuente del libro por falta de sitio y las letras no salían. Comprobar el tamaño o avisar cuando algo no cabe.

- **Fuentes con el suavizado en el gris**: si los píxeles de una letra son todos opacos y el borde es gris, el juego la suma o la resta (no la mezcla). Para dibujarla oscura sobre papel, usar ese gris como transparencia; si no, los bordes salen negros y la letra tosca.
- **Probar en el mismo sitio que el vídeo del original**: comparar una captura propia en otro lugar (una partida guardada más adelante) no dice nada de la luz; hay que ir al mismo nivel y cámara y poner las dos imágenes juntas.

## Comprobar el sonido

- **Grabar lo que suena** sin micrófono: la captura en bucle de WASAPI (`AUDCLNT_STREAMFLAGS_LOOPBACK` sobre la salida predeterminada) graba lo que el programa toca de verdad, unas 70 líneas de C++. Con eso se ve si un sonido llega a sonar, cuándo y cuánto dura, sin depender de lo que se oye.
- **Reconocer un sonido en un vídeo del original**: extraer su audio (FFmpeg) y buscar cada muestra del juego por correlación cruzada normalizada (con FFT). Con la grabación del vídeo, comprimida y mezclada, una coincidencia de 0,4 ya es clara (el ruido da 0,05); hay que ignorar los tramos de silencio, que hacen dividir entre casi cero. Si varios trozos coinciden con desfases que cuadran entre sí, es el mismo sonido.
- Si un sonido del vídeo no aparece entre las muestras, buscar en el ejecutable qué se pone al abrir esa pantalla (aquí: una música MIDI, no una muestra).

## Partículas

- **Un sistema de partículas se reconoce por sus números**: cuántas, cuánto viven, cada cuánto nacen, forma. Con eso y la textura (8×32 alargada = lluvia) se adivina para qué es cada uno antes de leer todo el código.
- **Seguir quién crea cada tipo de objeto del dibujo** (llamadas a la función que los crea, con el tipo como primer argumento) lleva a todas las fuentes de efectos: lluvia, cosas del nivel, armas, actores.
- **Para comprobar un efecto que sale de vez en cuando** (relámpagos): muchas capturas seguidas y medir el brillo medio de cada una; los picos dicen cuáles mirar.
- **Para saber qué sonido es cada muestra sin oírla**: decodificarla y medir su fuerza cada 50 ms. Un disparo es fuerte y se apaga despacio; un clic es débil y corto; una recarga son varios chasquidos.
- **Al tapar la escena con otra cosa (vídeo, documento), quitar todas sus capas**, no solo la que se vio fallar: arreglar el logo sobre el vídeo no arregló la sombra, que es otra capa.

## Efectos que viven en los datos, no en el código (2026-12-01)

- Un efecto visual que "no aparece en el código" (la sangre, el destello al herir) puede estar entero en los datos: el código solo dice "suelta el grupo N de efectos de este actor". Buscar quién usa el campo del objeto que se recorre (aquí `+0x2D4`) con un buscador de patrones en el C de todas las funciones llevó en minutos a la función que lo llena y, de ahí, a la tabla del registro del nivel.
- Volcar esa tabla para todos los niveles antes de escribir nada confirmó el formato (6 grupos de 3, la cuarta pareja siempre vacía) y mostró qué tipos hacían falta de verdad.
- Para probar un efecto de menos de un segundo, las capturas con espera fija no sirven: hizo falta un guion que mantenga teclas pulsadas (apuntar) y saque varias capturas seguidas justo después del disparo, más un registro temporal para saber a qué actor se dio.

## Buscar el mismo mecanismo con otro nombre (2026-12-01)

- "Apuntar hacia abajo al perro" no estaba en el código de disparar sino en el de la vista libre: el juego usa los mismos dos números (mirar a los lados y arriba/abajo) para el mando y para el blanco fijado. Al buscar una función, seguir los campos que escribe y ver quién más los escribe.
- Antes de suponer que una columna de una tabla es lo que parece (variantes "apuntar arriba/abajo"), volcarla: las columnas 4–7 eran de las pendientes del suelo, iguales en las filas de apuntar.
- Un valor que existe en los datos (el "empuje" de cada arma) puede no usarse en el ejecutable: comprobar con referencias a su dirección antes de implementarlo.
- Para comprobar un movimiento sutil (inclinar el brazo), forzar el valor a sus extremos con una variable de entorno temporal y comparar dos capturas: se ve mucho mejor que en una escena real.

## Seguir las tablas de funciones virtuales (2026-12-01)

- Un efecto que el usuario describe como "se teletransporta en un haz de luz" no estaba en el cerebro del monstruo: estaba en la cola de órdenes de la clase base y en sus funciones virtuales (aparecer, irse, morir), cada clase con las suyas. Volcar la tabla de funciones de la clase base y la de la clase concreta, lado a lado, muestra en seguida qué redefine cada monstruo.
- Para leer una tabla de funciones sin herramientas: buscar la dirección de una función conocida en el ejecutable (referencias de datos) y leer los punteros alrededor directamente del archivo PE.
- Para comprobar un efecto de muerte difícil de provocar jugando, forzar la muerte con una variable de entorno temporal y capturar justo después.

## Probar con lo que usa el jugador (2026-12-01)

- Las partidas guardadas del jugador dicen nivel, cámara, personaje y arma: cargarlas en la prueba en lugar de elegir un nivel al azar. Un error del brazo al disparar solo salía con el revólver, y otro de la luz solo en los exteriores.
- Las marcas de repetir de cada parte de una animación cuentan: una parte corta sin la marca 0x01 se juega una vez, aunque la animación siga.
- Si un efecto del juego es una luz más (el relámpago), meterlo en el mismo cálculo que las demás luces y no en una capa aparte: dos capas difuminadas de forma distinta dejan un borde donde se juntan.

## Seguir una variable global hasta sus lectores (2026-12-01)

- Para saber qué hacen dos marcas que una función solo escribe (`0x505730`, `0x505731`), buscar quién las lee (`ReferencesTo`): llevaron a las tres funciones de luz y a las constantes, que se leen directamente del ejecutable como `float`.
- Una variable que solo se escribe y nunca se lee (aquí `0x4C57D8`) no debe guiar el motor: las constantes que valen son las que leen las funciones de dibujo.
- Para probar algo que depende del inventario, basta con editar una copia de la partida guardada (la línea de objetos) en vez de jugar hasta conseguirlo.

## Buscar patrones en datos con su propio analizador (2026-12-01)

- Buscar bytes sueltos (`FF 33`) en un archivo de secuencias dio 118 "cambios de tempo" con valores absurdos (3 o 13000 por minuto): eran casualidades dentro de otros eventos. Recorriendo los eventos uno a uno, como el reproductor, salieron 42 de verdad, todos entre 90 y 123 por minuto.
- Antes de dar por hecho lo que dice una nota vieja del plan ("escaleras: estados 0x10 a 0x12"), comprobarla en el código y en el ejecutable: era una suposición de los primeros días y la función ya estaba hecha por otro camino.

## Pantallas de puzle: un motor pequeño dentro del juego (2026-12-02)

- Para dibujar algo en 2D como el original, buscar la función que da las órdenes a OpenGL: el `glBlendFunc` de cada caso dice el modo exacto. Leer las constantes con cuidado (0x300 es `GL_SRC_COLOR`, 0x301 `GL_ONE_MINUS_SRC_COLOR`): confundirlas invirtió la mira del telescopio.
- Una unidad desconocida (la "focal" de 1500 de una cámara) se puede adivinar con lo que se ve en pantalla (las flechas que el script pone bajo cada rueda: 80 píxeles entre ruedas de 4 unidades), pero hay que confirmarla en el ejecutable: allí salió la fórmula exacta (2·atan(240 / 2·valor)).
- El orden de los giros importa: los objetos del nivel giran en un orden y los del puzle en otro. Una rueda que gira en el plano de la pantalla en vez de rodar delata el orden equivocado; la función que construye la matriz lo dice (z, luego y, luego x).
- Dos funciones de script casi iguales (57 y 60) pueden diferir solo en poner o sumar: mirar la función que llaman por dentro, no solo los argumentos.
- Para probar pantallas que el jugador tarda en alcanzar, una variable de entorno temporal que las abre al arrancar (con el valor que daría el nivel) y capturas de la ventana con teclas enviadas; quitarla antes del commit.

## Un campo misterioso puede ser una función entera (2026-12-02)

- Dos puntos y una "luz de la cámara" sin explicar llevaban días apuntados como pendientes. Buscar en los datos qué cámaras tenían el campo (15 de cientos) y mirar sus matrices (determinante −1) lo resolvió en minutos: eran espejos. Ante un campo opcional, listar primero dónde aparece y cómo es.
- Un `glEnable` con una constante (0xC11 = `GL_SCISSOR_TEST`) alrededor de una segunda llamada de dibujo dice mucho de lo que hace esa pasada; conviene tener a mano las constantes de OpenGL al leer el ejecutable.
- En una copia reflejada, la luz reflejada sobre el modelo reflejado da lo mismo que la luz normal sobre el modelo normal: se pueden reutilizar los colores ya calculados y solo hace falta reflejar lo que el shader calcula por su cuenta (la linterna).
- Un archivo de pruebas con el nombre de un módulo de Python (`signal.py`, `dis.py`) en la carpeta del script rompe librerías que no tienen nada que ver: nombres propios para los scripts temporales.

## Comprobar las suposiciones viejas del plan en el ejecutable (2026-12-02)

- El plan arrastraba varios "faltan sus fundidos" y "falta la reacción del personaje". Al leer las funciones no había ni fundidos ni reacción: eran el principio y el final de cada fotograma, y una función que borra tres valores. Antes de hacer una tarea heredada de una nota antigua, leer qué hace de verdad la función.
- Mirar qué viene después de una llamada en los scripts (la función 63 siempre va seguida de un mensaje) dice cómo debe comportarse: si una función "espera una tecla" pero el script pone un texto justo detrás, lo más probable es que no espere.

## Las dos imágenes de un fondo pueden ser una base y una capa que se suma (2026-12-02)

- Ante una imagen "a oscuras" y otra "iluminada", lo primero es ver cómo las junta el ejecutable (`glBlendFunc(GL_ONE, GL_ONE)` = suma). Aquí la iluminada es solo la luz que se añade: mezclar las dos o tomar la más clara obligó a inventar arreglos (difuminar, calentar la oscura) que sobraban al sumarlas.
- Una prueba rápida con los datos lo confirma sin el ejecutable: si oscura + iluminada casi nunca pasa de 255 y la iluminada es más oscura en muchos píxeles, es una capa para sumar, no una versión completa.
- Copiar las luces por punto de malla (colores de vértice) en vez de por píxel da el mismo aspecto suave del original sin pasadas de difuminado.

## Volúmenes de sombra de un juego antiguo (2026-12-02)

- Las constantes de OpenGL se confunden fácil: `0x207` es `GL_ALWAYS`, no `GL_NOTEQUAL` (`0x205`); leído al revés, el código de la plantilla no tenía sentido. Tener la tabla delante.
- Un juego con la profundidad al revés (`GL_GEQUAL`) y la imagen dada la vuelta cambia qué caras son "de delante": no hace falta copiar sus `glCullFace`; basta con un volumen bien orientado y contar delante menos detrás.
- La "sombra" de un modelo en un banco puede ser una malla aparte con sus vecinos ya calculados: antes de calcular siluetas, mirar si el formato las trae.
- Un efecto raro en una captura (las piernas "transparentes") era la propia sombra cayendo hacia la cámara: ampliar la imagen antes de buscar un fallo.

## Un formato de consola en un juego de PC puede ser un resto (2026-12-02)

- Que una carpeta de la consola (`xa\`, ADX) esté en la instalación no quiere decir que el juego la use: seguir el texto con el formato del nombre (`%s\DIALOG\%s.wav`) hasta quien lo llama mostró que la versión de PC toca otros archivos, con una tabla de equivalencias en el ejecutable.
- Las tablas del ejecutable se buscan por su contenido (el primer nombre, el puntero a él, el puntero al puntero): así funciona con ejecutables de distinto idioma. Mejor tener ese lector en un solo sitio (`util/gameExecutable.h`).

## Leer bien los subgrupos de una animación (2026-12-02)

- Un grupo que parecía una "pose fija" era en realidad una animación encima de otra (el brazo que dispara sobre las piernas que andan), con su reloj, su peso y sus propios momentos. Se descubrió buscando dónde estaba el momento del disparo: no estaba en la lista de la animación sino en sus grupos. Cuando un evento "falta", mirar todos los punteros de cada estructura, no solo los que ya se entendían.
- Un "cono de puntería" provisional se notaba poco en las pruebas, pero el juego no tiene cono: elige por delante y a la vista. Lo provisional hay que marcarlo como tal y volver a él.
- Las clases de C++ del juego (sus tablas de funciones, sus nombres `GE_...`) se encuentran buscando el texto del nombre, la estructura que lo apunta, la función que devuelve esa estructura y las tablas que tienen esa función: así se tienen todas las variantes de un objeto (aquí, seis clases de arma).

## FPS modernos (2026-12-02)

- Antes de poner un tope de FPS, mirar en el ejecutable cómo marcaba el ritmo el original: aquí era un mínimo de 15 ms por fotograma con `Sleep` (unos 66 FPS), no 30. Se busca por las llamadas a `timeGetTime`/`Sleep`.
- Si todo el motor avanza por milisegundos reales (no por fotogramas), cambiar el tope de FPS es solo esperar al final del fotograma (`SDL_DelayPrecise` hasta la hora del siguiente, sin intentar recuperar fotogramas lentos) y cambiar la sincronización vertical es un `bgfx::reset` con o sin `BGFX_RESET_VSYNC`. Las animaciones del juego que van "por fotogramas de 30" se llevan con su propio reloj acumulado.
- Al probar con teclas simuladas, la ventana puede perder el foco y las teclas acaban en otra aplicación: comprobar el foco antes de cada tecla o probar con opciones de línea de órdenes.

## Una escena trabada: mirar qué espera (2026-12-02)

- Cuando una escena guiada se queda parada, registrar qué orden sigue esperando y con qué argumentos lleva al fallo en un minuto (aquí: "esperar a que termine la animación 401").
- Al insertar líneas con un script de reemplazo de texto tras un `if`/`else` sin llaves, solo la primera queda dentro: revisar el resultado o poner siempre llaves.

## Lo que el juego recuerda de cada nivel (2026-12-02)

- Si un objeto cogido vuelve a aparecer al cargar o al volver a un nivel, buscar en el ejecutable quién escribe en el estado de la partida al salir del nivel y al guardar: aquí cada objeto con una marca guarda un byte en una tabla del estado, en el sitio que dice el propio archivo del nivel.
- Para encontrarlo sirvió buscar en todo el código decompilado el desplazamiento de esa tabla (`0xB0C`): salen juntos quien la pone a cero, quien la lee y quien la escribe.

## Pantalla completa sin cambiar la resolución (2026-12-02)

- La pantalla completa "de escritorio" (SDL3: `SDL_SetWindowFullscreenMode(w, nullptr)` y luego `SDL_SetWindowFullscreen`) no cambia la resolución del monitor: es lo más seguro con juegos 4:3, que se dibujan centrados con bandas.
- Los tamaños de ventana ofrecidos se filtran con el área útil de la pantalla (`SDL_GetDisplayUsableBounds`), y un tamaño guardado que ya no cabe se baja al mayor que cabe.
- Alt+Intro debe tragarse el Intro: si no, además de cambiar de modo, el juego recibe un "aceptar".

## Resolución propia con bgfx (2026-12-02)

- Para dibujar a una resolución elegida (1080, 4K) sin tocar el resto del dibujo: todas las vistas al mismo framebuffer (color + D24S8, para que sigan valiendo la profundidad y el stencil de las sombras), con el tamaño de esa imagen en lugar del de la ventana, y una vista final que la pinta en toda la ventana. La imagen tiene la forma de la ventana, así que las bandas y el ratón no cambian.
- **Cambiar de API gráfica en marcha** (Direct3D 11/12, Vulkan) es `bgfx::shutdown` + `bgfx::init` con otro tipo, siempre que el renderizador guarde una copia en memoria de todo lo que sube (texturas de modelos, capas de menús, atlas de letras) y la vuelva a subir al arrancar; lo que no guarda (el fondo y sus máscaras) lo vuelve a dar el juego. Si la API elegida no arranca, volver a Direct3D 11 y guardarlo, para que el siguiente arranque no falle. Para reiniciar bgfx en el mismo programa, compilarlo con `BGFX_CONFIG_MULTITHREADED` apagado en vez de llamar a `bgfx::renderFrame()` antes de `init`: ese truco no se puede repetir tras un `shutdown` (su comprobación falla en Debug y aborta). Probar siempre también en Debug.
- En OpenGL la imagen sale al revés: mirar `bgfx::getCaps()->originBottomLeft` al pintarla.

## Antialiasing con bgfx (2026-12-02)

- Sobre fondos prerenderizados, el suavizado útil es el multimuestreo (MSAA) del dibujo 3D: los fondos son imágenes y no tienen bordes que suavizar.
- Con bgfx basta con crear el framebuffer propio con `BGFX_TEXTURE_RT_MSAA_Xn` en el color y también en la profundidad con stencil (`| BGFX_TEXTURE_RT_WRITE_ONLY`): así las sombras por volúmenes en el stencil salen suavizadas, y bgfx resuelve el color solo al usarlo como textura para pintarlo en la ventana. Hay que rehacerlo al cambiar las muestras.

## Launcher pequeño con Dear ImGui (2026-12-02)

- Para un launcher de una sola pantalla basta Dear ImGui con el renderizador de SDL (sin el motor de dibujo del juego): todo dibujado con la lista de dibujo (`AddRectFilled`, `AddImageRounded`, `AddRectFilledMultiColor` para fundir una imagen con el fondo) y botones `InvisibleButton` encima, en unidades del diseño multiplicadas por la escala de Windows.
- Las imágenes y letras van dentro del exe con un script de CMake (`file(READ ... HEX)` y una expresión regular que hace la lista de bytes), sin herramientas aparte.
- La comprobación de miles de archivos (1,5 GB) tarda en frío cerca de un minuto: en un hilo, con barra solo si pasa de 0,3 s, y guardando el CRC de cada archivo con su tamaño y fecha; la vez siguiente es casi instantánea.
- Para varias ediciones de idioma: una tabla con los archivos comunes una vez y los distintos por edición (bits); de una edición que no se tiene, se comprueban los comunes y solo que estén los demás. GOG dice el idioma en `goggame-<id>.info` (`"languages": ["en-US"]`).
- La portada vertical de GOG Galaxy está en su caché (`C:\ProgramData\GOG.com\Galaxy\webcache\<usuario>\gog\<id>\*_glx_vertical_cover.webp`); la API `api.gog.com/v2/games/<id>` da la imagen de fondo de Galaxy.
- Un programa de ventana (sin consola) que abre otro con `SDL_CreateProcess` falla: SDL le pasa la entrada y salida propias, que no existen. Pedirlas a nada (`SDL_PROCESS_STDIO_NULL`) con `SDL_CreateProcessWithProperties`.
- Las instalaciones de GOG de distintos idiomas no traen siempre los mismos archivos sueltos (la española no tiene las marcas vacías de CD `alone_cd1.dat`/`alone_cd2.dat`): en la tabla de comprobación solo los archivos que el motor lee, y probarla con cada idioma instalado.

## Traducciones de la edición del jugador (2026-12-02)

- Si cada edición del juego trae sus textos traducidos, usar los suyos en vez de traducir: el cambio se hace en un solo sitio (donde se leen los archivos de textos), con la misma tabla que usa el ejecutable original, buscada por su contenido para que sirva con cualquier versión.
- Un archivo de traducción puede estar en la carpeta aunque el ejecutable de esa edición no lo use (la inglesa trae el `locale` español): decidir por el ejecutable, no por el archivo.
- Los textos sueltos del ejecutable suelen ir en el mismo orden en todas las ediciones: leerlos por su posición tras un texto fijo, comprobando otro texto fijo más adelante. Ojo con los textos de 1 o 2 letras (`/`, `%s`), que una búsqueda de "textos de 3 letras o más" no muestra y corren las posiciones.
- Buscar un texto del menú por su contenido en inglés deja de funcionar en cuanto el archivo está traducido: buscarlos por su número.
- Lo que el motor añade (opciones nuevas) no está en ninguna edición: tabla propia por idioma, en la misma codificación que las fuentes del juego (aquí Latin-1), y con textos cortos que quepan en las columnas del juego.

## Mirar con la linterna: mover el brazo, no la luz (2026-12-02)

- Si en el juego la luz sale de un hueso de la mano, la manera fiel de "mirar" es mover el esqueleto (aquí, las mezclas de 4 poses de la animación con dos ejes de 0 a 1) y dejar que la luz siga a la mano; girar solo la luz deja el brazo quieto y se nota enseguida.
- Antes de inventar, buscar quién usa los mismos campos que una función ya conocida: los ejes de apuntar al blanco (`+0x98`, `+0x9C`) eran también los de la vista libre.

## Actualizar el launcher desde GitHub (2026-12-02)

- `releases/latest` de la API de GitHub **no devuelve las pre-releases** (las alfas y betas): da 404 si solo hay esas. Para que las alfas se actualicen, pedir `releases?per_page=1` (la más nueva, sea o no pre-release).
- Comprobar también que el paquete ya está subido en la release (su nombre en la respuesta): una release puede publicarse unos minutos antes que su zip.
- El ejecutable que está abierto no se puede sobrescribir, pero sí **mover**: se mueven los viejos a `Update\old`, se ponen los nuevos y la carpeta se borra al abrir la próxima vez. Si algo falla, todo vuelve atrás.
- `curl` y `tar` de `System32` (el `tar` de Windows también abre `.zip`) bastan para descargar y descomprimir sin librerías; siempre con la ruta de `System32` para no ejecutar uno puesto junto al programa.
- Probarlo de verdad: un paquete con una versión inventada más vieja (`makeRelease.py 0.0.9`) en una carpeta aparte, que se actualiza a la release publicada.
- En PowerShell, `-DVAR=0.1.0-alpha.1` sin comillas se parte en el punto (CMake recibe "0" y un argumento suelto): poner el argumento entero entre comillas.

## Un número de punto no siempre es de la lista que parece (2026-12-03)

- Si un script manda a un actor al "punto 7" y el nivel solo tiene 6 puntos marcados, el número es de otra lista. Mirar en el ejecutable qué tabla indexa ese campo (aquí `+0x274` se usa como índice del mapa de caminos, de 0x20 bytes por punto) en vez de suponerlo por el nombre de la función.
- Para probar una secuencia de un disparador, basta con poner al héroe justo sobre la línea del disparador (`--level --camera --at`): salta sola al arrancar y se puede capturar entera.

## Un estado "esperando respuesta" no debe depender de que el script corra (2026-12-03)

- Si una pantalla para el juego (y con él los scripts) y espera a que se cierre una pregunta, la pregunta tiene que darse por cerrada en cuanto el jugador contesta, no cuando el script recoge la respuesta. Si no, cada parte espera a la otra y se queda en bucle.
- Para reproducir un fallo de "usar" en una zona, mirar si la zona pide mirar hacia un lado (flag 0x02 y su ángulo): si el héroe está de espaldas, la acción no salta y parece otro fallo.
- En herramientas de pruebas que mandan teclas, dejar claro si los códigos van en hexadecimal: "69" como 0x69 es el 9 del teclado numérico, no la E.

## Un registro de juego ahorra horas de búsqueda (2026-12-03)

- Buscar a ciegas dónde ocurre una escena (probar niveles, comparar fondos) costó mucho y no la encontró. Un registro con la hora, el nivel, la cámara, la posición y los cambios de estado (bandas, héroe llevado o quieto, vídeos, preguntas, paredes de disparo cruzadas) la encontró en una sola partida del jugador.
- Mejor apuntar solo los cambios de estado (comparando con el fotograma anterior) que una línea por fotograma: se lee de un vistazo.
- Como en Alone: un registro por sesión y el anterior guardado aparte (`play.prev.log`), también en la versión de los jugadores, para que lo manden con sus informes.
- Al traducir el estado de un personaje, mirar quién lo usa (el `switch` de su actualización), no solo quién lo pone: un estado cuya rama está vacía significa "quieto", no "libre".

## Momentos de una animación: copiar los bordes exactos del original (2026-12-03)

- Al juntar los sucesos de una animación entre dos instantes, decidir qué borde se incluye importa: si la animación se para en su final y el final se incluye, el suceso del último instante se repite en cada fotograma (aquí, un golpe que quitaba vida varias veces). Copiar del ejecutable qué borde entra (antes sí, ahora no) en lugar de "arreglar" a ojo el caso del final.

## Un número de un método no es daño solo porque sale al atacar (2026-12-03)

- Se tomó el argumento de un método virtual que se llama al atacar como "daño" sin mirar qué hace el método. Era una **distancia** (coloca al monstruo frente al héroe). Antes de dar nombre a un número, descompilar la función que lo recibe y seguir qué toca (aquí, posición y orientación, nada de vida).
- Si una mecánica entera (agarrar y forcejear) no está hecha, sus efectos aparecen mal "aproximados" en otro sitio. Al ver un valor raro en el registro (67 de un golpe cuando los demás son 5), buscar la mecánica que falta en lugar de ajustar el número.
- Los datos del juego dicen mucho: listar los momentos de las animaciones de todos los modelos de todos los niveles (un volcado temporal) dio de una vez qué animación de cada monstruo agarra y con qué animaciones del héroe.

## Contadores por fotograma en un motor con otra velocidad (2026-12-03)

- El original cuenta "fotogramas sin moverse" a 30 por segundo. A más fotogramas por segundo, un monstruo que anda despacio puede no avanzar un centímetro entero en un fotograma y contaría como parado. Mejor guardar el último sitio donde se movió y medir el **tiempo** desde entonces (10 fotogramas = 333 ms).
- Para entender un comportamiento raro de los monstruos, apuntar en el registro cada cambio de comportamiento de cada actor (con su sitio y su meta): se vio enseguida un perro saltando entre "deambular" y "perseguir" varias veces por segundo.

## Si el original tapa al personaje, mirar la profundidad antes que inventar un recorte (2026-12-03)

- **Funciona: medir antes de suponer.** Para "el agua le llega a la cintura" se compararon dos alturas en el mismo punto: el suelo del mapa de choques (−23) y la malla de la cámara (86). En los suelos secos coinciden; en el agua hay 109 cm. Eso dijo enseguida que el efecto no estaba en el modelo ni en una animación, sino en **qué tapa a qué**.
- **Funciona: leer el estado de dibujo del original.** La función que dibuja la malla encendía la prueba de profundidad y la escribía, y nadie la borraba antes de los modelos. Copiarlo (la malla en la profundidad antes de los modelos) basta para el agua, los charcos poco hondos y cualquier otro sitio donde el escenario deba tapar al personaje. No hay que hacer recortes a mano por zona.
- **No funciona: fiarse de una nota antigua sin volver al código.** Una nota decía "cuesta abajo 4, arriba 6". Al mirar de nuevo las comparaciones (`<` y `>`) y qué columna de la matriz es "adelante", estaba al revés.
- **Funciona: hacerlo general desde el principio.** Las marcas del suelo (pendiente, agua, sin agua) se leyeron de todos los niveles de una vez para saber dónde salen, en vez de arreglar solo la zona que se vio.
- **No funciona: dar por "inútil" una función del juego porque no se encontró quién lee lo que guarda.** La función 44 de los scripts guardaba un punto "que nada lee"; sí se leía, a través de dos funciones pequeñas que suman una constante. Para encontrarlas sirvió **decompilar el ejecutable entero en un solo archivo** y buscar ahí el nombre de la variable, en lugar de ir función por función.
- **Funciona: dar a cada esquina de una partícula tumbada su propia profundidad.** Un sprite de cara a la cámara puede ir con una sola profundidad, pero un anillo plano sobre el agua alrededor de un personaje tiene una mitad delante y otra detrás de él: con una sola profundidad se dibuja entero encima o entero debajo.
- **Funciona: cuando un script "teletransporta" al héroe sin animación, mirar qué le hace al actor justo antes.** El salto lo hace el script, pero la escena la hace el cerebro del monstruo con el comportamiento que el script le pone. En el cerebro, las funciones pequeñas de vectores (resta, escala) dicen si se coloca delante o detrás del héroe, y el código máquina dice el valor que Ghidra pierde en las llamadas a métodos (mostrar u ocultar).
- **Funciona: seguir los punteros del objeto hasta el dato del nivel.** El exe ponía al monstruo a una altura `*(+0x5C) + 0x20`; buscar quién escribe `+0x5C` llevó al lector de registros, y así se vio que era la z de su registro en el nivel, no la del suelo. Usar la del suelo lo dejaba bajo el agua.
- **Funciona: comprobar las unidades de un número de script mirando la conversión del exe y todos sus usos.** Un argumento que parecía centímetros (300) pasaba por una división entre 4096 antes de usarse: era una fracción en coma fija. Listar ese argumento en todos los niveles (siempre menor que 4096) lo confirmó sin jugar.
- **Funciona: cuando el original tiene un solo campo de estado y el motor nuevo varios booleanos, cada cambio de estado debe apagar todos los demás.** Una escalera (estado 1) no se soltaba con "devolver el control" (estado 0) porque esa función solo apagaba su propio booleano.
- **No funciona: guardar en una cola las órdenes de un script que cambian el estado del personaje y aplicarlas al final del fotograma.** Si el script pide después otra cosa al personaje (una animación) en el mismo fotograma, la orden atrasada la borra. Las órdenes deben aplicarse al momento, en el orden del script, como hace el original.
- **Funciona: cuando un personaje "atraviesa" algo en una escena, mirar el registro de altura.** Si la z no cambia mientras la animación debería subirlo, el motor está tirando el movimiento vertical de la animación o pegándolo al suelo.
- **Funciona: cuando algo salta "sin motivo" justo tras cambiar de nivel, buscar estado que sobrevive al cambio.** Un temporizador que guarda solo un número de script lanza el script de ese número del nivel nuevo. Mirar qué borra el original al cambiar de nivel.
- **Funciona: si una lista de texturas compartida se indexa contando las de cada modelo, volver a enviarla cuando cambia la lista, no en cada sitio que la cambia.** Comparar cada fotograma la lista de modelos con la enviada encuentra los casos que se olvidan (un evento de animación que cambia una mano).
- **Funciona: buscar en los datos archivos que el motor no carga.** Una letra más en los nombres (`view_NNB`) era el fondo con las luces encendidas; el exe elegía la letra con una cuenta (`B` o `D`) que el descompilador no enseña porque va en los argumentos de `sprintf`: mirar los bytes de la llamada.
- **No funcionó: buscar a mano dónde los scripts usan una función.** Mirando solo las zonas de acción se escapó la zona 21 al salir, que apaga la luz del nivel 3 tras la radio. Lo que funciona es listar con una herramienta todas las llamadas de todos los tipos de script (entrada, salida, acción, numerados, temporizadores) y revisarlas todas.
- **Cuidado con los efectos que pasan sin verse.** La función 35 ya cambiaba la luz del nivel, pero el fondo no cambiaba y nadie lo notaba. Tener la función hecha no basta: hay que comprobar en pantalla, contra un vídeo del juego original, que su efecto se ve.
- **Funciona: compilar de vez en cuando desde un clon nuevo, en una carpeta vacía.** En la carpeta de trabajo todo compila porque los archivos están en el disco, aunque Git no los lleve: el `.gitignore` de una librería de terceros (`*Targets.cmake` de SDL) escondía un archivo necesario y nadie más podía compilar.
- **Funciona: `/d1trimfile:<carpeta>` en MSVC** para que los `__FILE__` de los ejecutables no lleven la ruta de la máquina donde se compilaron (con GCC y Clang, `-ffile-prefix-map`). Comprobarlo buscando la ruta dentro de los `.exe`.
- **Funciona: comparar un recurso en todos los archivos donde aparece, no solo en el primero.** El modelo del héroe parecía uno solo porque se leía del nivel 1; hacer una tabla del modelo de cada nivel (con el número que usa el exe y un resumen de sus vértices y texturas) enseñó que Aline tiene dos ropas.
- **Funciona: medir cuánto dura un sonido antes de decidir cuándo cortarlo.** La voz de elegir personaje dura más que la pausa antes del vídeo: el exe la deja seguir encima. Mirar qué apaga de verdad el exe al empezar un vídeo (solo la música y los bucles).
- **Funciona: medir la posición de un personaje en un vídeo del original con dos cámaras.** Con la x de pantalla en dos cámaras distintas y sus datos (posición, ángulos, campo de visión) se despeja dónde estaba en el mundo, y se compara con la nuestra: así se vio que la diferencia eran 40 cm al acabar de caminar.
- **Cuidado al pasar cuentas del exe a 2D.** Una prueba de "ya llegó" con vectores 3D no es igual que en el plano si el punto está a otra altura: el exe deja pasar al héroe más allá del punto. Copiar las cuentas con las mismas coordenadas que usa el exe.
- **Cuidado con quién añade la carpeta a una ruta.** Si una función de carga pone la carpeta delante y otra que la llama ya la trae, la ruta sale doble y el fallo parece de datos. Copiar del exe quién arma la ruta (aquí el inventario con `\BOOK\%s` y los scripts con la ruta entera) y que el cargador la reciba completa.
- **Funciona: que cada fallo silencioso deje una línea en el registro.** Un libro que no se abre o un script que no arranca no se veían en ningún sitio; con una línea que dice por qué, el fallo se encuentra en una prueba.
- **Funciona: antes de culpar al dibujo, calcular el modelo fuera del motor.** Un monstruo que salía "roto" se dibujó con la herramienta de Python en su sitio y desde la misma cámara: quedaba de verdad pegado a la lente. El exe proyecta los puntos él mismo (la distancia mínima es 1 y OpenGL recorta a 10 cm, por una escala de la profundidad 1/distancia), igual que el motor. Así se descarta en minutos un fallo de malla o de animación.
- **Un camino de código que nunca se usó es un fallo esperando.** Cerrar un libro abierto por un script no se había ejecutado nunca (ninguno llegaba a abrirse) y tenía una llamada con imágenes nulas. Cuando se arregla algo que antes fallaba antes de tiempo, probar también todo lo que viene después.
- **Lo transparente, después de lo que tapa.** Si el motor original dibuja el escenario entero antes de los modelos y uno nuevo pone el primer plano al final, todo lo que se dibuja sin escribir profundidad (transparente, brillos) queda tapado por un primer plano que debería estar detrás. Separar los modelos en dos pasadas: lo sólido antes del primer plano y lo transparente después.
- **Pedir el vídeo del original pronto.** Las cuentas decían que el monstruo estaba bien colocado; el vídeo enseñó en un vistazo lo que faltaba (que es transparente y queda por encima de los muebles).
- **Una regla puesta a ojo para un caso acaba aplicándose a otros.** Un material "transparente" se trató como brillo a plena luz porque así se veía bien el fogonazo de un arma; años de modelos después, un monstruo con la misma marca salía siempre brillante. Atar la excepción a lo que la decide en el exe (aquí una marca del modelo, no del material) en vez de a la marca más a mano.

## Probar sin quitarle el ordenador al usuario (2026-12-04)

- **Que el programa se pulse sus propias teclas.** Mandar pulsaciones al sistema (keybd_event, SendInput) obliga a tener la ventana delante y choca con lo que hace la persona. Mejor un modo de prueba del propio motor: una lista de pasos (esperar, pulsar, mantener, soltar, capturar, salir) que el bucle principal ejecuta como si fueran teclas reales, sin escuchar el teclado, el ratón ni el mando, con la ventana sin foco (`SDL_WINDOW_NOT_FOCUSABLE`, sin `SDL_RaiseWindow`) y sin sonido. Las capturas, del propio renderizador (`bgfx::requestScreenShot` y la llamada `screenShot` del `CallbackI`), no de la pantalla.
- **El reloj de la prueba empieza cuando el juego está listo**, no al arrancar: la carga del nivel tarda distinto cada vez y las esperas fijas desde el arranque caen en otro momento.
- **Antes de culpar a la entrada, mirar al personaje.** Una acción que "no responde" puede pedir mirar hacia un lado: capturar justo antes de pulsar y comprobar hacia dónde mira.

## Los modos de mezcla del 2D no son los del 3D (2026-12-04)

- El mismo motor tenía una tabla de mezclas para los brillos 3D y otra lógica distinta para los triángulos 2D (los menús, el mapa). Deducir los modos del 2D de la tabla del 3D daba resultados absurdos (una cuadrícula que se dibuja veinte veces encima de sí misma quedaría blanca si fuera "sumar"). La respuesta estaba en el método que dibuja el triángulo (su `switch` del modo): buscar siempre la función que hace la llamada a OpenGL en vez de suponer.
- **El orden de los bytes del color se mira en la llamada final** (`glColor4ub(bajo, medio, alto)`): en el 2D el byte bajo es el rojo. Una función de gris (pesos 0,299/0,587/0,114) también lo delata.

## Lo que dura más que un nivel hay que pararlo en todas las salidas (2026-12-04)

- Una escena (conversación, música, efecto) que se termina "al cambiar de nivel" suele terminarse solo en el camino normal de cambio de nivel. Cargar una partida, empezar otra y volver al título son otras puertas de salida y hay que repasarlas todas: mejor una sola función que "acaba lo que había en marcha" y que llamen todas.
- **Pausar el juego no pausa el sonido ya lanzado.** Si el mezclador solo sabe parar o callar todo, la pausa necesita congelar las voces que sonaban (y dejar sonar las nuevas, las del menú) en vez de un interruptor general.

## Fondos más grandes: lo que se medía en píxeles del original (2026-12-04)

- Al dejar que el jugador ponga fondos de mayor tamaño, todo lo que se calculaba con el tamaño de la textura del fondo cambia sin avisar. Aquí la proyección de la cámara 3D dividía la focal (en píxeles del 640 × 480 del juego) entre el ancho de la textura: con un fondo 4 veces más grande, los modelos habrían salido 4 veces más pequeños. Buscar cada uso del tamaño de la textura y separar el tamaño **lógico** (el del juego) del **real** (el de la imagen).
- Lo que se dibuja con coordenadas normalizadas (0..1) sirve a cualquier tamaño sin tocarlo: el primer plano toma el color del fondo por su posición en pantalla y la máscara por las UV de la hoja, así que solo hubo que subir texturas más grandes.
- Para comprobar que una imagen propia se usa, una copia teñida (aquí rojiza) y agrandada se distingue a simple vista en una captura, y el registro de juego dice qué archivos y a qué tamaño se cargaron.

## Un menú propio con otro aspecto encima del juego, sin otro motor de dibujo (2026-12-04)

- Para que un menú del motor (no del juego) tenga el aspecto del launcher (otra letra, paneles redondeados), basta Dear ImGui como **generador de triángulos**: se dibuja a mano con su `ImDrawList` (como el launcher) y sus vértices (posición en píxeles, UV de su atlas de letras, color) se pasan al shader de la capa de textos que ya existía, pasando los píxeles a −1..1 y con un recorte por cada orden. No hace falta el backend de bgfx de ImGui ni sus shaders.
- Se dibuja en una vista propia, la última, al tamaño de la ventana: así el texto sale nítido aunque el juego se dibuje a otra resolución y se escale.
- La letra se rehace cuando cambia el alto de la ventana (tamaños en "píxeles de una ventana de 720 de alto" × escala), para que no salga borrosa al estirarla.

## Imágenes grandes al cambiar de escena: medir y leerlas a la vez (2026-12-05)

- Antes de arreglar un tirón, medirlo por partes con un reloj (`std::chrono::steady_clock`) escrito en el registro de juego: aquí la sospecha era subir las texturas y resultó ser descomprimir los archivos (la subida, 2-3 ms).
- Los archivos independientes de una misma escena (fondo oscuro, fondo de linterna, máscara) se pueden descomprimir a la vez en hilos (`std::async`): el tiempo pasa a ser el del más lento y no la suma. stb_image se puede usar desde varios hilos a la vez.
- Una máscara de un solo canal se pide con 1 canal a stb (`req_comp = 1`): pedirla en RGBA para quedarse con uno multiplica por 4 la memoria y el trabajo.
- Leer un archivo con `istreambuf_iterator` va byte a byte; con imágenes de varios MB, mejor el tamaño (`tellg`) y un solo `read`. En Debug la diferencia es enorme.
- Medir también en la versión optimizada: en Debug todo puede tardar 4 o 5 veces más y engañar sobre lo que notará el jugador.

## Una espera del original que para todo el juego (2026-12-05)

- Si una función del exe tiene su propio bucle de dibujo (aquí el fundido de la función 16, `0x419571`), el juego entero está parado mientras dura: ni botones, ni personaje, ni otros scripts. Imitarla con un script que espera mientras el resto sigue abre huecos (aquí, volver a arrancar el script de una puerta con cada pulsación).
- Copiarla como un estado del bucle principal que solo dibuja y tira la entrada, igual que con las imágenes a pantalla completa de los scripts.
- Mirar también el fotograma de después: en el original el script sigue en la misma llamada, y en el nuestro los botones se leen antes que los scripts; hay que descartar la entrada hasta que los scripts hayan dado su paso.
- Para encontrar quién hace algo, el registro de juego del jugador lo dice al instante (aquí, cuatro `zone 12 action` en medio segundo).

## Mensajes que hacen esperar al script (2026-12-05)

- En el exe, una función de script que dibuja algo con su propio bucle (la caja de textos, el subtítulo, el fundido) hace esperar al script hasta que acaba. Al reimplementarla hay que devolver "esperar" hasta que se cierre; si no, lo que viene después en el script (otra pantalla, un cambio de nivel) se adelanta y se monta encima.
- Pista para encontrarlo: buscar `do { … } while` con las llamadas de dibujar un fotograma dentro de la función del exe.
- Para entender una pantalla de puzle, desensamblar sus propios scripts (el bloque de la pantalla y su lista de scripts en +0x4C) con el mismo desensamblador de los niveles: aquí mostró que usar cierra el candado con un temporizador de 2,5 s, no al momento, y que nuestro motor ya lo hacía bien.

## Sombras suaves sin cambiar las del original (2026-12-05)

- Las sombras del juego (volúmenes contados en el stencil y triángulos en el suelo) tienen cantos duros: a 640 × 480 no se notaba, a resoluciones altas se ven los polígonos de su modelo de sombra. Para suavizarlas sin cambiar su forma ni su oscuridad: dibujarlas en una imagen aparte (rojo: dentro de un volumen; verde: la oscuridad del suelo, con mezcla "máximo" para que cada píxel cuente una vez), desenfocarla en dos pasadas (a lo ancho y a lo alto, 5 lecturas con filtro lineal = 9 muestras de una campana) y oscurecer la escena multiplicando por "1 − sombra".
- La imagen aparte va a la mitad de tamaño: cuesta poco y el desenfoque la disimula.
- Un desenfoque normal aclara la sombra: reparte su oscuridad hacia fuera y las sombras finas (piernas, brazos) quedan grises. En un juego de terror las sombras tienen que verse: después del desenfoque, `smoothstep(0, 0,5, valor)` deja negra del todo cualquier parte que esté a más de la mitad dentro de la sombra, y solo el borde queda en degradado.
- Por eso la imagen guarda solo "hay sombra" (1) y la oscuridad va aparte en un uniform: si se guarda la oscuridad (0,55) en la imagen, la curva la llevaría a negro.
- Los modelos no deben recibir la sombra (en el juego, el stencil a 0x80 donde se dibujan): con la sombra suave, los modelos dejan un 1 en el stencil y el oscurecimiento solo se aplica donde queda 0.
- Las del suelo no se suman dentro de un volumen (el juego solo las pinta donde el stencil está a 0): en el shader, `rojo × 0,35 + (1 − rojo) × verde`.
- Una vista de bgfx nueva va en el orden de dibujo por su número: las de la sombra antes de las que la usan.
- Opción del jugador (Video, "Sombras: Suaves / Originales"), para quien quiera el aspecto del original.

## Bordes de máscara sin escalones (2026-12-06)

- Una máscara de recorte con `discard` (o alpha test) da siempre escalones a la resolución de pantalla, por suave que sea la imagen de la máscara, y el MSAA no lo arregla. Mejor: filtro lineal y la máscara como transparencia (blend), con un borde de 1-2 píxeles de pantalla: `cover = clamp((m - c) / (1.5 * fwidth(m)) + 0.5, 0, 1)`.
- Limitar `fwidth` (aquí a 0,33): donde la textura salta de un trozo a otro de la hoja, `fwidth` es enorme y el objeto se volvía medio transparente en las uniones de sus triángulos (rayas finas por donde se veía lo de detrás).
- Centrar el corte algo por debajo de 0,5 (aquí 0,25): donde dos objetos con borde suave se tocan, los dos quedan a medias y se ve el fondo entre ellos (el típico defecto de "conflación" del antialiasing por cobertura).
- Al subir la resolución de los fondos, revisar también las imágenes intermedias que el motor calcula al tamaño original (aquí la de la luz, 640 × 480): su borde se ve en escalones aunque la máscara ya sea buena. Un objeto que solo existe en la versión iluminada del fondo enseña ese borde.
- Para ver un borde de recorte, pintar el objeto de un color fuerte (aquí F4 lo pone en rojo) y ampliar: se ve mejor que con el personaje detrás, que es difícil de colocar.

## Empujar muebles: dos fallos pequeños que se tapaban (2026-12-06)

- Ante un "no pasa nada", mirar primero el script de la zona: aquí pedía una tecla mantenida y el motor le daba las recién pulsadas. Comprobar en el ejecutable qué lectura usa cada función (la del inventario y los menús es "recién pulsado"; la que mueve al héroe, "mantenido") en vez de fiarse del nombre que se le puso.
- Un vídeo del original del jugador ahorra mucho: deja ver qué debe pasar (animación del héroe, el mueble que se mueve, la puerta que aparece) antes de tocar nada.
- Las tablas que el ejecutable indexa sin comprobar pueden acabar a media fila; leerlas "solo por filas enteras" pierde datos. Mejor leer lo que haya hasta el final y rellenar el resto con "ninguno".
- Para colocar al personaje en una prueba, usar el sitio exacto del registro del jugador (`--at x,y,z`) y probar varios giros con una captura en cada uno, en vez de adivinar hacia dónde mira.

## Recortar a una forma que el juego no guarda: buscarla en otros datos (2026-12-06)

- El espejo solo guardaba un rectángulo y un borde. Calcular el cristal con la geometría del reflejo (plano, borde, ancho ajustado al rectángulo) **no funcionó**: el dibujo del fondo no coincide con la geometría simplificada del juego (el marco está girado de otra forma).
- **Sí funcionó** dibujar la malla de la escena encima del fondo (`tools/drawViewMeshes.py`): los grafistas dejaron un agujero en la malla donde está el cristal. Rasterizar los triángulos en una máscara pequeña y quedarse con el trozo sin cubrir más grande da la forma exacta, incluso la de un espejo redondeado.
- Al rasterizar triángulos vecinos, ensanchar cada uno medio píxel; si no, quedan rendijas que se leen como "agujero".
- Para recortar en el sombreador con `gl_FragCoord`, bgfx con Direct3D 11/12 y Vulkan da el origen arriba a la izquierda; comprobarlo con capturas de los tres. Atar siempre una textura (aunque sea blanca) a la etapa del muestreador: con Vulkan una sin atar puede fallar.
- Los ajustes hechos a mano (aquí, cuánto recortar la franja del marco) se miden sobre el fondo que de verdad se ve: con los fondos mejorados la franja no mide lo mismo que en el original (16 se quedó corto, 33 se pasó y 22, medido en el fondo del jugador con líneas de prueba dibujadas encima, acertó).
- Revisar **todos** los casos con una hoja de contactos (máscara sobre la captura de cada cámara) antes de dar algo por bueno: así salieron los dos espejos sin agujero y los dos que necesitan un recorte a mano.

## Movimiento de labios propio a partir de otra versión del juego (2026-12-06)

- Otra versión del mismo juego (aquí la de PS2) es una buena guía aunque no se use nada suyo: mostró **qué** mueve (un hueso de mandíbula) y **dónde** (la caja de puntos y la bisagra), y con eso se fabricó lo mismo sobre los modelos de PC, que no lo tienen.
- Antes de inventar quién habla, buscarlo en los datos: en las escenas de radio el héroe pone la animación de hablar o de escuchar en el mismo bloque que cada frase. Los nombres de los archivos de voz engañaban (las `CA_` parecían frases de Carnby y son quejidos).
- Para sincronizar con el audio, preguntar al mezclador en qué punto va la voz y restarle lo que aún no ha salido por los altavoces; no contar el tiempo por fuera, que se desfasa si el juego va lento.
- Para juzgar un cambio pequeño de un modelo (la boca ocupa pocos píxeles en el juego), dibujar el modelo aparte de cerca, con el mismo cálculo, en vez de pelear con la cámara del juego.
- Para que una boca se abra en un modelo que no la tiene, girar la barbilla no basta si los labios comparten puntos: se estira la piel y la boca sigue cerrada. Hay que mirar la malla (dibujar los triángulos con sus números), encontrar la línea compartida, darle al labio de abajo copias de esos puntos y rellenar el hueco con un color oscuro de la misma textura. Ojo con los triángulos sueltos que solo tocan la línea: van con el labio con el que comparten lado, o se abre una grieta.
- Cuando los datos no dicen quién habla, combinar pistas baratas en orden: la animación que el guion da en el mismo momento que la voz, luego el tono de la voz (hombre o mujer, por autocorrelación), y por último "sigue hablando el mismo". Dejar la decisión en el registro de juego para poder corregir casos concretos.
- Reconocer una malla por una parte suya (aquí los puntos de la boca relativos al hueso de la cabeza) en vez de por nivel o archivo: los mismos personajes aparecen en muchos archivos con modelos algo distintos y así se cubren todos de una vez.
- Para enseñar un modelo al usuario, dibujarlo con su textura de verdad (por píxel) o sacarlo del propio motor: un dibujo de colores planos por triángulo no se parece al juego y confunde.
- Abrir una boca bajando solo la mandíbula da una ranura recta (boca de muñeco de ventrílocuo). Parece natural si la barbilla baja con un borde suave (más en el centro que a los lados), el labio de arriba sube un poco, las comisuras se cierran algo y el interior es un rojo oscuro y no negro. Comparar siempre con dónde acaban los labios *pintados* en la textura, no con la malla: pueden no coincidir.
- Antes de decir "todos los personajes", recorrer **todos** los modelos de todos los niveles y sacar una hoja con una cabeza de cada uno (la parte más alta de cada modelo, sin repetidos): mirar solo las escenas que se conocen deja fuera personajes que el juego trata de otra forma (aquí, personas que son objetos del nivel y no personajes).
- Probar cada cara con un dibujo que use el mismo cálculo que el motor y contar lo que sale (puntos del labio, bordes separados): un cero delata enseguida una cara que no se abre.

- Si la versión de PC de un juego quitó algo (aquí las bocas que se mueven), buscarlo en la de otra consola: las mismas escenas pueden traer las órdenes que faltan (quién habla en cada frase). Sacar solo el dato que hace falta, como números en una tabla propia, nunca los archivos.
- Comprobar una tabla así con otra señal independiente (aquí el tono de la voz: hombre o mujer) antes de fiarse: también los datos originales tienen descuidos.

- Un mismo dato leído en varios sitios con un "valor por defecto" distinto en cada uno (0 en una pantalla, lleno en otra) acaba en contradicciones: guardarlo en un solo lugar, el mismo que usa el original, y leerlo siempre con una única función.

- Un valor "por ahora fijo" (aquí, a qué distancia llega un monstruo) apuntado como pendiente acaba dando fallos de tiempos en las escenas: buscar en el constructor de la clase base quién escribe ese campo; con el resultado completo del descompilador se encuentra rápido buscando la escritura `+0xNNN) =`.

- Un fallo que "a veces sí y a veces no" en la música suele ser una carrera entre dos órdenes seguidas: el reproductor guarda una sola petición pendiente y la segunda pisa a la primera antes de que suene. Registrar por separado lo pedido y lo que empieza a sonar lo deja ver en un solo registro; una cola de una petición lo arregla sin cambiar los scripts.

- Cuando un script lee una marca que ningún script parece poner, buscar los bytes de la instrucción que la escribe en los archivos ya descomprimidos (aquí `3E 68 00 0B`, "poner el bit 11 de la variable 104"): apareció en un script al que no llegaba la lista, porque colgaba de un campo de la cabecera (el script de salida del nivel) que se había dejado "sin estudiar". Un campo de cabecera sin estudiar que apunta a código es casi siempre algo que falta en el motor.

- Para saber qué guarda el juego de un objeto al salir de un nivel, seguir la función de "salir del nivel" hasta los métodos virtuales que llama en cada lista (aquí el `+0xC` de cada cosa, que en los actores lleva a su `+0x50`): leer la tabla de métodos de la clase directamente del ejecutable (la dirección que pone su constructor), porque el descompilador no muestra los datos. El empaquetado de bits del guardado dice exactamente qué campos sobreviven y cuáles no (aquí, la posición no).

- Una opción que el jugador ve como una sola (la resolución) debe ser un solo valor: guardar uno por modo hace que al cambiar de modo parezca que cambió sola. Y una lista que ofrece "la del monitor" no debe ofrecer también ese mismo tamaño como fijo.

- Un cerebro (o cualquier lógica) hecho a mano al principio, antes de tener las piezas comunes, se queda atrás cuando luego se copian del ejecutable los demás: conviene volver a él y pasarlo al mismo armazón en cuanto existe, en vez de parchearlo. Aquí el primer monstruo hecho seguía sin buscar camino semanas después, cuando todos los demás ya lo hacían, y el documento lo decía ("sin hacer").
- Antes de ligar una animación o efecto a "cuando aparece", buscar quién llama al método en el ejecutable y en qué estado: aquí la animación de aparecer solo se veía con una de las dos órdenes de los scripts que hacen aparecer a un actor.

- Cuando una función del ejecutable devuelve "ha acabado", mirar todos sus bits: aquí la misma respuesta junta el final de la animación (1, 2) y el de sus grupos y mezclas (× 4), y cada estado mira bits distintos. Tomarla como un solo "acabó" hizo que el héroe se quedara 2 s quieto tras cada disparo.

- Lo que el ejecutable **no escribe** también cuenta: aquí la pose del hueso raíz nunca se rellenaba al animar y se quedaba en el 0 con que se preparó el búfer. Tomar como valor por defecto la posición de reposo (lo "lógico") hacía flotar a un personaje cuya raíz no estaba en el suelo. Al copiar un bucle del ejecutable, mirar qué casos se salta y con qué valor quedan.

- Mejora propia de la luz del juego sin tocar su cálculo: la misma fórmula del ejecutable, que el juego aplica en los puntos de la malla (colores de vértice), se puede evaluar en cada píxel pasando la posición del punto al shader de píxeles. Se mantienen las dos (opción) y el resultado tiene la forma del original, pero con borde limpio a cualquier resolución.
- Texturas pequeñas de modelos antiguos: generar los mipmaps uno mismo (media de 4 píxeles) y pedir filtro anisótropo; la opción se aplica volviendo a crear las texturas.
- En pruebas automáticas, ignorar también la posición del ratón del usuario, no solo sus botones: un menú que reacciona al ratón encima puede cambiar opciones solo.

- Al empezar una partida nueva, borrar **todo** lo que la partida guarda, no solo la estructura principal: aquí las variables de los scripts (los indicadores de "esto ya pasó") vivían en otro sitio y se quedaban de la partida cargada antes. El fallo solo se ve al cargar y luego empezar otra sin cerrar el juego. Para encontrarlo sirvió leer en las partidas guardadas el indicador que pide el script.

- Texturas propias de modelos: nombrarlas por el CRC de sus píxeles (y su tamaño) y no por archivo o modelo. El mismo personaje está en casi todos los niveles: así son 271 texturas distintas en vez de miles, y una sola imagen sirve en todas partes. Al usar la del jugador, tomar la transparencia de la original (ampliada) evita que una imagen sin canal alfa, o con bordes suavizados, rompa los recortes (pelo, rejas).
- Para exportar "todo lo que tiene modelos" sirvió recorrer la carpeta del juego entera e intentar leer un banco de modelos en cada archivo (descartando vídeos, sonidos y fondos por su nombre): menos de 20 s para 1713 archivos, y no se escapa ningún archivo que no se conociera.

- Un efecto que suma y resta (granulado) sin leer la imagen de debajo: dibujarlo dos veces sobre la pantalla, la mitad clara con mezcla de suma y la mitad oscura con resta inversa (`BLEND_EQUATION_REVSUB`). No hace falta una imagen intermedia ni otra pasada de composición. Ojo con la capa final que se borra antes de dibujar: el efecto necesita su propia capa sin borrado.

- Antes de "arreglar" que un ataque no acierta, reproducir la geometría exacta del original: posición y giro de la raíz en el instante del golpe y la prueba de ángulo del exe. Aquí el original también fallaba (el salto del perro es una pasada); lo que faltaba de verdad era otra cosa (la sangre). El desensamblado directo (capstone sobre el exe) resolvió lo que el C de Ghidra escondía: la escala ×4096 y la comparación `≥ 0xF00` no salían en el C.
- El sitio de la raíz de una animación va en el marco con que empezó la animación: si la raíz también gira, el avance de cada fotograma se gira con el rumbo menos el giro acumulado de la raíz, no con el rumbo actual.

- Los apaños provisionales ("de momento, al morir se reinicia el nivel") acaban pareciendo errores al jugador. Dejar en el comentario qué hace el original y con qué dirección, para cambiarlo luego sin volver a investigar.

- Probar solo combinaciones que existen en el juego: en cada nivel, el archivo del personaje que no lo visita es una versión antigua del `DRAM`. Probar a Aline en un nivel de Carnby cargó los datos de Carnby y dio una conclusión falsa ("los dos tienen el mismo quejido"). Mirar en la partida del jugador con qué personaje juega antes de comparar.
- Cuando un registro da algo raro (un "?", un archivo de respaldo cargado), parar y averiguar por qué antes de sacar conclusiones.

- Las tablas de datos con una marca que "casi nunca" se usa (aquí, la de documento que no es libro) esconden fallos que solo ve quien llega a ese objeto. Al leer una tabla, buscar en el exe qué hace cada valor de cada columna y hacerlo todo, aunque solo lo use una fila.
- Para comprobar "¿se puede leer todo?": sacar con un script todas las rutas que nombran los datos del juego (los textos de los scripts de cada nivel y las tablas del inventario) y mirar que existan, en vez de esperar a que el jugador tropiece con una.

- Antes de decir que una parte está terminada, buscar en los documentos del exe todo lo marcado "sin hacer" y comprobar que esté en el plan: lo estudiado y no hecho se olvida si solo queda en las notas del ejecutable.
- Cuando la lógica de un objeto depende de dónde está el jugador (aparecer al acercarse), probarla con un atajo temporal que lo mueva o mate a una hora dada: andar hasta allí en las pruebas automáticas falla porque los monstruos agarran al héroe.

- Un comentario "not done" o "sin hacer" no prueba nada: de cinco detalles apuntados así, tres ya estaban hechos y otro tenía mal el nombre (una "reacción" que era parar la vibración). Antes de planear, leer el código que hay detrás y la función del exe entera, y al acabar algo, borrar o corregir todos los comentarios que lo daban por pendiente.
- Para saber qué datos usan un momento de animación o una función de script: un volcado temporal en el propio motor al cargar cada nivel (con los dos personajes) da la lista exacta; una búsqueda de bytes en los archivos da falsos positivos.

- Al guardar algo que está a medio camino (un monstruo desapareciendo), mirar qué hace el exe con **todos** los campos de ese estado intermedio, no solo con el principal: aquí pasaba a "ausente" pero se olvidaba "oculto". Y prever un arreglo al cargar para las partidas ya guardadas con el fallo.

- Imágenes de menú propias del jugador sin tocar el resto: la imagen grande de los menús (atlas) se hizo el doble de ancha y las propias van en la mitad nueva; cada imagen guarda dos sitios (la del juego y la propia) y encender o apagar es cambiar de lista, sin volver a subir nada a la tarjeta. Una imagen con transparencia sacada del brillo (luz sobre negro, como el logo) debe pasar por la misma conversión al leer la del jugador.

## Icono del programa (2026-12-09)

- Un icono tiene que leerse a 16 píxeles (barra de tareas, explorador): una silueta sencilla con mucho contraste (oscuro sobre una luz) funciona; un paisaje con detalles no. Probar las muestras a 256, 48, 32 y 16 sobre fondo claro y oscuro antes de elegir.
- Dibujarlo con un script (a 2048, reducido con Lanczos y un poco más nítido en los tamaños pequeños) deja el icono reproducible y sin depender de un programa de dibujo; un `.ico` con varios tamaños (16, 20, 24, 32, 40, 48, 64, 128, 256) evita que Windows lo escale mal.
- En Windows, SDL3 usa como icono de la ventana el primer icono de los recursos del `.exe` (`EnumResourceNames` con `RT_GROUP_ICON`): basta un `.rc` con el icono en el proyecto de CMake, sin código. El mismo `.rc` puede llevar `VERSIONINFO` con la versión de la compilación (las definiciones de CMake llegan también al compilador de recursos).

## Luces que lo alumbran todo sobre una malla tosca (2026-12-09)

- Si el fondo se ilumina por una malla 3D aproximada (luz en sus puntos, imagen iluminada sumada encima), una luz que llega igual a toda la malla (un relámpago) dibuja la forma de la malla donde no coincide con el dibujo: el cielo dentro del cono tosco de una torre. Una luz que se apaga dentro de la malla (una linterna) casi no lo muestra. Para un destello general, mejor iluminar toda la imagen a la vez que la malla.
- Buscar "el cielo" por continuidad de color desde el borde de arriba funciona en exteriores, pero en salas con paredes lisas se extiende por paredes enteras: medirlo en todas las cámaras antes de fiarse de una regla así.
- Para cazar un suceso que llega al azar (un relámpago) en una prueba automática, muchas capturas seguidas y quedarse con las más claras; si no aparece ninguno, apuntar en el registro cuándo ocurre antes de pensar que el cambio no funciona.

## La música en su propio reloj (2026-12-09)

- Un secuenciador de música (notas que se lanzan en su momento) no debe avanzar por fotogramas: cualquier fotograma lento (cargar una imagen) la deja muda y luego la retrasa. Como hacían los juegos de la época con un temporizador, mejor un hilo que la avance por el tiempo real.
- Para que el juego siga mandando (pausa, vídeos), basta con que cada fotograma diga "puede sonar"; el hilo sigue mientras el fotograma anterior lo dijo. Así un fotograma lento no la para y la pausa sí, sin enumerar todos los estados del juego.
- Al pasar algo a otro hilo, revisar todo lo que toca: aquí, la caché de sonidos cargados, el mezclador y el registro de juego necesitaban su cerrojo.

## Llevar un motor con bgfx y SDL3 a Linux (2026-12-09)

- **Compilar en WSL** (Ubuntu dentro de Windows) con el código en `/mnt/d` y la carpeta de compilación en el disco de Linux: así se prueba sin otro ordenador. El Vulkan de WSL por software es lento; con Dozen (Vulkan sobre Direct3D 12) va con la tarjeta.
- **Finales de línea**: los shaders que lee `shaderc` deben tener LF (un `.gitattributes` con `eol=lf`); con CRLF, en Linux falla el `#include`.
- **Rutas del juego**: un juego de Windows nombra sus archivos con `\` y mayúsculas cualquiera. Una sola función que traduzca la ruta (barras y búsqueda sin mayúsculas, con lo leído de cada carpeta guardado) en los pocos sitios donde se abren archivos es mejor que cambiar todos los nombres.
- **bgfx en Linux** necesita la pantalla y la ventana nativas (X11: `ndt` + número de ventana; Wayland: `ndt` + superficie y `NativeWindowHandleType::Wayland`). Sin ellas `bgfx::init` falla sin decir nada.
- **OpenGL en bgfx**: pedir 3.3 (`BGFX_OPENGL_VERSION 33`) y compilar los shaders con el perfil 150 (el 330 no lo acepta el optimizador de `shaderc`); el 2.1 por defecto sale mal. Todo lo que lee una imagen dibujada por el propio motor, o usa `gl_FragCoord`, debe tener en cuenta que OpenGL cuenta desde abajo (`originBottomLeft`): darle la vuelta en el shader solo con `BGFX_SHADER_LANGUAGE_GLSL`, y pasar desde la CPU los rectángulos contados desde abajo con la altura negativa (así el shader no cambia).
- **Paquete portable de Linux**: `.tar.gz` (guarda la marca de ejecutable), el runtime de C++ dentro (`-static-libstdc++ -static-libgcc`), las `.so` junto al programa con `RPATH $ORIGIN`. Comprobar con `ldd` que solo pide bibliotecas del sistema básicas, y con `objdump -T` qué glibc necesita (aquí 2.38: Linux de 2023 en adelante).

## Paquetes de texturas (.texture) y su descarga (2026-12-09)

- Lo mismo que en Alone y Time Gate: un ZIP **sin comprimir** (las imágenes JPG/PNG ya lo están) con las mismas carpetas que `UserData`; el juego lee cada imagen directamente del archivo con su índice, sin extraer nada. Una sola función "imagen del jugador" (suelta primero, luego los paquetes por orden de nombre) en vez de tocar cada sitio que lee imágenes.
- Leer el índice al arrancar y abrir el archivo en cada lectura permite leer desde varios hilos sin cerrojos.
- La descarga desde Google Drive: `drive.usercontent.google.com/download?id=<id>&export=download&confirm=t` con curl. Se baja a un `.part` y solo se guarda si mide exactamente lo esperado y empieza por `PK` (si no, Drive devolvió una página).
- C++: `std::vector<uint8_t> end(size_t(tail));` es una declaración de función ("most vexing parse"); usar `static_cast` o llaves.

## Llevar el motor a macOS sin tener un Mac (2026-12-10)

- **Compilar y probar en los Mac de GitHub** (Actions, `macos-15`), como en Alone: una rama `mac-build` del repositorio público lanza la comprobación, y otra acción añade el paquete de Mac a cada release. Sin los datos del juego (nunca se suben), el juego se detiene antes de dibujar: por eso una opción propia, `--check-renderer`, arranca el renderizador con una imagen de prueba hecha por el programa (barras de colores), dibuja un segundo, guarda la captura y sale; la captura se baja como artefacto y se mira.
- **Shaders de Metal**: `shaderc` de bgfx los traduce también en Windows (`--platform osx --profile metal`), así que se comprueban antes de ir al Mac. Pero el resultado es código Metal que el Mac compila al usarlo: en el Mac de GitHub se saca ese código de cada cabecera (va tras su longitud de 32 bits, empieza por `#include <metal_stdlib>`) y se compila con `xcrun -sdk macosx metal` (`tools/checkMetalShaders.py`). Así se prueban todos, también los que la imagen de prueba no usa.
- **La ventana para bgfx en macOS**: crear la ventana de SDL3 con `SDL_WINDOW_METAL` y darle a bgfx la capa de `SDL_Metal_CreateView` + `SDL_Metal_GetLayer`. No hace falta Objective-C (en Alone se usó un `.mm` que hacía lo mismo). Con `SDL_WINDOW_HIGH_PIXEL_DENSITY` la capa va a los píxeles reales de las pantallas Retina, y el tamaño para bgfx sale de `SDL_GetWindowSizeInPixels`.
- **FFmpeg para Mac**: no hay compilaciones LGPL listas como las de BtbN. Se compila en el Mac desde el código de ffmpeg.org (comprobado con su SHA-256) con `--disable-everything` y solo lo que usa el juego (el demultiplexor `bink` y los decodificadores `bink`, `binkaudio_rdft` y `binkaudio_dct`, más swscale y swresample), una vez por procesador (`-arch arm64` y `-arch x86_64`, el de Intel sin NASM) y unido con `lipo`. `--install-name-dir=@rpath` y el programa con `@executable_path` las buscan a su lado. Antes de ir al Mac, las mismas opciones se probaron en WSL con un pequeño programa que decodifica todos los fotogramas: los 51 vídeos sin errores.
- **zlib en macOS**: definir `Z_HAVE_UNISTD_H` fuera de Windows; el compilador de Apple no acepta `lseek` y compañía sin su declaración.
- **Un archivo que el `.gitignore` de una biblioteca esconde** (`sdltargets.cmake` de SDL, que coincide con `*Targets.cmake`) se añade a mano con `git add -f`, y hay que repetirlo en cada copia del repositorio: el `git add -A` del repositorio público se lo saltó, y quien lo clonaba no podía compilar. Comparar `git ls-tree -r --name-only` de los dos repositorios encuentra estas diferencias.

## Llevar el motor a Android (2026-12-10)

- **Un solo programa**: Android abre una biblioteca (`libmain.so`) desde la parte Java de SDL. El launcher y el juego se compilan juntos en ella: el launcher (`launcherMain`) corre primero con su propia ventana y, al pulsar Jugar, la cierra y el juego sigue en el mismo proceso. Al juntarlos salen choques de nombres que en dos programas no existían (implementaciones de `stb_image`, tipos con el mismo nombre): hacer privadas las implementaciones (`STB_IMAGE_STATIC`) y renombrar.
- **Shaders sin `shaderc` en la compilación**: con el NDK no se compila la herramienta de bgfx. Se compilan antes en el PC (`tools/makeAndroidShaders.py`: ESSL 300 para OpenGL ES y SPIR-V para Vulkan) y se guardan como cabeceras en el repositorio.
- **FFmpeg para Android**: el mismo FFmpeg pequeño que en macOS (solo Bink), compilado en WSL con el NDK para Linux (`--target-os=android`, arm64, API 24) y con `-Wl,-z,max-page-size=16384` para los móviles con páginas de 16 KB (Android 15). Sus `.so` van en `jniLibs` del Gradle.
- **La superficie de la ventana cambia** al volver de segundo plano: comparar cada fotograma la de `SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER` y, si cambió, darla otra vez a bgfx (`setPlatformData` y `reset`).
- **Mando táctil como mando virtual de SDL** (`SDL_AttachVirtualJoystick`): los dedos mueven sus botones y ejes y el juego lo lee como un mando real, con las mismas acciones. Tamaños en unidades de densidad (`SDL_GetWindowDisplayScale`, 1/160 de pulgada) y no en píxeles, para que tengan el mismo tamaño en el dedo en cualquier pantalla; en las bandas negras del lado de la imagen 4:3 cuando caben. La cruceta (control de tanque) y un stick, como en Alone.
- **El dedo como ratón, hecho por el programa**: con `SDL_HINT_TOUCH_MOUSE_EVENTS` apagado, los toques que no caen en el mando se convierten en un clic propio. Así un toque sobre un botón no pulsa también el menú que hay debajo, y un toque que empieza y acaba entre dos fotogramas no se pierde (cuenta como pulsado en el fotograma en que llegó). Leer el botón del ratón "pulsado ahora" con un toque rápido falla.
- **Orientación**: la pista `SDL_HINT_ORIENTATIONS` se aplica al crear cada ventana. El launcher, con ventana redimensionable y vertical y horizontal permitidos, gira con el móvil; el juego crea su ventana solo con horizontal. En el manifiesto, `fullUser` para no forzar nada al arrancar.
- **Launcher en vertical** sin rehacerlo: la misma escala en las dos posiciones (las letras se hacen una vez), un diseño en columna del ancho de la pantalla para la pantalla principal y los paneles siempre en el centro del diseño apaisado.
- **Resolución por defecto en el móvil** más baja que la pantalla (720 de alto), como en Alone: la de la pantalla entera es demasiado para muchos móviles.

## La capa de menús no debe escribir la transparencia (2026-12-10)

- Al dibujar una capa semitransparente sobre la imagen final, usar solo `WRITE_RGB`. Si también se escribe el canal alfa, la imagen de la ventana queda con alfa menor que 1 y, según la API y el modo (Vulkan en pantalla completa en Windows), el sistema la compone transparente y se ve el escritorio detrás. En ventana no se notaba.
- En un menú que se maneja con ratón y con mando, el ratón solo debe cambiar la elección cuando se mueve: si cuenta "estar encima", un puntero quieto anula cada pulsación del mando. Un registro con lo que recibe el menú distingue "no llega" de "llega y algo lo deshace".

## Un esquema de mando con líneas que no se cruzan (2026-12-10)

- Para señalar los botones de un dibujo de mando, poner cada etiqueta a la altura de su botón y luego separarlas lo justo (pasada hacia abajo y otra hacia arriba con un espacio mínimo). Repartirlas a la misma distancia sin mirar el botón cruza casi todas las líneas.
- Si dos botones están a la misma altura, la etiqueta de arriba va al más lejano: así sus líneas no se cortan.
- Las líneas deben dibujarse después de la imagen; si la capa pinta primero las formas y después los rectángulos con textura, hace falta un modo "encima".
- El dibujo propio va dentro del ejecutable con su transparencia: al leerlo, no forzar el alfa a opaco como se hace con los fondos.

## FFmpeg solo con lo necesario, también en Windows (2026-12-10)

- Para reproducir un único formato (aquí Bink), compilar FFmpeg con `--disable-everything` y activar solo su demuxer y decodificadores (más `protocol=file`, swscale y swresample) deja las cinco bibliotecas en unos 4 MB, en vez de unos 110 MB de una compilación completa. Vale para todas las plataformas.
- En Windows no hace falta MSYS2: se compila en WSL con MinGW-w64 (`--target-os=mingw32 --cross-prefix=x86_64-w64-mingw32-`, con `-static-libgcc`). Las DLL resultantes solo importan KERNEL32, msvcrt y bcrypt, y Visual Studio enlaza con las bibliotecas de importación que `dlltool -d <x>.def` hace a partir de los `.def` que instala FFmpeg.
- Comprobar las dependencias de las DLL nuevas con `objdump -p | grep "DLL Name"` antes de publicar: una `libgcc_s_seh-1.dll` o `libwinpthread-1.dll` que falte en el equipo del jugador impide abrir los vídeos.

## bgfx: el borrado de una vista con recorte (2026-12-10)

- En bgfx, el borrado de una vista (`setViewClear`) respeta su `setViewScissor` en Vulkan y Direct3D 12, pero no en Direct3D 11. Si una vista con recorte es la única que borra una imagen, lo que queda fuera del recorte guarda basura de la memoria de la tarjeta (en un juego, trozos de otras texturas). Solución: una vista anterior sin recorte, que no dibuja nada y solo borra (`touch`).
- Probar los cambios del dibujo en todas las API: este fallo solo se veía en dos de las tres.

## Ediciones de otros idiomas: compararlas enteras (2026-12-10)

- Una traducción no tiene por qué parecerse a otra: la española de *The New Nightmare* cambia solo voces, vídeos y el ejecutable (y trae sus textos en un archivo aparte), mientras que la francesa cambia también niveles, objetos, libros y menús, y no trae esa carpeta. Comparar cada edición entera con la base, archivo por archivo (tamaño y CRC), y guardar aparte solo lo que cambia.
- En la tabla de archivos conocidos de un launcher, no dar por hecho que lo que falta en la lista de cambios de una edición es igual al de la base: también puede faltar en esa edición. Leer la instalación entera.
- Los juegos de PC que vienen de consola guardan a veces los textos de la consola con códigos de botón; si la edición no trae los de PC, cambiarlos por los nombres de las teclas que usa el propio ejecutable de ese idioma.

## Saber si cambió lo que se dibuja: no por la dirección en memoria (2026-12-10)

- Guardar "de qué objeto son las texturas que tiene la tarjeta" con un puntero falla si el objeto se sustituye en el mismo sitio (una variable que se reutiliza): la dirección no cambia y las texturas viejas se quedan. Al cambiar el contenido, olvidar también lo guardado para esa dirección (o guardar un número que cambie con cada carga).

## Paquetes de idioma: otra edición encima de la del jugador (2026-12-10)

- Si una traducción cambia archivos del juego con **los mismos nombres** (voces, niveles, vídeos y el ejecutable), basta una capa encima: un ZIP sin comprimir con los archivos de esa edición que se lee antes que la carpeta del juego. Para que sirva encima de cualquier edición, meter todo archivo que **no sea igual en todas** (no solo lo que cambia frente a una), sacándolo de la tabla de archivos conocidos del launcher.
- Todo tiene que pasar por una sola función de lectura: los sitios que abrían archivos por su cuenta (WAV con `SDL_LoadWAV(ruta)`, vídeos con FFmpeg) se saltaban la capa. Los WAV se leen a memoria y se abren con `SDL_LoadWAV_IO(SDL_IOFromConstMem(...))`.
- FFmpeg lee un vídeo de dentro de un ZIP sin extraerlo con un `AVIOContext` propio (`avio_alloc_context` con funciones de leer y buscar sobre el trozo del ZIP, que responden a `AVSEEK_SIZE`): sirve cualquier archivo guardado sin compresión. Al cerrar, liberar el búfer y el contexto aparte (`avformat_close_input` no los libera).
- El idioma de la edición no se puede sacar de un archivo de la instalación (el `goggame-*.info` de GOG) cuando hay un paquete encima: sale del ejecutable que se usa.

## Las pausas del original que viven dentro de una función (2026-12-10)

- Cuando una función del ejecutable lleva su propio bucle (una caja de pregunta, un fundido a negro), el juego entero queda parado mientras tanto: solo dibuja y lee teclas. Al rehacerla como un estado que dura varios fotogramas, hay que parar a mano todo lo demás (monstruos, scripts, el héroe), o seguirán moviéndose. Y al acabar, el original sigue **en el mismo fotograma**: no añadir esperas propias después.
- Mirar el orden de las cosas dentro de un fotograma del original (aquí: la escena antes que el héroe y que el dibujo); un fotograma de diferencia basta para que se vea algo que el original nunca enseña.
- Para saber si falta algo por hacer, en vez de probar el juego entero: contar todos los códigos que aparecen en los datos (órdenes de escenas, funciones de scripts, momentos de animaciones) y compararlos con los que atiende cada función del ejecutable que los lee, y con los que atiende el motor propio. Así salieron los momentos de los objetos con modelo (los tentáculos de una planta), que nadie había echado en falta.
- Antes de rehacer un efecto que parece faltar, buscar **byte a byte** en el ejecutable quién lee la variable que cambia: Ghidra puede no ver lecturas, y a veces nadie la lee (restos de la versión de consola); entonces no hay nada que hacer.
- Una cola de órdenes del original puede **perder** órdenes a propósito: cada orden mira el estado actual y la que no encaja se descarta. Cumplir las órdenes al momento, sin ese estado intermedio ("llegando"), cambia lo que pasa (aquí, dos monstruos que el script parecía quitar seguían en el juego).
- Con tres ángulos, el orden de los giros importa y casi nunca se nota: la mayoría de las cosas solo giran sobre un eje. Comprobar con una que gire en los tres, y usar para dibujar el mismo camino que usa el original para dibujar (aquí, el del esqueleto), no otra matriz que tenga para otra cosa.
- No usar un valor del juego (la vida −1) como marca de "aún sin dar" si ese valor puede salir jugando: una vida baja de 0 con un disparo fuerte. Una marca aparte cuesta lo mismo y evita monstruos inmortales.
- Repasar **todas las clases a la vez** con una tabla (comportamientos que tiene el ejecutable frente a los nuestros, métodos de herida, de muerte y de efectos por su tabla de métodos) encuentra en una tarde lo que, monstruo a monstruo y jugando, saldría a lo largo de semanas. Las tablas de métodos de clase son la lista completa de lo que hay que mirar.
- Un monstruo que "no hace nada raro" puede tener vacíos que el original también tiene (aquí, el Triceraptor que alterna entre quieto y perseguir cuando el mapa de caminos no une su punto con el del héroe): comprobar en el ejecutable antes de "arreglarlo".
- Si un efecto "no aparece" porque su número de modelo es mayor que los modelos del banco, no es un dato roto: el número pasa por una **tabla de traducción** del banco. Comprobar cada camino de creación de objetos (aquí los actores usan el número directo y los efectos una tabla); el mismo descuido había dejado otro efecto dibujado con un modelo equivocado que "parecía bien".

## Jugar desde las imágenes de los CD, sin instalar (2026-12-10)

- Si el jugador tiene el juego en imágenes de CD, no hace falta extraer nada: una capa de lectura más (como los paquetes de idioma) que responde por la carpeta del juego con los archivos de las imágenes. Así no se escribe nada en disco y se respeta la regla de no tocar la copia del jugador.
- Leer ISO 9660 es poco código: el descriptor del sector 16, la carpeta raíz y sus fichas (cada ficha no cruza de sector: un largo 0 salta al siguiente). Para `.bin` basta probar las dos posiciones de los datos en un sector de 2352 bytes (16 en MODE1, 24 en MODE2) buscando "CD001"; el `.cue` solo hace falta para saber qué `.bin` es (buscar su nombre sin mirar mayúsculas).
- El instalador de InstallShield 5 (`DATA1.HDR`/`.cab`) también es sencillo, y cada archivo trae su MD5: con eso se comprueba la lectura entera sin tener nada con qué comparar.
- Varias copias del mismo archivo en distintos CD pueden **no ser iguales** (aquí el CD3 traía niveles en inglés que el instalador tiene en ruso): comparar antes de decidir cuál gana, en vez de suponer que el último disco es el bueno.
- El tamaño del ejecutable no basta para saber la edición (la rusa mide lo mismo que la inglesa): mirar algo de su contenido, como el primer texto de una tabla conocida.
- La correspondencia entre códigos de letra y letras de una fuente puede estar en el ejecutable, no en la fuente: buscarla por su contenido (la parte ASCII es la misma en todas las ediciones) en lugar de suponer Latin-1.

## Otra tienda, casi la misma edición (2026-12-11)

- Antes de decir si una versión de otra tienda (Steam) es compatible, compararla archivo a archivo con una conocida: aquí era la misma de GOG salvo 17 bytes del ejecutable y un archivo que esa edición no lee. Mirar qué hacen los bytes distintos (aquí, un arreglo de la tienda para el renderizador original) dice enseguida si importan para un motor propio, que solo lee datos.
- Una tabla de archivos conocidos tratada como "ediciones" (bits) admite una edición nueva sin tocar el resto: los archivos comunes pasan a llevar también su bit, y "igual en todas" se compara con una constante (`kEveryEdition`), no con la lista escrita a mano en cada sitio.
- Al regenerar una tabla así, compararla con la anterior quitando lo nuevo: debe salir idéntica. Aquí destapó que la instalación de una edición había cambiado de idioma desde la última vez.
- Steam deja dicho dónde instaló cada juego en la entrada de desinstalación de Windows (`Steam App <número>`); como reserva, sus bibliotecas (`libraryfolders.vdf`) y el `appmanifest_<número>.acf` de cada una. La detección automática solo debe elegir carpeta si el jugador no tiene una; elegirla a mano tiene que seguir funcionando.

## Imágenes de CD de otra edición: los nombres recortados (2026-12-11)

- Un lector de ISO 9660 que solo lea la lista principal puede ver nombres recortados a 8 letras con sufijos inventados (`VIE_001F.DCG`): muchos CD de la época llevan los nombres reales en la lista Joliet (descriptor suplementario con `%/@`, `%/C` o `%/E`, nombres en UTF-16 big endian). Leer Joliet cuando está y la lista principal si no.
- Dos ediciones del mismo juego en CD pueden repartir los archivos de forma distinta (un instalador comprimido en una, los archivos sueltos en otra): mapear cada forma conocida a la carpeta del juego, en vez de suponer una sola.
- Las versiones digitales suelen ser el CD con el ejecutable retocado (quitar la comprobación del CD, arreglos para tarjetas modernas): unos pocos bytes. Compararlas byte a byte y mirar qué hace el cambio dice si importa para un motor propio.

## Pruebas automáticas: ninguna ventana (2026-12-11)

- Un modo de pruebas que no roba el foco ni oye el teclado también debe evitar las ventanas modales (mensajes de error): una ventana así para la prueba hasta que alguien la cierra y molesta a quien usa el equipo. En ese modo, los errores van solo al registro.

## Ediciones con el mismo ejecutable de tamaño (2026-12-11)

- Dos traducciones pueden tener ejecutables del mismo tamaño (la española y la portuguesa): reconocer la edición por un texto propio del ejecutable (el primero de una tabla conocida), no por el tamaño.
- Una traducción puede renombrar o quitar archivos de voz: la tabla de archivos conocidos debe admitir archivos que solo tiene una edición, y para una edición desconocida comprobar solo los de la edición base.

## Paquetes descargables con versiones (2026-12-11)

- Al publicar una versión nueva de un paquete opcional (los fondos mejorados), no darlo por "no instalado" si el jugador tiene la anterior: avisar (un punto en el botón) y dejarle elegir entre actualizar o quitarlo; la vieja sigue funcionando mientras tanto y solo se borra cuando la nueva llegó entera.
- Antes de cambiar el enlace, comprobar que el servidor da el archivo y no una página de aviso: pedir los primeros bytes (`curl -r 0-3`) y mirar la firma (`PK` en un ZIP) y el tamaño total de `Content-Range`.

## Compilar los paquetes en GitHub (2026-12-11)

- Que el servidor compile y adjunte los paquetes al publicar una versión (una acción por sistema, la llave de Android como secreto del repositorio) deja libre el PC, no depende de que el equipo local tenga la llave a mano y tarda lo mismo para cada versión.
- Probar la acción antes en una rama propia (un `push` a esa rama la lanza, sin adjuntar nada) y comparar la firma del `.apk` que sale con la de uno firmado en local (`apksigner verify --print-certs`): Android solo actualiza una app firmada con la misma llave.
- Los equipos del servidor cambian solos de versión de Visual Studio: buscar el instalado con `vswhere` y usar su propio CMake, en vez de fijar un generador.
- Los scripts que se ejecutan en Linux (`gradlew`) necesitan el permiso de ejecución guardado en Git (`git update-index --chmod=+x`). En Windows, con `core.filemode=false`, `git apply` no aplica ese cambio de permiso de un parche: hay que repetirlo a mano en el otro repositorio.

## Pantalla ancha en un juego de fondos fijos 4:3 (2026-12-11)

- Agrandar la imagen 4:3 al ancho de la pantalla y elegir qué franja vertical se ve funciona mejor que estirar o inventar los lados: no hace falta pintar nada nuevo. Se mueve toda la escena (fondo, modelos, luz, primer plano) con un solo desplazamiento en el dibujo final; los textos y menús quedan aparte, en su caja 4:3.
- La franja debe seguir al héroe con una zona tranquila (si no, la imagen se mueve con cada paso), saltar al cambiar de cámara y, sobre todo, tener un límite duro: proyectar la cabeza y los pies y no dejar nunca que salgan de lo que se ve. Sin ese límite, en cámaras con el héroe muy cerca de la cámara se le cortaba la cabeza.
- Inclinar la franja un poco hacia donde apunta la linterna ayuda en un juego de linterna: el jugador ve lo que alumbra.
- Para las pantallas que deben quedar 4:3 (inventario, mapa, vídeos), la misma imagen reducida a 32 × 24 y agrandada por la tarjeta, oscurecida, da unos lados borrosos sin coste. Ojo: el borrado de color de una vista ignora el recorte (scissor) y se come esos lados; hay que apagar el borrado de color de la vista de la imagen cuando hay lados.
- Pasar de 16:9 a pantallas más anchas (21:9) agrandando aún más la imagen deja ver muy poca altura: mejor tope en 16:9 y lados borrosos más allá.
- Los vídeos de un juego de 2001 suelen venir ya con franjas negras dentro (aquí 640 × 320 en una pantalla 4:3): en 16:9 se agrandan al ancho como la escena y caben enteros. Decidirlo por la altura real de cada vídeo deja en 4:3 los que no caben (un logo a pantalla entera).
- En las escenas del juego (las que ponen bandas de cine), la franja debe ir al centro, que es como el juego las encuadra. Primero se hizo con un movimiento suave y se cambió a de golpe: mientras se movía se veía el borde de las bandas un rato, peor que el salto (que coincide con el corte a la escena). En cambio, el límite que mantiene al héroe dentro de la vista también tiene que ser suave (rápido, pero no inmediato); si no, al acabar la escena la imagen salta.

## El haz de la linterna visible en el aire (2026-12-11)

- En un juego de fondos fijos con una malla de la escena por cámara, el haz en el aire sale barato: se recorre la línea de mirada de cada píxel desde la cámara hasta la malla (32 pasos, con un desfase distinto en cada píxel para que no salgan bandas) y se suma cuánto pasa dentro del cono. La profundidad de la malla se guarda en el alfa de la imagen de la luz que ya se dibujaba; los modelos escriben solo ese alfa, así tapan el haz sin cambiar la luz.
- Sin la profundidad de los personajes, el haz y el polvo se dibujaban encima de la espalda del héroe: se notaba al momento que era falso.
- Con la misma fórmula que ilumina, la linterna apuntando a la cámara dejaba un velo blanco sobre toda la imagen. Hay que concentrar el haz en su centro, apagarlo antes que la luz (aquí al 60 % del alcance), quitarlo junto a la cámara, atenuarlo al mirar hacia la lámpara y saturarlo suave (1 − e^−x).
- Las motas de polvo flotando en el haz (de 1 o 2 píxeles, del mismo tamaño) parecían pegatinas en un juego de cámaras fijas con personajes pequeños en pantalla: se quitaron. Antes de añadir partículas así, probar con una captura de cerca.
- El destello de la linterna del juego (una imagen de 64 píxeles agrandada a 96) se muestra un poco aunque la linterna apunte de lado o al suelo: a 640 × 480 pasaba por un brillo, a 1080 se ve como una mancha borrosa pegada al cuerpo. Basta con mostrarlo solo cuando apunta de verdad a la cámara (una curva suave entre 0,5 y 0,9 de ese "mirar a la cámara").
- Varias mejoras de la misma cosa (aquí la luz fina, el haz y el destello de la linterna) mejor en una sola opción: el jugador no tiene que entender cada pieza.
- La luz "a trozos" en los personajes de 2001 tenía dos causas. En la cara, las normales: que en un modelo de pocos triángulos cambian bruscamente de un punto al vecino. Mezclar cada normal con las de sus vecinos (contando como uno los puntos en el mismo sitio, por las costuras de la textura) dos veces lo arregla. Probar cada idea con una comparación de cerca antes de seguir: dos de las tres primeras no cambiaron nada.
- Para suavizar el paso de la luz a la sombra sin aclarar todo (y perder el ambiente oscuro), ((f + w) / (1 + w))² en vez de (f + w) / (1 + w): el centro de la zona iluminada queda igual y solo el borde se vuelve gradual.
- Una linterna que no alumbra la mano que la sostiene se ve rara: un poco de luz alrededor de la lámpara (70 cm, débil) lo arregla.
- La otra causa, en el codo y el cuello: el juego ilumina cada punto desde la posición de su hueso, así que la luz salta donde cambia el hueso. Iluminar desde cada punto no sirve aquí (la luz propia del héroe está casi dentro de su cuerpo: desde la piel queda detrás y lo deja a oscuras); mezclar esas posiciones de hueso con las de los vecinos (cuatro veces) da el paso gradual y conserva la luz del juego.
- Probar siempre con los dos personajes, de frente a la cámara y en las mismas posturas: con uno solo de espaldas no se ve la mitad de los problemas.
- Antes de corregir un "corte" en la piel, aislar la causa: pintar el modelo de un color liso (sin textura) separa la luz del dibujo. En el hombro de Aline los colores de la textura a los dos lados de la unión eran iguales (medido en el registro) y el corte venía de la luz; igualar el color de las costuras de la textura no cambió nada y se quitó. Si tras varias pruebas no hay mejora visible, dejarlo: el resto de la mejora ya era claramente mejor.

## La música de otra consola escondida en los archivos de PC (2026-12-12)

- Los ports de esa época suelen traer datos de las otras versiones sin usar. Antes de pedir imágenes de disco, comparar archivos: aquí los de música eran idénticos en PC y Dreamcast y llevaban al final los instrumentos de Dreamcast (`SMPB`), que el PC salta. La opción no necesita nada del jugador.
- Para un chip de sonido, los emuladores de código abierto son la mejor documentación de los tiempos de sus envolventes y de su filtro: se leen como referencia y se escribe el código propio.
- Antes de afirmar qué falta, recorrer todos los datos: contar qué eventos, controles e instrumentos se usan de verdad. Así salieron el filtro (1.090 de 1.228), las subidas lentas y 19.180 desviaciones de tono; y se vio que el eco del chip casi no se usa (lo que se había dado por hecho al principio).
- La altura de una muestra se puede deducir mal por una octava. Si las dos versiones comparten grabaciones (aquí los ambientes), comparar su largo y la nota en que cada una la toca resuelve la octava sin escuchar.
- Un campo cuyos valores van 0, 1, 2, 3... en orden dentro de cada archivo es un índice, no un parámetro: mirar la distribución de un campo antes de darle un sentido.
- Grabar en un WAV la mezcla de la música durante una prueba (aunque vaya sin sonido) permite medir lo que se cambia (volumen, agudos, notas fijas) sin molestar al jugador. Para lo que solo pasa jugando (una música que empieza tras una escena de la historia), grabar la salida de Windows mientras el jugador juega.
- Una nota «colgada» se buscó primero en la partitura (notas sin soltar al saltar de sección): no había ninguna en 2.376 marcas. Comprobarlo con los datos antes de dar una causa por buena.

- Un efecto suave calculado a baja resolución (el haz en el aire a 640 × 480) no se nota por dentro, pero sí en su corte contra un objeto que lo tapa: los escalones de la rejilla aparecen en el contorno. Calcularlo al doble con la profundidad fina mejora pero no basta: con antialiasing el modelo tiene un borde suave y un efecto que lo corta con un sí/no por píxel lo vuelve a dentar. Leer varias profundidades por píxel y contar en cada paso la parte que ve hasta ahí da un corte suavizado por el mismo precio que uno solo.

- Una lista de archivos de referencia hecha desde una instalación que ha cambiado de idioma puede llevar restos del idioma anterior (el instalador no borra lo que el nuevo no trae). Comprobarla con la lista de archivos del propio instalador (en GOG, `goggame-galaxyFileList.ini`) o con una instalación nueva antes de dar un archivo por obligatorio.

- Las traducciones hechas por terceros a veces meten palabras enteras dibujadas en la fuente, en el hueco de un carácter que no se usa (la rusa de este juego: 'ї' = "ПРИЦЕЛ"). Un lector de fuentes que deduce las filas de la hoja por el orden de los dibujos se equivoca con ellos: mejor agruparlos también por su altura en la imagen. Y los textos propios del motor tienen que caber en todos los idiomas: medir el más largo y achicar si no cabe, en lugar de suponer el ancho del inglés.

- Para cambiar los botones de un mando, mejor "elige la acción y pulsa el botón que la hará" (con unos segundos de espera a la vista y los dos botones cambiándose la acción) que ir pasando acciones en cada botón: con el mando los botones de aceptar y volver del menú también son botones de juego, y así el menú no se los come mientras espera.

- Un efecto añadido que se apoya en un dato del juego hecho para otra cosa (el foco en la muñeca, pensado para alumbrar el escenario) puede verse mal en lo nuevo: el haz visible tiene que salir de donde el ojo espera (la lente). Usar para cada efecto el punto que le corresponde, aunque el juego no lo necesitara.

- Al colocar un objeto con esqueleto, mirar qué punto del modelo pone el juego en el sitio del objeto: puede ser su primer hueso, no el origen del modelo. Si casi todos los modelos tienen ese hueso en el origen, el error solo se ve en uno (aquí, un arma que quedaba medio escondida tras un mueble). Para encontrar los casos, listar los modelos cuyo primer hueso no esté en el origen.

- En un juego con control de tanque, el movimiento libre en el stick no gusta a todos: hay jugadores que quieren el tanque en el stick porque la cruceta de su mando es incómoda. Basta una opción que convierta el stick en cuatro "botones" pasado la mitad (como la cruceta), y conviene ponerla donde ya se ve qué hace el stick (aquí, su etiqueta en el dibujo del mando, que se elige y cambia).

- Si la máquina de scripts propia pone un límite de instrucciones por fotograma (para no colgarse) y la original no lo tiene, un script que espera dando vueltas a una pregunta ("¿sigue sonando la voz?") se muere en la nuestra y en la original solo congela un momento. Las funciones por las que se espera así tienen que dejar acabar el fotograma mientras la respuesta no cambie.

- En Windows, un programa abierto por un launcher que se cierra enseguida puede no conseguir ponerse delante cuando por fin muestra su ventana, y el mando no le llega hasta un clic. Dos redes: el launcher llama a `AllowSetForegroundWindow` con el identificador del proceso nuevo y el juego, solo la primera vez que se muestra, se pone delante con `SDL_HINT_FORCE_RAISEWINDOW`. Si el launcher incluye `windows.h` y sus macros chocan con nombres propios, basta declarar esa función sola. Aun así, cuando la cadena de programas es más larga (un depurador que abre el launcher), un solo intento puede fallar: mejor reintentar unos segundos mientras la ventana no haya tenido nunca el foco, parar en cuanto lo tenga y apuntar en el registro cuándo gana y pierde el foco, para distinguir "no ve el mando" de "no tiene el foco".

- Un objeto plano hecho con dos caras pegadas (una foto con su reverso) solo se ve bien si se quita la cara de atrás, como hacía el original con `GL_CULL_FACE`; dibujando las dos, se pelean por la profundidad y salen trozos de la de atrás. Para saber qué orden de vértices es "delante" en el motor nuevo, basta probar las dos opciones con un personaje: con la mala se ve su interior (la cara en la nuca). En un reflejo con espejo (matriz de determinante −1) el orden se invierte.

- Un estado temporal que se pone al empezar algo (no recibir daño mientras un monstruo corre a su sitio) y se quita al acabarlo se queda puesto para siempre si otra orden interrumpe ese "algo". Mirar en el original qué hace al cambiar de estado: aquí, cambiar de comportamiento quitaba la protección. Poner en el registro de juego esos estados escondidos ahorra horas.

- Para que el mando vibre de forma continua mientras dura un efecto (un temblor de pantalla), basta renovar en cada fotograma una vibración corta (unos 120 ms): no hace falta saber cuándo acaba, se para sola un momento después, también si el juego se pausa.

- Una forma sacada automáticamente de otros datos (aquí, el cristal de un espejo a partir del agujero de la malla) puede fallar en algún caso. Pintarla encima de la imagen de **todos** los casos, en una hoja de contactos, muestra en seguida cuáles no sirven, y para esos basta una tabla pequeña con la forma medida a mano. Al medir una forma vista en perspectiva, comprobar la inclinación de cada borde: un borde que parece horizontal suele bajar hacia un lado, y quien juega lo ve antes que una medida rápida.
- Antes de cambiar nada por "algo que tapa" un personaje, sacar una captura con el primer plano resaltado: si lo que tapa está en la máscara del juego, el original hace lo mismo.

- Antes de "arreglar" un efecto que parece raro (un proyectil quieto en el aire), grabar la ventana del jugador a ráfagas (8 imágenes por segundo bastan) mientras lo repite, y leer en el original cada estado del efecto: casi todo lo raro era del juego; la diferencia real estaba en un detalle pequeño (la orientación y la velocidad de los emisores de partículas).

- Un salto raro después de un vídeo hay que mirarlo fotograma a fotograma (el vídeo del jugador a 60 imágenes por segundo, con ffmpeg): ahí se separan los fallos propios (un único fotograma mal dibujado al cambiar de modo) de lo que hace el original (un fundido que vuelve a enseñar la escena de antes). Al cambiar de "modo vídeo" a "modo juego", el primer fotograma suele quedar a medias: dibujarlo negro es lo más seguro.

- Un texto con marcas (como una página web pequeña) puede venir distinto en cada idioma: el traductor usó marcas que el texto inglés no usa (aquí, una ventana por línea para colocar una escritura en espejo). Al rehacer el intérprete de marcas, copiar del original qué hace cada marca con la "pluma" (dónde la deja y cuándo pasa de página), no lo que basta para el texto inglés, y buscar en los textos de todos los idiomas las combinaciones raras de marcas.
- Si una pantalla que se abre desde un script sale vacía la primera vez y bien después, sospechar que en ese mismo fotograma otra capa se dibuja después y la borra: volver a ponerla en cada fotograma lo arregla.

- Si un monstruo "vuela bajo" o "camina por el aire", mirar en el constructor de su clase las marcas de colisión (aquí, la de pegarse al suelo): en un motor propio es fácil pegar a todos al suelo por defecto, y un solo monstruo volador queda a ras del suelo sin que nada falle.

- Una función de script que en el original "bloquea" (abre una pantalla y vuelve al script cuando se cierra) no debe dejar pasar un fotograma del juego al terminar en un motor que reparte los scripts por fotogramas: si el script encadena otra pantalla igual, entre las dos se cuela la escena. Seguir el script en el mismo momento en que se cierra la pantalla lo evita. Un vídeo del jugador a 60 imágenes por segundo, buscando los fotogramas cuyo borde deja de ser negro, encuentra estos destellos de un fotograma.

- Cuando una escena "lleva" al personaje (girar hacia un punto y andar hasta pasarlo), comprobar qué hace el original al final de cada paso: aquí el giro se vuelve a calcular desde la posición real al terminar. Si el personaje llega deslizándose (venía corriendo), un giro calculado al principio lo deja de espaldas y la escena no acaba nunca. Para reproducirlo basta probar varias salidas corriendo desde puntos distintos y comparar el código viejo y el nuevo con una variable de entorno temporal.

- Los mandos que se conectan y desconectan en marcha no deben depender solo de los avisos (eventos) de conexión: una comprobación barata una vez por segundo ("¿sigue conectado el que uso?, si no tengo ninguno, ¿hay alguno?") recupera los casos en que un aviso se pierde. Apuntar en el registro cada mando abierto o cerrado, con su nombre, ayuda a entender los fallos que solo pasan en el equipo de un jugador.

- Si un recurso se reparte con un número (canales de música, huecos), averiguar en el original **quién lo suelta**, no solo quién lo pide. Aquí el original soltaba los canales al cargar otro archivo en el mismo banco; sin eso, los canales se fueron llenando nivel a nivel (y con las partidas guardadas) hasta que una música ya no tuvo sitio y no sonó, sin ningún error. Mirar en la partida guardada el valor que el script recibió (`-1`) llevó directo a la causa.

- Un personaje que "tiembla" sin moverse suele ser un cambio de estado en cada fotograma: dos comprobaciones que no miden lo mismo (aquí "cerca" en 3D frente a "llegado" solo en el plano) se mandan el una a la otra. El registro de juego lo muestra al momento (estado 2, 4, 2, 4...); la causa se encontró buscando en el original qué igualaba las dos medidas (poner al actor a la altura del punto).

- Una barra de vida añadida (mejora propia) debe guardar su propio "valor mostrado" aparte del valor real: así puede subir poco a poco (como una barra de carga) y dejar ver un momento el trozo perdido. Conviene que se quede con el mismo enemigo mientras siga en la pelea (si elige siempre "el más cercano", salta entre dos y vuelve a empezar) y que espere un par de segundos antes de soltarlo cuando sale de la vista. Mostrarla solo tras el primer golpe del jugador evita que aparezca por enemigos que aún no se han enfrentado.

- Cuando un estado nuevo empieza en el mismo fotograma en que acaba una animación, la marca de "animación terminada" todavía es de la animación anterior. Hay que comprobar que el estado ya estaba activo antes de este fotograma (o que la animación terminada es la suya); si no, el estado nuevo se salta entero (un monstruo que moría al acabar su animación de herido desaparecía sin su animación de muerte).
- No todas las animaciones mueven al personaje: en este motor la animación solo desplaza al monstruo si su código llama a la función que lo mueve. Mirar en el ejecutable si cada estado la llama antes de aplicar el desplazamiento de la animación en todos los casos.
- Si una lista del original no tiene límite ni desplazamiento, mirar en el ejecutable cómo coloca cada elemento antes de suponer un fallo propio: aquí el original también dibujaba fuera del cuadro. Para la mejora basta guardar "la primera fila que se ve" y moverla solo cuando lo elegido sale de las filas visibles (así la lista no salta al volver hacia arriba), con una barra fina en los colores que ya usa la pantalla.
- Si una carpeta de datos trae varias versiones del mismo archivo (`Carnby01`, `Carnby02`...), buscar en el ejecutable cómo forma el nombre (aquí un `%02d` con un valor del estado de la partida) y quién cambia ese valor. Contar lo que trae cada versión (aquí los monstruos) confirma enseguida qué se ve en cada momento de la historia, y avisa de las versiones que ningún script elige (sobras de desarrollo).
- Al recorrer muchos archivos con una herramienta y esconder sus errores, un resultado vacío puede ser un fallo de la herramienta y no "no hay nada": probar primero con un archivo donde se sabe que hay algo. Aquí una búsqueda vacía hizo creer que dos versiones de un nivel no se usaban nunca, cuando las elegían scripts de otras versiones.
- Cuando algo del juego "no responde", listar todos los sitios que hacen lo mismo (aquí, cada amuleto que se coge y el bit que lo marca) antes de buscar el fallo en el motor: un dato repetido por los creadores (dos objetos con el mismo bit) se ve enseguida en la tabla. Si se arregla, que sea solo lo que se ve (no mostrar lo que ya no se puede coger) sin cambiar las reglas del juego.
- Tres números junto a un punto no son siempre ángulos en radianes: aquí eran cuartos de vuelta (por π/2) que el juego aplica al punto antes de usarlo. Si un valor sale absurdo (el agua 2 m por encima del suelo) en pocos niveles, comparar los datos de esos niveles con los de los que van bien: los raros tenían z = 0 y un giro distinto de (0, 0, 1).
- Antes de arreglar «un sonido en bucle que se nota», averiguar qué suena de verdad y en el mismo estado que el jugador: aquí una partida guardada en ese sitio decía qué secuencias sonaban (el viento, `vent_c`), que no salían al abrir el nivel directamente. Anotar cada nota (muestra, bucle, cuándo empieza y se suelta) lleva enseguida a las muestras que se repiten.
- Un WAV comprimido (IMA ADPCM) rellena su último bloque; su largo de verdad está en el bloque `fact`. Si el sonido se repite en bucle, ese relleno es un hueco de silencio en cada vuelta. SDL lo ignora salvo con `SDL_HINT_WAVE_FACT_CHUNK` = `truncate`; mirar los últimos valores descomprimidos (ceros seguidos) lo delata.
- Al copiar una cuenta del original, fijarse en los casos que la cortan antes de llegar a ella (aquí, «más de 15 m: el mínimo»): sin ese caso, la cuenta parece bien y los sonidos lejanos suenan varias veces más fuerte.
- Si un efecto «revela» algo en un juego de fondos fijos, buscar primero si hay **archivos de más** en la carpeta del nivel (aquí cámaras N + 30 sin cámara propia) y en el ejecutable quién suma ese número al cargarlos. Una función de los scripts que parece repetida («poner la cámara» con otra marca) puede ser justo la que lo activa.
- Si un monstruo muerto «vuelve» al cargar, comprobar primero qué guarda la partida y luego quién lo revive: aquí la partida estaba bien y era el script de entrada del nivel, que el juego ejecuta también al cargar. Anotar en el registro cada llamada de los scripts a las funciones de los actores (aparecer, irse, volver a empezar) señala enseguida la línea. Para que cargar «devuelva el momento guardado» sin romper la música ni lo que el script vigila, basta con dejarlo correr una pasada y devolver después lo que la partida guardaba.
- Si algo «ataca invisible», separar lo que decide si está presente (y actúa) de lo que decide si se dibuja: aquí eran dos cosas distintas, y un efecto de irse dejaba oculto el modelo para la siguiente vez. Mirar en el ejecutable qué hace exactamente «mostrar»: el original no solo marcaba visible, sino que reiniciaba todo el aspecto del modelo. Para probarlo, basta con forzar la misma secuencia de órdenes (aparecer, irse con efecto, aparecer) y anotar en el registro cuándo se reinicia algo que estaba oculto.
- Si un efecto de partículas sale girado o de otro tamaño, comprobar primero si es una sola partícula con una imagen (un rayo, un destello): entonces lo que falla es cómo se dibuja su cuadrado, no la dirección en que se mueve. Sacar la imagen a un PNG dice enseguida cómo debe verse, y copiar del ejecutable las cuatro esquinas tal cual (aquí cada esquina a un cuarto de vuelta de la anterior, a distancia r del centro: un cuadrado de lado r × 1,41, no 2r) evita que un giro de 45° y un tamaño mal puestos se compensen a medias. Para saber qué dibuja algo, apagar categorías de dibujo una a una en una prueba es más rápido que adivinar.
- Separar «lo que el juego considera presente» de «lo que dibuja»: aquí el monstruo se marcaba oculto al irse, pero una animación de su modelo lo volvía a mostrar para desvanecerlo. Si un efecto «no se ve», mirar si lo que lo oculta llega antes o después de lo que lo muestra, y volver a aplicar lo que la animación ya había puesto.
- Comprobar cada orden de una tabla de funciones contra el ejecutable, no por lo que «parece» por sus valores: la orden 16 de las escenas, tomada por «dar un objeto» porque sus números eran pequeños, era «mostrar u ocultar un objeto del nivel». Recorrer todos los archivos que usan una orden (aquí once escenas) dice enseguida qué valores toma y a cuántos sitios afecta el error.
- Un efecto de partículas que «no se mueve bien» puede estar bien calculado y mal orientado: comprobar con qué ejes pone el juego el emisor (aquí los de un hueso del arma, distintos para cada héroe) antes de tocar la física de las partículas. Volcar los huesos del modelo (el cañón estaba a 70 cm por su eje x) lo aclara enseguida.
- Los textos de depuración que quedan en el ejecutable sirven para nombrar marcas: una que no se entendía se leyó en el formato de «Is Carnby» que imprime la función que crea los nombres de partida.
- Android de 32 bits (`armeabi-v7a`, pedido por jugadores con cajas de TV que llevan Android de 32 bits en chips de 64): basta con añadir la ABI a `abiFilters` de Gradle y compilar las librerías nativas de terceros (aquí FFmpeg) también para ella, cada una en `lib/<abi>/`; un solo APK las lleva todas y Android elige. FFmpeg para ARMv7 con el NDK: `--arch=arm --cpu=armv7-a --enable-neon --enable-pic` y el compilador `armv7a-linux-androideabi<API>-clang`; comprobar con `llvm-readelf -d` que ninguna `.so` tiene `TEXTREL` (Android las rechaza). Para probar la versión de 32 en un móvil de 64: `adb install --abi armeabi-v7a`.
- Un movimiento «robótico» en un juego antiguo puede ser una interpolación lineal donde el original hace otra cosa: aquí el juego, en cada fotograma, avanzaba desde donde estaba una fracción que crecía con el tiempo (`actual + (destino − actual) × t/T`), lo que da una salida rápida y una llegada suave. Esa forma depende de los fotogramas por segundo; para copiarla en un motor que va a cualquier velocidad, se integra: lo que queda del giro tras t de T ms, a fotogramas de d ms, es `e^(−t² / (2·T·d))`, y cada fotograma avanza `1 − e^(−(t₁² − t₀²) / (2·T·d))` de lo que falta.
- Antes de llamar «fallo nuestro» a algo que desaparece al cargar, mirar qué guarda el original de cada parte del juego: aquí el exe pasa el aviso de guardar a cada objeto del nivel por su tabla de funciones, y la de los acompañantes estaba vacía. Si el original no lo guarda, la mejora segura es añadirlo al formato propio de partida con una línea nueva que las partidas viejas no tienen (cargan como siempre) y devolverlo después de todo lo demás de la carga.
- Una orden de guion que parece «no hacer nada» (su función solo devuelve una constante) puede estar señalando algo a quien la llama: aquí devolver 1 en lugar de 0 hacía que el intérprete de escenas cerrara la escena entera. Al copiar una tabla de órdenes, mirar también qué hace el llamador con el valor devuelto.
- Cuando un juego salió en varias plataformas, comparar el mismo guion en la otra versión ayuda a ver errores de datos: aquí la versión de PS2 tenía la orden de esconder a un personaje después de la toma y la de PC justo antes; el orden de PS2 era el que encajaba con lo que se ve en el original.
- No deducir un punto de anclaje (la boca de un arma) del dibujo que se pone en él: aquí el centro del fogonazo servía en las armas normales, pero en el arma de rayo el «fogonazo» era el rayo entero y su centro quedaba a un metro. El exe usaba un hueso del modelo del arma; los huesos de los modelos suelen marcar esos puntos y vale la pena listarlos (sitio de cada hueso y tamaño de cada modelo) antes de calcular nada.
- Los valores de los cuerpos de choque (altura desde la que se busca el suelo, radio) pueden ser distintos para cada tipo de personaje aunque la función sea la misma: buscar todas las llamadas a la función que los fija antes de reutilizar los del héroe. Aquí los monstruos buscaban el suelo desde más arriba, y eso arreglaba solo los sitios de aparecer mal puestos en los datos del nivel.

- Un indicador de la interfaz que «no cambia» puede estar bien dibujado pero con un tope propio: aquí un máximo de 40 dibujos escondía toda bajada por encima de 40. Antes de poner topes de seguridad, mirar en el original qué se muestra de verdad (aquí, un porcentaje para las armas con la marca de indicador de su tabla).

- Los valores de reserva («si no hay postura, un metro sobre los pies») se notan cuando el caso raro es el normal: un cuerpo oculto sigue teniendo huesos. Antes de poner una reserva, mirar si el original consulta la condición; aquí no miraba si el modelo estaba visible.

- Una regla general («la caja de munición se quita al vaciarse») puede tener excepciones por objeto en el original. Al copiar una función del exe, mirar cada comparación con una constante (aquí los objetos `0x5A` y `0x77`): suelen ser tipos con reglas propias.

- Si un sonido «no suena», comprobar que su archivo existe en los datos del juego antes de buscar el fallo en el motor: aquí el ejecutable nombra muestras que ninguna edición de PC trae (restos de otras versiones). Vale la pena listar de una vez todos los nombres del ejecutable que no tienen archivo.

- Antes de «arreglar» algo que el jugador no pidió, separar su queja en partes: aquí la queja era solo que el monstruo aparecía de golpe (que se quedara quieto estaba bien), y cambiar la animación de aparición siguiendo una marca del exe lo hizo atacar siendo aún invisible. Si el código leído contradice lo que el jugador ve en el original, falta una pieza: no cambiar lo que ya se comportaba como el original hasta encontrarla.

- Antes de copiar una matriz de giro del exe, mirar cómo la pasa a cada cosa: aquí la misma matriz va tal cual a las partículas y traspuesta a los modelos. Y mirar la forma del modelo (hacia qué eje es largo, qué extremo es la punta) antes de decidir su orientación: un modelo alargado deja ver enseguida un eje cambiado, una bola o una nube de humo lo esconden.

- Una matriz aproximada (aquí la del cañón sacada de la muñeca del héroe) puede valer para algo pequeño (chispas en la boca del arma) y fallar para algo largo (un haz). Probar un cambio de orientación disparando en varias direcciones, no en una sola.

- Un monstruo que «no ataca» puede estar girando en un punto del mapa de caminos: registrar su posición cada segundo (y la lista de puntos) lo muestra enseguida, y dibujar el camino sobre el mapa de choques enseña por qué no ve el siguiente. Probar una cuadrícula de posiciones de salida dice si el paso es estrecho por pocos centímetros (entonces cualquier diferencia mínima con el original lo rompe).

- El significado de una marca deducido de un solo caso (aquí «+0x40 a 0: la luz alumbra el decorado», visto en el relámpago) puede ser otro: buscar **todas** las lecturas de ese campo en el exe. Aquí la única lectura estaba en el dibujo de los modelos, y el decorado no lo miraba.

- Para un fallo que solo sale en la partida del jugador, pedirle que guarde justo ahí (aquí con F5) y cargar su partida en la prueba: se ahorra horas de buscar la postura, el ángulo y lo que lleva en las manos.
- Una marca rara de una sombra por volumen (plantilla) se aísla quitando la sombra de cada pieza una por una, y se confirma volcando los triángulos del volumen y comprobando que cada borde aparece tantas veces en un sentido como en el otro (volumen cerrado). Las mallas de los juegos viejos pueden tener caras superpuestas: sacar los laterales de la tabla de vecinos falla con ellas; juntar los bordes por la posición de sus extremos y anular los de sentidos opuestos no falla nunca.
