# Novedades

## 0.3.8 - 2026-12-01

- **Sin botón en la barra de tareas.** La ventana usa siempre `WS_EX_TOOLWINDOW`: no aparece en la
  barra de tareas ni en Alt+Tab, aunque «Siempre encima» esté apagado. Ese interruptor ahora solo
  controla el topmost; el único acceso es el icono de la bandeja.

## 0.3.7 - 2026-12-01

- **Tildes y signos correctos.** El `.cpp` es UTF-8; MSVC lo leía como Windows-1252 y los literales
  acentuados salían como «posiciÃ³n», «â€”», etc. `build.bat` ahora compila con `/utf-8`: se corrigen
  el menú de la bandeja, el de opciones, los tooltips y los mensajes de error de toda la app.

## 0.3.6 - 2026-12-01

- **Icono propio.** El `.exe`, la ventana y la bandeja usan `assets/icon.ico` (torre pixel art, con
  tamaños de 16 a 256) en lugar del caballo que se generaba en runtime. La bandeja toma el tamaño
  16 y la ventana el 16/32 del mismo `.ico`.

## 0.3.5 - 2026-12-01

- **Solo tablero en partida.** Al empezar una partida LAN la ventana se achica a 132×132: el
  tablero con su marco, sin el menú lateral. Al volver a buscar o al lobby, el menú reaparece y la
  ventana vuelve a 172×132. El resultado también se muestra en el tablero, sin menú; un clic vuelve
  a buscar.

## 0.3.4 - 2026-11-30

- **Desconexión detectada de verdad.** El socket de partida activa el keepalive TCP (10 s sin
  tráfico, sondas cada 3 s). Si el rival pierde la red o se cuelga, el socket termina en error, se
  marca la desconexión y a los 60 s de gracia aparece «rival se fue». Antes, si el FIN/RST no llegaba
  (red caída, PC dormida, cambio de subred), el lado que solo esperaba se quedaba para siempre
  esperando una jugada.

## 0.3.3 - 2026-11-30

- **Los `_` del campo activo.** Mientras el cursor está en un campo, ese campo completa sus tres
  lugares con `_` (por ejemplo `8__` o `30_`), para ver cuánto falta escribir o borrar. Al pasar a
  otro campo con Tab o las flechas, el campo que queda atrás oculta sus `_` si ya tiene números; los
  vacíos siguen mostrando `___`.

## 0.3.2 - 2026-11-30

- **Cursor en la IP.** Una barrita parpadeante marca el campo activo: se mueve con Tab y con las
  flechas, se dibuja al final de los dígitos escritos o al principio del `___` cuando el campo está
  vacío. Así se ve dónde va el próximo número.

## 0.3.1 - 2026-11-30

- **Campos de la IP.** La máscara ahora son cuatro campos independientes: se escribe en el campo
  activo, Tab (o Shift+Tab) pasa al siguiente/anterior y las flechas izquierda/derecha/arriba/abajo
  también. En cuanto un campo tiene un número deja de mostrar `_`; solo quedan `___` en los campos
  vacíos. El punto automático y el guardado de `PeerIP` siguen igual.

## 0.3.0 - 2026-11-30

- **Conexión directa por IP.** En el cartel de búsqueda hay una máscara `___.___.___.___`: se escribe
  la IP del otro y los puntos caen solos cada tres números. Enter pasa el cartel a «conectando…» con
  la misma animación de puntos y espera a que el otro también le dé a conectar; el que empezó primero
  arbitra y juega blancas. La última IP queda en `tinychess.ini` (`PeerIP`). Sirve para redes con
  subredes distintas, donde el broadcast no llega; necesita que el router las rutee y el firewall
  deje pasar UDP 45871 y TCP 45872.
- La 0.2.2 y anteriores no conocen esta modalidad; hay que usar la 0.3.0 en las dos PCs.

## 0.2.2 - 2026-11-30

- **Cartel de búsqueda.** Mientras espera pareja, el tablero muestra un cartel como el del resultado
  con «buscando» y puntos que aparecen cada 300 ms. El texto queda alineado a la izquierda dentro de
  un ancho fijo, así la palabra no se mueve cuando cambian los puntos.

## 0.2.1 - 2026-11-30

- **Descubrimiento en todas las interfaces.** El anuncio UDP ya no depende del broadcast limitado:
  se manda también al broadcast dirigido de cada adaptador activo (así una VPN o un adaptador
  virtual no se lleva el paquete). Sigue el 127.0.0.1 para probar en una sola PC.
