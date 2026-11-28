# Novedades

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
