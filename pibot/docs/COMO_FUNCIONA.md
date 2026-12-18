# Cómo funciona πbot

πbot es un firmware de acordes para el M-VAVE FM-1, construido sobre Skiff. Este documento describe el enfoque del
sistema, lo que lo diferencia, los límites que se aceptaron a propósito y cómo se adaptó a lo que el aparato puede
hacer de verdad (teclado y voces).

## La idea

**La canción se piensa en armonía, no en notas.** Transponer, reusar una sección en otra tonalidad o cambiar el modo
no rompe nada, porque todo es relativo al grado.

**La modulación es un objeto de primera clase.** Eliges entre qué tonalidades vas y con qué estilo, y el sistema arma
el puente con criterio teórico: pivote por función, V7, ii–V, pedal. Eso normalmente es conocimiento que tiene que
traer el músico.

## Cómo está armada una canción

- **El banco de progresiones.** Una progresión es material sin tonalidad: una lista de hasta 16 acordes escritos
  como grados (I, ii, V7, bVI…), cada uno con su duración. Tiene un papel (intro, verso, pre, coro, puente, solo,
  outro). Hay hasta 12 en una canción.
- **Las partes.** Una parte pone una progresión en un lugar de la canción, con su tonalidad y su modo, las vueltas
  que da, cómo pasa a la siguiente y su batería. Hasta 24 partes. La misma progresión puede sonar en varias partes y
  en distintas tonalidades: se escribe una vez.
- **La transición.** Entre dos partes en tonalidades distintas, πbot arma el puente: directo, por acorde pivote (un
  acorde que tiene función en las dos tonalidades), por la dominante (V7 de la nueva), por ii–V, o por pedal. Un
  estilo de modulación (pop, clásico, jazz, dream, shoegaze, cine) elige el tipo, si suma el V7 y dónde suena
  (al final de la parte, repartido, o al empezar la siguiente) según el salto entre las dos tonalidades.
- **La batería.** 14 estilos escritos a mano, cada uno con cuatro variaciones, tres energías y sus métricas
  (4/4, 3/4, 6/8; el breakbeat, sólo 4/4). Rellenos al final de la vuelta y platillo al entrar a una parte. Nada se
  sortea: suena igual cada vez. El estilo sugiere el kit; EDIT (canal batería) lo cambia.
- **Las maneras y las líneas de bajo.** Cada acorde se toca con una de 8 maneras (A–H: bloque, rasgueo, arpegios,
  ritmos) o en bloque una vez («—»), y lleva una de 8 líneas de bajo (por grado desde su fundamental) o la nota grave
  sostenida. Se editan en ARP.
- **El loop.** La melodía grabada encima de la canción: un gajo por sección o una toma por vuelta. Se guarda por
  grados, así que sigue los cambios de tonalidad y de modo.

## El teclado

- **Blancas (16):** los grados. Las siete primeras son las tríadas de I a VII de la tonalidad; las siete siguientes,
  las séptimas de I a VII; las dos últimas dependen del modo: en mayor, iv y bVI prestados del modo menor. (0.74) En menor, esas dos dan **IV
  mayor** (préstamo dórico; con 7, IV7) y **V7** (menor armónico); la blanca del v sigue dando v menor. En dórico,
  **bVI** (del eólico) y **V7**; en frigio, **I mayor** (frigio dominante) y **V7**; en mixolidio, **iv** y **V7**.
- **Negras (11):** los colores, que se suman a la blanca: 7, 9, sus4, inv1, inv2, 6/9, 11/#11, sus2, abierto, sostén y
  prestado. Los intervalos son fijos, no salen de la escala: la 9 es siempre la 9ª mayor y la 6 la 6ª mayor. La
  **11/#11** da 11 sobre acordes menores y semidisminuidos y #11 sobre mayores y dominantes. **sus2 + sus4** juntas
  dan un power chord (fundamental, quinta y octava). **prestado** toma el acorde del mismo grado en el modo paralelo
  (en mayor, el menor; en menor, el mayor): en C mayor, III → bIII, V → v, VI → bVI, VII → bVII. GLO › teclas lo
  muestra: con una negra apretada, las blancas dicen qué dan.