- **Estado de la red.** El tooltip de la bandeja muestra cuántas instancias ve mientras busca
  («0 en la red», «1 en la red»); si el puerto UDP no se pudo abrir, lo dice directamente. Sirve
  para separar un problema de firewall/red de uno de emparejamiento.

## 0.2.0 - 2026-11-30

- **Ajedrez en la red local.** Cada instancia se anuncia por UDP (puerto 45871); la que lleva más
  tiempo esperando inicia la conexión TCP (45872), arbitra y juega blancas. La otra acepta, juega
  negras y ve el tablero girado. Un tercero libre mira una partida en curso y sigue esperando a otro
  libre para jugar.
- **Partida y observar son acciones.** La búsqueda arranca con la espada o el ojo; el tablero del
  inicio sigue con la exhibición aleatoria. El ojo abre la lista de partidas en curso (id contra id)
  y al elegir una se ve el tablero desde blancas.
- **Resultado y abandono.** El jaque mate, el ahogado, el material insuficiente y las 50 jugadas
  terminan la partida; el resultado queda hasta tocar algo y después vuelve a la bolsa. Si el rival
  se cae, a los 60 s gana el que quedó, con el aviso «rival se fue».
- **La ventana se muestra cuando toca.** Si está oculta y llega el turno, aparece sola; también
  cuando termina la partida.
- **Bandera oculta `--multi`.** Permite abrir dos instancias en la misma PC (sin el bloqueo de
  instancia única y con puerto TCP propio) para probar el emparejamiento.
- **Sin cifrado ni autenticación.** Es una LAN de confianza; Windows puede pedir permiso de red la
  primera vez y el aislamiento de clientes del Wi-Fi puede impedir que se vean.

## 0.1.34 - 2026-11-27

- **Rebobinado más rápido.** La exhibición vuelve hacia atrás cada 50 ms por jugada.

## 0.1.33 - 2026-11-27

- **Final y rollback de la exhibición.** Detecta rey contra rey y material insuficiente, ahogado,
  jaque mate y 50 jugadas. Guarda las posiciones y las rebobina cada 100 ms hasta la inicial; después
  arranca otra partida aleatoria.

## 0.1.32 - 2026-11-27

- **Exhibición en el inicio.** El tablero del lobby juega solo: cada segundo elige una jugada legal
  al azar, alternando blancas y negras; si no hay jugadas, vuelve a la posición inicial.

## 0.1.31 - 2026-11-27

- **Esquinas de la placa.** Las maderas de arriba y abajo pasan a dibujarse después que las laterales,
  así tapan las esquinas como se pidió.

## 0.1.30 - 2026-11-27

- **Otro pixel a la derecha.** La caja marrón se mueve 1 px más a la derecha y el menú lateral crece
  otro 1 px (ventana 172×132).

## 0.1.29 - 2026-11-27

- **Ajuste fino del menú.** La caja marrón se mueve 1 px a la derecha y crece 1 px por lado; el menú
  lateral crece 5 px hacia la derecha (ventana 171×132) y el borde exterior queda al final.

## 0.1.28 - 2026-11-27

- **Más aire y menú más ancho.** Los iconos ganan 1 px de aire por lado (botón de 24). La caja marrón
  y el menú lateral crecen 2 px, y la ventana pasa a 166×132.

## 0.1.27 - 2026-11-27

- **Borde limpio y fondo más oscuro.** Se van los cuadraditos de las esquinas: el marco queda en
  oscuro–claro–oscuro. El fondo del botón pasa al marrón de la celda oscura.

## 0.1.26 - 2026-11-27

- **Borde con el claro de los iconos.** La línea clara del marco y el centro de las esquinas pasan al
  blanco de los iconos; los filos oscuros no cambian.

## 0.1.25 - 2026-11-27

- **Reversión de la prueba de iconos.** Vuelven los iconos claros; `kMenuIconBrown` queda apagado.

## 0.1.24 - 2026-11-27

- **Prueba de iconos marrones.** Los iconos del menú pintan sus píxeles claros en el marrón del fondo
  y conservan el contorno oscuro. Es un cambio reversible (`kMenuIconBrown`).

## 0.1.23 - 2026-11-27

- **Esquinas cuadradas.** Cada esquina de la cajita lleva un cuadradito de borde oscuro y centro
  claro, en lugar del cruce de las líneas del marco.

