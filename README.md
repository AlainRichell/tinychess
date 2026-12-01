# Tiny Chess

Un tablero que flota. La misma ventana de Tiny Browser y Tiny Shell —sin marco, se arrastra con Alt,
se esconde con Ctrl+Alt+C, puede quedar siempre encima y vive en la bandeja— pero dentro hay un
ajedrez dibujado píxel a píxel, con las piezas en PNG que se editan y se incrustan al compilar.

## Qué hace hoy (0.3.0)

- **Ventana de 172×132.** El tablero de siempre (132×132: 2 px de marco + 8×8 celdas de 16 px) más un
  menú lateral de 40 px, del mismo color del marco. No se redimensiona.
- **Pantalla inicial.** La posición inicial, la placa de 80×20 con marco de madera de dos tonos, cara
  de pergamino y un rombo a cada lado del texto «tinychess», y el menú lateral con marco, cuatro
  botones de 24×24 y sus iconos. Mientras está en el inicio, una exhibición juega sola y rebobina al
  terminar.
- **Partida en la red local.** Clic en la espada o Enter: entra en la bolsa y busca pareja; mientras
  espera, un cartel «buscando» con puntos y la máscara de una IP. Cada instancia se anuncia por UDP;
  la que lleva más tiempo esperando inicia la conexión TCP, arbitra y juega blancas. La otra juega
  negras con el tablero girado. La ventana se muestra sola si estaba oculta y llega el turno. Esc
  vuelve al inicio.
- **Conexión directa.** Si las PCs están en subredes distintas, escribí la IP del otro en la máscara
  del cartel (los puntos caen solos cada tres números) y dale Enter: el cartel pasa a «conectando…»
  y espera a que el otro haga lo mismo con tu IP. El que empezó primero juega blancas. La última IP
  se guarda en `tinychess.ini` (`PeerIP`). Con Tab o las flechas pasás de un campo al otro; el campo
  donde está el cursor completa sus tres lugares con `_` mientras escribís o borrás, y al salir de
  él los `_` se ocultan si ya tiene números. Una barrita parpadeante marca dónde va el próximo
  número.
- **Desconexión.** El socket de partida usa keepalive TCP (10 s inactivo, 3 s entre sondas); si el
  rival pierde la red, el otro lado se entera, cierra la partida y a los 60 s muestra «rival se fue».
- **Solo tablero.** Mientras hay una partida, la ventana se achica a 132×132 (el tablero con su
  marco) y el menú lateral desaparece; al volver a buscar o al lobby vuelve a 172×132 con el menú.
- **Icono.** `assets/icon.ico` (16–256 px) es el icono del `.exe`, de la ventana y de la bandeja.
- **Observar.** El ojo abre la lista de partidas en curso (id contra id); al elegir una se ve desde
  blancas. El que observa sigue libre y, si aparece un rival, deja de mirar y juega.
- **Resultado.** Jaque mate, ahogado, material insuficiente y 50 jugadas terminan la partida. El
  resultado queda hasta tocar algo; después vuelve a la bolsa. Si el rival se cae, a los 60 s gana el
  que quedó, con «rival se fue».
- **Motor de ajedrez completo.** Movimientos legales, enroque corto y largo, captura al paso,
  coronación (automática a dama), jaque, jaque mate y ahogado; el anfitrión arbitra y sincroniza cada
  jugada y las tablas por material insuficiente o 50 jugadas.
- **Piezas editables.** Doce PNG de 16×16 en `assets/pieces/` (el set de Retro Chess, MIT) que se
  retocan con cualquier editor de píxeles y se vuelven a incrustar con `build.bat`.
- **Se arrastra con Alt.** Los bordes de 2 px también sirven de agarre. No hay barra de título; el
  menú vive en la bandeja y en el clic derecho.
- **Se esconde de una.** Ctrl+Alt+C desde cualquier aplicación, o un clic en el icono de la bandeja.
- **Siempre encima por defecto.** Se quita desde el menú; la elección queda en `tinychess.ini`.
- **Una sola instancia.** Abrir el ejecutable otra vez trae al frente la que ya está. Para pruebas,
  `tinychess.exe --multi` abre una segunda instancia con puerto propio.
- **La posición no se guarda sola.** Como en Tiny Shell: se guarda a mano con «Guardar posición».

## Cómo se usa

- En la pantalla inicial: clic en la espada (menú derecho) o Enter para buscar partida; el ojo abre la
  lista de partidas en curso; el engranaje abre las opciones (siempre encima, guardar posición); el
  símbolo de encendido cierra la aplicación. En el inicio, las piezas se mueven solas de exhibición.
- Durante la búsqueda, Esc vuelve al inicio. En la partida, el resultado queda en el tablero hasta
  que toques algo; entonces vuelve a la bolsa.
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

El menú en sí es una columna con marco propio, un cajón y cuatro botones de 24×24 con marco de 3 px
(oscuro–claro–oscuro): el icono de 16×16 va en el centro, con 4 px de aire. El marco del menú no
depende del borde del tablero, así que se puede ocultar más adelante sin dejar huecos.

## La red local

- **Descubrimiento:** cada instancia manda un anuncio UDP al puerto 45871 al broadcast dirigido de
  cada adaptador activo (y a 127.0.0.1 para pruebas en la misma PC) con su id, si está libre,
  cuánto lleva esperando y, si arbitra una partida, la posición, el último movimiento y el
  resultado. Los anuncios se repiten cada segundo.
- **Emparejamiento:** con las instancias libres ordenadas por tiempo de espera, la más antigua
  conecta por TCP al puerto 45872 de la siguiente. La más antigua arbitra y juega blancas; la otra
  juega negras. Si la siguiente no responde, prueba la que sigue.
- **Sincronización:** el anfitrión aplica la jugada, valida y manda la posición completa al invitado;
  el invitado manda su jugada y el anfitrión la valida. Cada uno ve su lado abajo.
- **Observar:** el ojo escucha los anuncios de las partidas en curso y muestra la lista; al elegir
  una, el tablero se pinta con la posición del anfitrión y sigue sus anuncios. El observador sigue
  libre: cuando aparece otro libre, el emparejamiento lo saca de la lista.
- **Abandono:** si la conexión se corta, se espera un minuto; después gana el que quedó y el resultado
  queda hasta tocar algo.
- **Conexión directa:** en el cartel de búsqueda se escribe la IP del otro en una máscara con los
  puntos automáticos; Enter cambia el cartel a «conectando…» (misma animación de puntos). El que
  empezó primero conecta y juega blancas; el otro espera y juega negras. La última IP queda en
  `PeerIP`. Es la salida cuando las PCs están en subredes distintas y el broadcast no cruza; el
  router tiene que rutear entre ellas y el firewall dejar pasar UDP 45871 y TCP 45872.

En la misma PC, `tinychess.exe --multi` abre una segunda instancia sin el bloqueo de instancia única
y con puerto TCP propio; sirve para probar el emparejamiento sin otra máquina.

## Compilar

    cmd.exe /d /s /c "cd /d C:\Alain\Personal\tinychess && build.bat"

Queda `tinychess.exe`: un solo binario estático, sin runtime que instalar.

## Lo que sigue

- Elección de pieza al coronar.
- Tablas por repetición.
- Sonido de movimiento y captura.
