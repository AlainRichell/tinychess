# Tiny Chess

Un tablero que flota. La misma ventana de Tiny Browser y Tiny Shell —sin marco, se arrastra con Alt,
se esconde con Ctrl+Alt+C, puede quedar siempre encima y vive en la bandeja— pero dentro hay un
ajedrez dibujado píxel a píxel, con las piezas en PNG que se editan y se incrustan al compilar.

## Qué hace hoy (0.1.27)

- **Ventana de 164×132.** El tablero de siempre (132×132: 2 px de marco + 8×8 celdas de 16 px) más un
  menú lateral de dos celdas (32 px), del mismo color del marco. No se redimensiona.
- **Pantalla inicial.** La posición inicial, la placa de 80×20 con marco de madera de dos tonos, cara
  de pergamino y un rombo a cada lado del texto «tinychess», y el menú lateral como una columna
  tallada: marco gótico, cuatro nichos con partida (espadas), observar (ojo), opciones (engranaje) y
  salir (encendido).
- **Búsqueda.** Clic en la espada o Enter: la placa y las piezas desaparecen y las 64 celdas
  alternan claro/oscuro cada 500 ms; el nicho activo se enciende. El ojo busca partidas para
  observar (la red lo conectará cuando exista). Esc vuelve al inicio (provisional; la red es el paso
  siguiente).
- **Motor de ajedrez completo.** Movimientos legales, enroque corto y largo, captura al paso,
  coronación (automática a dama), jaque, jaque mate y ahogado, listo para arbitrar la partida en red.
- **Piezas editables.** Doce PNG de 16×16 en `assets/pieces/` (el set de Retro Chess, MIT) que se
  retocan con cualquier editor de píxeles y se vuelven a incrustar con `build.bat`.
- **Se arrastra con Alt.** Los bordes de 2 px también sirven de agarre. No hay barra de título; el
  menú vive en la bandeja y en el clic derecho.
- **Se esconde de una.** Ctrl+Alt+C desde cualquier aplicación, o un clic en el icono de la bandeja.
- **Siempre encima por defecto.** Se quita desde el menú; la elección queda en `tinychess.ini`.
- **Una sola instancia.** Abrir el ejecutable otra vez trae al frente la que ya está.
- **La posición no se guarda sola.** Como en Tiny Shell: se guarda a mano con «Guardar posición».

## Cómo se usa

- En la pantalla inicial: clic en la espada (menú derecho) o Enter; las celdas empiezan a alternar
  mientras busca una partida. El ojo busca partidas para observar; el engranaje abre las opciones
  (siempre encima, guardar posición); el símbolo de encendido cierra la aplicación.
- Esc vuelve al inicio mientras busca.
- Clic derecho o bandeja: «Volver al inicio», siempre encima, guardar posición y salir.
- Alt+arrastrar: mover la ventana. Ctrl+Alt+C: mostrar u ocultar.
- Alt+F4 esconde la ventana; para cerrar del todo, «Salir» en la bandeja o el símbolo de encendido
  del menú.

El estado (inicio, búsqueda, turno, jaque, mate) se lee en el tooltip del icono de la bandeja. Cuando
haya partida, el borde se pone rojo con el jaque mate y gris con el ahogado, y el rey en jaque se tiñe.

## Las piezas

Están en `assets/pieces/`, como PNG de 16×16 con fondo transparente, uno por pieza y color:

    w_pawn.png  w_rook.png  w_knight.png  w_bishop.png  w_queen.png  w_king.png
    b_pawn.png  b_rook.png  b_knight.png  b_bishop.png  b_queen.png  b_king.png

Se editan con cualquier editor de píxeles y se vuelven a empaquetar al compilar: `build.bat` las
incrusta como recursos del `.exe`, así que el ejecutable sigue yendo solo y no hay que generar
ningún archivo intermedio ni instalar Python.

`preview.png` muestra el set completo al 10× y `preview_board.png` la posición inicial. Son una foto
del set para verlo de un vistazo; si cambiás una pieza, el PNG suelto es la verdad.

El set base es el de Retro Chess (9 Days Wonder, MIT) y ya lleva tus retoques de forma; los PNG son
la versión actual. Base común, contorno de 1 px, luz arriba a la izquierda y sombra abajo a la
derecha. El aviso completo de la licencia está en `NOTICE.md`; si lo redistribuís con las piezas
cambiadas, mantené el aviso mientras siga siendo el mismo dibujo de base.

## Los iconos del menú

Los cuatro botones del menú lateral están en `assets/menu/` como PNG de 16×16 con fondo transparente:
`swords.png` (partida), `eye.png` (observar), `settings.png` (opciones) y `power.png` (salir). Igual
que las piezas, se editan con cualquier editor de píxeles y `build.bat` las incrusta en el `.exe`. Las
formas de espadas, engranaje y salida están basadas en Material Symbols (Apache 2.0); el ojo es
propio. El aviso está en `NOTICE.md`.

El menú en sí no es una tira: es una columna con marco de cuatro capas, cuatro nichos de 26×26 con
esquinas en arco, remates en diamante y un damasco de un solo tono. Los iconos van centrados en el
nicho con 5 px de aire; el activo enciende el nicho y el hover solo el marco. Si cambiás el tamaño de
un icono, el nicho no cambia: el aire se reparte solo.

## Compilar

    cmd.exe /d /s /c "cd /d C:\Alain\Personal\tinychess && build.bat"

Queda `tinychess.exe`: un solo binario estático, sin runtime que instalar.

## Lo que sigue

- **Red local automática.** UDP en la subred para encontrarse; la instancia libre más antigua arbitra
  y juega blancas, la otra juega negras con el tablero girado. Un tercero libre espera a otro libre
  (el cuarto) para jugar; observar ya tiene su icono (el ojo), no entra solo: la red lo conectará a
  las partidas en curso.
- Elección de pieza al coronar.
- Tablas por repetición y regla de 50 movimientos.
- Sonido de movimiento y captura.