- **SEL** (un toque) cambia el teclado: acordes → melodía → bajo → acordes. En melodía y bajo cada tecla es su nota
  (con la escala fija, ajustada a la tonalidad); el bajo, dos octavas más abajo.
- La voz que se toca sigue a la anterior (conducción de voces): el acorde nuevo queda lo más cerca posible del que
  sonaba, sin saltos.

## Límites aceptados (decisiones de diseño)

πbot privilegia tener poca fricción para componer melodías sobre progresiones. Por eso estos límites son
decisiones, no faltas. Quedan anotados por si algún día se quieren resolver.

| Límite | Por qué se aceptó | Si se quisiera resolver |
|---|---|---|
| El bajo sigue al acorde: su fundamental, su inversión, el pedal de tónica o una línea (ARP) escrita por grados. No hay bajo independiente (F/G), pedal de dominante, ni aproximación al acorde siguiente. | El bajo sale del acorde; las líneas se escriben una vez y sirven para cualquier acorde. | Pendientes en `PLAN.md`: slash chords, pedal de dominante, «última nota = aproximación». |
| No hay contramelodías ni voces escritas aparte: las maneras arpegian el acorde, el loop guarda una melodía. | La melodía es del músico; el sistema pone la armonía. | Una segunda voz que haga notas guía (3ª y 7ª), o una nota fija arriba (pendiente en `PLAN.md`). |
| Las dominantes secundarias y los acordes alterados no tienen tecla: se escriben en SEQ (Tipo «dom7» sobre II, III, VI…). No hay bII7 ni b9/#9/b13. | Las 11 negras están ocupadas. | Una negra «tercera» (pendiente en `PLAN.md`), liberando «abierto». |
| La batería toca solo lo escrito (estilos, variaciones, energías). | Suena bien siempre y no hay que programarla. | Un editor de pasos por estilo propio (USR), guardado con la canción. |
| Compases 4/4, 3/4 y 6/8. | Cubren lo que se compone en los estilos de πbot. | 5/4 y 7/8 (pendiente en `PLAN.md`): cada estilo de batería necesitaría sus ritmos. |
| La flash del FM-1 está casi llena. | Skiff y πbot ocupan casi todo el espacio de la aplicación. | Buscar código que no se use antes de sumar funciones grandes. |

## El teclado en la práctica (Port 21)

Lo que el FM-1 permite, medido en su firmware (`fm1_input.h`) y en Skiff:

- La matriz de teclas tiene diodos: no hay teclas fantasma y se pueden apretar todas a la vez.
- No hay velocidad: todas las teclas suenan igual de fuerte.
- El rebote es de 1–2 ms al apretar y ~9 ms al soltar; el teclado se lee cada ~0,6 ms y el audio va en bloques de
  ~0,7 ms. La mano humana, en cambio, separa las teclas de un "a la vez" por 10–30 ms.

Con eso, el teclado de acordes funciona así:

1. **Un acorde a la vez.** Manda la última blanca apretada. Si se pasa de una blanca a otra sin soltar (legato), el
   acorde cambia sin hueco y sin dos acordes encimados. Al soltar la nueva, vuelve el de la blanca que sigue
   apretada, si sigue apretada 60 ms después (al soltar las dos casi juntas, la anterior no alcanza a sonar). Antes,
   dos blancas sonaban como dos acordes juntos: se ensuciaba la armonía y se gastaban voces.
2. **La blanca espera 12 ms a sus negras.** Lo que se aprieta "junto" entra en el mismo acorde, que se ataca una vez.
   12 ms no se perciben como retraso; si ya había una negra apretada, no espera. Una negra que llega después cambia el
   acorde en el acto: sólo entran o salen las notas que cambian, sin volver a atacar el resto.
3. **Soltar una negra cambia el acorde 50 ms después.** Al soltar todo, la negra suele levantarse un poco antes que
   la blanca: antes eso disparaba notas nuevas (por ejemplo, el bajo de la fundamental al soltar inv1) justo
   cuando el acorde terminaba. Ahora el acorde termina como estaba.
