# Tiny Chess

Un tablero que flota. La misma ventana de Tiny Browser y Tiny Shell —sin marco, se arrastra con Alt,
se esconde con Ctrl+Alt+C, puede quedar siempre encima y vive en la bandeja— pero dentro hay un
ajedrez dibujado píxel a píxel, con las piezas en PNG que se editan y se incrustan al compilar.

## Qué hace hoy (0.1.0)

- **132×132 exactos.** 2 px de marco + 8×8 celdas de 16 px; las piezas también son de 16×16. La
  ventana no se redimensiona: el tablero siempre mide lo mismo.
- **Ajedrez completo en local.** Dos jugadores en la misma máquina. Movimientos legales, capturas,
  enroque corto y largo, captura al paso, coronación (por ahora automática a dama), jaque, jaque mate
  y ahogado.
- **Piezas editables.** Doce PNG de 16×16 en `assets/pieces/` (el set de Retro Chess, MIT) que se
  retocan con cualquier editor de píxeles y se vuelven a incrustar con `build.bat`.
- **Se arrastra con Alt.** El borde de 2 px también sirve de agarre. No hay barra de título; el menú
  vive en la bandeja y en el clic derecho.
- **Se esconde de una.** Ctrl+Alt+C desde cualquier aplicación, o un clic en el icono de la bandeja.
- **Siempre encima por defecto.** Se quita desde el menú; la elección queda en `tinychess.ini`.
- **Una sola instancia.** Abrir el ejecutable otra vez trae al frente la que ya está.
- **La posición no se guarda sola.** Como en Tiny Shell: se guarda a mano con «Guardar posición».

## Cómo se usa

- Clic en una pieza: se marca y aparecen sus destinos legales (punto) o capturas (aro).
- Clic en el destino: mueve. La coronación sale dama.
- Clic derecho: menú (nueva partida, siempre encima, guardar posición, salir).
- Alt+arrastrar: mover la ventana. Ctrl+Alt+C: mostrar u ocultar.
- Alt+F4 esconde la ventana; para cerrar del todo, «Salir» en la bandeja.

El estado de la partida (turno, jaque, mate o tablas) se lee en el tooltip del icono de la bandeja:
el borde se pone rojo con el jaque mate y gris con el ahogado, y el rey en jaque se tiñe de rojo.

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

## Compilar

    cmd.exe /d /s /c "cd /d C:\Alain\Personal\tinychess && build.bat"

Queda `tinychess.exe`: un solo binario estático, sin runtime que instalar.

## Lo que sigue

- **Red local.** Un ejecutable hace de anfitrión y el otro se une por IP; las mismas reglas en los
  dos lados y el anfitrión como árbitro.
- Elección de pieza al coronar.
- Tablas por repetición y regla de 50 movimientos.
- Sonido de movimiento y captura.