## 0.1.22 - 2026-11-27

- **Borde interno oscuro.** La cajita queda con los dos filos del marco en el oscuro de la paleta y
  la línea clara en medio; el relleno sigue en el color de la celda clara.

## 0.1.21 - 2026-11-27

- **Borde oscuro y relleno claro.** El filo exterior de cada cajita pasa al oscuro de la paleta; el
  marco sigue claro con la línea al medio y el relleno de adentro toma el color de la celda clara.

## 0.1.20 - 2026-11-27

- **Botones como cajita.** El marco de cada botón pasa a 3 px con una línea clara por el medio del
  grosor; todo el borde en tonos claros y el interior oscuro, con el icono al ras.

## 0.1.19 - 2026-11-27

- **Menú con hendidura.** Borde exterior del tablero igual; fuera, el tan de la celda oscura; los
  cuatro botones más juntos y centrados dentro de un rectángulo del color del menú con bisel hundido
  (oscuro arriba/izquierda, clarito abajo/derecha).

## 0.1.18 - 2026-11-27

- **Botones más chicos.** El cuadrado de cada botón pasa de 26 a 22 px (2 px menos por lado); los
  iconos quedan en el mismo sitio y el borde exterior del menú sigue siendo el del tablero.

## 0.1.17 - 2026-11-27

- **Menú plano.** Quedan solo los cuatro botones: se van los puntos blancos, la cruz, los remates, la
  columna de rombos y los marcos extra del cajón.

## 0.1.16 - 2026-11-27

- **Sin hueco a la derecha.** El cajón de botones llega hasta el marco exterior y los botones quedan
  centrados; se van los espacios claritos que quedaban entre los botones y el borde.

## 0.1.15 - 2026-11-27

- **Vuelta atrás y solo el borde derecho.** Se restaura el marco tan y los nichos de 0.1.13; el nicho
  ya no deja la línea oscura a la derecha y el hueco entre el cajón y el marco exterior pasa a crema,
  sin la línea tan ni la oscura.

## 0.1.14 - 2026-11-27

- **Se van las rayas del borde derecho.** El cajón de botones lleva su bisel clarito hasta el marco
  exterior: no queda ni la franja tan ni el hueco oscuro entre medio. Lo mismo en el borde inferior.

## 0.1.13 - 2026-11-27

- **Menú de vuelta y mejorado.** Vuelven los cuatro nichos, los remates y la columna de rombos; se
  van el damasco y los bordes negros de cada nicho, que eran el ruido. Queda el bisel del cuadro y
  la alineación 1 px a la izquierda.

## 0.1.12 - 2026-11-27

- **Menú limpio.** Se van el damasco, los remates, la columna de rombos y los marcos de cada botón.
  Queda una sola caja biselada (arriba/izquierda marrón oscuro, abajo/derecha clarito), cuatro
  iconos, separadores finos y la banda activa/hover. Se mantienen el marco del tablero y el
  separador tan del borde.

## 0.1.11 - 2026-11-27

- **Cuadro de botones.** El cuadro que agrupa los cuatro botones se mueve 1 px a la izquierda; su
  borde interno pasa a bisel: arriba/izquierda en marrón oscuro, abajo/derecha en el tono claro.
  Los botones conservan su marco claro.

## 0.1.10 - 2026-11-27

- **El separador no corta el marco.** El borde tan entre el tablero y el menú empieza y termina dentro
  del marco exterior; el borde de 2 px del tablero sigue completo arriba y abajo.

## 0.1.9 - 2026-11-27

- **Separador del menú.** Los 2 px entre el tablero y el menú pasan del marrón oscuro al color de
  las celdas oscuras (`#B58863`), y el marco izquierdo del menú usa el mismo tono; el borde deja de
  leerse como una línea aparte y se funde con el tablero.

## 0.1.8 - 2026-11-27

- **Marco continuo.** El menú pierde el borde negro; el marco de 2 px del tablero sigue por el
  exterior y rodea el menú, que queda dentro del mismo marco. El interior conserva el marco
  madera/crema, los remates de tres filas y los cuatro nichos.

## 0.1.7 - 2026-11-27

- **Texto de la placa, junto.** La palabra «tinychess» se mueve 1 px a la izquierda como bloque; la
  «t» conserva su desfase de 1 px y los rombos no se tocan. Queda centrada entre ellos.