4. **Las inversiones salen de las teclas apretadas:** inv1, inv2 o las dos juntas, que en un acorde con séptima es la
   tercera inversión (la séptima en el bajo; en una tríada, la segunda). Antes, soltar una inversión borraba la otra
   aunque siguiera apretada.

## Las voces (Port 21)

**Lo que hay.** Skiff suena 16 voces a la vez con los dos núcleos, que es como viene el FM-1 (8 con uno). Cada motor
tiene además su tope por pista: FM6 6, VOICE 4, PHYS y GRAIN 3; el resto llega a 16. Un acorde de πbot tiene hasta
8 notas (el bajo y hasta 7 arriba, con todos los colores y abierto).

**Lo que pasaba.** Si un acorde no cabía, Skiff le quitaba una voz a lo que llevaba más tiempo sonando: podía ser
una nota importante del acorde, o de la melodía o la batería. El simulador, además, contaba 8 voces (las de un
núcleo), no las 16 del FM-1.

**La estrategia.**
- El acorde se ajusta antes de sonar a lo que cabe: el tope del motor (más el bajo, si va en su pista) y el total
  menos 3 voces que quedan para la melodía y la batería (13 con dos núcleos, 5 con uno). Se quita, en este orden: la
  nota que dobla al bajo, la quinta justa, la fundamental de arriba (no en una inversión: ahí el bajo no es la
  fundamental y se perdería); si aún sobra, las más agudas que no sean colores pedidos. Los colores pedidos (9, 6,
  11/#11) nunca se quitan (0.74; antes la novena se iba después de la fundamental). Sólo si no hay otra salida se
  quitan las de arriba. La conducción de voces sigue usando el acorde completo, así que no se nota el recorte.
- Lo mismo vale para la canción al reproducirse.
- Las familias de sonidos para acordes usan motores sin tope corto (SAMPLE, ANALOG, WHEEL, PHASE) o FM6. VOICE (4)
  queda sólo en Solista, que es para la melodía.
- El simulador cuenta las 16 voces del FM-1.

**Medido en el simulador** (las 5 canciones de fábrica con su batería, piano y bajo aparte): como máximo 9 voces de
16 a la vez, ninguna perdida. Un acorde 7 9 #11 abierto en FM6 queda en sus 6 voces sin perder ninguna al azar.
Con un núcleo (8 voces) el recorte deja el acorde en 5 notas.

**Lo que falta medir en el aparato:** la carga de CPU con el piano de muestras y el órgano WHEEL con 13 voces de
acorde, melodía y batería a la vez (MENU › INFO de Skiff).

## El bajo (Port 22)

El bajo es la nota de abajo de cada acorde (o el pedal). Antes sonaba con el sonido de los acordes: con pads y
cuerdas quedaba barroso, con campanas o pluck no tenía peso. Ahora suena en su propia pista de Skiff (la 3),
monofónico, con su propio sonido: EDIT, canal «bajo» (EDIT es una sola página, un mezclador de cinco canales; SELECT
elige el canal). Familias: Cuerda (PICK BASS de fábrica, contrabajo),
Sintético, FM, Órgano (pedalera), y **Con los acordes**, que es lo de antes (para piano solo, por ejemplo). Al
reproducir, al arpegiar y al rasguear, el bajo sigue yendo a su pista. Además no cuenta en el tope de voces del
sonido de los acordes, así que los acordes tienen una voz más. «SEL + SEQ: sin acordes» lo silencia junto con ellos.

En el parlante del FM-1 el bajo (65–100 Hz) se va a oír poco: es un parlante chico. Con audífonos o por la salida, se
oye entero. MENU › AUDIO de Skiff tiene BASS+ para el parlante.

## Dinámica al reproducir (Port 22)

El FM-1 no tiene velocidad. Al reproducir la canción, la fuerza de acordes y bajo sigue la energía de la parte (la de
su batería: suave 84 %, media 100 %, fuerte 114 %), y el acorde que cae en el primer tiempo del compás lleva un acento
(+6 %). Tocando en vivo, todas las teclas suenan igual.

## Sonidos y volúmenes (Port 21 y 22)

- **De fábrica:** acordes con el piano de muestras de Skiff (SAMPLE PIANO, el mismo con que Skiff enciende),
  melodía con flauta (SAMPLE FLUTE), bajo PICK BASS (FM6). (Port 43) Ya no hay canciones de fábrica en SAVE: se
  empieza con «nueva» (en blanco); sus datos siguen en el núcleo, como material de las pruebas del computador (el
  firmware no los lleva desde la 0.73). SAVE guarda 8 canciones.
- **Las perillas de EDIT** (K2–K4 del canal elegido: Brillo, Golpe…) mueven el parámetro que corresponde a cada motor de Skiff; antes había
  dos juegos (ANALOG y FM6) y con el piano de muestras «Grosor» movía la afinación.
- **Familias:** Piano, EP, Pad, Órgano (el órgano de ruedas de Skiff, WHEEL), Cuerdas, Pluck, Campana, Drone, Viento
  (flauta, saxo, clarinete, metales), Solista (leads), Metales y Metal FM.
- **Volumen por preset:** cada preset trae un ajuste medido en el simulador para que todos suenen parejo al cambiar
  de sonido (antes había hasta 12 dB de diferencia entre uno y otro).
- **Mezcla:** una nota de la melodía suena a la par del acorde que la acompaña, o un poco encima; el bajo 2 dB
  debajo del acorde; la batería, un poco debajo de los acordes. Pistas: acordes −9 dB, melodía −2 dB, bajo −7 dB,
  batería −8 dB (LEVEL de Skiff). Con 3 dB menos que en el Port 21, el limitador de Skiff (en −5 dBFS) ya casi no
  actúa: el ataque de un acorde de piano lo hacía trabajar hasta un 9 % del tiempo y bajar hasta 5 dB; ahora, como
  mucho un 3 % y 2 dB, en el coro fuerte. MASTER tiene margen para compensar.
- **Las pruebas escuchan la mezcla:** el simulador mide cada instrumento solo y comprueba estas proporciones y que el
  limitador quede casi quieto. No reemplaza escuchar, pero avisa si algo se descompensa.

## Las pistas de Skiff

Cada instrumento de πbot va en una pista de Skiff (`pibot_app.c`): pista 1 los acordes, 2 la melodía, **3 el bajo**,
4 la batería y 5 el loop (que usa el sonido de la melodía). Si el bajo está «Con los acordes», va en la pista 1.

## La mascota (Port 24 y 28)
La π de arriba a la derecha es la mascota de πbot. Vive en el encabezado: pasea, juega con una pelotita, salta con
cada acorde o nota, con PLAY se queda y baila al compás y, si nadie toca nada 45 s, vuelve a su lugar y se duerme
(«z z») hasta la próxima tecla. Pasa por detrás de los textos del encabezado, así que nunca tapa información; no le
afectan los cambios de pantalla. Cuando sólo se mueve ella, se redibuja sólo la franja de arriba. (Hito 5: las
visuales al tocar se sacaron del firmware para dejar memoria libre; la mascota sigue a la vista mientras se toca.)

## GLIDE LEAD (Port 26)
Solista, variante 5: un lead monofónico. Ligando notas (la nueva mientras la anterior sigue apretada) desliza de una
a otra sin volver a atacar; al soltar, vuelve a la que sigue apretada. Tocando suelto, cada nota ataca y no desliza.
En EDIT (canal melodía): Glide de 0 a 500 ms (118 de fábrica, el mismo tiempo para cualquier intervalo), Modo (legato o
siempre: desliza también entre notas sueltas), Corte y Resonancia. Es el ANALOG de Skiff: una sierra con una
cuadrada una octava abajo, un filtro con algo de resonancia y una envolvente de filtro corta.

## VOX PAD (Port 27)
Pad, variante 4: un coro sintetizado con el motor de voz de Skiff. Entra despacio (~0,3 s), se apaga largo (~2 s),
tiene un vibrato suave que llega tarde, y cada nota queda un poco desafinada para que suene a coro. EDIT K2 "Vocal"
pasa de A a E, I, O, U (y muestra cuál); K4 "Va hacia" hace que cada nota se deslice hacia otra vocal en ~½ s; una
LFO con destino "vocal" la mueve sola. Toca hasta 4 voces (el acorde se ajusta a 4; el
bajo va aparte).
