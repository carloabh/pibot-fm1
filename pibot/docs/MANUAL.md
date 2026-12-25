# πbot 0.83: manual de uso

πbot es un firmware para el M-VAVE FM-1, hecho sobre Skiff, para **capturar ideas musicales**: una progresión de
acordes armada por secciones, con batería, bajo y una melodía encima. Este manual describe cómo funciona la versión
0.83, pantalla por pantalla.

El aparato muestra todo en inglés. En este manual, los nombres en **negrita** son los que se ven en la pantalla, con su
explicación en español al lado.

Las capturas salen del simulador (el mismo código que corre en el FM-1), con la canción de prueba «Pivot demo»: lo que
importa es la pantalla, no la canción.

---

## Índice

1. [Ideas básicas](#1-ideas-básicas)
2. [Los controles del FM-1](#2-los-controles-del-fm-1)
3. [Lo que se repite en todas las pantallas](#3-lo-que-se-repite-en-todas-las-pantallas)
4. [El teclado: acordes, melodía y bajo](#4-el-teclado-acordes-melodía-y-bajo)
5. [SEL mantenido: los atajos](#5-sel-mantenido-los-atajos)
6. [REC: grabar](#6-rec-grabar)
7. [HOME: la canción](#7-home-la-canción)
8. [SEQ: las secciones y sus acordes](#8-seq-las-secciones-y-sus-acordes)
9. [ARP: cómo se tocan los acordes y las líneas de bajo](#9-arp-cómo-se-tocan-los-acordes-y-las-líneas-de-bajo)
10. [EDIT: el mezclador y los sonidos](#10-edit-el-mezclador-y-los-sonidos)
11. [FX: los efectos](#11-fx-los-efectos)
12. [ENV: las envolventes](#12-env-las-envolventes)
13. [LFO: las modulaciones](#13-lfo-las-modulaciones)
14. [GLO: ajustes y ayuda](#14-glo-ajustes-y-ayuda)
15. [SAVE: canciones y plantillas](#15-save-canciones-y-plantillas)
16. [Límites](#16-límites)
17. [Resumen rápido](#17-resumen-rápido)

---

## 1. Ideas básicas

**La canción se escribe en grados, no en notas.** Un acorde es «V7» o «vi», no «G7» o «Am». Por eso se puede
transponer una sección, o usarla en otra tonalidad, sin reescribirla.

La canción tiene tres niveles:

| Nivel | Qué es | Dónde se edita |
|---|---|---|
| **Sección** (Section) | Una progresión de hasta 16 acordes con un papel (Intro, Verse, Chorus, Bridge…) y un compás (4/4, 3/4 o 6/8). Hasta 12 secciones por canción. | SEQ |
| **Parte** (Part) | Pone una sección en un lugar de la canción, con su tonalidad, su modo, sus vueltas y su batería. La misma sección puede sonar en varias partes y en tonalidades distintas. Hasta 24 partes. | HOME |
| **Canción** (Song) | La lista de partes, más el tempo, los sonidos, la mezcla y los efectos. Se guardan 8. | HOME, SAVE |

Encima de eso:

- **Maneras (Way, A–H):** 8 formas de tocar un acorde (bloque, rasgueo, arpegio, ritmos). Cada acorde usa una, o «—», que
  es el acorde en bloque una vez. Se editan en ARP.
- **Líneas de bajo (Bass, 1–8):** figuras de bajo de 1 o 2 compases, guardadas por grado: la misma línea sigue a cada
  acorde. Sin línea, el bajo toca la nota grave del acorde, sostenida.
- **Transiciones:** cuando dos partes seguidas están en tonalidades distintas, πbot arma el puente (pivote, dominante,
  ii–V, pedal) según un estilo.
- **Loop:** la melodía grabada sobre la canción, que sigue los cambios de tonalidad.

---

## 2. Los controles del FM-1

| Control | Qué hace en πbot |
|---|---|
| **Teclas blancas (16)** | Con el teclado en acordes, los grados de la tonalidad. En melodía o bajo, notas. |
| **Teclas negras (11)** | Con el teclado en acordes, los colores del acorde (7, 9, sus4, inversiones, sustain…). En melodía o bajo, notas. |
| **K1–K4** | Las cuatro perillas de abajo. El pie de cada pantalla dice qué hace cada una y su valor. |
| **SELECT** | Cambia el grupo de K2–K4 (las barritas sobre el pie dicen cuántos grupos hay). En EDIT elige el canal. |
| **PRESETS / ALGORITHM** | Cambian el sonido del instrumento activo: PRESETS la familia (Piano, EP, Pad…) y ALGORITHM la variante. |
| **HOME · SEQ · ARP · EDIT · FX · ENV · LFO · GLO · SAVE** | Abren su pantalla. Apretado otra vez, el mismo botón pasa a la página siguiente (y vuelve a la primera). Desde SEQ, ARP, EDIT, FX, ENV, LFO, GLO y SAVE, **HOME vuelve a la canción**. |
| **PLAY** | Toca la canción desde la parte elegida; en SEQ, la sección sola, en loop. Otra vez: para. |
| **REC** | Toque corto: graba donde corresponde. Mantenido: la lista de todo lo que se puede grabar. |
| **OCT+ / OCT−** | **OCT+ ejecuta** lo que la pantalla propone (agregar, borrar, crear, guardar…). **OCT− cancela o vuelve.** Si no hay nada que hacer, OCT+ lo dice: «nothing to do · octave: SEL + OCT+». |
| **SEL** | Toque: cambia el teclado (acordes → melodía → bajo). Mantenido: atajos con otros botones, y K1 mueve. |
| **GLO mantenido** | El mapa del FM-1: lo que se aprieta o se gira se explica (ver [GLO](#14-glo-ajustes-y-ayuda)). |

Tres reglas valen en todo el firmware:

1. Si algo existe, se ve en la pantalla.
2. El mismo gesto hace lo mismo en todas partes: OCT+ ejecuta, OCT− vuelve, SEL + K1 mueve, REC escribe.
3. Nada cambia sin que se note: cada acción deja un aviso corto y gris.

**Borrar siempre lleva dos pasos:** una perilla pone **Delete: yes** y OCT+ confirma. OCT− o girar otra cosa lo cancela.

---

## 3. Lo que se repite en todas las pantallas

![HOME tocando](manual/02-home-tocando.png)

**El encabezado** (arriba), de izquierda a derecha:

- un **punto naranja** antes del nombre de la pantalla, si hay cambios que todavía no se guardaron;
- la **pantalla y su página** (HOME, P1/4);
- la **etiqueta del teclado**: CHORDS (acordes), MELODY (melodía) o BASS (bajo), siempre visible;
- la etiqueta de **REC** cuando se graba (REC, REC HOLD, REC TIME, REC BASS);
- el nombre de la página, de la canción o de lo que se edita;
- a la derecha, el **tempo** o, mientras suena, el **acorde que suena** («G7», «Dm7») y la vuelta («pass 1/2»);
- la **batería**, solo cuando queda menos del 50 %: una pila y el porcentaje, de a 5 (gris; naranja desde 20 %, rosado
  desde 10 %). Es un cálculo aproximado a partir del voltaje. No sale con el FM-1 conectado por USB a un computador, ni
  donde no cabe (por ejemplo, mientras suena la canción en HOME, el acorde y la vuelta ocupan su lugar);
- la **mascota** πbot: duerme si no se toca nada y baila cuando suena la canción.

**El pie** (abajo): K1–K4 con su nombre y su valor. La perilla que se acaba de girar se ilumina en verde. Un
**candado** marca la que no se puede usar ahí (por ejemplo, una parte fijada). Las barritas sobre el pie son los
grupos de SELECT: la verde es el activo.

![La batería al 45 %](manual/82-bateria.png)

**Los avisos:** una línea gris sobre el pie, que dura menos de dos segundos.

![Un aviso](manual/55-aviso.png)

**Al encender**, la pantalla de arranque dura unos 2,5 segundos; cualquier tecla o botón la corta. Luego se abre HOME
con la última canción.

![Arranque](manual/00-arranque.png)

---

## 4. El teclado: acordes, melodía y bajo

Un toque de **SEL** cambia lo que toca el teclado: **acordes → melodía → bajo → acordes**. La etiqueta del encabezado
lo dice siempre, y la luz de SEL queda encendida en melodía y bajo.

### Acordes

- **Blancas:** las 7 primeras son las tríadas de I a VII de la tonalidad de la parte; las 7 siguientes, las séptimas
  de I a VII; las dos últimas dependen del modo: en mayor, **iv** y **bVI** prestados del modo menor.
  - **En menor**, esas dos últimas dan **IV mayor** (préstamo dórico; F en Cm, con 7 da F7) y **V7** (menor
    armónico; G7 en Cm). La blanca del v sigue dando **v menor** (Gm). En mayor y lidio, iv y bVI.
  - En los otros modos (en C):

    | Modo | Blanca 15 | Blanca 16 |
    |---|---|---|
    | major, lydian (mayor, lidio) | **iv** (Fm) | **bVI** (Ab) |
    | minor (menor) | **IV** (F; con 7, F7) | **V7** (G7) |
    | dorian (dórico) | **bVI** (Ab, del eólico; con 7, Abmaj7) | **V7** (G7) |
    | phrygian (frigio) | **I mayor** (C, frigio dominante; con 7, C7) | **V7** (G7) |
    | mixol. (mixolidio) | **iv** (Fm) | **V7** (G7) |
- **Negras:** se suman a la blanca: **7, 9, sus4, inv1, inv2, 6/9, 11/#11, sus2,
  open (abierto), sustain (sostén), borrowed (prestado).**
  - los colores son intervalos fijos: **9** es la 9ª mayor y **6/9** suma la 6ª mayor y la 9ª, sobre cualquier grado;
  - **11/#11** da **11** sobre acordes menores y semidisminuidos (Dm11) y **#11** sobre mayores y dominantes
    (Cmaj7#11, G7#11);
  - **sus2 + sus4** juntas: **power chord** (fundamental, quinta y octava, sin tercera; «G5»);
  - inv1 + inv2 juntas: tercera inversión en un acorde con séptima;
  - **open** abre el acorde: reparte sus notas en un registro más amplio;
  - **sustain** mantiene el acorde al soltar la blanca, hasta soltar la negra;
  - **borrowed** toma el acorde del mismo grado en el modo paralelo (ver la tabla de abajo);
  - una negra sola no suena.
- **Open y sustain se pueden dejar puestas:** un **toque corto** (sin tocar blancas) la activa y otro la quita; un aviso
  lo dice y arriba queda la etiqueta **OPEN**, **SUST** u **OPEN·SUST** (mientras se graba, solo la letra). Mantenidas
  mientras se toca una blanca funcionan como las demás negras.
  - Con **open** puesta, todos los acordes salen abiertos, también los que se graban con REC.
  - Con **sustain** puesta, cada acorde sigue sonando hasta el siguiente. Se corta con otro toque, con PLAY o STOP, o con
    SEL + PLAY (que además la quita). Pasar a melodía o bajo también la quita; open queda para cuando se vuelva a acordes.

    ![Open y sustain puestas](manual/83-open-sustain.png)
- **Un acorde a la vez:** manda la última blanca apretada. Al pasar de una blanca a otra sin soltar, el acorde cambia
  sin hueco. Al soltar la nueva, vuelve el de la que sigue apretada.
- Una negra que llega después de la blanca cambia el acorde en el acto: solo entran o salen las notas que cambian.
- Las voces siguen al acorde anterior: el nuevo queda lo más cerca posible, sin saltos.

**GLO › keys** muestra qué toca cada tecla en la tonalidad actual, y se iluminan al apretarlas. **Mantener una
negra muestra lo que dan las blancas con ella**: con 7 apretada se ven las séptimas, con borrowed los acordes
prestados (y una línea lo explica). Se abre rápido **manteniendo SEQ**, y ahí **K2 Key cambia el tono y K3 Mode el modo** de la
parte: el teclado toca en la tonalidad nueva en el acto, para probar antes de grabar (SEL + REC lo deshace).

![GLO keys, acordes](manual/49-glo-teclas.png)

#### Qué da «borrowed»

**Borrowed** (prestado) toma el acorde del mismo grado en el **modo paralelo**: en mayor, el del menor; en menor, el del mayor. En C:

| Blanca | C major | + borrowed | C minor | + borrowed |
|---|---|---|---|---|
| 1 | I (C) | i (Cm) | i (Cm) | I (C) |
| 2 | ii (Dm) | ii° (Ddim) | ii° (Ddim) | ii (Dm) |
| 3 | iii (Em) | **bIII (Eb)** | III (Eb) | #iii (Em) |
| 4 | IV (F) | **iv (Fm)** | iv (Fm) | **IV (F)** |
| 5 | V (G) | **v (Gm)** | v (Gm) | **V (G)** |
| 6 | vi (Am) | **bVI (Ab)** | VI (Ab) | #vi (Am) |
| 7 | vii° (Bdim) | **bVII (Bb)** | VII (Bb) | vii° (Bdim) |
| 8–14 (séptimas) | Imaj7 … viiø7 | i7, iiø7, bIIImaj7, iv7, v7, bVImaj7, bVII7 | i7 … VII7 | Imaj7, ii7, #iii7, IVmaj7, **V7**, #vi7, viiø7 |
| 15 | iv (Fm) | iv (Fm) | **IV (F)** | IV (F) |
| 16 | bVI (Ab) | bVI (Ab) | **V7 (G7)** | V7 (G7) |

Los más usados: en mayor, **bVII** (blanca 7 + borrowed), **bIII** (3), **bVI** (6) e **iv** (4 o la blanca 15); en
menor, **V** (5) y **IV** (4). Con «borrowed» apretado, GLO › keys lo muestra:

![GLO keys con borrowed apretado, en C major](manual/49b-glo-teclas-prestado.png)

![GLO keys en C minor: las dos últimas dan IV y V7](manual/49c-glo-teclas-menor.png)

### Melodía

Las teclas tienen dos modos (**Keys**: K4 en GLO › keys, o la fila **Melody keys** de GLO › settings):

- **piano**: cada tecla es su nota, cromática, de fa a sol, como un teclado común.
- **scale**: las blancas tocan la escala de la sección que suena (sonando, la que suena; en SEQ, la de la sección),
  desde su tónica: la primera blanca es la tónica en o sobre el fa de abajo. Las negras dan, en orden, las cinco notas
  que quedan fuera de la escala. Así cualquier blanca va con la progresión, en cualquier tono y modo.

La octava se corre con **SEL + OCT+ / OCT−** (de −2 a +2) o en **GLO › Melody octave**.

![GLO keys, melodía](manual/50-glo-teclas-melodia.png)

### Bajo

Igual que la melodía, dos octavas más abajo, con el sonido del bajo. **SEL + OCT** corre su octava (de −1 a +1).
Con el teclado en bajo, un toque de REC graba la línea de bajo elegida (ver [ARP P3](#p3-lines-las-líneas-de-bajo)).

---

## 5. SEL mantenido: los atajos

Mantener SEL un momento muestra lo que hace con cada botón:

![SEL mantenido](manual/07-sel-mantenido.png)

| Atajo | En pantalla | Qué hace |
|---|---|---|
| **SEL + PLAY** | panic | Pánico: todo en silencio (también suelta la reverb congelada). |
| **SEL + OCT+ / OCT−** | octave mel. / bass oct. | Octava de la melodía (o del bajo, si el teclado está en bajo). |
| **SEL + SAVE** | save | Guarda la canción en su lugar, o en el primero libre si es nueva (ver [SAVE](#15-save-canciones-y-plantillas)). |
| **SEL + REC** | undo | Deshace el último cambio (acordes, partes, tomas de loop, líneas de bajo…). |
| **SEL + SEQ** | silence | Silencio rápido, en ronda: suena todo → sin acordes (batería y melodía; etiqueta −CHORDS) → sin batería (acordes y melodía; etiqueta −DRUMS). |
| **SEL + FX** | freeze | Congela la reverb (queda sonando su cola); otra vez la suelta. |
| **SEL + sustain** | tonic | Pedal: el bajo queda en la tónica. |
| **SEL + K1** | move | Mueve lo elegido: una parte en HOME, un acorde en SEQ. |
| **SEL + ALGORITHM** | — | Vuelve las macros del sonido activo a las de fábrica. |
| **SEL + girar una perilla** | — | Pasos finos (volumen de a 0,5 dB, valores largos de a 1). |

Soltar SEL sin haberlo usado cambia el teclado.

---

## 6. REC: grabar

### Toque corto

Depende de dónde se está:

| Dónde | REC |
|---|---|
| SEQ | Prende o apaga REC en el último modo usado. |
| HOME P4 (loop) | Graba la melodía encima de la canción. |
| Teclado en bajo, o en ARP P3/P4 | Graba la línea de bajo elegida (una toma con cuenta). Otro toque la termina. |
| Cualquier otra pantalla | Abre SEQ en la sección de la parte elegida, con REC prendido. |

REC escribe acordes, así que en SEQ el teclado vuelve a acordes solo, y un aviso lo dice («keyboard: chords · REC on»).

### Mantenido: la lista

Mantener REC (un tercio de segundo) muestra todo lo que se puede grabar. **La blanca que se aprieta elige y empieza a
grabar en el acto**, desde cualquier pantalla. Soltar REC sin tocar una tecla no hace nada, y las teclas apretadas
mientras se mantiene REC no suenan.

![REC mantenido](manual/15-rec-lista.png)

1. **chords · adds** (acordes, agrega): SEQ, cada blanca agrega un acorde al final.
2. **chords · fixed** (acordes, fijo): SEQ, cada blanca reemplaza el acorde elegido y se queda en él.
3. **chords · in time** (acordes, a tiempo): SEQ, graba cuándo se toca cada acorde (ver [REC TIME](#rec-time)).
4. **melody (in the loop)** (melodía): HOME P4, grabando una toma.
5. **bass line N** (línea de bajo): ARP P3, una toma de la línea elegida.

---

## 7. HOME: la canción

HOME tiene cuatro páginas: **song (canción) → pivot (pivote) → drums (batería) → loop**. El botón HOME pasa de una a otra. En las cuatro,
**K1 recorre las partes** y **SEL + K1 mueve la parte** (con la canción detenida; P1 lo recuerda abajo: «SEL + K1
moves it»).

### P1 song: la canción

![HOME, canción nueva](manual/01-home-nueva.png)

La lista de partes. Cada fila: el color de su papel (Intro, Verse, Chorus…), el nombre de la sección, la tonalidad,
las vueltas (×2) y lo que dura. «empty» en naranja: la sección todavía no tiene acordes. Abajo, el total de compases
y el tiempo de la canción (∞ si alguna parte se repite sin fin). Con la canción sonando, ▶ marca la parte que suena y
una barra verde avanza por la fila.

Una canción nueva empieza con una sección «Verse» vacía, en C, sin batería. El teclado ya toca: no hace falta tener
una canción para tocar acordes.

![HOME tocando](manual/02-home-tocando.png)

**PLAY** toca la canción desde la parte elegida.

**Perillas, con una parte elegida** (tres grupos de SELECT):

| Grupo | K2 | K3 | K4 |
|---|---|---|---|
| 1 | **Section:** qué sección toca esta parte | **Key:** la tónica | **Loops:** las vueltas, 1–32, o ∞ |
| 2 | **Mode:** major, minor, dorian, phrygian, lydian, mixol. | **Lock:** «yes» fija la parte | — |
| 3 | **Delete:** «yes» y OCT+ la borra | — | — |

![HOME, Mode y Lock](manual/03-home-modo.png)

Una parte **fijada** no cambia: sus perillas llevan candado, que parpadea si se intenta.

![Parte fijada](manual/04-home-bloqueada.png)

**La fila «+»** (después de la última parte) agrega partes. **K2 Add** elige qué: una de las secciones que ya existen,
una sección nueva de cierto papel («new: Outro»), o **new: N.C.** (una parte sin acordes, para silencios o un bajo solo).
**OCT+ la agrega.** La parte nueva toma la tonalidad de la última.

![Agregar una parte](manual/05-home-agregar.png)

Para borrar una parte: SELECT al grupo 3, K2 Delete «yes», **OCT+** borra y **OCT−** cancela.

![Borrar una parte](manual/06-home-borrar.png)

### P2 pivot: el paso entre tonalidades

![Pivote](manual/08-pivote.png)

Cómo se pasa de cada parte a la siguiente cuando cambia la tonalidad. Cada fila muestra la progresión de la parte, con
los acordes del puente marcados. Abajo, el salto («C→G»), el acorde pivote y lo que es en cada tonalidad («Am: vi in C
and ii in G») y lo que se va a tocar («pivot Am D7 · at the end»). Si la parte siguiente está en la misma tonalidad, no
hay perillas.

| Grupo | K2 | K3 | K4 |
|---|---|---|---|
| 1 | **Style:** personal, pop, classic, jazz, dream, shoegaze, film | **Type:** direct (directa), pivot (acorde pivote), dom. (dominante), ii–V, pedal | **Place:** before (al final de la parte), spread (repartido), after (al empezar la siguiente). Con pedal: la nota del pedal |
| 2 | **Pivot:** auto, o cuál de los acordes comunes (con tipo pivot) | **V7:** suma la dominante de la nueva tonalidad | — |

Un estilo elige Type, Place y V7 según el salto. Tocar Type, Place, Pivot o V7 deja el estilo en «personal».

![Pivote, tipo ii–V](manual/09-pivote-tipo.png)

### P3 drums: la batería

![Batería](manual/10-bateria.png)

La batería de cada parte, con una grilla que la dibuja. 14 estilos escritos a mano, sin nada al azar: suena igual
cada vez. Al girar una perilla, se escucha.

| Grupo | K2 | K3 | K4 |
|---|---|---|---|
| 1 | **Style:** no, pop, rock, altern. (alternativo), shoegaze, dream, ballad, film (cine), jazz, neo soul, rap, trap, electro, p.punk (post-punk), breaks (breakbeat). Solo salen los que existen en el compás de la sección; breaks, solo en 4/4 | **Var.** (variación): A–D | **Energy:** soft, medium, strong |
| 2 | **Fill:** yes/no, el redoble al final de la vuelta | — | — |

**OCT+ copia esta batería a todas las partes.**

![Batería en todas las partes](manual/11-bateria-todas.png)

### P4 loop: la melodía grabada

La melodía grabada sobre la canción. Dos conceptos:

- **Gajo** (en pantalla, *slice*): melodía de una **sección**; suena cada vez que esa sección suena.
- **Toma** (*take*): melodía de **una vuelta** de una parte. Si una vuelta tiene toma, suena la toma; si no, el gajo.

Con **Follow: key**, la melodía se transpone con la tonalidad de cada parte; con **fixed**, no. El loop usa el sonido
de la melodía.

**La rueda** muestra un tercio de la canción: un arco por vuelta, del color de su sección, con compases y tiempos. Las
notas van en la franja de adentro (más afuera, más agudas): verde el gajo, naranja la toma, rojo lo que se está
grabando. La marca de arriba es el punto actual. Arriba a la izquierda, la «pizza» es la canción entera.

![Loop, la rueda](manual/12-loop-rueda.png)

- **K1 Wheel** gira la rueda (de a 1/16; rápido, de a un tiempo o un compás; con SEL, de a 1/64). La nota más cercana se
  destaca en blanco y suena al llegar.
- Con PLAY, la rueda sigue a la canción.
- **REC** graba una **toma de canción**: lo que se toca queda en la vuelta que suena.

![Loop grabando](manual/13-loop-grabando.png)

| Grupo | K2 | K3 | K4 |
|---|---|---|---|
| 1, la vuelta | **Follow:** key (sigue el tono) o fixed (fijo) | **Volume** del loop | **Delete:** take (la toma) o slice (el gajo); OCT+ lo borra |
| 2, la nota (sobre una nota) | **Pitch:** la altura | **Pos.:** la posición | **Dur.:** la duración (hasta el final de la vuelta siguiente: la nota puede seguir sonando sobre la otra vuelta) |
| 3, más (sobre una nota) | **Velocity:** la fuerza | **Delete:** borra la nota (OCT+) | **Quantize:** ajusta la vuelta a 1/16, 1/8, 1/8T, 1/4 (OCT+) |

**OCT+ abre la vuelta como rollo de piano** (la toma o el gajo, en grande). En el rollo, K1 recorre las notas, K2–K4
las editan, y un grupo más cuantiza la vuelta entera (**K2 Quantize** cuánto, **K3 Grid** la grilla, OCT+ aplica). **REC en el rollo graba
el gajo** (se repite cada vez). **OCT− vuelve a la rueda.**

![Loop, el rollo](manual/14-loop-rollo.png)

---

## 8. SEQ: las secciones y sus acordes

SEQ abre la sección de la parte elegida. **SEQ otra vez pasa a la sección siguiente**; después de la última aparece
«new section». **HOME** vuelve a la canción. **Mantener SEQ** abre las teclas (GLO › keys) con el tono y el modo
en K2 y K3.

![SEQ](manual/16-seq.png)

- Arriba, las pestañas de las secciones (la abierta, resaltada) y cuántas veces está en la canción.
- Al medio, los acordes como bloques: el ancho es lo que dura, la línea de color arriba es su manera, «×1» su
  duración. El último bloque, punteado, es «+» (agregar al final).
- Debajo, el acorde elegido: nombre, cuál es y cuántos hay («chord 2/4»), compases («· open» si se grabó con
  esa negra), la línea de bajo («bass sect. n.» es la de la sección; «bass note», la nota sostenida) y la manera que usa («way B»).
- Abajo: tonalidad, compases y acordes de la sección.

**PLAY** toca la sección sola, en loop («audition»), con su batería.

**K1 recorre:** la sección (antes del primer acorde), cada acorde y el «+». **SEL + K1 mueve el acorde.**

### Con la sección elegida

![SEQ, la sección](manual/17-seq-seccion.png)

| Grupo | K2 | K3 | K4 |
|---|---|---|---|
| 1 | **Role** (papel): Intro, Verse, Pre, Chorus, Bridge, Solo, Outro | **Base:** cuánto dura «×1»: 1, 2 o 4 compases por acorde (bars) | **Meter** (compás): 4/4, 3/4, 6/8 |
| 2 | **Copy:** «yes» y OCT+ crea una variante (copia) de la sección | **Way:** la manera de todos sus acordes de una vez («—» o A–H; «mixed» si son distintas) | **Bass:** su línea de bajo (note, 1–8) |
| 3 | **Delete:** «yes» y OCT+ la borra (solo si no está en la canción: si no, dice «in use») | — | — |

### Con un acorde elegido

| Grupo | K2 | K3 | K4 |
|---|---|---|---|
| 1 | **Dur.** (duración): ½, ×1, ×2… (en REC TIME, en tiempos: beats) | **Type:** diat. (la tríada del grado), 7th, 9th, add9, sus2, sus4, major, minor, dom7, dim, aug (conserva los colores: 6, 11/#11, open, pedal, borrowed) | **Inv.** (inversión): root (fundamental), 1st, 2nd, 3rd |
| 2 | **Degree** (grado): I a VII | **Plays** (suena): yes · bass (solo el bajo) · N.C. (silencio) | **Way:** «—» (bloque una vez) o A–H |
| 3 | **Delete:** «yes» y OCT+ lo borra | **Bass:** sect. (la línea de su sección), note, o una línea 1–8 | **Open:** yes/no, el acorde abierto sin volver a grabar |

![SEQ, la manera del acorde](manual/18-seq-manera.png)

![SEQ, el bajo del acorde](manual/19-seq-bajo.png)

**N.C.** (sin acorde) deja un hueco: silencio, o solo el bajo («N.C. · bass D»). Se ve en gris.

![Un acorde N.C.](manual/20-seq-nc.png)

### Una sección nueva

Después de la última sección, SEQ muestra «new section». **K2 Role elige el papel y OCT+ la crea.** Las secciones
nuevas toman el último compás elegido.

![Sección nueva](manual/21-seq-nueva.png)

### Escribir acordes con REC

Con REC prendido, las blancas (con sus negras) escriben acordes. El modo se elige manteniendo REC (ver
[REC](#6-rec-grabar)); un toque corto prende el último modo.

**REC (chords · adds):** cada blanca agrega un acorde al final de la sección y avanza.

![REC agrega](manual/22-seq-rec.png)

**REC HOLD (chords · fixed):** cada blanca reemplaza el acorde elegido y se queda ahí. Sirve para corregir uno sin tocar los demás.

![REC HOLD](manual/23-seq-rec-fijo.png)

#### REC TIME

Graba **cuándo** se toca cada acorde. **PLAY vacía la sección, da la cuenta y graba**; cada blanca empieza un acorde
nuevo en ese momento, ajustado a la corchea, y cada acorde dura hasta el siguiente. **REC, o PLAY otra vez, terminan la toma**
(el FM-1 no tiene STOP). Los acordes quedan con su duración exacta («1 beat», «2 beats»).

![REC TIME](manual/24-seq-rec-tiempo.png)

La cuenta (**Count**) y el metrónomo (**Metronome**) se ajustan en GLO. Máximo 16 acordes por sección.

---

## 9. ARP: cómo se tocan los acordes y las líneas de bajo

ARP tiene cuatro páginas: **pattern (patrón) → detail (detalle) → lines (líneas) → line (línea)**. El botón ARP pasa de una a otra.

### P1 pattern: las maneras

![ARP, pattern](manual/25-arp-patron.png)

La grilla de las 8 **maneras** (A–H), una fila cada una: modo, repetición o paso, rango y largo. Lo que se cambia
se ve en blanco; lo que quedó de fábrica, en gris. Debajo, un dibujo de cómo suena la manera elegida, y quién la usa
(«Verse, Chorus · 2 chords», o «unused»). Con la canción detenida, el teclado toca con la manera que se edita.

| Grupo | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| 1 | **Way:** A–H | **Mode:** block (bloque), strum (rasgueo), up (arriba), down (abajo), up-dn (arriba y abajo), random (azar) | **Repeat** (block y strum): once (una vez), 1/4 … 1/32, o un ritmo. **Rate** (los arpegios): 1/4 … 1/32 | **Range:** 1–4 octavas (oct) |
| 2 | Way | **Gate:** cuánto dura cada golpe, 10–100 % («—» si suena una sola vez) | — | — |

Los **ritmos** de Repeat: charleston, tresillo, offbeat (contratiempo), 2 and 4, bossa, clave, gallop (galope),
syncopated (sincopado). En 3/4 y 6/8 algunos cambian (hemiola, bell…).

![ARP, un ritmo](manual/26-arp-ritmo.png)

### P2 detail: el detalle

![ARP, detail](manual/27-arp-detalle.png)

Lo fino de la manera elegida, con una vista previa sobre una tríada (o sobre el acorde que suena).

| Mode | K2 | K3 | K4 | Grupo 2, K2 |
|---|---|---|---|---|
| block, up, down, up-dn | **Accent:** qué golpes suenan más fuerte (no, 1st, every 2, 3 o 4) | — | **Swing** | **Human** (humano: pequeñas variaciones) |
| strum | **Rate:** tiempo entre cuerdas | **Dir.** (dirección): down, up, alternate | **Swing** | **Human** |
| random | **Density:** cuántas notas suenan | — | **Swing** | **Human** |

### P3 lines: las líneas de bajo

![ARP, lines](manual/28-arp-lineas.png)

Las 8 líneas de bajo, con un dibujo de cada una. Se guardan **por grado desde la fundamental del acorde**: una línea
grabada sobre C (C-E-G) toca A-C-E sobre Am. Abajo, quién la usa.

| Grupo | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| 1 | **Line:** 1–8 | **Delete:** «yes» y OCT+ la borra (aunque esté en uso; SEL + REC la recupera) | **Hear** (oír): la línea suena en loop sobre el acorde de la última blanca, sin PLAY | **Bars** (compases): 1 o 2 |
| 2 | Line | **Copy:** «yes» y OCT+ la copia en la primera línea libre, que queda elegida (para variarla en P4) | — | — |

**REC graba la línea elegida**: cuenta un compás y graba 1 o 2 compases sobre lo que suena. El teclado pasa a bajo
solo. REC otra vez termina la toma; SEL + REC la deshace.

![Toma de la línea de bajo](manual/29-arp-toma.png)

Un acorde usa la línea de su sección, la suya o ninguna («note»: la nota grave del acorde, sostenida). Se elige en
SEQ (grupo 2 de la sección o grupo 3 del acorde).

### P4 line: la línea, nota por nota

![ARP, line](manual/30-arp-linea.png)

La línea elegida en P3, como rollo de piano, en semicorcheas.

| Grupo | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| 1 | **Note:** cuál se edita | **Pitch** (altura): de a un grado; con SEL, la alteración | **Pos.** (posición) | **Dur.** (duración) |
| 2 | Note | **Velocity** (fuerza): 15 niveles | **Delete:** «yes» y OCT+ la borra | **New:** «yes» y OCT+ agrega una después |

---

## 10. EDIT: el mezclador y los sonidos

![EDIT, acordes](manual/31-edit-acordes.png)

Una sola página: el mezclador de cinco canales, **chords, bass, drums, loop, melody** (acordes, bajo, batería,
loop y melodía). **SELECT elige el canal**
(o EDIT otra vez pasa al siguiente). Arriba, el sonido del canal; un asterisco (*) si sus macros no son las de fábrica.

**El teclado se presta:** al elegir acordes, bajo o melodía, el teclado toca ese canal. Al salir de EDIT vuelve el de
antes (salvo que se haya cambiado a mano con SEL).

| Canal | K1 | K2 | K3 | K4 | PRESETS / ALGORITHM |
|---|---|---|---|---|---|
| chords, melody | **Volume** | tres macros del sonido (dependen del motor: Bright, Peak, Body, Attack, Ratio, Saturat., Glide…) | | | familia / variante |
| bass | **Volume** | tres macros | | | familia / variante |
| drums | **Volume** | **Kit** («Style»: el que sugiere el estilo, o uno fijo) | **Tune** (afinación) | **Decay** (caída) | PRESETS: el kit |
| loop | **Volume** | — | — | — | (usa el sonido de la melodía) |

Las macros más comunes: **Bright** es el brillo; **Peak**, la resonancia; **Body**, el grosor; **Attack**, el golpe
del comienzo; **Ratio**, el timbre de los sonidos FM.

El volumen va de a 1 dB (con SEL, de a 0,5); por debajo de −24 dB, el canal queda apagado (**off**).

![EDIT, bajo](manual/32-edit-bajo.png)

![EDIT, batería](manual/33-edit-bateria.png)

![EDIT, loop](manual/34-edit-loop.png)

**Los sonidos:**

- Acordes y melodía: Piano, EP, Pad, Organ (órgano), Strings (cuerdas), Pluck, Bell (campana), Drone, Wind (viento),
  Lead (solista), Brass (metales), FM Brass (metal FM). Cada familia tiene de 2 a 5 variantes.
- Bajo: With chords (el bajo sale del sonido de los acordes, sin canal propio: su volumen y su ENV quedan con
  candado), String (cuerda), Synth (sintético), FM, Organ (órgano).
- Batería: Acoustic, 808, Lo-fi, Room (cuarto), Brushes (escobillas), Electro, Toms.

**SEL + ALGORITHM** vuelve las macros a las de fábrica. El filtro y el drive de cada instrumento están en **FX P5**.

---

## 11. FX: los efectos

FX tiene seis páginas: **delay → reverb → modulation → master → filter → sends**. Las cuatro primeras dibujan lo que
hace el efecto y muestran, debajo, cuánto le manda cada canal.

### P1 delay

![FX delay](manual/35-fx-delay.png)

K1 **Type** (mono, stereo, ping-pong, tape: cinta) · K2 **Time** (el tiempo, en figuras: sigue al tempo) ·
K3 **Repeats** (repeticiones) · K4 **Tone** (tono).

### P2 reverb

![FX reverb](manual/36-fx-reverb.png)

K1 **Type** (room: sala, spring: resorte, hall: salón, shimmer: sube una octava) · K2 **Size** (tamaño) ·
K3 **Pre-dly** (pre-retardo) · K4 **Tone** (tono). **SEL + FX congela** la reverb.

### P3 modulation: la modulación

![FX modulation](manual/37-fx-modulacion.png)

K1 **Type** (chorus, flanger, phaser, ensemble) · K2 **Rate** (rapidez) · K3 **Depth** (profundidad) ·
K4 **Feedbk.** (realimentación).

### P4 master

![FX master](manual/38-fx-master.png)

Sobre toda la mezcla, al final: K1 **Filter** (a la izquierda, low: pasa bajos; a la derecha, high: pasa altos) ·
K2 **Satur.** (saturación) · K3 **Comp.** (compresión) · K4 **Bright** (brillo).

### P5 filter: el filtro

![FX filter](manual/39-fx-filtro.png)

El filtro de cada instrumento, después del sonido. K1 **Instr.** (chords o melody) · K2 **Type** (low: pasa bajos,
band: pasa banda, high: pasa altos) · K3 **Cutoff** (corte) · K4 **Reson.** (resonancia). Grupo 2: K2 **Drive**
(saturación).

### P6 sends: los envíos

![FX sends](manual/40-fx-envios.png)

La matriz **canales × efectos**: cada casilla dice cuánto manda ese canal a ese efecto («·» = nada). K1 **Effect**
elige el efecto (columna), K2 **Channel** el canal (fila) y K3 **Send** cuánto. **OCT+ prende o apaga** el envío elegido.

---

## 12. ENV: las envolventes

ENV tiene dos páginas, **amplitude (amplitud) → filter (filtro)**, de un instrumento. **SELECT grupo 2, K2
Instr.** elige cuál: chords, melody (el loop la sigue) o bass. ENV abre en el que toca el teclado; el teclado no cambia al elegir otro
acá.

### P1 amplitude: la amplitud

![ENV amplitude](manual/41-env-amplitud.png)

K1 **Attack** (ataque) · K2 **Decay** (caída) · K3 **Sustain** (sostén) · K4 **Release** (final: lo que tarda en apagarse al soltar). El dibujo muestra
la curva con sus tramos.

### P2 filter: el filtro de cada nota

![ENV filter](manual/42-env-filtro.png)

Cómo se abre el filtro con cada nota. K1 **Amount** (cantidad; en cero, el filtro queda como el sonido) ·
K2 **Attack** · K3 **Decay** · K4 **Sustain**. El final (Release) es el de la amplitud.

![ENV, elegir el instrumento](manual/43-env-instr.png)

Si el bajo suena «With chords», su ENV queda con candado: no tiene envolvente propia.

---

## 13. LFO: las modulaciones

Dos LFO (osciladores lentos que mueven un parámetro). LFO tiene tres páginas: **LFO 1 → LFO 2 → channels (canales)**. Arriba, la
forma en una ventana de compases, con un punto donde va.

![LFO](manual/44-lfo.png)

| Grupo | K1 | K2 | K3 | K4 |
|---|---|---|---|---|
| 1 | **Shape** (forma): sine, tri., saw, square, random | **Rate** (rapidez): de 16 compases (16 bar) a 1/16T | **Depth** (profundidad): 0 = apagada | **Dest.** (destino): cutoff (corte), volume, pitch (afinación), pan (paneo), echo (eco), space (espacio) |
| 2 | Shape | **Channels:** chords, melody, drums, bass o all (todos) | **Phase:** free (libre), bar (alineada a la canción) o chord (empieza con cada acorde; en la melodía dice note, con cada nota) | — |

![LFO, grupo 2](manual/45-lfo-grupo2.png)

### P3 channels: la matriz

![LFO channels](manual/46-lfo-canales.png)

La matriz **canales × LFO**: la casilla marcada dice el destino con que esa LFO mueve ese canal. K1 **LFO**
elige la LFO, K2 **Channel** el canal, K3 **Depth** la profundidad y K4 **Dest.** el destino. **OCT+ marca o quita.** La
batería no tiene afinación: si el destino es pitch, lo avisa en naranja.

---

## 14. GLO: ajustes y ayuda

GLO tiene cuatro páginas: **settings (ajustes) → first steps (primeros pasos) → keys (teclas) → about (acerca de)**.

### GLO mantenido: el mapa del FM-1

![El mapa del FM-1](manual/78-glo-mapa.png)

Mantener GLO un momento (un tercio de segundo) abre un dibujo del FM-1. **Apretar cualquier botón o girar cualquier
perilla lo ilumina y explica abajo qué hace**, sin hacer su acción (SEQ no abre SEQ, PLAY no toca, SEL no cambia el
teclado). **K1 recorre todos los controles** uno por uno. Las teclas siguen sonando y se explican según el teclado
(acordes, melodía o bajo). **GLO lo cierra** y deja la pantalla donde estaba. El toque corto de GLO sigue pasando de
página, al soltarlo.

### P1 settings: los ajustes

![GLO settings](manual/47-glo-ajustes.png)

Una lista: **K1 elige la fila, K2 cambia el valor.** Debajo, qué hace la fila elegida.

| Fila | Qué es |
|---|---|
| **Tempo** | 40–240 BPM, de toda la canción. |
| **Transpose** | Sube o baja toda la canción, de a un semitono. |
| **At the end** | Al terminar: repeats (vuelve al inicio) o stops (se detiene). |
| **Count** | Compases de cuenta antes de sonar: no, 1 bar o 2 bars. |
| **Names** | Cómo se llaman las secciones: pop (Verse, Chorus…) o classic (A, B…). |
| **Metronome** | Clic en cada pulso: yes o no. |
| **Melody keys** | Las teclas de la melodía y el bajo: piano o scale (las blancas siguen la escala; ver la [sección 4](#4-el-teclado-acordes-melodía-y-bajo)). |
| **Melody octave** | Corre el teclado de la melodía (−2 a +2). |

### P2 first steps: los primeros pasos

![GLO first steps](manual/48-glo-pasos.png)

Ocho pasos para empezar, sin perillas:

1. Una blanca: un acorde de la tonalidad.
2. Blanca + negra: 7, 9, sus4, inversión…
3. SEQ, REC: escribir los acordes.
4. PLAY: escuchar la canción.
5. HOME, en «+»: OCT+ agrega una sección.
6. HOME, K3: la tonalidad de la sección.
7. SAVE P2: las plantillas de estructura.
8. EDIT: el sonido. FX: los efectos.

### P3 keys: las teclas

Qué toca cada tecla con el teclado actual (ver las capturas de la [sección 4](#4-el-teclado-acordes-melodía-y-bajo)).
Las teclas se iluminan al apretarlas. **K2 Key** y **K3 Mode** cambian la tonalidad de la parte elegida (la misma de
HOME P1), y el teclado la toca en el acto: es la tonalidad de verdad de esa parte (queda en la canción; SEL + REC lo
deshace). **K4 Keys**: piano o scale, para la melodía y el bajo. También se abre **manteniendo SEQ** desde cualquier
pantalla.

![GLO keys en scale](manual/79-teclas-escala.png)

### P4 about: acerca de

![GLO about](manual/51-glo-acerca.png)

La versión de πbot, la base (Skiff), el autor y los agradecimientos.

---

## 15. SAVE: canciones y plantillas

SAVE tiene dos páginas: **songs (canciones) → templates (plantillas)**.

### P1 songs: las canciones

![SAVE songs](manual/52-save-canciones.png)

Ocho lugares en una grilla. Cada lugar muestra qué tiene: las letras **C** (acordes), **D** (batería), **B** (bajo) y
**L** (loop) se pintan si la canción tiene esa parte. **▶** marca la canción abierta.
«free»: lugar vacío. Debajo, el nombre, las partes y el tempo del lugar elegido.

**K1 Place elige el lugar, K2 Action la acción, OCT+ la ejecuta, OCT− vuelve a HOME.**

| Acción | Qué hace |
|---|---|
| **Open** (abrir) | Carga la canción de ese lugar. |
| **Save** (guardar) | Guarda la canción abierta ahí. Sobre otra canción, pide **OCT+ dos veces**. |
| **Delete** (borrar) | Vacía el lugar (**OCT+ dos veces**). |
| **New** (nueva) | Empieza una canción en blanco (como la primera vez). |

**Los nombres no se escriben:** al guardar una canción en un lugar que no es el suyo, recibe un nombre al azar que
empieza con «The» («The new beach», «The brief moon»), con una animación de tragamonedas. Guardarla de vuelta en
su lugar conserva el nombre.

![Guardada en otro lugar](manual/53-save-guardada.png)

**SEL + SAVE** guarda rápido desde cualquier pantalla: en su lugar, o en el primero libre si es nueva.

**Autoguardado:** la canción abierta se guarda sola 3 segundos después del último cambio, cuando nada suena. El punto
naranja del encabezado indica que hay cambios sin autoguardar. Al encender vuelve la última canción. El autoguardado
no reemplaza a SAVE: los 8 lugares solo cambian con Save o Delete.

### P2 templates: las plantillas

![SAVE templates](manual/54-save-plantillas.png)

Estructuras de canción listas (Verse-Chorus, Pop, With pre-chorus, AABA, Final lift, Build / drop, Rondo, Loop).
**K1 Pick** elige; debajo se ven sus partes
en colores, qué secciones existentes reusa (reuses) y cuáles crea vacías (creates empty). **OCT+ la aplica** (reemplaza la lista de partes,
no los acordes de las secciones que ya existen). **OCT− vuelve.**

---

## 16. Límites

| Qué | Cuánto |
|---|---|
| Secciones por canción | 12 |
| Acordes por sección | 16 |
| Partes por canción | 24 |
| Vueltas por parte | 1–32, o ∞ |
| Maneras | 8 (A–H) |
| Líneas de bajo | 8, de 1 o 2 compases, en semicorcheas |
| Canciones guardadas | 8 |
| Compases | 4/4, 3/4, 6/8 (por sección) |
| LFO | 2 |

Además:

- El FM-1 no tiene sensibilidad: todas las teclas suenan igual de fuerte. La fuerza de las notas del loop y de las
  líneas de bajo se ajusta después, con perilla.
- La batería toca solo lo escrito (estilos, variaciones, energías); no hay editor de pasos.
- En la memoria del firmware quedan unos 23 KB libres (0.83) para funciones nuevas.

---

## 17. Resumen rápido

| Quiero… | Cómo |
|---|---|
| Tocar acordes | Teclado en CHORDS: blanca = grado, negra = color. |
| Que los acordes sigan sonando sin mantener nada | Un toque en sustain; otro toque lo quita. |
| Tocar melodía o bajo | SEL (toque) hasta MELODY o BASS. |
| Escribir una progresión | Mantener REC → blanca 1 (chords · adds), o SEQ y REC. |
| Grabar el ritmo de los acordes | Mantener REC → blanca 3 (chords · in time), PLAY. |
| Grabar una melodía | Mantener REC → blanca 4, PLAY. |
| Grabar una línea de bajo | Mantener REC → blanca 5. |
| Escuchar una sección sola | SEQ, PLAY. |
| Escuchar la canción | HOME, elegir la parte con K1, PLAY. |
| Agregar una parte | HOME P1, K1 hasta «+», K2 Add, OCT+. |
| Cambiar la tonalidad de una parte | HOME P1, K3 Key; o mantener SEQ: K2 Key, K3 Mode, y tocar. |
| Elegir cómo se toca un acorde | SEQ, acorde, SELECT grupo 2, K4 Way. Editar la manera en ARP. |
| Poner batería | HOME P3, K2 Style; OCT+ para todas las partes. |
| Que la melodía calce con los acordes | Mantener SEQ, K4 Keys en scale. |
| Cambiar un sonido | EDIT, SELECT el canal, PRESETS / ALGORITHM. |
| Deshacer | SEL + REC. |
| Silenciar todo | SEL + PLAY. |
| Guardar | SEL + SAVE, o SAVE › Save › OCT+. |
| Volver a la canción | HOME. |