## 0.1.6 - 2026-11-27

- **Ajuste del texto de la placa.** La palabra «tinychess» sube 1 px y solo la «t» se mueve 1 px a la
  derecha; el resto de las letras y los rombos quedan donde estaban.

## 0.1.5 - 2026-11-27

- **La píldora es una placa.** El cartel «tinychess» deja de ser una cápsula: ahora es un
  rectángulo de 80×20 con marco de madera de dos tonos (borde oscuro, veta clara y oscura, línea
  crema), cara de pergamino con bisel hundido y un rombo de 5×5 a cada lado del texto. Sigue en el
  centro del tablero, en el mismo sitio.

## 0.1.4 - 2026-11-27

- **El menú, una pieza tallada.** El menú deja de ser una tira plana: un marco de cuatro capas
  (oscuro, tan, crema), cuatro nichos de 26×26 con esquinas en arco para los iconos, remates en
  diamante arriba y abajo, una columna de rombos entre nichos y un damasco de un solo tono en el
  fondo. Los iconos quedan 16×16 dentro del nicho, con 5 px de aire, así pesan menos frente a las
  piezas y dejan de leerse como botones sueltos.
- **Activo y hover.** La opción activa enciende su nicho (relleno más claro y marco crema); pasar el
  mouse por otra enciende solo el marco, para que la columna siga siendo la misma pieza.
- **Una sola pieza con el tablero.** El marco del menú ocupa el bloque visual de 34 px (los 32 del
  menú más el borde derecho del tablero), así que el borde ya no es una franja aparte.

## 0.1.3 - 2026-11-27

- **Iconos del menú centrados.** El borde derecho del tablero (2 px) y el menú (32 px) comparten
  color, así que el bloque se lee como 34 px; los iconos y la banda de búsqueda se centran ahora en
  ese bloque visual, no en los 32 del menú. Quedan 1 px a la izquierda y parecen centrados. El menú
  sigue siendo un panel de 32 px y el borde derecho sigue siendo del tablero.

## 0.1.2 - 2026-11-27

- **Menú lateral de cuatro iconos.** De arriba a abajo: partida (espadas cruzadas), observar (ojo),
  opciones (engranaje) y salir (encendido), en reemplazo del texto «unirse a partida». Son PNG de
  16×16 en `assets/menu/`, editables y reempaquetados por `build.bat`; el ojo es propio y las formas
  de espadas, engranaje y salida están basadas en Material Symbols (Apache 2.0). La opción activa se
  resalta con una banda más clara y una barra al costado.
- **Partida y observar.** La espada inicia la búsqueda de partida; el ojo entra en la misma búsqueda
  en modo observar, con la opción activa resaltada. Enter sigue iniciando la búsqueda de partida.
- **Opciones y salida.** El engranaje abre el menú de opciones (siempre encima, guardar posición); el
  icono de encendido cierra la aplicación.

## 0.1.1 - 2026-11-27

- **Pantalla inicial.** La ventana pasa a 164×132: el tablero de 132 más un menú lateral de dos
  celdas (32 px) del color del marco. En el centro del tablero, una píldora de 80×16 (cuatro celdas
  más media a cada lado) con «tinychess»; en el menú, «unirse a partida» en vertical.
- **Búsqueda.** Clic en el menú o Enter: la píldora y las piezas desaparecen y las celdas alternan
  claro/oscuro cada 500 ms. Esc vuelve al inicio (provisional, hasta que exista la red).
- **El arranque ya no es una partida local.** El motor de ajedrez queda listo para arbitrar la
  partida en red, que es el siguiente paso.
- **Bandeja.** «Nueva partida» pasa a «Volver al inicio».

## 0.1.0 - 2026-11-24

- **El tablero, primero.** Ventana fija de 132×132: 2 px de marco y 8×8 celdas de 16 px, con piezas
  de 16×16 y la posición inicial completa.
- **Ya se juega en local.** Movimientos legales (enroque corto y largo, captura al paso y
  coronación), jaque, jaque mate y ahogado.
- **Piezas editables.** Los doce PNG de 16×16 del set de Retro Chess (MIT) están en
  `assets/pieces/`, incrustados al compilar; se retocan con cualquier editor de píxeles.
- **Ventana de la familia.** Sin marco, se arrastra con Alt o desde el borde, Ctrl+Alt+C para
  mostrar y ocultar, bandeja con menú, siempre encima opcional y una sola instancia.
