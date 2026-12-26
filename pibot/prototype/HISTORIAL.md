# πbot

Firmware de acordes para el M-VAVE FM-1. Esta es la etapa 1: el núcleo armónico en C y un prototipo web que lo usa tal cual.

## Qué hay

```
core/pivot_core.h, .c   Núcleo portable (C99, sin malloc, sin libc): acordes por grado,
                        funciones T/S/D, voicing con conducción de voces, pivotes entre
                        tonalidades, 6 destinos vecinos, bloqueo de escala, reproductor
                        por tiempos con secciones, vueltas y puentes, canciones de fábrica.
tests/test_core.c       177 pruebas en el computador (gcc).
web/wasm_api.c          Capa delgada que expone el núcleo a JavaScript.
web/index.src.html      Interfaz que imita el FM-1: pantalla 240×240, 27 pads, perillas, botones.
build.sh                Compila a WebAssembly (clang + wasm-ld) y genera dist/pivot.html.
dist/pivot.html         Prototipo en un solo archivo.
```

## Compilar y probar

```sh
gcc -std=c99 -Wall -o test_core tests/test_core.c core/pivot_core.c && ./test_core
./build.sh        # necesita clang con objetivo wasm32 y wasm-ld
```

Para usar Web MIDI con el FM-1 real, abre `dist/pivot.html` directamente en Chrome o Edge en el computador. Dentro de la vista de claude.ai el navegador bloquea Web MIDI.

## Modelo de datos

Dos niveles, como en Verso (bloques y secciones):

- **Banco de progresiones** (hasta 12): nombre, rol (Intro, Verso, Pre, Coro, Puente, Solo, Outro), duración base (½ a 16 tiempos) y hasta 16 acordes. Cada acorde es grado + alteración + calidad + extensiones + inversión + multiplicador de la base (×0.5 a ×4, como Playback Timings de Scaler 2). La progresión no tiene tonalidad fija.
- **Estructura** (hasta 24 partes): cada parte apunta a una progresión y define su tonalidad, vueltas y transición (directa o pivote, con pivote automático o elegido). El mismo coro puede aparecer varias veces y en otra tonalidad; una variante se crea duplicando la progresión.
- El reproductor avanza por semicorcheas. Las partes con progresión vacía se saltan.
- Una canción ocupa 1472 bytes. "Copiar código" son esos bytes en base64, base para un futuro SysEx.

Plantillas de estructura (Verso-Coro, Pop, Con precoro, AABA, Subida final, Build / drop, Rondó, Loop): reemplazan la estructura y reusan progresiones del banco por rol; crean vacías las que falten.

Flujos: estructura primero (agregar partes por rol crea o reusa la progresión de ese rol) o progresiones primero (grabar en el banco y después ordenarlas).

## Lógica del pivote

1. Se listan las tríadas diatónicas que existen en las dos tonalidades.
2. Puntaje según la función que cumplen en la tonalidad de destino: predominante (S) > sustituto de tónica > tónica o dominante. En caso de empate gana el que no es la tónica de partida.
3. Puente: pivote → V7 de la nueva tonalidad (se omite si el pivote ya es dominante) → sección siguiente.

## Próximos pasos (port al FM-1)

1. Seguridad: respaldo completo de 1 MiB y FM-1.fwsc V15 guardado; plan de rescate (MvaveFM1Unbricker / fm1_rescue.py).
2. Fork de fm1-base o Dinghy (ya soportan el chip UC25HQ80 y la pantalla nueva).
3. Reemplazar web/wasm_api.c por la capa de la plataforma: matriz de teclas, encoders, ST7789, USB-MIDI y almacenamiento A/B con CRC.
4. Validar en fm1-emu con `--flash-chip uc25hq80` antes del FM-1 real.

## Canciones de referencia (fábrica)

| Canción | Tonalidad y tempo | Duración simulada / grabación | Qué está verificado |
|---|---|---|---|
| Right Place (Radiohead) | centro C, 124 BPM, ciclos de 10 tiempos | 4:12 / 4:11 | tempo, acordes C Db Eb F, 10/4; reparto dentro del ciclo y forma estimados |
| Daylight (Max Richter) | Bb menor, 61 BPM | 5:54 / 6:11 | tonalidad, tempo y progresión (Hooktheory); un compás por acorde estimado |
| Beauty (Thomas Newman) | C dórico → Eb, 85 BPM | 3:18 / 3:19 | ostinato dórico y movimiento Eb–F; acordes del cambio de un análisis escolar; tempo por detección automática; forma estimada |
| Eple (Röyksopp) | F menor, 107 BPM | 3:44 / 3:51 | tonalidad, tempo y progresiones de Hooktheory; duración por acorde y forma estimadas |

Las transiciones de estas canciones son directas para que la duración se compare con la grabación.

## Créditos y licencias de terceros

- **Muestras de piano**: Versilian Community Sample Library (VCSL), de Versilian Studios LLC (Sam Gossner y colaboradores), CC0 1.0. Se usan el Steinway B (`Grand Piano, Steinway B/Sus`, capa vl3) y el vertical Knight (`Upright Piano, Knight/Sustains`, capa vl2), 8 zonas cada uno. https://github.com/sgossner/VCSL
- **Método de muestras** (8 bits mu-law a 22,05 kHz, pre-énfasis antes de cuantizar, zonas con ataque + loop): tomado de h1, de Jake Handy, licencia MIT. https://github.com/jakehandy/h1 (`core/smp.h`, `tools/samples/build.py`).

`tools/piano_build.py` corta las zonas: quita el silencio inicial, mide la afinación real y el t60 de cada nota, aplana la envolvente desde 0,25 s, busca el loop donde el cruce menos cancela y escribe `web/piano_smp.js`. Cada piano ocupa ~125–135 KB; para el FM-1 se elegiría uno solo.

## Modulación (v4.14)

La modulación es una propiedad de la parte y suena en su **última vuelta**, reemplazando sus últimos acordes; no alarga la canción y cada acorde dura lo que el que reemplaza (las duraciones se ajustan en SEQ). Tipos (`pv_part.trans`):

- **directa**: cambia de tonalidad sin acordes intermedios.
- **pivote**: acorde común a las dos tonalidades (auto o elegido) + V7 de la nueva (se puede apagar con `PV_PF_NOV7`). Ocupa el lugar de los dos últimos acordes.
- **dominante**: sólo el V7 de la nueva, en lugar del último acorde.

`pv_modulation()` devuelve esos acordes; el reproductor los arma al empezar la última vuelta (`arm_mod`). El puente agregado sólo queda para el pivote en vivo (teclas de destino).

### Modulación v4.21: ii–V, lugar y recetas

- Tipo nuevo **ii–V** (`PV_TR_IIV`): ii7 y V7 de la tonalidad nueva.
- **Lugar** (`pv_part.flags` bits 2-3, `PV_PL_*`): antes (última vuelta de la parte), repartida (el pivote antes, el resto en la primera vuelta de la siguiente) o después (todo al comienzo de la siguiente). `pv_mod_before()` dice cuántos van antes; el reproductor guarda el resto (`pend`) y lo aplica al entrar (`post`).
- **Estilos de modulación** (`pv_part.flags` bits 4-6, `PV_MS_*`, `pv_mod_spec()`): reglas que eligen tipo, V7 y lugar según el salto entre tonalidades. Pop: ½ o 1 tono arriba de golpe, si no V7 · clásico: pivote + V7 · jazz: ii–V repartido · dream pop: pedal si hay nota común, si no pivote sin V7 · shoegaze: pedal si hay nota común, si no de golpe · cine: mediantes de golpe, si no el V7 abre la parte nueva · personal: los valores guardados. No cambian tonalidades.

- Tipo **pedal** (`PV_TR_PEDAL`): no cambia acordes; `pv_common_tone()` elige una nota común (tónica vieja, su 5ª, su 3ª…) que queda en el bajo en los últimos `PV_PEDAL_SPAN` acordes de la parte y los primeros de la siguiente.

## Generador procedural (v4.28) · `core/pivot_gen.c`

SAVE P3: K1 recorre las progresiones por número (para volver a una anterior), K2 elige el estilo (pop, rock, alternativo, shoegaze, dream pop, pedal, mediantes, neoclásico, jazz, neo soul, rap). Cada estilo tiene además un mecanismo: Markov por pesos y saltos (pop, rock —corpus Rolling Stone 200—, alternativo —plagal ≫ auténtica—, neoclásico, jazz, neo soul, rap); forma paralela (shoegaze: a veces una misma forma de mano se desplaza); vaivén A–B / A–B–A–C (dream pop); pedal de tónica con cambios de color arriba (pedal); transformaciones P, L, R y mediantes cromáticas (mediantes, el sonido de cine). Curación: por cada número se prueban hasta 8 candidatos derivados por hash y se queda el primero que pasa (acordes distintos, presupuesto de raros, sin repeticiones contiguas, el último distinto del primero, I–V–vi–IV exacto penalizado en pop). K3 Largo: `pv_gen_fit` estira o encoge el loop a 2, 4, 6 u 8 compases conservando las proporciones (resto mayor, mínimo un tiempo por acorde); «estilo» deja el largo original. OCT+ genera otra y la toca en loop marcando el acorde que suena, PLAY detiene o reanuda el loop (salir de la página lo detiene), OCT− la manda a SEQ como sección nueva (rol Verso) con sus duraciones. `pv_generate_auto(style, seed)` elige con la semilla un patrón de ritmo armónico del estilo (cuántos acordes y cuánto dura cada uno, p. ej. rap 2 acordes × 2 compases, Nirvana mezcla medio compás y uno) y luego los acordes. Número visible (#0000–9999): mismo número y estilo = misma progresión, PRNG xorshift32, reproducible en WASM y firmware. Cada estilo es una tabla: vocabulario relativo a la tónica con pesos y marca de "raro", preferencias de salto de la fundamental (12 pesos por semitono), patrones de duración. `pv_generate` (rol, largo, rareza, acordes fijos) sigue en el núcleo para uso interno. Pensadas para loop (rol interno `R_LOOP`): arrancan en I más a menudo (≈40–60 %), el último acorde casi nunca es el primero ni la tónica, así la vuelta se mueve. OCT+ salta números que sonarían igual. Son aproximaciones del lenguaje de cada estilo, no imitaciones.

## Batería (v4.31) · `core/pivot_drum.c`

Propiedad de cada parte, como la modulación: `pv_part.drum` (bits 0-4 estilo, 0 = sin batería; bit 5 sin relleno) y `pv_part.dseed` (variación 0–99). La canción pasa de 1497 a 1545 bytes; `loadBytes` migra (partes de 7 → 9 bytes). Una parte nueva hereda la batería de la anterior.

Cada estilo (pop, rock, alternativo/motorik, shoegaze, dream pop, balada, cine, jazz, neo soul, rap, trap, electro) es una grilla de 16 semicorcheas por voz (bombo, caja, hi-hat, abierto, ride, clap/aro, tom grave, tom agudo, platillo) con un dígito de probabilidad por casilla: 9 siempre, 0 nunca, 1–8 opcional y más suave cuanto más bajo (ghost notes). La variación decide de forma determinista (hash de estilo, variación, voz, paso y compás par/impar) qué opcionales suenan: frase de dos compases. Relleno: la segunda mitad del último compás de la última vuelta usa la grilla de relleno del estilo (alineada al final de la vuelta, sirve para vueltas de largo impar). Al entrar a una parte, platillo. El reproductor lleva `lpos`/`llen` (posición y largo de la vuelta) y `pv_player_drum()` da los golpes de cada semicorchea. Swing por estilo (jazz de corcheas; neo soul y rap de semicorcheas).

Sonido: síntesis en el navegador por kit (acústica, 808, lo-fi, cuarto, escobillas, electro, tambores); el estilo sugiere uno y EDIT P3 puede fijar otro para todas las partes, con tono, caída y volumen. Por MIDI sale en el canal 10 con el mapa GM (36 bombo, 38 caja, 42/46 hi-hat, 51 ride, 39 clap, 45/50 toms, 49 platillo): en el FM-1 la batería puede ir a un módulo externo.

## SEL como SHIFT (v4.33)

SEL ya no tiene página. Un toque cambia el teclado (progresión ↔ melodía) al soltar, sólo si mientras estuvo apretado no se usó como SHIFT. Mantenido: SEL + perilla = ajuste fino (pasos de 1) · SEL + PLAY = pánico (detiene todo, silencia y manda All Notes Off por MIDI) · SEL + OCT−/OCT+ = octava de la melodía · SEL + SAVE = guardar · SEL + FX reservado para congelar la reverb. En el navegador, la tecla Shift hace de SEL mantenido. La octava de melodía también está en GLO P2 (grupo 2 con SELECT).

## ENV y LFO (v4.34)

ENV P1 amplitud funciona en todas las familias: piano, campana y pluck ya no fijan A/D/S; su decay natural va en un nodo aparte (`nd`) que empieza al terminar el ataque, y la envolvente se multiplica con él. Ataque hasta 6 s (lineal si pasa de 50 ms), release hasta 10 s; los valores de fábrica se reescalaron para sonar igual. ENV P2 filtro: pasa bajos por voz (`vf`), cerrado en `f·2^(7·(1−cant))`, abre a 18 kHz en el ataque, baja al sustain (log), el release sigue al de amplitud. Por familia, como la de amplitud (`SND[d].fenv`).

LFO: la señal se calcula en JS y se programa en dos ConstantSource (bipolar y unipolar) cada 25 ms, 200 ms adelante. Así la fase se alinea a la canción (desde PLAY), se reinicia con cada acorde o va libre, y existe la forma aleatoria (sample & hold, determinista por ciclo). Volumen, eco y espacio usan la unipolar: bajan desde el nivel puesto en vez de invertir la fase. Instrumento: acordes, melodía, batería (bus con paneo nuevo) o todos. 15 velocidades, de 16 compases a 1/16T. El dibujo muestra los ciclos reales de la ventana y un punto en la posición actual.

## Revisión general (v4.36)

- **Instrumento activo**: uno solo. El modo del teclado y el sonido que editan PRESETS, ALGORITHM, EDIT, FX y ENV van juntos (progresión ↔ acordes, melodía ↔ melodía). Lo cambian SEL (toque) y EDIT P1/P2.
- **FX compartidos** (`makeFX`, `fxGlobal`): un delay (digital, cinta con vaivén y saturación en la realimentación, ping-pong), una reverb (sala, hall, placa, shimmer: transpositor de octava por dos líneas de retardo en contrafase que realimenta la cola) y una modulación (chorus, flanger, ensamble) para toda la mezcla; cada instrumento (acordes, melodía, batería) tiene envíos `sD/sR/sM`. Master (`makeMaster`): filtro DJ, saturación, brillo, compresión y limitador. SEL + FX congela la reverb (cuatro peines con realimentación 0,975 y filtro sin pico; la entrada se cierra). El filtro de cada instrumento pasó a EDIT (SELECT 2).
- **OCT+ ejecuta o confirma, OCT− vuelve o cancela**, en todas las pantallas. Mover partes (HOME) y acordes (SEQ): SEL + K1. Sin acciones de mantener.
- **Deshacer**: SEL + REC. Antes de cada acción se compara la canción; si cambió se guarda el estado anterior (40 pasos; girar la misma perilla seguido cuenta como uno).
- **El sonido se guarda con la canción**: el código es `bytes~patch`, con el patch en JSON (sonidos, filtros, ENV, FX, LFO, ARP, batería). Los códigos viejos, sin patch, siguen cargando.
- **Pantallas**: sin valores repetidos (GLO muestra qué perilla mueve cada cosa; ARP P2 explica la perilla que giras), rótulos de perillas que se achican hasta caber, coma decimal, «escala fija» y «bloquear» en vez de dos «bloqueo», bajo PLAY se lee qué va a tocar (canción, sección o loop).

## Generador: jazz y neoclásico (v4.37)

- **Jazz** (`gen_jazz`): se arma hacia atrás desde la tónica del compás 1 (a veces iii7). Cada acorde prepara al siguiente, y el último prepara la vuelta: a un acorde de llegada lo prepara su V7 (70 %) o el sustituto tritonal (30 %, cuenta como raro); a una dominante, su ii7 (70 %) o otra dominante (cadena); a un ii7, su V7 o el vi7. Novenas a veces. Ritmo: 1 acorde por compás, o ii–V de medio compás cada uno al final.
- **Neoclásico** (`gen_schema`): esquemas galantes de Gjerdingen con su bajo (por eso las inversiones): Romanesca (por grados y por saltos), Prinner (con V4/3 o vii°6), Fonte, Monte, Meyer, Quiescenza (sobre pedal), cadencia convergente, Fenaroli, Do-Re-Mi, Lamento y Ponte. Loops de 4: un esquema; de 8: uno de apertura y uno de secuencia o cierre. Si el loop terminaría igual que empieza, el último pasa a V (semicadencia). Novena o 6/9 a veces en I, IV y vi.

## Arte (v4.38)

Mientras se mantiene una tecla (del teclado en pantalla, del computador o del Axiom), la pantalla entera se vuelve una escena ASCII en un lienzo de 40 × 30 caracteres, con fósforo verde, ámbar, cian o blanco, líneas de barrido y viñeta de tubo. Al soltar vuelve todo. Cada tecla blanca tiene su escena y las negras otras cuatro: perspectiva con sol rayado, hexaedro e icosaedro de alambre que giran (con ejes de CAD), toro con luminancia (a la donut.c), Lissajous en retícula de osciloscopio, Mandelbrot que se acerca, autómata celular que baja como papel continuo, curvas de nivel, hipotrocoide de plóter que se va dibujando, rosa polar, campo estelar, crestas (líneas de ruido con línea oculta), espiral áurea, moiré, teselado hexagonal que rota y órbitas. Las razones del acorde que suena (5:4 de una tercera mayor, 3:2 de una quinta…) ajustan las proporciones: la figura de Lissajous de un acorde mayor es 3:2, la del toro y la rosa cambian con la calidad.

## Modo acorde en vivo (v4.40)

- Negras con la blanca apretada (`revoice`, v4.41): apretar suma el modificador, soltar vuelve al acorde base, apretar otra la suma; sin re-ataque: sólo entran y salen las notas que cambian. Solas no suenan. En SEQ el acorde recién agregado se reescribe al apretar una negra (no al soltarla) con `w_rec_replace`, que conserva la duración.
- ARP en vivo: con la canción detenida y un modo que pulsa, la blanca se arpegia al tempo con el mismo motor de la canción (`arpRun`); el bajo sostenido también. Al soltar, para.
- Si la ventana pierde el foco, se sueltan todas las teclas (nada queda pegado).
- Las escenas de arte muestran el acorde que suena abajo a la izquierda; una negra no cambia la escena de la blanca que ya está sonando.

## Nombre y logo (v4.42)

El firmware ahora se llama **πbot**. El logo es una π que es un robot (la barra es la cabeza, con antena y ojos; las patas son las de la π), en ASCII, igual que las escenas:

```
      .
   ___|___
 [=(o)=(o)=]
    |   |
    |   |
   _|   |_
```

Al encender, la pantalla lo imprime línea a línea en fósforo verde, parpadea, y dice «> listo». Cualquier botón, perilla o tecla lo salta.

- Negra «pedal» (v4.43): además de dejar el bajo en la tónica, sostiene. Con ella apretada, soltar la blanca no apaga el acorde (`sustained`); una blanca nueva reemplaza al que quedó sonando; soltar el pedal lo apaga. Con ARP en vivo, el arpegio sigue mientras el pedal esté abajo.

## Errores encontrados con pruebas al azar (v4.44)

Se probó con un recorrido aleatorio de 1.500 acciones por semilla (botones, perillas, SEL como SHIFT, teclas, cambio de modo), revisando la canción, las pantallas y el audio. Arreglado:

- **La mezcla podía quedar muda para siempre** (NaN en un filtro). Causa: `cancelAndHoldAtTime` al cortar una rampa exponencial a la mitad. Ahora el valor de las envolventes en el instante del corte se calcula (`ampAt`, `filtAt`) y si una nota ya se estaba soltando, sigue desde donde iba. Barridos del filtro de al menos 15 ms. Además, un guardián revisa la salida cada 400 ms y, si aparece un valor inválido o una realimentación desbocada, rehace el audio y avisa.
- **Delay de cinta desbocado**: la saturación estaba dentro de la realimentación con ganancia mayor que 1. Ahora usa un recorte suave de pendiente 1 (también en el lazo del shimmer).
- **LFO al corte con el filtro abierto**: pasaba de Nyquist y desestabilizaba el filtro. Ahora sube como mucho hasta 18 kHz; las formas en escalón tienen bordes de 2 ms.
- **Acordes y modificadores pegados** si se cambiaba el modo del teclado con una tecla apretada, o si la misma tecla llegaba dos veces sin soltarse. Ahora cada tecla suelta lo que ella encendió.
- **SELECT** fallaba la primera vez en SEQ.
- **OCT− en SAVE** volvía a «GLO P2» con un nombre de pantalla que no existía y dejaba la pantalla en negro.
- **Pánico** no apagaba las colas de los efectos, el congelado, el pedal ni el ARP en vivo.

## Mejoras de uso (v4.45)

- **Autoguardado**: cada 2,5 s, si algo cambió, la canción y su sonido quedan en el navegador (`pibot-sesion`); al abrir se recupera. SEL + SAVE sigue guardando en su propio lugar.
- **Deshacer también el sonido**: cada paso guarda los bytes de la canción y el patch.
- **Arte al tocar** (GLO P2, SELECT): nunca · en vivo (no en SEQ ni grabando) · siempre.
- **Sostén**: la negra que era «pedal» ahora sólo sostiene; SEL + sostén además deja el bajo en la tónica.
- **Aceleración**: girar rápido el tempo o la variación de batería avanza de a 2 y luego de a 5.
- **Axiom según el modo**: en melodía toca notas; en acorde sus teclas son las de la pantalla, en la misma disposición desde Fa (blancas = grados, negras = colores).

## Firma en pantalla (v4.46)

Arriba a la derecha de todas las pantallas está la carita de πbot: una π de 11 × 12 píxeles con antena, ojos en la barra y las patas de la π. Parpadea cada unos segundos y, mientras suena la canción, mira de un lado a otro al compás.

## Batería más simple (v4.47)

- **Energía por parte** (bits 6-7 de `pv_part.drum`: 0 media, 1 suave, 2 fuerte; `pv_drum_hits_e`): suave baja en 3 la probabilidad de los golpes opcionales, suena al 78 % y no pone platillo al entrar; fuerte la sube en 3 y suena al 112 %. HOME P3: K2 estilo · K3 energía · K4 relleno · SELECT 2: variación. OCT+ copia la batería de la parte a todas.
- **Suena donde compones**: la audición de SEQ toca la batería de la primera parte que usa esa sección; el loop del generador trae un ritmo del estilo (K4 lo apaga).
- **EDIT P3**: el kit va como texto (K1 o PRESETS lo cambian); las barras son tono, caída y volumen.

## Silencio rápido (v4.48)

SEL + SEQ pasa por: todo → sin acordes (batería y melodía) → sin batería (acordes y melodía) → todo. Es de vivo, no se guarda. Silencia también lo que sale por MIDI (canal de acordes, canal 10). La melodía siempre suena. Mientras algo está silenciado, el encabezado de todas las pantallas lo muestra (−ACORDES, −BATERÍA).

## Ritmos curados y métrica (v4.49)

- **Batería escrita a mano** (`core/pivot_drum.c`): cada estilo tiene, por métrica, cuatro ritmos fijos (A, B, C, D) y un relleno. Ya no hay grilla de probabilidades ni 100 variaciones: lo que suena es lo escrito. Las tres energías van marcadas en la misma grilla (`X x g` siempre · `M m h` media y fuerte · `F f q` sólo fuerte · `A a` suave y media · `N n` sólo media · `S s` sólo suave), así que suave puede cambiar caja por aro y fuerte el hi-hat por ride. Sólo la fuerza lleva una humanización pequeña y fija. 12 estilos en 4/4, 9 en 3/4 y 9 en 6/8 (rap, trap y electro son de 4/4): 120 ritmos, 360 con sus energías.
- **HOME P3**: K2 estilo (sólo los que existen en la métrica) · K3 variación A–D · K4 energía · SELECT 2: relleno. `dseed` guarda 0..3; las canciones viejas (0..99) quedan en una de las cuatro.
- **Métrica de la canción** (`pv_song.meter`, último byte: 1546 bytes; los códigos de 1545 se cargan en 4/4). GLO P1 · SELECT · K3: 4/4, 3/4 o 6/8. Un compás dura 16 o 12 semicorcheas. Las duraciones se siguen escribiendo como en 4/4 (base 16 = un compás) y `pv_layout` las lleva al compás real ajustando cada comienzo al tiempo: medio compás es un pulso en 6/8 y dos tiempos + uno en 3/4; si dos acordes caerían juntos, se ajusta a la corchea o a la semicorchea. En 4/4 no cambia nada. Siguen la métrica: reproductor, vuelta de la batería, relleno (segunda mitad del último compás), metrónomo y cuenta de entrada (en 6/8 marcan los dos pulsos), LFO en compases, textos de duración, marcas de SEQ y el loop del generador. El tempo es siempre de negra. Una parte con un estilo que no existe en la métrica calla (la lista lo dice y GLO avisa cuántas).
- **Prueba de ritmos** (abajo de la página): todos los ritmos por métrica y energía, cuatro compases en loop con relleno, la grilla de lo que suena, ✗ para marcar los que fallan con una nota, y "Copiar lista de fallas".

## Menos cosas que saber de memoria (v4.50)

Tres reglas: si algo existe, se ve; el mismo gesto hace lo mismo en todas partes; nada cambia sin que se note. Los avisos son cortos y grises.

- **SEL mantenido** muestra sus combinaciones (PLAY pánico, REC deshace, SAVE guarda, SEQ silencio, FX congela, OCT octava, sostén tónica) y abajo qué hacen las perillas (mover o fino). Al tocarlo y soltarlo sigue cambiando el teclado.
- **Páginas con nombre**: al tocar un botón, el encabezado muestra un momento sus páginas con la actual en blanco. **Grupos de SELECT con nombre**: al girar SELECT o al llegar a la pantalla, cada tramo del slider dice su grupo.
- **REC escribe acordes**: en SEQ lo prende y apaga; desde otra pantalla abre la sección de la parte elegida ya escribiendo. Con REC, la blanca reemplaza el acorde elegido (conserva su duración) y avanza; sobre “+” agrega. Sin REC, las blancas sólo suenan, en todas partes. Mover acordes y partes es siempre SEL + K1.
- **Generador**: OCT+ pone la progresión en la canción como parte nueva, detrás de la parte elegida, y lo dice.
- **EDIT**: el teclado vuelve a como estaba al volver a HOME, SEQ, SAVE o GLO (ENV, FX, LFO y ARP siguen con el instrumento de EDIT). El rótulo dice MELODÍA. "Teclado: acordes / melodía" en vez de progresión.
- **GLO** muestra todos los valores; los del grupo activo en blanco con su perilla.
- **Negra sola**: un aviso ("7 listo · toca una blanca") en vez del arte.
- **Arreglos**: la fila marcada ya no queda en otra parte tras cargar o deshacer; la rueda y el trackpad acumulan el desplazamiento (una muesca = un paso, trackpad un paso cada 50 px); textos de REC al día; ENV P2 sin texto encimado; mensajes de SEQ más cortos.

## Delay estable (v4.51)

- El filtro de tono del delay estaba dentro de la realimentación con el Q por defecto (1 dB): en Chrome eso da un pico de ×1,25 cerca del corte. Con muchas repeticiones cada vuelta salía más fuerte: digital desde ~89, ping-pong (dos filtros por vuelta) desde ~71; la cinta quedaba sonando sola, contenida por su saturación. Ahora esos filtros (y el tono de la reverb, que alimenta el shimmer) usan Q −6 dB: sin pico, ganancia máxima 1. Medido con un golpe de ruido y repeticiones en 95: las seis combinaciones de tipo y tono decaen.

## Envíos y guardián (v4.52)

- **Los envíos no se aplicaban al girarlos.** En FX (SELECT 2: acordes · melodía · batería) la perilla cambiaba el número pero no el sonido: sólo `fxGlobal()` se llamaba, y los envíos viven en cada canal (`fxApply`, `drumSends`). Quedaban como estaban hasta que algo más (p. ej. el filtro de EDIT) los recalculaba. Ahora se aplican en el acto.
- **El guardián ya no detiene la música.** Si rehace el audio (valor inválido o realimentación), vuelve a tocar desde la parte en que iba, sin cuenta de entrada. El corte que se oía era el delay ping-pong creciendo (arreglado en v4.51): con repeticiones en 95 la v4.50 se reiniciaba a los ~34 s; la v4.52 suena el minuto completo sin reinicio.

## LFO de acordes y melodía (v4.53)

- Medido con una señal limpia, destino por destino, en acordes y melodía: volumen, afinación (±50 cents), paneo, eco y espacio funcionaban, y cada LFO toca sólo su instrumento.
- **Corte**: sólo podía subir el corte hasta 18 kHz; con el filtro abierto (lo normal) no tenía lugar y no hacía nada (±0,2 dB), y a corte 70 tampoco. Ahora mueve ±3 octavas y, si arriba no cabe, el centro baja para que el vaivén quepa entre 30 Hz y 18 kHz: con el filtro abierto, ±39 dB en un tono de 2,5 kHz. Igual en la batería. Se fue el aviso "su filtro está abierto".
- **Fase por nota**: con fase "acorde" y la LFO sólo en la melodía, ahora empieza con cada nota de la melodía (y se llama "nota"); antes se reiniciaba con los acordes.

## Post punk (v4.54)

- Estilo 13 de batería, al final de la lista (las canciones guardadas no cambian), kit cuarto, recto, con platillo de entrada; sólo 4/4. A: hi-hat en semicorcheas que empuja, bombo en 1 y 3 (en fuerte, uno más) · B: bombo en negras con abierto al final en fuerte (disco punk) · C: tribal de toms graves con agudo en los "y"; la caja entra en media y fuerte · D: medio tiempo frío, caja en el 3, corcheas (ride en fuerte) · relleno: semicorcheas de caja y bajada de toms.

## SEQ en la tonalidad de la parte (v4.55)

- SEQ tocaba, escribía y reproducía en la tonalidad de la primera parte que usa la sección (`w_prog_ktonic`), mientras HOME usa la de la parte elegida. Si una sección se usa en partes con distinta tonalidad (en la demo, el Coro en G y en A), la misma tecla blanca sonaba distinto en HOME y en SEQ, y lo escrito en SEQ se oía en otra tonalidad al tocar la canción. Ahora SEQ (teclado, nombres de los acordes y PLAY de la sección) usa la tonalidad de la parte desde la que entraste, si usa esa sección; si no, la de la primera parte que la usa.

## Pivote dice por qué no se puede cambiar (v4.56)

- En HOME P2, si la parte siguiente está en la misma tonalidad (o es la última y la canción termina) no hay modulación y K2–K4 quedan vacías. Antes sólo decía "misma tonalidad"; ahora dice a qué parte va, que no modula y dónde cambiarlo (tono en P1 K3, o GLO P1 K3 para que la canción repita).

## Melodía sin escala fija (v4.57)

- La escala fija de la melodía (GLO P2 K2) viene apagada: el teclado de melodía toca exactamente la tecla apretada, cromático desde F3. Encendida, cada nota fuera de la escala de la parte que suena se corre a la más cercana (primero abajo). No se guarda con la canción.

## Carita siempre visible (v4.58)

- El ícono de πbot queda arriba a la derecha también mientras se muestra el arte, sobre un pequeño fondo oscuro para que se lea encima de los caracteres.

## LOOP: una melodía grabada encima de la canción (v4.59)

- HOME P4 "loop". Es una capa aparte: no cambia acordes, batería ni secciones, y una canción sin loop suena igual que antes. Se guarda con la canción (en el patch, después de "~"), entra en deshacer (SEL + REC) y en el autoguardado.
- Vista principal: el círculo de la canción en grande, del que se ve un tercio (arcos de cada vuelta del color de su sección, con compases y tiempos marcados y el nombre de cada vuelta). Adentro, la melodía en una franja junto al anillo (más afuera, más aguda): verde si viene del gajo, naranja si es una toma de canción, rojo mientras se graba. Arriba al centro, bajo una marca, queda fijo el foco y lo que gira es la circunferencia.
- Con PLAY, en el centro del círculo: el acorde que suena (grande), su grado y tonalidad (en rosa durante un pivote), la sección con su vuelta y compás, y la nota del loop que está sonando.
- La pizza, arriba a la izquierda (bajo HOME): la canción entera en pequeño; cada tajada es una parte, del color de su sección (la elegida, encendida). El contorno blanco es el tercio que se ve en grande y la aguja marca dónde va la canción.
- K1 gira la rueda (de a 1/16; rápido, de a un tiempo o un compás; con SEL, de a 1/64). La vuelta es la que queda bajo la marca, y la nota más cercana (hasta un tiempo de distancia) se destaca en blanco y suena al llegar a ella; si está a una semicorchea o menos, el imán la deja justo bajo la marca. Con PLAY la rueda sigue a la canción, y al parar queda donde paró.
- Al llegar a una nota, K2–K4 pasan solos a «nota» (altura, posición, duración); al dejar las notas atrás vuelven a «vuelta». Lo mismo al parar la canción sobre una nota. SELECT elige a mano mientras te quedes ahí: SELECT elige qué hacen K2–K4: «vuelta» (sigue el tono / fijo · volumen · borrar la toma o el gajo de esa vuelta, OCT+ confirma) · «nota» (altura · posición, y la rueda sigue a la nota · duración) · «más» (fuerza · borrar la nota · cuantizar su vuelta a 1/16, 1/8, 1/8T o 1/4; OCT+ aplica). OCT+ abre la vuelta como rollo de piano. PRESETS y ALGORITHM eligen el sonido del loop.
- Vista gajo (OCT+): la sección en grande, como rollo de piano, con la tónica marcada, conservando el grupo en que estabas. SELECT: «nota» (K1 nota · K2 altura, un grado de la escala; con SEL, un semitono · K3 posición · K4 duración, libres de a 1/24 de semicorchea, ~7 ms a 90 BPM, acelerando al girar rápido; con SEL, de a 1/16) · «más» (K2 fuerza · K3 borrar la nota, OCT+) · «cuantiza» (K2 intensidad · K3 grilla; OCT+ cuantiza). OCT− vuelve al círculo.
- Grabar: REC en LOOP (el teclado pasa a melodía) y PLAY. En la vista canción graba una toma de canción (sólo esa vuelta de esa parte); en la vista gajo graba por sección (se repite cada vez que suena esa sección, y la vista sigue a la sección que suena). Al terminar una vuelta en que tocaste, lo nuevo reemplaza a lo anterior; si en una vuelta no tocas, queda lo que había. Un paso de deshacer por vuelta.
- Donde hay toma de canción, suena la toma en vez del gajo. Suenan como mucho dos notas a la vez, con su propio sonido (PRESETS y ALGORITHM en LOOP; por defecto Campana · Celesta). La LFO de melodía también lo mueve.
- Sigue el tono: cada nota guarda la tonalidad en que se grabó; si la parte está en otra, se mueve a la tónica más cercana y, si la nota es de la escala, al mismo grado del modo nuevo.
- Las tomas siguen a su parte al borrar, mover o insertar partes; los gajos siguen a su sección al borrar secciones. Cargar una canción de fábrica o aplicar una plantilla limpia el loop.
- Para el port: la capa es independiente del núcleo (en el prototipo vive en JS). Nota = posición y duración en 1/24 de semicorchea, altura, fuerza, tonalidad y modo de grabación. Dos voces y una pista del FM-1.

## Pulido de pantallas (v4.60)

Viene de la revisión de diseño de todas las pantallas. Sólo presentación: no cambia sonido, funcionamiento ni formato de canción. Toma lo que el firmware ya hizo en Port 29.
- Etiqueta del encabezado: MELODÍA sólo donde el modo del teclado importa (HOME y sus páginas, SEQ, LOOP). En las pantallas de sonido (EDIT, FX, ENV, ARP) ya no sale, y eso además evita los encabezados cortados con "…". En la LFO la etiqueta dice a qué se aplica (ACORDES, MELODÍA, BATERÍA, TODOS) y el título queda "LFO 1" / "LFO 2" (como Port 29). REC sigue mandando.
- K1 siempre con nombre: Parte (HOME P1–P3), Acorde o Sección (SEQ), Elige (canciones y plantillas), Gira (LOOP), Nota (rollo). Un K1 sin valor se escribe en grande, como antes la flecha.
- Vocabulario en español: Decay → Caída (también en las macros de Pluck y Campana), Sust. → Sostén, Rel. → Final, Gate → Largo, Rate → Paso, Veloc. → Rapidez (LFO, modulación y rasgueo), Pre → Pre-ret., hall → salón, chorus → coro, Esc. fija → Escala, Martillo → Martil. (sin achicar la letra), Nº → Idea. Swing queda (es el término de uso). Los nombres de preset no se tocan.
- Filtro extra de EDIT como en Port 29: "Filtro", "F. corte", "F. reson.", "Drive"; los grupos de SELECT se llaman "sonido" y "filtro extra".
- Textos: SEQ en el "+" dice "agregar al final"; HOME P2 "pivote Am D7 · al final"; HOME P3 dice "sin batería" en cada parte y la ayuda va en dos líneas; EDIT batería: "K1 o PRESETS: kit · ritmo: HOME P3" abajo, sin apretarse junto a los deslizadores; generador "OCT+ a la canción, tras parte N"; GLO "GLO ›" para la otra página; LOOP "fuerza 100" en vez de "f100", una vuelta vacía dice "vacía · REC y PLAY graban", el rollo dice "OCT− rueda", avisos de REC más cortos.
- Gris tenue (#5f5e5a) fuera de los textos que informan: la tira de páginas, "SELECT", las perillas de GLO y los rótulos de frecuencia pasan a #888780. El tenue queda para líneas y para perillas sin uso. (Contraste medido en pantalla de computador; confirmar en el FM-1.)
- ENV: si dos tramos quedan juntos (ataque y caída en 0 ms) se escribe "A·D" una sola vez.
- No cambió: la pestaña de SEQ en blanco (es el foco del cursor, como la nota blanca del LOOP; el morado es "elegido" en listas); la vista previa de ARP P2 ya muestra acento, bajo y swing (con los valores de fábrica se ve igual que P1).

## Idioma: español e inglés (v4.61)

- GLO P2, grupo 2, K4 «Idioma»: español / English. Se guarda en el navegador (no en la canción) y vale para toda la pantalla del aparato. La página web alrededor del aparato sigue en español.
- Cómo funciona: el código sigue escribiendo en español y la traducción ocurre al dibujar. `txt`, `clipTxt`, `fitTxt`, el pie y `measureText` pasan por `TT()`, así los anchos se miden ya traducidos. En español `TT` no hace nada: las pantallas en español quedan idénticas (comprobado comparando capturas).
- El diccionario es `i18n/strings.json`, generado por `i18n/build_strings.py` (se edita ahí) y metido en la página por `build.sh`. Es el mismo archivo que debe usar el firmware, para que los dos idiomas no se separen.
  - `words`: texto español entero → inglés. Una clave «pantalla|texto» gana sobre la general, para palabras que cambian según la pantalla: Tono es Key en HOME, Tone en FX (`dly|Tono`, `rvb|Tono`) y Tune en el kit (`sndd|Tono`); Final es Release en ENV y At end en GLO (`glo|Final`); Largo es Gate en ARP y Length en el generador (`gen|Largo`).
  - `templates`: [español, inglés] con `{}` para cada parte variable, que a su vez se traduce («{} compases» → «{} bars», «pivote {}» → «pivot {}», «¿borrar {}?» → «delete {}?»).
  - Si un texto no está entero ni calza con una plantilla, se prueba por trozos: separados por « · », «: », « — » o «, »; con un número al final («Coro 2/2»); con un prefijo de perilla o botón («K2 …», «SEL + …», «OCT+ …»); y al final palabra por palabra.
- Las abreviaturas de sección cambian con el idioma (V, Pr, Ch, Br…) y en la rueda del LOOP el compás se escribe «b» (bar) en vez de «c».
- Términos propios: gajo → slice, vuelta → pass, toma → take, sigue el tono → follow, la perilla de la rueda → Wheel. Se cambian en `build_strings.py`.
- Revisión: se recorrieron todas las pantallas, grupos y perillas en inglés, y miles de acciones al azar, anotando todo texto que no se traducía. Lo que queda sin traducir son nombres que valen igual en los dos idiomas (acordes, grados, HOME, LFO, «post punk»).
- Para el port: el núcleo no cambia (los nombres de sección también se traducen al dibujar). En el firmware conviene generar desde `strings.json` un encabezado C con los pares ordenados (para buscar por bisección) y las plantillas, y aplicar el mismo orden de búsqueda en la función que dibuja texto. El idioma va en las preferencias del aparato.

## Port 1: πbot suena en el simulador de Skiff

- Con `PIBOT=1`, el simulador de Skiff toca πbot (`pibot/app/pibot_app.c`, compilado por `pibot/tools/build_emu.sh`): las
  16 blancas son los grados de la tonalidad de la parte, las 11 negras los colores (como el prototipo: solas no suenan,
  con la blanca cambian el acorde en vivo sin re-atacar, 4 y 5 invierten, el sostén mantiene). Todas las notas del
  acorde, con el bajo, van a la pista 1 (FM6 TINE EP); la batería de πbot a la pista 4 (DRUM de Skiff, mapa GM).
- PLAY y STOP son los de Skiff: πbot sigue su transporte y avanza una semicorchea por cada cuarto de negra de Skiff.
  Arranca con la canción de fábrica 0, como el prototipo. La pantalla todavía es la de Skiff.
- Las teclas del FM-1 se leen por su posición real (F3..G5). El `WHITE_NOTE` del prototipo no sirve para eso: es la
  escala de la melodía y pone la cuarta blanca en Bb (ver pendiente abajo).
- Cambios en Skiff, marcados "(πbot)": `firmware/src/seq.c` (πbot en vez del teclado de Skiff) y `web/emu/felucca_web.c`
  (incluir πbot, arrancarlo, funciones para las pruebas). Sin `PIBOT=1` Skiff queda igual.
- Pruebas: `pibot/tests/emu_test.mjs` (18 comprobaciones: acordes, «7» sin re-ataque, inversión, negra sola, sostén,
  PLAY con acordes y batería, STOP). Las 177 del núcleo siguen pasando.
- Pendiente de revisar en el prototipo: en modo melodía la tecla B3 tocaría Bb (`WHITE_NOTE[3] = 5`, que también es
  una negra).
- Pendiente (Carlo, en el simulador publicado): con los modificadores el sonido es irregular. Por revisar más adelante.
  Sospechas: el límite de voces de Skiff (8 con un núcleo; FM6 TINE EP con colas largas y acordes de 5 a 7 notas roba
  voces al entrar las notas nuevas), y que la conducción de voces se recalcula en cada cambio y puede mover notas que
  ya sonaban.

## Port 2: HOME P1 en la pantalla del FM-1

- Con `PIBOT=1` la pantalla y los controles son de πbot (`pibot/app/pibot_ui.c`): HOME P1 como `drawHome` / `drawList`
  del prototipo, con el lienzo y las fuentes de Skiff y los colores del prototipo. Encabezado (HOME, canción, BPM o
  vuelta / modula, la carita), la lista de partes (color del rol, ▶ y progreso en la que suena, sección, tono, vueltas,
  duración; "vacía" en naranja), el total en minutos y compases, y el pie K1–K4.
- K1 recorre las partes (sin fin) y la elegida manda en el teclado; K2 sección, K3 tono, K4 vueltas (0 = ∞); la perilla
  girada se ilumina; una parte bloqueada no cambia y el candado parpadea. PLAY toca la canción desde la parte elegida.
- La fuente: la de Skiff (Barlow Condensed) con á é í ó ú ñ ¿ ¡ × ∞ (`pibot/tools/gen_font.py`, sólo para πbot). El ▶
  y la ↕ se dibujan (la fuente no los trae).
- La pantalla se vuelve a dibujar sólo cuando cambia lo que muestra.
- La fila "+" (K2: una sección que existe o "nueva: rol"; OCT+ la agrega al final), los grupos de SELECT (sección ·
  tono · vueltas; modo · bloquear; borrar: K2 "sí", OCT+ confirma, OCT− cancela), SEL + K1 mueve la parte (con la
  canción detenida) y los avisos (una línea sobre el pie, 1,7 s). Los botones que todavía no tienen pantalla lo dicen:
  "EDIT: sin uso todavía", como el prototipo.
- Todavía no: REC en HOME, la vista de SEL mantenido, el toque de SEL (teclado de melodía), HOME para pasar a P2 y P3.
- Pruebas: 19 más en `pibot/tests/emu_test.mjs` (K1–K4, PLAY desde la parte elegida, SELECT, modo, bloqueo, agregar,
  mover, borrar, avisos).

## Port 3: HOME P2 pivote y P3 batería
- HOME pasa entre las tres páginas (canción, pivote, batería), en loop. Al cambiar aparece la tira de páginas y la
  etiqueta "P1/3" en la cabecera, como en el prototipo.
- P2 pivote: por parte, los grados en romanos, el cuadro de la modulación y los acordes pivote subrayados; abajo, el
  resumen (de qué tonalidad a cuál y qué suena). K2 estilo, K3 tipo, K4 lugar o pedal; SELECT abre el grupo 2
  (pivote / V7) cuando la modulación es de tipo pivote. Al tocar un parámetro a mano, el estilo pasa a "personal".
- P3 batería: la etiqueta del estilo por parte, la grilla del compás y, con la canción detenida, al cambiar algo se
  escucha un compás. K2 estilo, K3 variación, K4 energía; SELECT abre el grupo 2 (relleno). OCT+ copia la batería
  de la parte a todas.
- La letra suma ° ø — – −; las flechas → y ⤵ se dibujan a mano (no están en la letra de Skiff).
- Pruebas: pibot/tests/emu_test.mjs suma P2 y P3 (estilo, tipo → personal, audición, OCT+ a todas).

## Port 4: SEQ y REC
- SEQ desde la canción abre la sección de la parte elegida, con el cursor en "+". Arriba, la tira de secciones; al
  centro, los acordes en el tiempo (ancho según duración, color según función, el que suena con marco blanco y
  barra de avance); abajo, lo elegido y la tonalidad y el largo. SEQ otra vez pasa a la sección siguiente y, tras la
  última, a "+ nueva" (K2 rol, OCT+ la crea).
- K1 recorre la sección, los acordes y "+". Sección: K2 rol, K3 base; SELECT 2 duplicar, SELECT 3 borrar (OCT+
  confirma; si está en la canción, el candado parpadea). Acorde: K2 duración, K3 tipo, K4 inversión; SELECT 2 grado;
  SELECT 3 borrar. SEL + K1 mueve el acorde.
- REC: en SEQ enciende o apaga la escritura; fuera de SEQ abre la sección de la parte escribiendo desde el primer
  acorde. Con REC, la blanca reemplaza el acorde elegido (conserva su duración) y pasa al siguiente; en "+" agrega al
  final (máximo 16). Una negra después de la blanca reescribe lo grabado; soltarla no lo borra.
- PLAY en SEQ toca la sección sola, en loop, en la tonalidad de la parte desde la que se entró. HOME vuelve a la canción.
- (πbot, técnico) Borrar una sección con la audición sonando pide detenerla primero: el reproductor la está leyendo.
- La letra suma ª y ½.

## Port 5: GLO y SAVE
- GLO abre "canción"; GLO otra vez pasa a "interpretación" (la otra página queda plegada en su título, como en el
  prototipo). Canción: K1 tempo, K2 transponer, K3 al terminar; SELECT 2: K2 nombres, K3 métrica (con el aviso de
  las baterías que callan en esa métrica). Interpretación: K1 metrónomo (el de Skiff). HOME vuelve a la canción.
- (πbot, técnico) El tempo va de 40 a 240, el rango de Skiff (el prototipo bajaba a 30), y cambia también el de
  Skiff. En el prototipo, en el grupo 2, la perilla K1 mostraba el tempo pero no lo cambiaba; aquí lo cambia en los
  dos grupos.
- Pendiente en GLO: "Entrada" (cuenta antes de empezar), escala fija, canales MIDI, octava de la melodía y "arte al
  tocar": llegan con la melodía y el MIDI. La cuenta de Skiff sólo existe grabando una pista; para πbot hay que
  hacer una propia.
- SAVE: canciones → plantillas → generador, en loop, con la tira de páginas como HOME.
  - Canciones: las de fábrica; OCT+ carga la elegida (detiene lo que suena), OCT− vuelve. Guardar y cargar la
    canción propia llega con el hito 4 (sectores de proyecto de Skiff).
  - Plantillas: la lista, la forma (un bloque por parte, ancho según vueltas), qué reusa y qué crea vacío; OCT+ la
    aplica. La flecha ↑ del prototipo (parte que sube de tono) es un "+" (la letra no trae flechas).
  - Generador: K1 otra (o la anterior) y suena en loop; K2 estilo, K3 largo, K4 batería; PLAY prende o apaga el
    loop; OCT+ la manda a la canción como parte nueva tras la parte elegida; OCT− vuelve. Salir del generador lo
    calla.
- La letra suma º.

## Port 6: SEL, melodía y SHIFT
- SEL (un toque, al soltarlo sin haberlo usado) cambia el teclado entre acordes y melodía; el encabezado lo marca
  ("MELODÍA" en verde; "REC" en rojo cuando graba). REC vuelve el teclado a acordes.
- Melodía: cada tecla toca su nota, de Fa3 a Sol5, en la pista 2 de Skiff (ANALOG SYNTH PLUCK, lo más parecido al
  Pluck del prototipo). **Decisión para Carlo:** en el FM-1 cada tecla toca su propia nota (la 7.ª tecla, Si3, toca
  Si). El prototipo, con su WHITE_NOTE, hacía sonar Si♭ en esa blanca. Si se prefiere la del prototipo, es un cambio
  de una línea (pb_mel_keys).
- SEL mantenido es SHIFT: después de un instante aparece el panel "SEL +" con lo que hace cada combinación que
  existe: SEL + PLAY pánico (todo en silencio), SEL + OCT± octava de la melodía, SEL + sostén deja el bajo en la
  tónica (en acordes). SEL + K1 mueve (la parte o el acorde), como antes. Otros botones con SEL avisan "sin función".
  El prototipo además tiene SEL + REC deshacer, SEL + SAVE guardar, SEL + SEQ silencio y SEL + FX congelar: llegan
  con el deshacer, el guardado (hito 4), la mezcla y los efectos. "Fino" (SEL + perilla) no hace falta todavía: las
  perillas ya van de a uno.
- GLO interpretación suma K2 escala fija (la melodía, a la escala de la tonalidad) y, en el grupo 2, la octava de
  la melodía.
- (técnico) Con REC o MELODÍA en el encabezado, la tira de páginas no cabe: se muestra sólo la página actual.

## Port 7: EDIT y el sonido (hito 3, primera parte)
- Cada familia de sonido de πbot apunta a presets de Skiff (tabla de docs/PLAN.md, buscados por nombre en su código):
  Piano (FM6 GLASS KEYS, FM6 TINE EP, ANALOG SINE KEY), EP (TINE EP, GLASS KEYS, ISOTOPE), Pad (ANALOG SOFT PAD,
  SUNSET PAD, FM6 PAD, ANALOG DARK STRINGS), Órgano (FM6 FM ORGAN), Cuerdas (ANALOG STRINGS, PWM STR, DARK STRINGS),
  Pluck (ANALOG SYNTH PLUCK, FM6 NYLON PICK, FM MARIMBA), Campana (FM6 GLASS BELL, GRAVE BELL), Drone (ANALOG WIND
  SWEEP, FM6 DARK MATTER). Es una primera propuesta para escuchar: las variantes son presets de Skiff, no las del
  prototipo (Cola, Vertical…), porque esos sonidos no existen en el FM-1.
- EDIT abre el sonido del instrumento activo (P1 acordes, P2 melodía); EDIT otra vez cambia de página y el teclado va
  con ella, como en el prototipo. PRESETS cambia la familia y ALGORITHM la variante, desde cualquier pantalla, con
  un aviso ("acordes: Pad · SOFT PAD").
- (técnico) El cambio usa las funciones de Skiff (set_engine_of, apply_preset_to): el motor se cambia con su
  fundido y suelta lo que suena. Los acordes quedan siempre polifónicos.
- Pendiente: las macros K1–K4 de cada familia (brillo, martillo…), el filtro propio, la batería (EDIT P3), FX, ENV,
  LFO y ARP.

## Port 8: guardar (hito 4)
- La canción se guarda en la flash con el almacén de Skiff (storage.c: dos copias, con verificación; un corte de luz
  deja la anterior). Con πbot la interfaz de proyectos de Skiff no existe, así que πbot usa dos de sus espacios de
  proyecto: el 1 para "la guardada" y el 2 para el autoguardado. Se guarda la canción, los sonidos elegidos (EDIT), la
  octava de la melodía y la escala fija (pibot/app/pibot_store.c).
- SAVE > canciones, como el prototipo: "guardar la canción actual" arriba, las de fábrica y "la guardada" al final
  (con su nombre, gris si no hay). OCT+ ejecuta. SEL + SAVE también guarda, desde cualquier pantalla.
- Autoguardado: cuando la canción cambió y lleva 3 s quieta, con nada sonando, se guarda sola. Al encender vuelve lo
  último que se tocó; si no hay nada guardado, la canción de fábrica 1, como antes.
- (aparato) Borrar un sector de la flash detiene el audio un momento: por eso el autoguardado espera silencio. Falta
  medir en el FM-1 cuánto dura esa pausa.
- En el simulador la flash vive en el navegador (como Skiff): borrar los datos del sitio borra lo guardado.

## Port 9: deshacer (SEL + REC)
- SEL + REC deshace el último cambio a la canción, como el prototipo: girar el mismo control seguido (dentro de
  1,5 s) cuenta como un solo cambio; lo que escribe REC con el teclado también se deshace. Aviso "deshecho (n más)" o
  "nada que deshacer". Cargar otra canción vacía la lista. El panel de SEL mantenido suma "REC deshace".
- (técnico) 8 pasos (el prototipo guarda 40): en el FM-1 cada paso es una canción entera en RAM (unos 1,5 KB). A
  medir en el aparato si caben más. Deshacer no toca los sonidos (el prototipo también los volvía atrás).

## Port 10: FX, ENV y LFO
- FX, ENV y LFO abren pantallas con los parámetros reales de Skiff (sus tablas TP y GP, escritos con su propio formato:
  "1/8", "47%", "1.22s"). Nada inventado: cada fila es un parámetro de Skiff.
  - FX (pulsar otra vez cambia de página): delay (tiempo, repeticiones, color, mezcla), reverb (tipo, tamaño,
    apagado) y modulación (modo, velocidad, profundidad, realimentación). Cada página tiene un segundo grupo
    (SELECT) con los envíos de acordes, melodía y batería.
  - ENV: ataque, caída, sostén y suelta del instrumento activo (acordes o melodía; SEL cambia).
  - LFO: velocidad, forma, altura y filtro; grupo 2: entrada, volumen, timbre y fase. También del instrumento activo.
- Perillas: en los rangos largos cada paso avanza 4; con SEL mantenido, de a 1 (ajuste fino).
- Estos ajustes se guardan con la canción (guardada y autoguardado).
- (aparato) Falta oír en el FM-1 que los envíos y el LFO suenen como en el simulador.

## Port 11: ARP (el del prototipo)
- Primero se probó el arpegiador de Skiff; Carlo eligió el del prototipo, que es el que queda. Mismos modos,
  parámetros y valores de fábrica que index.src.html:
  - P1 patrón: K1 modo (bloque, rasgueo, arriba, abajo, ar-ab, azar) · K2 rate (1/4 … 1/32, con tresillos); en
    bloque y rasgueo "repite" (acorde = una vez, sostenido) · K3 rango (1–4 octavas) · K4 gate.
  - P2 detalle según el modo: acento, bajo (no, sí, −8va), swing, humano · rasgueo: velocidad y dirección · azar:
    densidad. Girar una perilla muestra qué hace.
  - Arriba, un compás del patrón sobre el acorde que suena (o una tríada), con el bajo, la fuerza y el swing.
  - ARP pasa de patrón a detalle; HOME vuelve.
- Vale para la canción, el generador y, con la canción detenida y un modo que pulsa, la blanca que mantienes
  (la última apretada manda; con negras cambia el acorde sin cortar el paso). Rasgueo sin repetir, al tocar: las
  cuerdas cada 35 ms, como el prototipo.
- Sólo los acordes, como en el prototipo: la melodía no se arpegia.
- (técnico) pibot_app.c: un motor propio con una cola de notas con su tiempo (encender, apagar tras el gate), al
  bloque de audio. Cada nota sabe quién la encendió, para que un apagado viejo no corte la misma nota tocada de nuevo.
  El azar y "humano" usan un generador de números propio.
- Se guarda con la canción (el registro pasa a la versión 2; lo guardado con la 1 se lee con el ARP de fábrica).
- ARP ya no dice "sin uso todavía": todos los botones tienen su función.

## Port 12: EDIT completo (macros, filtro, batería)
- EDIT P1/P2 como el prototipo (drawSnd): la familia, la variante y, en el grupo 1, cuatro macros en barras (K1–K4).
  Las macros son parámetros reales del motor de Skiff, con nombre en castellano (a decidir con Carlo: el prototipo
  tenía macros propias por familia, como Martillo o Leslie, que dependían de su síntesis):
  - ANALOG: Brillo (CUTOFF), Resonan. (RES), Grosor (DETUNE), Ruido (NOISE).
  - FM6: Brillo (MOD LVL), Golpe (MOD ENV), Ratio (RATIO), Grosor (DETUNE).
- Grupo 2 (SELECT): el filtro propio del instrumento, con su curva: tipo (bajos, banda, altos), corte, resonancia y
  drive. Es el INSERT FILTR de Skiff y su DIST; se enciende al tocarlo (abierto hasta entonces).
- Cambiar de familia o de variante conserva los envíos a los efectos y el filtro propio (como el prototipo, que los
  guarda por instrumento). Las macros vuelven a las del preset nuevo.
- EDIT P3: la batería (drawSndD): K1 o PRESETS el kit (estilo = el que sugiere el estilo de cada parte, o uno para
  todas), K2 tono, K3 caída, K4 volumen. Cambiar el kit lo hace escuchar. EDIT pasa acordes → melodía → batería; P3
  no cambia el teclado.
- Los kits de πbot son kits del motor DRUM de Skiff (a probar con Carlo si suenan como su nombre): acústica STD,
  808 80, lo-fi 77, cuarto DEEP, escobillas TIGHT, electro 10, tambores PERC.
- El kit elegido se guarda con la canción.

## Port 13: cuenta de entrada y metrónomo con la métrica
- GLO P1 K4: Entrada (sin cuenta, 1 compás, 2 compases), como el prototipo. Con PLAY, antes de la canción (o de la
  sección en SEQ) suenan los tiempos de la métrica: 4 en 4/4, 3 en 3/4, los dos pulsos en 6/8; el primero de cada
  compás, más agudo. Aviso "entrada: 1 compás".
- El metrónomo (GLO P2 K1) ahora lo lleva πbot con el clic de Skiff (click.c): sigue la métrica de la canción (en 6/8,
  los pulsos) y empieza con la canción, después de la entrada. Antes era el de Skiff, que siempre marca negras en 4/4.
- Los dos se guardan con la canción (en el registro, el byte que estaba libre).

## Port 14: SEL + SEQ (silencio) y SEL + FX (congelar)
- SEL + SEQ, como el prototipo (mixSet): todo → sin acordes → sin batería → todo, con aviso; mientras algo calla, la
  cabecera lo muestra ("−ACORDES", "−BATERÍA"). Es de vivo: no se guarda. Usa el corte de pistas de Skiff
  (perform.c perf_cut, el de las negras de GLO): baja el volumen en 3 ms sin cortar las notas, así al volver el acorde
  sigue sonando, como el bus del prototipo.
- SEL + FX congela la reverb y la suelta. El prototipo realimentaba la cola y cerraba la entrada; Skiff no tiene
  congelado, así que se hace con sus parámetros: los envíos a la reverb a 0 y SIZE al máximo (en HALL la cola dura
  unos 9 s). Al soltarla vuelve todo como estaba; si se guarda congelada, se guarda lo de antes. FX > reverb lo
  muestra ("congelada · SEL + FX la suelta"). El pánico la suelta.
- El panel de SEL mantenido suma "SEQ silencio" y "FX congela".

## Port 15: arte al tocar
- Como el prototipo (drawArt): mientras hay teclas apretadas, la pantalla es una lámina de caracteres en fósforo
  (40 x 30). Cada blanca tiene su escena (perspectiva, hexaedro, toro, Lissajous, Mandelbrot, autómata, curvas de
  nivel, hipotrocoide, rosa polar, campo estelar, icosaedro, crestas) y las negras las suyas (espiral áurea, moiré,
  teselado, órbitas); el acorde que suena cambia sus proporciones. Abajo, el acorde (o la nota) y "FIG. nn · nombre";
  la carita sigue arriba.
- GLO P2, grupo 2, K3: arte al tocar nunca, en vivo (de fábrica: al tocar, salvo en SEQ o grabando), siempre. Se
  guarda con la canción.
- (técnico) Los caracteres son propios, de 5 x 7 (Skiff no tiene una letra tan chica); la lámina se calcula una vez
  por cuadro, a unos 12 cuadros por segundo; seno con la tabla de Skiff (dsp.c sine_i), raíz y potencias propias.
  Sin las líneas de barrido ni la viñeta del navegador (el lienzo no tiene transparencias).
- (aparato) Las escenas pesadas van con menos puntos que en el navegador (toro, Mandelbrot de 40 pasos). Falta medir
  en el FM-1 que dibujar no le quite tiempo al audio; si pesa, se baja el ritmo de cuadros.

## Port 16: ENV del prototipo
- ENV ya no es una lista de perillas: como el prototipo (drawEnv, drawFenv), dos páginas del instrumento activo.
  P1 amplitud: K1 ataque · K2 decay · K3 sustain · K4 release, con la curva ADSR; el tramo que se gira se ilumina.
  P2 filtro, de cada nota: K1 cantidad (0 = apagado, "no") · K2 ataque · K3 decay · K4 sustain; el release es el de
  amplitud. Apagado, la pantalla lo dice ("K1 Cantidad lo enciende").
- (técnico) Con lo de Skiff: P1 es el ADSR de la pista (P_ATK..P_REL); P2 es su ENV 2 (P_EG2_*) llevado al corte por
  la matriz de modulación (un lugar con ENV2 → CUT; usa el que ya lo tenga, o uno libre, o el 4). En ANALOG abre su
  filtro; en FM6 sube el nivel de modulación (su brillo). El release de ENV 2 sigue al de amplitud.
- Cada familia guarda la suya: lo que se gire en ENV queda para esa familia; al cambiar de familia y volver, vuelve.
  Si nunca se tocó, la familia trae la del sonido. (Por ahora esa memoria es de la sesión: no se guarda con la canción.)

## Port 17: las dos LFO del prototipo
- LFO ya no muestra la LFO de Skiff de cada pista: como el prototipo (LFOS, drawLfo), dos LFO. P1 LFO 1 · P2 LFO 2:
  K1 forma (seno, triángulo, sierra, cuadrada, aleatoria) · K2 velocidad (16 compases a 1/16T; los compases siguen
  la métrica) · K3 profundidad (0 = apagada) · K4 destino (corte, volumen, afinación, paneo, eco, espacio) · SELECT 2:
  K2 instrumento (acordes, melodía, batería, todos) · K3 fase (libre; compás, desde PLAY; acorde, con cada acorde, o
  "nota" si es solo de la melodía). Arriba la forma, con el punto blanco donde va; avisa si la batería no tiene
  afinación. De fábrica, apagadas (LFO 1 seno 1 compás → corte de acordes; LFO 2 triángulo 2 comp → volumen de la
  melodía). Se guardan con la canción (registro versión 3; las canciones de antes se leen con las LFO apagadas).
- (técnico) Skiff tiene una LFO por pista y no sigue el compás de πbot ni se reinicia con el acorde, así que la señal
  se calcula en πbot una vez por bloque y entra por la matriz de modulación de cada pista: dos fuentes nuevas, PB1 y
  PB2, agregadas al final de la lista de Skiff (mod.c, params.c, marcadas "(πbot)"). πbot pone y saca su lugar en la
  matriz. Corte ±3 octavas a fondo; afinación ±50 cents; volumen, eco y espacio bajan desde el nivel puesto.
- Diferencias con el prototipo: el corte es el filtro del motor (en FM6, el nivel de modulación), no el filtro de FX;
  si el filtro ya está abierto, la mitad de arriba no se oye (el prototipo bajaba el centro). La afinación va de a
  1/16 de semitono (la matriz de Skiff no tiene más fino). La LFO propia de cada sonido de Skiff sigue sonando como
  venga en el sonido.
- (aparato) Por verificar en el FM-1: que corte y volumen muevan la batería (el motor DRUM pasa por la matriz, pero
  no lo medí).

## Port 18: FX del prototipo (delay, reverb, modulación, master)
- FX tiene cuatro páginas, como el prototipo, cada una con su dibujo arriba y los envíos de acordes, melodía y batería
  abajo (barras; SELECT 2 los mueve, K2 · K3 · K4):
  - P1 delay: K1 tipo · K2 tiempo · K3 repeticiones · K4 tono; los ecos en 4 negras (ping-pong: izquierda y derecha),
    y cuántos ms son al tempo.
  - P2 reverb: K1 tipo · K2 tamaño · K4 tono; la cola en 10 s y cuánto dura. Congelada (SEL + FX), lo dice.
  - P3 modulación: K1 tipo · K2 velocidad · K3 profundidad · K4 realimentación; la onda.
  - P4 master, a toda la mezcla al final: K1 filtro (a la izquierda pasa bajos, a la derecha pasa altos) · K2
    saturación · K3 compresión · K4 brillo; la respuesta dibujada y dos barras. Se guarda con la canción.
- (técnico) Delay, reverb y modulación son los de Skiff (GLO de Skiff): DELAY MODE, TIME, FEEDBACK, COLOR; REVERB
  TYPE, SIZE, DAMP (Tono es DAMP al revés); CHORUS MODE, RATE, DEPTH, FEEDBACK. El filtro del master es el de la capa
  FX de Skiff (perform.c, su perilla FILTER). Saturación, compresión (4:1, umbral hasta −10 dB) y brillo (±6 dB sobre
  ~3 kHz) Skiff no los tiene: los escribí en πbot, muestra por muestra antes del limitador de Skiff (fx.c master_out,
  marcado "(πbot)"). En 0 no hacen nada.
- Diferencias con el prototipo, por lo que tiene Skiff (decisión para Carlo):
  - delay: mono, estéreo y ping-pong (no hay "cinta"; el COLOR oscurece las repeticiones);
  - reverb: sala, resorte y hall (no hay placa ni shimmer) y no tiene pre-delay: K3 queda vacía;
  - modulación: chorus, flanger y phaser (no hay ensamble).
  Si hacen falta, se pueden escribir en πbot como el master; cuestan CPU y memoria (el pre-delay, unos 17 KB).
- (aparato) Por medir en el FM-1: el costo del master de πbot (unas pocas multiplicaciones y una división por
  muestra, solo si algo está en uso).

## Port 19: cinta, pre-delay, shimmer y ensamble (lo que Skiff no tenía)
- Escritos en πbot, como en el prototipo:
  - delay "cinta": las repeticiones se mueven (vaivén de 0,55 Hz, ±2,5 ms), son más oscuras y se saturan suave dentro
    de la realimentación;
  - reverb: K3 Pre, pre-delay de 0 a 180 ms (el prototipo llegaba a 200); y el tipo "shimmer": hall con la cola
    pasada por un transpositor de octava que vuelve a entrar a la reverb a 0,28, con techo;
  - modulación "ensamble": tres voces de chorus a un tercio de ciclo, con un vibrato rápido encima; con el delay en
    estéreo o ping-pong se abren a los lados (con delay mono o cinta suenan al centro).
- Tipos ahora: delay mono, estéreo, ping-pong, cinta · reverb sala, resorte, hall, shimmer · modulación chorus,
  flanger, phaser, ensamble. Se guardan con la canción (registro versión 4; las de antes toman lo que tenía Skiff).
- (técnico) Enganchados en los buses de Skiff (fx.c fx_buses, marcados "(πbot)"). La cinta usa la línea del delay
  MONO de Skiff y su mismo índice: pasar de cinta a mono no deja basura. El ensamble usa la línea del chorus. El
  pre-delay va a media velocidad, como HALL (8 KB). El transpositor del shimmer: dos lecturas en contrafase con ventana
  triangular, 2048 muestras (4 KB; el del prototipo era de 80 ms, este de 46). En total, 12 KB de memoria nueva.
- Pruebas: cada uno cambia el sonido, sin desbordes; la octava del shimmer vuelve a entrar y la cola se apaga sola.
- (aparato) Por medir en el FM-1: la CPU de cada uno (por muestra: la cinta, una lectura entre muestras y la curva de
  saturación; el ensamble, tres lecturas y seis senos; el shimmer, dos lecturas y dos divisiones) y que los 12 KB
  quepan junto a lo de Skiff.

## Port 20: la pantalla de arranque
- Como el prototipo (drawBoot): al encender, 2,6 s del logo en fósforo verde. El robot se imprime línea a línea y
  parpadea; después "πbot" grande, "firmware de acordes · FM-1" y "> listo_" con el cursor. Cualquier botón, tecla o
  perilla la corta (y hace lo suyo, como en el prototipo).
- (técnico) "πbot" con letras de píxel propias (la letra grande de Skiff solo tiene números); el robot va letra por
  letra en celdas de 8 px para que no se deforme. Sin el brillo difuso ni las líneas de barrido del navegador (el
  lienzo no tiene transparencias): un borde verde oscuro hace de brillo y el fondo va a rayas.
- (aparato) En el FM-1, antes de esta pantalla todavía aparece el logo de Skiff (main.c draw_splash, ~0,4 s); en el
  hito 5 se decide si se reemplaza.

## Port 21: el teclado en la práctica, las voces, los sonidos y el volumen
- Documento nuevo `pibot/docs/COMO_FUNCIONA.md`: el enfoque (la canción en armonía, la modulación como objeto de
  primera clase), cómo se arma una canción, y los límites aceptados como decisiones de diseño (sin bajo ni
  contramelodía escritos, melodía en vivo, generador por reglas, batería escrita), con cómo se resolverían.
- Teclado, según lo que el FM-1 permite (matriz con diodos, sin velocidad, rebote de 1–9 ms):
  - un acorde a la vez: manda la última blanca; al soltarla vuelve la que sigue apretada (antes, dos blancas
    sonaban dos acordes encimados);
  - la blanca espera 12 ms a sus negras: lo apretado "junto" se ataca una vez;
  - soltar una negra cambia el acorde 50 ms después: al soltar todo ya no aparecen notas fantasma;
  - las inversiones salen de las teclas apretadas; inv1 + inv2 = tercera inversión (en tríada, segunda). Antes,
    soltar una borraba la otra.
- Voces: el acorde se ajusta a lo que cabe (tope del motor, y 16 − 3 voces para melodía y batería) quitando en
  orden la nota que dobla al bajo, la quinta, la fundamental de arriba, la novena; antes Skiff quitaba una al azar.
  También en la canción. El simulador cuenta 16 voces como el FM-1 con dos núcleos (antes 8).
  Medido: canciones de fábrica con batería, máximo 9 de 16, ninguna perdida.
- Sonidos: piano de muestras de Skiff para los acordes y flauta para la melodía de fábrica; Órgano con el motor
  WHEEL; familias nuevas Viento y Solista; fuera de los acordes los motores de 3 voces. Arreglado: la memoria de
  envolvente por familia tenía lugar para 8 familias.
- Volumen: cada preset trae su ajuste medido (había hasta 12 dB de diferencia); pistas: acordes −6 dB, melodía
  +1 dB, batería −5 dB. Al encender, los envíos a reverb y delay son los del preset (el piano quedaba seco).
- (técnico) `firmware/src/core.h`: `VOICES_1CORE` se puede definir desde afuera (πbot); `build_emu.sh` lo pone en 16.
  Exportes de prueba nuevos: voces, cargar canción de fábrica, elegir sonido, silenciar pistas.
- (aparato) Falta medir la CPU con piano de muestras u órgano WHEEL y 13 voces de acorde más melodía y batería.

## Port 22: el bajo en su pista, y lo que no andaba tan bien
- El bajo suena en su propia pista de Skiff (la 3), monofónico y con su sonido: EDIT P4 «sonido del bajo» (EDIT pasa
  a tener cuatro páginas). Familias: Cuerda (PICK BASS de fábrica, contrabajo), Sintético, FM, Órgano, y «Con los
  acordes», que es lo de antes. Vale en vivo, al reproducir, en el ARP y en el rasgueo; cada nota de bajo recuerda su
  pista para apagarse ahí. Ya no cuenta en el tope de voces de los acordes. «SEL + SEQ: sin acordes» lo silencia
  también. Se guarda (registro versión 5; los de antes cargan el bajo de fábrica).
- Arreglado: al soltar la blanca nueva y enseguida la anterior, la anterior volvía a sonar un instante. Ahora vuelve
  sólo si sigue apretada 60 ms después.
- Arreglado: el recorte de voces podía quitar la fundamental en una inversión (el bajo no es la fundamental): en una
  inversión se queda.
- Con una negra ya apretada, la blanca suena sin esperar los 12 ms de gracia.
- Las canciones de fábrica traen batería (cambio en `core/`, las 177 pruebas pasan): Demo pivote pop, Right Place y
  Eple electro, Daylight cine suave, Beauty neo soul suave; intro y outro suaves, coro fuerte; la variación por
  progresión.
- Dinámica al reproducir: acordes y bajo con la energía de la parte (suave 84 %, media 100 %, fuerte 114 %) y +6 % en
  el acorde que cae en el primer tiempo.
- Margen del master: el ataque de un acorde de piano hacía trabajar el limitador de Skiff hasta un 9 % del tiempo
  (hasta 5 dB). Todas las pistas 3 dB más abajo, en la misma proporción: como mucho 3 % y 2 dB.
- Las perillas de EDIT por motor (SAMPLE, WHEEL, PHASE, LOFI, VOICE, PHYS además de ANALOG y FM6): con el piano de
  muestras, «Grosor» movía su afinación.
- Pruebas que escuchan la mezcla: cada instrumento solo en el simulador; la melodía a la par del acorde o encima, el
  bajo 2 dB debajo, la batería cerca, el limitador casi quieto. Y pruebas de todo lo de arriba.
- (técnico) `zig cc` compila las pruebas del núcleo en este PC (no hay `cc`).
- (aparato) Sigue sin medir la CPU en el FM-1. El bajo, en el parlante del FM-1, se va a oír poco (65–100 Hz).

## Port 23: la luz de SEL
- SEL se enciende mientras el teclado está en melodía, y se apaga al volver a acordes (también con el pánico).
- (técnico) `firmware/src/ui_input.c` ui_leds llama a `pb_leds` (πbot) antes de juntar las luces; las demás siguen
  siendo las de Skiff.

## Port 24: la mascota
Pedido de Carlo: la carita (la π de arriba a la derecha) pasa a ser una mascota que se mueve, juega y duerme, y a la
que no le afectan los cambios de pantalla ni el arte.
- Vive en la franja del encabezado, sobre su línea. Camina a la derecha del nombre, la página y las etiquetas
  (MELODÍA, REC, −ACORDES); por los textos del encabezado (el contexto, el tempo) pasa **por detrás**: nunca tapa
  información.
- Cada tanto da un paseo, o juega a patear una pelotita roja por la línea (2 a 4 patadas), y vuelve a casa (donde
  estaba la carita).
- Salta con cada acorde o nota; con la canción sonando, baila al compás y no se va de paseo.
- Sin tocar nada 45 s (y sin canción), vuelve a casa y se duerme: ojos cerrados y unas «z» que suben. La primera
  tecla, botón o perilla la despierta de un salto.
- Su estado es de πbot, no de la pantalla: cambiar de pantalla no la mueve. Va encima de todo, también del arte
  (con un recuadro del fondo del arte para que se vea).
- (técnico) `pb_pet_tick` cada cuadro (un paso cada 40 ms, ~25 px/s); `pb_pet_sig` aparte de `pb_signature`: si sólo
  se movió la mascota, `pibot_draw` redibuja sólo la franja de arriba (24 filas), no la pantalla entera. El parpadeo
  y la mirada al compás salieron de `pb_signature`. Cuánto cuesta en el FM-1 no está medido (en el simulador, nada).
- Pruebas en el simulador: camina sin salirse, juega con la pelotita, se duerme a los 45 s, una tecla la despierta,
  salta con un acorde, cambiar de pantalla no la mueve (`web_pb_pet`).

## Port 25: la mascota por toda la pantalla
Pedido de Carlo: que ande por toda la pantalla, no sólo por el encabezado, y que baile con PLAY.
- Pasea hacia puntos de toda la pantalla (en diagonal si hace falta), dibujada encima de todo y sin fondo propio:
  al pasar tapa sólo sus píxeles (acordado: encima, no por detrás de los textos).
- Con PLAY se queda donde está y baila: un saltito en cada tiempo, se balancea a un lado y al otro, y alterna los
  pies al compás. Al parar, sigue con lo suyo.
- Juega con la pelotita sobre su propio piso (la fila donde está); se duerme donde esté (ya no vuelve a una casa).
- (técnico) Se redibujan sólo las filas donde estaba y donde está (`pet_rows`), toda la anchura; si cambia algo
  más, la pantalla entera como siempre. Prueba nueva: tras moverse, la pantalla es idéntica a redibujarla entera
  (sin rastros). Lo de pasar por detrás de los textos del encabezado (Port 24) se quitó.

## Port 26: GLIDE LEAD
Pedido de Carlo: un lead monofónico con glide. Acordado: con lo que Skiff ya tiene, sin DSP nuevo.
- Solista, variante 5: GLIDE LEAD (ANALOG). Modo LEG de Skiff: monofónico, prioridad a la última nota; al soltar,
  vuelve deslizando a la que sigue apretada; el glide sólo entre notas ligadas y sin redisparar la envolvente. Notas
  sueltas: sin glide, la envolvente se redispara.
- El glide va en semitonos (logarítmico), con GL MODE TIME: el mismo tiempo para cualquier intervalo. De 0 a 500 ms,
  118 ms de fábrica (GLIDE 36: dura (1 + g²/8) bloques de 32 muestras; el tope de πbot es 74 = 497 ms).
- Sonido: WAVE SUB (una sierra y, una octava abajo, una cuadrada a poco nivel: Skiff no tiene sierra y cuadrada a la
  misma altura), pasabajos con algo de resonancia, y ENV 2 (la envolvente de filtro de πbot) corta: abre en ~120 ms
  hasta un 24 %. LFO y envíos, los de la pista. Volumen medido: a la par de SAW LEAD (lv −4).
- EDIT de la melodía con GLIDE LEAD: K1 Glide (en ms; "no" en 0) · K2 Modo (legato / siempre) · K3 Corte ·
  K4 Resonancia. "Siempre" es MONO de Skiff: desliza también entre notas sueltas, y redispara.
- (técnico, arreglo en Skiff) `voice.c` glide TIME (πbot): el paso iba en 1/16 de semitono por bloque como mínimo,
  así que un intervalo chico se deslizaba mucho más rápido que lo puesto (2 semitonos a 118 ms duraban ~23 ms).
  Ahora el paso lleva fracción (`gacc`, 1/256): dura lo puesto para cualquier intervalo. RATE (lo de Skiff de
  siempre) no cambia.
- Pruebas en el simulador: legato 2 semitonos 118 ms sin redisparar; vuelve a la nota apretada deslizando; nota
  suelta sin glide; glide al tope, una octava en ~500 ms; modo siempre desliza y redispara.

## Port 27: VOX PAD
Pedido de Carlo: un pad vocal sintetizado. Acordado: sobre el motor VOICE de Skiff (formantes tipo Klatt), sin DSP
nuevo ni muestras.
- Pad, variante 4: VOX PAD. Lo pedido, con qué parámetro de Skiff:
  - aire: BREATH (ruido mezclado antes de los resonadores). La fuente es el pulso glotal de VOICE, no una sierra.
  - formantes: los de VOICE (cuatro resonadores en cascada, A E I O U de Hillenbrand et al. 1995), no 3 pasabanda en
    paralelo con los valores de Peterson y Barney: el motor ya existe y está medido.
  - "vocal": VOWEL pasa suave A→E→I→O→U (EDIT K2 "Vocal"). La LFO de πbot con destino corte la mueve (en VOICE el
    corte corre la vocal); por eso ese destino se llama "vocal" cuando la LFO va a un instrumento con VOICE.
  - ataque 310 ms (ATK 79), release 2 s (REL 105), vibrato 5,1 Hz ±10,7 cents que entra en ~680 ms (la LFO de la
    pista: RATE 88, PITCH 6, FADE 90).
  - coro: la matriz, RAND → PITCH AMT 1: cada nota, un desafinado al azar de hasta ±19 cents (de a 6). En POLY Skiff
    no desafina voz por voz (DETUNE es del UNISON).
  - voces: 4, el tope de VOICE en Skiff. Los acordes se ajustan a 4 notas (pb_fit; el bajo va en su pista). Una cola
    larga se corta si el acorde siguiente necesita sus voces.
- Volumen medido: a la par de SOFT PAD (lv −11).
- CPU (hostsim compilado en el PC, 20 s, acordes de 8 teclas, chorus/delay/reverb encendidos): VOX PAD con sus 4
  voces 5,0–5,6 % del tiempo real; SOFT PAD (ANALOG, 8 voces) 5,1–6,0 %. El PC es mucho más rápido que el FM-1:
  vale la comparación, no el número. En el chip, el costo estático de Skiff (tests/target_budget.txt) da
  formant_render 314 contra analog_render 585. No hizo falta recortar (2 formantes, menos voces). En el FM-1 no está
  medido.
- Pruebas en el simulador: motor y parámetros, la matriz RAND → PITCH, ataque lento, release largo, nunca más de 4
  voces, el nombre "vocal" del destino de la LFO.

## Port 28: la mascota vuelve al encabezado; el arte deja libre la franja de abajo
Carlo: la mascota por toda la pantalla no funciona. Vuelve a la franja de arriba, y no aparece con las visuales.
- La mascota es la del Port 24 (camina por el encabezado y pasa por detrás de sus textos, juega con la pelotita,
  salta con cada acorde o nota, se duerme en casa a los 45 s), con el baile del Port 25: con PLAY se queda donde
  está y baila (un saltito por tiempo, se balancea, los pies al compás).
- Con el arte (las visuales) no se dibuja; sigue viva y, al volver, está donde estaba.
- El arte deja libre abajo una franja de 24 px, con una línea tenue: el acorde (o la nota) a la izquierda y la
  escena a la derecha se leen siempre. La lámina pasa de 40 x 30 a 40 x 27 caracteres (las escenas se calculan con
  su alto: se ajustan solas).
- (técnico) Se quitó el redibujo por filas del Port 25; vuelve el de la franja de 24 filas.

## Port 29: lo que Carlo vio en el emulador publicado
1. EDIT: al volver de la página de filtro a la principal con SELECT, el pie mostraba los rótulos de la principal
   con los valores del filtro ("Brillo bajos", "Vocal abierto"). Las leyendas escriben sus valores en búferes
   propios, y mientras SELECT muestra el nombre de cada grupo se arma la leyenda de cada uno: el último (el filtro)
   pisaba los valores. Ahora primero los nombres y después la leyenda del grupo actual (`pb_footer_legend`); vale
   para todas las pantallas con grupos. Prueba: con el destello de SELECT y sin él, el pie dice lo mismo (VOX PAD,
   GLIDE LEAD, PIANO); con el orden de antes, falla como lo vio Carlo.
2. Dos filtros con los mismos nombres. En EDIT, la principal tiene el corte y la resonancia del motor (en ANALOG:
   CUTOFF, RES) y la página de SELECT es otro filtro, el INSERT FILTR de Skiff, después del sonido ("abierto" y 0 %:
   apagado). Pasaba en GLIDE LEAD ("Corte"/"Corte") y en todo ANALOG ("Resonan."/"Reson."). Ahora: el corte del
   motor se llama "Brillo" en todos los sonidos (GLIDE LEAD también); el otro, "Filtro" (bajos, banda, altos),
   "F. corte", "F. reson.", "Drive", con "filtro extra, después del sonido". Con SELECT, los grupos se llaman
   "sonido" y "filtro extra". Prueba: en ningún sonido (acordes y melodía, todas las variantes) la principal y el
   filtro extra repiten un rótulo. (Queda: ENV P2 "filtro" mueve el corte del motor, el "Brillo".)
3. VOICE (VOX PAD, VOX LEAD): K2 "Vocal" muestra la vocal (A, E, I, O, U, o entre dos: "A-E") en vez de un número.
   "Vocal 2" era VOWL2 de Skiff, la vocal hacia la que va cada nota durante TALK; con TALK en 0 (VOX PAD, VOX LEAD)
   no hacía nada. Ahora se llama "Va hacia" y también muestra la vocal; al girarla por primera vez enciende TALK
   (~0,5 s): cada nota empieza en Vocal y se desliza hacia ella. Mientras TALK esté en 0, "Va hacia" sigue a Vocal,
   así lo que se ve es lo que suena. Vocal y Va hacia, de a 1/8 de vocal (con SEL, fino). Pruebas: el recorrido
   A … U, y que girar Va hacia enciende TALK.
4. LFO: la etiqueta del encabezado mostraba el teclado (MELODÍA) y chocaba con "LFO 1 → acordes". En la LFO, la
   etiqueta dice ahora a qué se aplica (ACORDES, MELODÍA, BATERÍA, TODOS) y el título queda "LFO 1"; REC, si graba,
   sigue mandando. La etiqueta sale de `pb_head_tag`. Prueba: con el teclado en melodía, HOME dice MELODÍA y la LFO
   a los acordes dice ACORDES (a todos, TODOS).
5. HOME: la mascota se dibujaba encima de "canción". Pasaba con el teclado en melodía (o REC): al cambiar de
   página, la tira de páginas no cabe y muestra sólo la actual, y esa rama no contaba su ancho, así que la mascota
   no sabía que tenía que pasar por detrás. Ahora sí. Prueba: en varias pantallas (HOME y sus páginas, EDIT, LFO,
   SEQ, GLO), con el teclado en acordes y en melodía, el encabezado con y sin la mascota: ella sólo cambia píxeles
   del fondo (con el error: 31 de 600 cuadros encima del texto).
6. La página del simulador tiene su propio pie (pibot/web/footer.html, que pibot/tools/build_emu.sh pone en lugar
   del de Skiff): πbot con su versión (pibot/VERSION: 0.29, sigue al número de Port) y su autor, Carlo Alarcon, y el
   enlace a su código; los créditos de Skiff (illuminus5), Felucca (Leo Kuroshita, Hügelton Instruments) y X0X
   (charlesvestal), GPL-3.0, y la fuente (OFL). Install, Editor y Learn se quitaron (son páginas de Skiff que este
   sitio no publica). build_emu.sh falla si el pie no cambió o quedan esos enlaces; emu_test lo revisa también.

## Port 30: LOOP (del prototipo v4.59)
Una melodía grabada encima de la canción, en HOME P4/4 "loop". Módulos nuevos `app/pibot_loop.c` (datos, reproducción,
grabación, guardado) y `app/pibot_loop_ui.c` (pantalla y controles); sólo leen el reloj del reproductor. `core/` no
se tocó (177/177).
- **Qué se graba.** Un gajo (por sección: todas las partes de esa sección lo tocan) o una toma (parte:vuelta, sólo
  ahí); donde hay toma, manda la toma. Cada nota guarda posición y duración en 1/24 de semicorchea, altura, fuerza
  y la tónica y modo en que se tocó. "Sigue" (por defecto, tono) la lleva a la tonalidad de cada parte como
  `loopPitch` del prototipo: lo grabado en el Coro en G suena una segunda arriba en el Coro en A.
- **Voces.** A lo más 2, en la pista 5 (una pista liviana: ni PHYS ni GRAIN); la 3.ª corta la más vieja. Nunca le
  quita una voz a la melodía en vivo ni a los acordes: si no hay voz libre ni una propia para soltar, la nota se
  pierde (y se cuenta).
- **Grabar (REC en la página loop).** El teclado pasa a melodía. En la rueda graba una toma; en la vista de gajo,
  un gajo, y la vista sigue a la sección que suena. Usa el momento real de la tecla, no la semicorchea. Al terminar
  una vuelta en la que tocaste, lo nuevo reemplaza lo viejo; una vuelta sin tocar deja lo viejo. Lo viejo calla
  desde la primera nota nueva. Se graban a lo más 2 notas a la vez.
- **Pantalla.** Un tercio del círculo de la canción (centro 120,176, radio 128) con arcos por parte, marcas y nombres;
  las notas en una banda: verde el gajo, naranjo la toma, rojo mientras graba. La marca queda arriba y la rueda gira
  (animada). K1 avanza de a 1/16; rápido, de a pulso o de a compás; con SEL, de a 1/64. La nota más cercana (a menos
  de un pulso) se ve blanca y suena; a 1/16 o menos, el imán la deja bajo la marca. Con PLAY la rueda sigue a la
  canción y el centro muestra acorde, grado, parte y la nota del loop. Grupos (SELECT, y solos según lo que haya bajo
  la marca): vuelta (Sigue, Volumen, Borrar con OCT+), nota (Altura, Posic., Durac.), más (Fuerza, Borrar,
  Cuantiza con OCT+). Pizza en (19,38). OCT+ abre la vuelta como rollo de piano; OCT− vuelve.
  PRESETS/ALGORITHM eligen el sonido del loop (de fábrica: Campana SAMPLE MUSIC BOX, el más cercano a la Campana
  Celesta del prototipo).
- **Deshacer.** Un paso por vuelta grabada y por edición (los giros seguidos de la misma perilla, un solo paso),
  en el mismo SEL+REC; hasta 8 pasos.
- **Cambios en la canción.** Las tomas siguen a su parte al borrar, mover o insertar partes; los gajos siguen a su
  sección y se borran con ella. Cargar una canción de fábrica o una plantilla borra el loop.
- **Guardar.** Un bloque aparte por canción (guardada y autoguardado), con firma de la canción: 16 B de cabecera,
  5 B por gajo/toma y 6 B por nota. Límites fijos: 560 notas en total, 128 por gajo o toma, 64 gajos/tomas
  (3696 B como máximo, cabe en un objeto de Skiff de 3840 B).
- **Memoria.** RAM: notas y claves 4008 B, reproducción y grabación 2204 B, pantalla 32 B, deshacer +1552 B
  (~7,8 KB en total). Flash: hasta 3696 B por objeto, dos objetos.
- **CPU (medido en el simulador, PC, no en el FM-1).** Dibujar la rueda: 0,13 ms (≈3000 píxeles de arcos, trazos
  radiales por paso de ángulo, sin trigonometría por píxel); tocando: 0,16 ms; el rollo: 0,07 ms. La reproducción
  es una cola de 64 eventos por bloque. Falta medirlo en el aparato; si pesa, el alivio es redibujar la rueda una
  vez por semicorchea mientras suena en vez de cada cuadro.
- **Distinto del prototipo:** 560 notas en total y no ilimitadas (un objeto de guardado mide 3840 B); Sigue y
  Volumen no son pasos de deshacer; el loop no tiene página de envíos a FX (usa los del preset); el texto "grande"
  usa la fuente mediana de Skiff; el rollo dice "OCT− rueda" en vez del ◯.
- Pruebas (emu_test): grabar toma y gajo, el tiempo al reproducir, Sigue (Coro G → Coro A) y fijo, prioridad de la
  toma, 2 voces con 3 de melodía sostenidas, K1 y el imán, editar con K2–K4, cuantizar, borrar, deshacer, guardar y
  cargar, cambios en la canción, tiempo de dibujo.
- Con la página loop, las pantallas fuera de HOME cambiaron de número interno (SEQ 4, GLO 5, SAVE 6, EDIT 7, FX/ENV/
  LFO 8, ARP 9); las pruebas viejas se ajustaron. Toda la suite del simulador: 302 pruebas, todas pasan.

## Port 31: pulido de pantallas (v4.60) e idioma (v4.61)
### 31.1 · v4.60
- La etiqueta MELODÍA sólo en HOME (sus cuatro páginas) y SEQ; la LFO ya decía a qué se aplica (Port 29).
- K1 con nombre: Parte (HOME P1–P3), Sección o Acorde (SEQ), Elige (canciones y plantillas); Gira y Nota en el LOOP
  ya estaban. Un K1 sin valor se escribe en grande, en lugar de la flecha ↕ (que ya no se dibuja). En la sección nueva
  de SEQ, K1 sigue sin nombre: en el firmware no hace nada ahí (en el prototipo mueve el cursor).
- Palabras: Caída, Sostén, Final (ENV y filtro), Rapidez (LFO, modulación, rasgueo), Paso y Largo (ARP), Pre-ret.,
  salón, coro, Escala (GLO), Idea (generador, sin #). "resorte" y "phaser" (tipos de Skiff que el prototipo no tiene)
  quedan como estaban. Las macros "Martillo" y "Decay" del prototipo no existen en el firmware (usa los parámetros de
  Skiff), así que no hubo nada que cambiar ahí.
- Textos: "agregar al final" (SEQ), "pivote Am D7 · al final" (HOME P2), "sin batería" en cada fila y la ayuda en dos
  líneas (HOME P3), "K1 o PRESETS: kit · ritmo: HOME P3" (EDIT batería), "OCT+ a la canción, tras parte N"
  (generador), "GLO ›", y en el LOOP "fuerza 100", "vacía · REC y PLAY graban" y avisos de REC más cortos.
- Gris: la tira de páginas, "SELECT", las perillas de GLO y FX y la duración del generador pasan al gris legible
  (#888780); las perillas sin uso, de #444441 a #5f5e5a. Falta confirmarlo en el FM-1.
- ENV: si dos tramos quedan juntos, un solo rótulo ("A·D").
- La fuente de πbot trae ahora "›" (código 0x9B).
- Prueba nueva: dónde sale MELODÍA, el nombre de K1 en HOME, SEQ y SAVE, y las palabras de la ENV.

### 31.2 · v4.61: el idioma
- GLO P2 (interpretación), K4 Idioma: español o inglés. Cambia a cada paso de la perilla, con un aviso.
- El código sigue escribiendo en español; la traducción ocurre al dibujar. `pb_txt` (por donde pasan `pb_text`,
  `pb_w` y `pb_clip`) llama a `pb_tr` (`app/pibot_i18n.c`); en español no hace nada. `pb_clip` traduce una sola vez
  y recorta lo traducido.
- El diccionario es el mismo del prototipo (`i18n/strings.json`): `tools/gen_strings.py` lo convierte en un
  encabezado C al compilar (565 palabras, 80 plantillas, unos 22 KB de constantes). `pb_tr` prueba como el `trTry`
  del prototipo: entero (con «pantalla|texto» primero: Tono es Key en HOME y Tone en FX), plantillas, trozos, número
  al final, prefijos, paréntesis, palabra por palabra. La memoria de trabajo es fija (16 niveles de 96 bytes), sin
  recursión profunda en la pila.
- En inglés cambian también las abreviaturas de sección (V, Pr, Ch, Br) y la "c" de compás en la rueda del LOOP ("b").
- El idioma va en el autoguardado (bit 5 del byte de ajustes; el registro no cambia de versión) y sólo se lee de ahí:
  abrir una canción guardada no cambia el idioma del aparato.
- Prueba nueva: la perilla, el pie de GLO y de la ENV en inglés, plantillas y trozos, el idioma tras volver a
  encender, y la vuelta a español.

## Port 32: la mascota quieta en su esquina, y sus transformaciones de π
Carlo: la mascota siempre en la misma esquina, y que a veces se transforme en algo de π (un círculo, el número 3.14…).
- Ya no camina ni juega con la pelotita: vive arriba a la derecha del encabezado (x 224). Sigue saltando con cada
  acorde, bailando con PLAY y durmiéndose a los 45 s sin tocar nada.
- Cada 6 a 14 s, si nadie tocó nada en 3 s, se transforma; las dos formas se turnan:
  - círculo (3,4 s): las patas se recogen, la barra baja al centro y un círculo de radio 5 se dibuja alrededor; la
    barra es su diámetro y da dos vueltas; después mira a los lados con su diámetro de cara y vuelve a ser π;
  - 3.14159265358979323846: la π se vuelve el número (dígitos de 4 x 7 píxeles, de su color), que corre hacia la
    izquierda a 30 px/s sin pasar por los textos del encabezado; la π entra otra vez por el borde detrás del último
    dígito (unos 4 s).
- Una tecla, una perilla, un acorde o PLAY cortan la transformación (vuelve de un salto).
- La animación avanza por pasos de 40 ms de la mascota, no con el reloj: redibujar sólo la franja de arriba da lo
  mismo que la pantalla entera.
- Pruebas: siempre en x 224; se ven las dos transformaciones; el número nunca encima del texto; las de antes (salta,
  baila, duerme, no está sobre el arte) siguen.

## Metales (v4.62)

- Familia nueva al final de la lista (las canciones guardadas no cambian de sonido): **Metales**, con macros Brillo · Subida · Grano · Golpe.
  - Brillo: dónde queda el filtro. Subida: la nota entra desde abajo, hasta 3 semitonos, en 35–145 ms (el «scoop»). Grano: aspereza de sampler de 8 bits (la amplitud se cuantiza en escalones). Golpe: cuánto se abre el filtro en el ataque antes de cerrarse.
  - Variantes: **Fairlight** (el riff de Running Up That Hill: un cello de la librería del Fairlight CMI, tocado corto, que entra desde abajo y con grano), **Sintética** (metales de sintetizador, abiertos), **Stab** (golpe corto y brillante), **Suave** (cerrado, tipo corno).
  - Síntesis: dos sierras apenas desafinadas y una cuadrada una octava abajo → pasa altos 110 Hz → formante a 750 Hz → pasa bajos con envolvente propia → (grano).
- Para acercarse más al disco: delay 1/16 con pocas repeticiones, reverb placa corta (~1 s), y tocar las notas cortas.
- Para el port: Skiff no trae este sonido tal cual. Lo más cercano es un preset de metales analógico con envolvente de altura (pitch envelope) para la subida y el motor LO-FI o un bitcrusher para el grano. Si no hay forma de cuantizar la amplitud, mejor dejar Fairlight sin grano que gastar CPU.

## Metal FM (v4.63)

- Familia nueva al final (después de Metales): **Metal FM**, macros Brillo · Subida · Vibrato · Ondula. Copia el BRASS de JAZZY (motor FM6, patch de fábrica F4 «BRASS SECT») tocado con la LFO de JAZZY en PITCH +1, FILTER +3, seno, 1,18 Hz, TRIG, fade 10 ms.
  - El patch (tools/gen_fm6_patches.py de JAZZY): algoritmo 5 del DX7 (tres pares moduladora→portadora), todas las razones 1, feedback 5 en el OP6. Portadoras OL 98/92/88, con detune +2 y −2 en la 2ª y la 3ª. Moduladoras OL 80/78/72, que atacan más lento que las portadoras y bajan a L2/L3 (es el «blat» de los metales). Envolvente de altura L1 = 46, que en msfa son −1,5 semitonos y suben a 0 con rate 80.
  - Unidades de JAZZY (voice.c): la altura va en 1/16 de semitono y `lfo·PITCH·3 >> 15`, así que PITCH +1 = ±3/16 semitono ≈ ±19 cents. FILTER +3 = ±3 pasos de corte de 127.
  - Prototipo: Brillo escala el índice de las moduladoras (50 = el patch). Subida es la entrada desde abajo, hasta 3 semitonos (50 = 1,5 st, sube en 45 ms). Vibrato es la LFO de altura, hasta ±75 ct (25 = JAZZY +1). Ondula es la LFO del corte, hasta ±10 st de detune del filtro (28 ≈ JAZZY +3). La LFO arranca en fase 0 con cada nota.
  - Variantes: **Jazzy** (el sonido de referencia), **Seca** (sin LFO), **Brillante**, **Corno**.
  - No copiado: la LFO interna del patch DX (lfs 33, retardo 50, pmd 6, pms 3), un vibrato retardado de pocos cents.
- Para el port: Skiff ya tiene FM6 con el banco del DX7. Sirve el mismo patch (se puede copiar de gen_fm6_patches.py de JAZZY, que es código abierto; conviene revisar su licencia antes de copiar los bytes) más una LFO por voz con disparo por nota hacia la altura y el corte. La LFO por voz es lo que hace falta: la LFO global de πbot va sincronizada al compás y no sirve para esto.

## Firma de arranque (v4.64)

- La pantalla de arranque ahora dice «Modular Formulaic Song Builder» y «by CCMUTE», centrado bajo πbot. Reemplaza a «firmware de acordes · FM-1». «> listo» bajó a y 226. No se traduce: va igual en los dos idiomas.
- Para el port: en la pantalla de arranque del firmware, cambiar el subtítulo por esas dos líneas centradas.
- **GLO › acerca de** (v4.64): es la tercera página de GLO; se llega apretando GLO otra vez después de «interpretación». Muestra:
  - πbot, «Modular Formulaic Song Builder» y «by CCMUTE»
  - Versión · M-VAVE FM-1
  - Base: Skiff (fork)
  - Autor: Carlo Alarcón
  - Código: carloabh/pibot-fm1
  - Gracias: Skiff · JAZZY

  No tiene perillas ni grupos. La versión sale de la constante `PIBOT_VER`, que hay que subir en cada versión. En inglés el título es ABOUT y los rótulos son Version / Based on / Author / Code / Thanks.
- Para el port: agregar `glo:2` a la familia GLO y dibujar la página fija. En el firmware conviene que la versión salga del mismo #define que use el build.

## Sistema de pantallas (v4.65)

Normalización de todas las pantallas. Estas reglas valen para el prototipo y para el firmware; conviene portarlas como funciones comunes y no pantalla por pantalla.

1. **Encabezado:** `FAMILIA · Pn/m · [tag] · página`, con la página en minúsculas. Los nombres de las páginas aparecen al llegar, en todas las familias. GLO dejó de usar secciones plegadas en el cuerpo.
2. **Tag de instrumento (uno solo):** dice a qué se aplica la pantalla, con un color fijo: ACORDES `#2F5F8A`, MELODÍA `#2E7D6B`, LOOP `#7E4A78`, BATERÍA `#8A6420`, TODOS `#55534d`.
   - Va en EDIT P1–P4, ENV, LFO (su destino) y ARP (siempre ACORDES).
   - Reemplaza «sonido de los acordes», «amplitud · melodía» y «instrumento: melodía · SEL cambia».
   - El tag de modo del teclado (MELODÍA en HOME/SEQ) y REC no cambian.
3. **El loop es un instrumento más:**
   - EDIT P3 «loop», igual a la de melodía. Al entrar, el teclado queda en melodía, pero toca con el sonido del loop (`setInstr('mel','loop')`).
   - ENV sigue al instrumento, así que también edita el loop.
   - La LFO tiene el destino «loop» (índice 4, agregado al final). Ojo: «melodía» ya no mueve el loop, y una canción guardada que contaba con eso hay que ajustarla.
   - Los envíos de FX incluyen al loop (punto 5).
   - EDIT ahora tiene 4 páginas: acordes · melodía · loop · batería.
4. **K1 fijo por página:** SELECT cambia solo K2–K4. Cambia en:
   - EDIT: K1 es la 1ª macro también en filtro y drive. Filtro = K2 tipo · K3 corte · K4 reson. Drive pasa a un 3er grupo (K2).
   - LFO: K1 forma en los dos grupos.
   - FX: K1 tipo en los dos grupos.
   - GLO P1: K1 tempo. GLO P2: K1 metrónomo.
5. **Envíos de FX:** en el grupo de envíos, K2 elige el instrumento (acordes · melodía · loop · batería) y K3 fija cuánto manda. Las cuatro barras siempre están a la vista y la elegida va en negrita.
6. **Color por función:**
   - verde `#5DCAA5` = valor
   - blanco `HOTC` = lo que se está moviendo, cuando eso ya es verde (faders, curvas, barras); antes no se distinguía
   - verde de resalte = texto activo
   - morado = fila elegida
   - naranjo = modulación o aviso
   - rojo = REC
7. **Línea de ayuda:** `hint()` va siempre en y=200, gris, 10 px, recortada a 224 px, con el formato «BOTÓN acción · BOTÓN acción». Reemplaza a unas siete variantes. En GLO dice qué hace la fila que estás moviendo.
8. **Pie:**
   - «K#» va a 8 px y el rótulo a 10 px, así caben 7 letras sin encoger. La prueba registra en `FOOTLONG` cualquier rótulo que no quepa; hoy está vacío en es y en.
   - Glosario de cambios: Bloquear→Fijar, Duplicar→Copiar, Pre-ret.→Pre-ret, F. corte→Corte, F. reson.→Reson., Instrum.→Instr., Ch ac./Ch mel→Can. A/Can. M, Nombres→Nombre, Métrica→Compás, Entrada→Cuenta. En inglés, Language pasa a Lang. en el pie.
   - Las perillas sin uso muestran «—». El pie se oculta cuando la página no tiene perillas (GLO › acerca de).
   - «off» pasa a «no» (ENV filtro, LFO).
9. **Variantes editadas:** una marca gris al lado de cada fader indica el valor de fábrica, y un «*» junto al nombre avisa que la variante se editó (también en los avisos). SEL + ALGORITHM la devuelve a fábrica. Es la misma idea del F n / OWN de JAZZY.
10. **Motor a la vista:** junto a la variante aparece con qué se hace el sonido: «muestras · Steinway B», «FM 2 op.», «FM 6 op. · alg. 5» o «síntesis». Sirve para mapear cada familia a un motor de Skiff.
11. **Mayúsculas:** los nombres van con mayúscula inicial (kits: Acústica, Lo-fi, Cuarto…; valor «Estilo»); las páginas y los valores van en minúscula; las secciones en MAYÚSCULAS.
12. **Batería (EDIT P4):** Tono crece desde el centro porque tiene signo. Las marcas grises indican el valor de partida (Caída 100 %, Volumen 80). Se quitaron los rótulos bajo los faders, igual que en las otras páginas de EDIT.
13. **GLO:**
    - Las filas salen de `GLO_ROWS()`, de donde también sale el pie, así que los dos dicen lo mismo.
    - Plural correcto («+1 semitono»).
    - «Entrada» pasa a «Cuenta», «Métrica» a «Compás» e «Idioma» a «Idioma de pantalla».
    - La versión de «acerca de» es `PIBOT_VER = 'v4.65'`.
14. **Ayuda HTML** al día: Metales, Metal FM, EDIT P3 loop, filtro/drive, envíos, LFO loop, GLO P3 y las reglas de K1, tag y línea de ayuda.

Verificado: 177/177 pruebas del núcleo; recorrido de las 27 pantallas con sus grupos, en es y en (sin rótulos encogidos ni texto sin traducir); grabación y prioridad del loop; persistencia del idioma; y una prueba funcional del loop en EDIT (macros, filtro, drive, restaurar a fábrica, envío de FX, destino de LFO y K1 fijo en GLO).

## Port 33: firma de arranque y GLO «acerca de» (v4.64); GLO de una sola tabla (v4.65)
- Arranque: bajo el πbot grande, «Modular Formulaic Song Builder» y «by CCMUTE»; «> listo» baja a y 226.
- GLO tiene tres páginas: canción (tempo, transponer, al terminar, cuenta, nombres, compás), interpretación
  (metrónomo, escala fija, octava de la melodía, arte al tocar, idioma de pantalla) y acerca de (πbot en grande,
  créditos y la versión del firmware, que sale de `pibot/VERSION`).
- Las filas, el pie y la línea de ayuda salen de la misma tabla (`pb_glo_rows`), como `GLO_ROWS()` del prototipo.
- Falta a propósito: las filas de canal MIDI del prototipo; el firmware no las tiene todavía.

## Port 34: sistema de pantallas (v4.65)
Las 14 reglas de v4.65, con estas decisiones propias del firmware:
- EDIT tiene 5 páginas: acordes · melodía · loop · batería · bajo (Carlo eligió el bajo al final). El color del tag
  BAJO (`#4F6B2C`) lo elegí yo; el prototipo no tiene bajo.
- EDIT P3 (loop) toca la melodía con el sonido de la pista del loop; al salir de EDIT, PAR y ARP se vuelve a la
  melodía normal.
- El nombre del motor que se muestra es el del motor de Skiff (ANALOG, FM6, SAMPLE…).
- Pendiente: el sonido del loop (macros, envío de FX y ENV) todavía no se guarda en la flash; vuelve al de fábrica al
  reiniciar.
- Después del commit del Port 34 se agregó:
  - en el pie, la flecha «←» ahora se dibuja (la fuente no la tenía y salía «?»);
  - el blanco de lo que se mueve (`PB_HOTC`) también en la curva del filtro;
  - los nombres de las páginas parpadean al entrar a cualquier familia;
  - Tono (batería) crece desde el centro, y Caída y Volumen marcan el valor de partida de Skiff;
  - el traductor ahora maneja la regla del «*» de variante editada y los textos en minúscula («copiar» igual que
    «Copiar»), y tiene 16 palabras nuevas (rótulos de macros, modos de delay y reverb, BAJO).
- Prueba nueva: en inglés recorre todas las pantallas, páginas, grupos y perillas, y el simulador anota cada texto
  que el traductor no supo traducir (solo en el simulador; el aparato no carga esa lista). Se ignoran los datos
  (acordes, grados, números con unidad, nombres de sonidos de Skiff). Hoy no falta ninguno.
- Verificado: pruebas del simulador «todo ok» y 177/177 del núcleo. No verificado: cómo se ve y suena en el FM-1.

## Port 35: el sonido del loop se guarda; las macros ya no vuelven a 0 al encender
- El registro de la canción pasa a la versión 6: guarda también los parámetros de la pista del loop (sus macros de
  EDIT P3, su envío de FX y su ENV). Las canciones guardadas antes (versión 5) se leen igual; su loop suena con el de
  fábrica de su variante.
- Error encontrado con la prueba nueva: al encender, cada parámetro guardado se acotaba con la tabla general de
  Skiff (`TP`, params.c), donde las macros del motor (P_E0..P_E7) no tienen rango (0..0). Algunas macros de la
  melodía y del loop volvían a 0 o a otro valor. Ahora esas, las del INSERT y la ENV sincronizada se acotan con el
  rango que da el motor (`track_desc`), después de poner el motor y el resto.
- Prueba: se editan las macros del loop y de los acordes, se apaga y se prende, y las cuatro pistas (acordes,
  melodía, batería, loop) quedan iguales en todos sus parámetros. Sin el arreglo, la prueba falla.
- Verificado en el simulador; las 177 del núcleo no cambian. Falta verlo en el FM-1.

## Port 36: Metales (v4.62) y Metal FM (v4.63)
Dos familias nuevas al final de la lista, para que las canciones guardadas no cambien de sonido. Se hacen con
parámetros de Skiff, sin DSP nuevo (`pb_xsnd_set`).
- **Licencia:** el patch del BRASS de JAZZY («BRASS SECT», F4) ya viene en Skiff (`tools/gen_fm6_patches.py`, patches
  propios de Felucca, GPL-3.0-only, la misma licencia de este fork). Se usa el preset FM BRASS de Skiff; no se copió
  nada de JAZZY.
- **Subida** (las dos): la nota entra desde abajo. Usa la matriz de Skiff, ENV 2 → PITCH con cantidad negativa (16 =
  3 semitonos). ENV 2 sube de golpe y baja a 0 en su caída (Metal FM: 45 ms). ENV 2 es también la envolvente del
  filtro de πbot (Golpe, ENV P2), así que comparten sus tiempos.
- **Metales** (sobre SYNTH BRASS de ANALOG):
  - Macros: Brillo = corte · Subida · Grano = DIST con tipo CRUSH (baja la resolución, como un sampler de 8 bits) ·
    Golpe = cuánto abre ENV 2 el filtro.
  - Fairlight y Suave usan la onda SUB (sierra y una cuadrada una octava abajo); Sintética y Stab usan dos sierras
    desafinadas.
  - Falta a propósito: el pasa altos de 110 Hz y el formante de 750 Hz del prototipo. El INSERT de la pista ya es el
    filtro de EDIT.
- **Metal FM** (sobre FM BRASS de FM6):
  - Brillo = MOD LVL (0 = el patch).
  - Vibrato y Ondula usan la LFO de la pista: seno a 1,18 Hz, vuelve a su fase con cada frase (TRIG NOTE), entra en
    10 ms.
  - Vibrato = su altura (8 = ±19 cents, como JAZZY +1). Ondula = su corte, que en FM6 mueve el brillo (3 = el FILTER
    +3 de JAZZY).
  - La LFO de Skiff es de la pista, no de cada voz: en acordes, se reinicia cuando empieza una frase, no con cada nota.
- **Valores de fábrica:** son los de las macros del prototipo, pasados a los rangos de Skiff. SEL + ALGORITHM
  también devuelve estas macros propias.
- **Volumen:** medido en el simulador contra las otras familias. Stab se mide en su ataque, como Pluck.
- **Pruebas nuevas:** PRESETS llega a las dos familias; sus macros y valores; las dos suenan; K2 cambia la subida y
  SEL + ALGORITHM la devuelve; Stab y Seca muestran sus diferencias.
- **No verificado:** cómo suenan y cuánta CPU usan en el FM-1. El CRUSH y la LFO ya existen en Skiff, pero Metal FM
  usa FM6, que es el motor más pesado.

## Port 37: comienzo limpio y GLO «primeros pasos» (decidido con Carlo)
Carlo: la canción precargada («Demo pivote») confunde al empezar. Se acordó tener un comienzo limpio y una página de
ayuda en GLO con los pasos para empezar, y nada más.
- **Comienzo limpio:** al encender sin nada guardado, πbot abre la canción «Nueva». Tiene una sección vacía (Verso)
  en C mayor, a 90 BPM, sin batería. El teclado toca desde el primer momento. La demo y las otras canciones de
  fábrica siguen en SAVE › canciones. Si hay un autoguardado, se abre eso, como antes.
- **Núcleo:** función nueva `pv_song_clean`, con 4 pruebas (ahora son 181).
- **GLO P3 «primeros pasos»:** ocho pasos numerados, sin perillas. «Acerca de» pasa a P4.
  1. Blanca: un acorde de la tonalidad
  2. Blanca + negra: 7, 9, sus4, inversión…
  3. SEQ, REC: escribe tus acordes
  4. PLAY: escucha la canción
  5. HOME, en +: OCT+ agrega una sección
  6. HOME K3: la tonalidad de la sección
  7. SAVE P2 plantillas · P3 generador
  8. EDIT el sonido · FX los efectos
- Los textos están en inglés en `build_strings.py`. La fuente no tiene « », así que el paso 5 va sin comillas.
- **Pruebas:** el arranque limpio (una sección vacía, sin batería; la primera blanca toca C), las 4 páginas de GLO y
  el recorrido en inglés. Las pruebas que suponían la demo al encender ahora la cargan desde SAVE.
- **Pendiente en el prototipo:** el prototipo todavía abre «Demo pivote» y no tiene la página de pasos. Hay que
  llevarle `pv_song_clean` y GLO P3 la próxima vez que se compile.

## Port 38: el loop y la melodía comparten instrumento (decidido con Carlo)
Carlo: grababa el loop oyendo la flauta de la melodía, y al reproducirlo sonaba la caja de música del loop. πbot es
para registrar ideas (melodías sobre acordes), no para tocar en vivo, así que lo que se graba tiene que ser lo que
suena después. Se acordó un solo instrumento para los dos.
- **Un instrumento:** el loop suena siempre con el instrumento de la melodía. Su pista (la 5) es una copia de la de la
  melodía (la 2): el motor, el preset y todos sus parámetros (macros, ENV, filtro, envíos, la LFO de πbot). Sigue en su
  propia pista para que lo que se toca en vivo no le quite voces. Se copia cada cuadro, sólo si algo cambió
  (`pl_snd_apply`).
- **El teclado:** fuera del modo acorde toca siempre la melodía, en todas las pantallas.
- **Dónde se cambia:** EDIT melodía, o PRESETS/ALGORITHM en LOOP. Es el mismo ajuste, y el aviso dice
  «melodía y loop: …».
- **EDIT:** queda en 4 páginas: acordes › melodía › batería › bajo. Ya no hay página «loop».
- **FX:** los envíos son 3 (acordes, melodía, batería). El loop usa los de la melodía.
- **LFO:** los destinos son acordes, melodía, batería y todos. «Melodía» mueve también el loop. Una LFO guardada con
  destino «loop» pasa a «melodía».
- **El volumen del loop** (LOOP K3) sigue aparte, para dejarlo más bajo que lo que se toca encima.
- **Canciones guardadas:** el formato no cambia. El sonido del loop que tenían guardado (registro v6, `tl`; `pl.snd` en
  el bloque del loop) ya no se lee: suenan con el de la melodía.
- **Pruebas:** el loop copia la pista de la melodía (al encender, al editar una macro, con SEL + ALGORITHM, al moverle un
  envío y después de encender otra vez), el teclado en EDIT melodía suena en la pista 2, PRESETS en LOOP cambia los
  dos, EDIT P3 batería y P4 bajo, y los 3 envíos de FX.
- **Pendiente en el prototipo:** el prototipo todavía tiene un sonido de loop aparte (Celesta) y la página EDIT loop.

## Port 39: el arte entra y sale con un fundido, y no tapa la grabación del loop (decidido con Carlo)
Carlo: el arte le da identidad a πbot y se queda como está, pero el cambio a pantalla completa era brusco. Además,
grabando el loop el arte tapaba la rueda, que es lo que hay que mirar ahí.
- **Fundido:** al tocar, la pantalla se apaga hacia el fondo en 120 ms y después el arte se enciende en otros 120 ms.
  Al soltar, al revés. Si se vuelve a tocar a mitad de camino, el fundido da la vuelta desde donde está, sin saltos. Un
  toque corto (menos de 120 ms) sólo baja un poco la pantalla, sin mostrar el arte.
- **Por qué pasa por el fondo:** πbot dibuja la pantalla en dos franjas de 120 px, sin guardarla. Mezclar la pantalla y
  el arte pediría dibujar las dos en cada cuadro. Bajar el brillo de una franja ya dibujada es barato
  (`pb_fade_band`), y sólo se hace durante el fundido.
- **Grabando el loop:** en «en vivo», el arte ya no sale con REC de LOOP, como ya no salía en SEQ ni con REC de canción.
- **Pruebas:** los pasos del fundido al tocar y al soltar, el toque corto, y que grabando el loop no sale el arte.
- **A medir en el FM-1:** cada paso del fundido avanza como mucho 40 ms. Si en el aparato un cuadro entero tarda más,
  el fundido dura un poco más que 240 ms, pero sigue viéndose por pasos.
- **Pendiente en el prototipo:** el prototipo todavía cambia de golpe y muestra el arte grabando el loop.

## Port 40: N.C., acordes que callan, y la sección N.C. (decidido con Carlo)
Carlo: no había forma de escribir silencios en los acordes: cortes (*break*), una melodía que entra antes que la
armonía, un final seco. Se acordó que cada acorde tenga un estado y que haya una sección en silencio. El nombre es
N.C. (*no chord*), como en las partituras.
- **Tres estados por acorde** (SEQ, grupo 2, K3 «Suena»): **sí** (como siempre), **bajo** (la armonía calla y queda el
  bajo: la nota grave que tendría el acorde, su fundamental o la de su inversión) y **N.C.** (no suena nada). La
  batería no depende de esto. El grado (K2), el largo y la inversión se siguen editando igual.
- **En pantalla:** la celda de SEQ dice «N.C.» en gris; si deja el bajo, abajo va su grado («ii ×1»). Lo elegido dice
  «N.C. · bajo D». La rueda del LOOP y la modulación de HOME dicen «N.C.».
- **La sección N.C.:** en el «+» de HOME, la última opción es «nueva: N.C.». Crea una sección «N.C.» (un compás en
  silencio) y la agrega como parte con una vuelta, sin batería y con la tonalidad de la parte anterior, para que el
  teclado y el loop sigan en tono. El largo se da con K4 Vueltas. Una segunda se llama «N.C. 2». Tiene rol puente,
  pero no cuenta al numerar los puentes.
- **Núcleo:** el estado va en los bits 4-5 de `deg` (el grado usa 0..6), así que las canciones guardadas y sus loops
  no cambian de formato: todos sus acordes quedan en «sí». `pv_chord_nc`, `pv_chord_set_nc`, `pv_prog_add_nc`,
  `pv_prog_is_nc`; el grado se lee con `pv_chord_deg`. `pv_voice` da 0 notas (N.C.) o sólo el bajo, sin tocar la
  conducción de voces: el acorde siguiente se enlaza con el último que sonó.
- **Modulación:** si una parte termina en N.C. (o sólo bajo) o la siguiente empieza así, el cambio de tonalidad es
  directo (`pv_mod_spec`).
- **ARP:** en «sólo bajo» el bajo suena aunque el ARP tenga el bajo apagado.
- **El generador y las plantillas** nunca crean N.C. **REC en SEQ** no tiene gesto para N.C.: se escribe un acorde y se
  cambia con K3.
- **Pruebas:** 16 del núcleo (ahora son 197) y 14 en el simulador: los tres estados en SEQ, que N.C. no suene, que
  «sólo bajo» deje sólo el bajo, la sección N.C. desde HOME.
- **Pendiente en el prototipo:** el prototipo todavía no tiene N.C.

## Port 41: la mezcla, en EDIT P5 (decidido con Carlo)
Carlo: el volumen de cada parte estaba repartido (la batería en EDIT P3, el loop en LOOP K3, los acordes y la melodía en
ningún lado) y era difícil de controlar. Se acordó una mezcla en EDIT, sin paneo.
- **EDIT P5 «mezcla»** (tag TODOS), la última página, para que EDIT siga abriendo en el instrumento que se toca. Cinco
  barras a la vez. K1–K4: acordes, bajo, batería, loop (lo que suena solo); SELECT: K1 melodía (lo que se toca). La del
  otro grupo se ve apagada. El teclado no cambia de modo en esta página. PRESETS y ALGORITHM no hacen nada.
- **Los valores** son dB respecto del balance de fábrica (0 dB, la marca gris). De a 1 dB; con SEL, de a 0,5 dB.
  Van de −24 dB a +6 dB; un paso más abajo, «apagado» (LEVEL 0). Arriba no pasa de lo que LEVEL de Skiff alcanza.
- **Cambiar de sonido conserva la mezcla:** el preset nuevo trae su volumen de fábrica (`PB_LV_*` + el del preset) y se
  le suma el de la mezcla.
- **El bajo «con los acordes»:** su barra lleva candado y dice «acordes»; suena con el volumen de los acordes. Su valor
  queda guardado para cuando vuelva a tener sonido propio.
- **Los atajos son el mismo valor:** EDIT P3 K4 «Volumen» de la batería y LOOP K3 «Volumen» mueven la barra de la mezcla
  y ahora se leen en dB.
- **El loop:** su volumen pasa de la fuerza de las notas (`pl.vol`, 0..100 %) a la pista (`pl.mx`): el de fábrica de la
  melodía más el suyo, aparte del de la melodía. Las notas suenan con la fuerza con que se grabaron. Los loops guardados
  antes se convierten (el 80 % de fábrica queda en −2 dB; 0 %, apagado). El bloque del loop pasa a la versión 2.
- **Guardado:** acordes, melodía y batería ya guardaban su LEVEL. La canción pasa a la versión 7 por el bajo
  (`mxb`); las de antes abren con todo a 0 dB.
- **Pruebas:** 20 en el simulador (las barras, el paso fino, apagado y vuelta, el tope, el preset que conserva la mezcla,
  los atajos de la batería, el bajo con los acordes, y que todo vuelva al encender otra vez). Las pruebas del loop que
  comparaban su pista con la de la melodía ya no comparan el volumen.
- **Sin verificar en el aparato:** la conversión del volumen viejo del loop supone que la fuerza escala la amplitud en
  forma lineal; el oído lo dirá en el FM-1.
- **Pendiente en el prototipo:** el prototipo todavía no tiene la mezcla.

## Port 42: sin la portada de Skiff al encender (pedido por Carlo)
- Al encender, Skiff mostraba su portada («Skiff», su versión, «on Felucca», sus autores) unos 0,43 s antes del logo de
  πbot. Con πbot (`PIBOT`), `draw_splash` (ui_draw.c, marcado «(πbot)») deja la pantalla en negro ese rato: el
  arranque, la espera y el teclado callado siguen igual; después viene el logo de πbot como antes.
- Los créditos a Skiff siguen en GLO «acerca de» (Base: Skiff) y en el pie de la página del simulador.
- **Prueba:** en el simulador, la pantalla al encender es lisa (con la portada de antes, la prueba falla).

## Port 43: sin canciones de fábrica; «nueva» en SAVE (pedido por Carlo)
- Carlo quiere empezar siempre en blanco, sin demos. SAVE › canciones queda en tres filas: «guardar la canción actual»,
  «nueva: en blanco» y «la guardada». Las cinco de fábrica (Demo pivote, Right Place, Daylight, Beauty, Eple) ya no
  están en la lista.
- **«nueva» + OCT+** deja la canción como al encender sin nada guardado (`pv_song_clean`): una sección vacía (Verso)
  en C mayor, a 90 BPM, en 4/4, sin batería. Aviso: «canción: Nueva». Igual que al cargar cualquier canción: se
  detiene lo que suena, el LOOP queda vacío y lo de antes no se deshace (lo que no se guardó, se pierde). Los sonidos
  no cambian.
- Las canciones de fábrica siguen en el núcleo (`pv_factory_load`): las usan las 197 pruebas del núcleo, las del
  simulador (`web_pb_factory`) y el prototipo. El núcleo no se tocó.
- Texto nuevo: «en blanco» → «blank» (`build_strings.py`).
- **Pruebas (simulador):** la lista tiene 3 filas; OCT+ en «nueva» deja una canción «Nueva» con una parte y sin
  batería; la prueba del LOOP que cargaba la canción de fábrica 2 ahora usa «nueva» (el loop queda vacío igual).
- **Pendiente en el prototipo:** su SAVE todavía lista las de fábrica (como el comienzo limpio del Port 37).
- Versión 0.43.

## Port 44: lo que hace OCT+, dicho en pantalla (pedido por Carlo)
Carlo: debe quedar claro cuándo una acción necesita un botón. Se revisaron todas las pantallas con acciones que se
ejecutan con OCT+; SEQ, plantillas, generador y LOOP ya lo decían. Se arreglaron cuatro (sólo textos: ningún botón
cambia lo que hace):
- **HOME, fila «+»:** a la derecha, «OCT+ agrega» (antes, sólo «OCT+»). Si el nombre de lo que se agrega es largo,
  se recorta con «…» para que no se encimen.
- **HOME, borrar una parte:** la línea de abajo (donde va el total) dice en rosa «OCT+ borra la parte · OCT− no».
  En la fila no cabe junto a «¿borrar esta parte?».
- **HOME P3, batería:** «OCT+ copia a todas» aparecía sólo sin batería; con batería, abajo va el ritmo y no se veía.
  Ahora, con batería, va arriba en el encabezado, en gris.
- **SAVE › canciones:** en vez de «OCT+ ejecuta», lo que hace en la fila elegida: «OCT+ guarda», «OCT+ empieza en
  blanco», «OCT+ la abre» (cada uno con «· OCT− vuelve»).
- Textos en inglés en `build_strings.py` (OCT+ adds, OCT+ deletes the part · OCT− no, OCT+ copies to all, OCT+
  saves / starts blank / opens it · OCT− back).
- **Simulador:** `web_pb_seen` y `web_pb_seen_redraw` (sólo en el simulador) devuelven los textos que dibujó la
  pantalla, para que las pruebas comprueben lo que se lee. Pruebas: cada uno de los cuatro textos aparece donde va, y
  su traducción al inglés.
- Versión 0.44.

## Port 45: REC FIJO en SEQ (decidido con Carlo)
Carlo quiere probar acordes en un mismo lugar de la sección sin que el cursor avance. Se eligió que REC cambie de
modo con cada toque (de tres opciones: REC cambia de modo, según dónde esté el cursor, o un ajuste en GLO).
- **REC en SEQ:** apagado → **REC** (como antes: la blanca escribe y pasa al siguiente) → **REC FIJO** → apagado.
- **REC FIJO:** la blanca reemplaza el acorde elegido (conserva su duración) y el cursor se queda ahí; la siguiente
  blanca lo vuelve a reemplazar. En «+» agrega el acorde y queda elegido el nuevo. Las negras lo reescriben igual que
  en REC.
- **Se ve:** el encabezado dice «REC FIJO» (en rojo, como REC); sobre un acorde, la línea roja dice «blanca:
  reemplaza, se queda» (en REC, «blanca: reemplaza y avanza»; antes «blanca: lo reemplaza»).
- REC desde otra pantalla abre SEQ en REC, como antes. En LOOP, REC no cambia.
- Inglés: REC HOLD, «white key: replaces, stays», «white key: replaces, moves on».
- **Pruebas (simulador):** REC dos veces = REC FIJO en el encabezado; la blanca reemplaza sin mover el cursor, dos
  veces seguidas; con negra; en «+» agrega y se queda en el nuevo; tres toques apagan.
- **Pendiente en el prototipo:** REC FIJO.
- Versión 0.45.

## Hito 5, paso 1: el firmware de πbot se arma (pedido por Carlo)
Hasta aquí πbot corría sólo en el simulador: el firmware que armaba GitHub (`felucca.fwsc`, artefacto `firmware-fm1`)
era Skiff sin πbot. Ahora:
- `PIBOT=1 ./build.sh` arma el firmware de πbot: `build/pibot.fwsc` (identidad de desarrollo FM-1_700).
  `tools/build.py` (marcado «(πbot)») le pasa `-DPIBOT=1`, genera la fuente con acentos y los textos en inglés en
  `build/pibot-gen`, y compila el núcleo (`pibot/core`) aparte para enlazarlo, como el simulador.
- `firmware/src/felucca.c` incluye πbot donde lo incluye el simulador (`web/emu/felucca_web.c`): sus teclas y su
  canción después de `seq.c`, su pantalla después de `ui_layer.c` (reemplaza a `ui_input` y `ui_draw`), su guardado
  después de `bank.c`. `main.c` llama a `pibot_boot` y `pibot_store_boot` al encender, como el simulador.
- `pibot/app/pibot_libc.c`: las funciones de texto que πbot usa y el firmware de Skiff no trae (strlen, strcpy, strcat,
  strncpy, strncat, strcmp, strncmp, memmove). `host_tracks_init` y `host_drums`, que en el simulador vienen de
  `tests/hostsim.c`, tienen su versión del aparato en `pibot_ui.c` (sin tocar el MASTER: lo pone la perilla).
- GitHub: el artefacto de Skiff pasa a llamarse `firmware-skiff`; el de πbot, `firmware-pibot` (con el registro de la
  compilación). Si el de πbot falla, el simulador se publica igual.
- **Comprobado en el PC:** el firmware con πbot compila en C (zig, sin ensamblar: el ensamblador del chip sólo está en
  GitHub); el simulador pasa todas sus pruebas.
- **Por ver en GitHub:** si enlaza, si cabe (la app tiene 0x8DFBC = 581 564 bytes; Skiff ya recortó para caber) y
  cuánta RAM usa. πbot usa punto flotante en sus dibujos (ENV, LFO, FX, visuales) y Skiff no lo usa en ninguna parte:
  si el chip o el enlazador no lo admiten, hay que pasar esos dibujos a enteros.

## Hito 5, paso 2: que quepa en la RAM (arreglo técnico)
GitHub compiló todo, pero no enlazó: la RAM (92 KB para `.data` + `.bss`) se pasaba por 43 456 bytes, y faltaba
`__udivdi3` (la división de 64 bits, que el compilador pide y la biblioteca de Skiff no trae). El punto flotante no dio
error.
- πbot sumaba 46 KB de variables, todas en cero al encender. Las grandes (deshacer, la pre-escucha y el sostén de la
  melodía, el loop, el guardado, el arte, las traducciones, la mezcla, `pb` y `pa`) van ahora al pool (`.pool` de
  `app.ld`: memoria que `main.c` pone en cero al encender, como la RAM normal), con `PB_POOL` (`pibot_app.c`).
  Medido en el PC: 45 102 bytes menos de RAM; quedan ~1,6 KB libres.
- Para hacerles sitio en el pool: el búfer del SLICER de Skiff (`sl_buf`, 48 KB), que también usan los efectos de
  búfer de su capa FX (REPEAT, REVERSE, TAPE, FREEZE, OCT UP/DN…), baja a 3 KB con `PIBOT` (`slicer.c`, `perform.c`,
  marcados «(πbot)»). πbot no usa ni el SLICER ni esos efectos (de la capa FX sólo el filtro DJ y los silencios); sus
  lecturas siguen dentro del búfer (OCT UP/DN tenía su propia máscara: también baja). El pool queda con ~12 KB libres
  (`build.py` pide al menos 8 KB).
- `pibot_libc.c`: la división y el resto de 64 bits (con y sin signo), probados contra los del PC en 2 millones de
  casos al azar, en 64 y en 32 bits.
- **Comprobado en el PC:** compila; el simulador pasa todas sus pruebas. **Por ver en GitHub:** si ahora enlaza, y
  cuánta flash usa.

## Hito 5, paso 3: los números con decimales (arreglo técnico)
Con el paso 2 la RAM ya alcanzó (GitHub no dio error de memoria), pero el enlace falló en `__ltsf2`: una de las
funciones con que el chip hace float por software. Skiff no usa float en ninguna parte y no las enlaza; πbot sí, sólo
en sus dibujos (las curvas de ENV, LFO y FX, y las visuales), nunca en el sonido, y sin biblioteca matemática (seno,
raíz y 2^x son propios).
- El toolchain de JieLi trae esas funciones (`pi32v2/lib/libcompiler-rt.a`, visto en su paquete). `tools/build.py`
  (marcado «(πbot)») la enlaza sólo con `PIBOT`: el firmware de Skiff queda igual. Los dibujos no cambian.
- **Por ver en GitHub:** si enlaza (se usa la variante por defecto de la biblioteca, la que va con `-target pi32v2`
  sin más, como compila Skiff), cuánta flash usa. **Por ver en el FM-1:** si las visuales más cargadas (el toro)
  van fluidas con float por software; si no, se pasan a enteros.
- **Resultado en GitHub (commit 16b74b4):** el firmware de πbot se arma entero y pasa todos los controles de Skiff.
  `pibot.fwsc` (610 429 bytes, identidad FM-1_700). App 571 372 de 581 564 bytes de flash (quedan ~10 KB); RAM
  92 560 de 94 208 (quedan ~1,6 KB); pool 348 380 de 360 448 (quedan ~12 KB); código en RAM 29 704 de 32 512. Los
  márgenes son chicos: lo que se agregue a πbot puede pedir hacer sitio otra vez.

## Hito 5, paso 4: sin visuales al tocar (decidido por Carlo) · versión 0.46
Medido en el firmware que se armó: las visuales al tocar (16 escenas de caracteres) ocupaban ~11 KB de flash (medido
compilando para RISC-V: el chip es otro, la cifra es aproximada), 5,5 KB de RAM (dos tablas de trabajo, la del toro
3D la más grande) y 2,4 KB del pool, y se dibujaban unas 12 veces por segundo con float por software mientras se toca.
Con la RAM a 1,6 KB de llenarse y πbot para capturar ideas, Carlo decidió sacarlas por completo.
- `pibot_ui.c`: fuera el bloque del arte (escenas, lámina, fundido de Port 39) y la fila «Arte al tocar» de GLO P2
  (K3 del grupo 2 queda vacío; el idioma sigue en K4). Quedan `pb_fsqrt` y `pb_fexp2`, que usan los dibujos de ENV,
  LFO y FX: la biblioteca de float (paso 3) sigue haciendo falta.
- `pibot_app.c`: las teclas ya no avisan al arte; fuera `pb.art` y `pb.lastname` (el nombre del acorde que sólo el arte
  mostraba). `pibot_store.c`: los bits del arte en el guardado quedan en 0 y se ignoran (lo guardado antes se lee bien).
- Simulador: fuera `web_pb_art`. Pruebas: las del arte y del fundido salen; entran «al tocar, la pantalla no se tapa»
  y «al tocar, la mascota sigue a la vista». La de GLO P2 gira K2 en vez de K3.
- Docs: `COMO_FUNCIONA.md` (la mascota) y `PLAN.md` (la pregunta abierta del arte, cerrada).
- Los textos del arte siguen en `i18n/strings.json` porque el prototipo los usa.
- **Pendiente en el prototipo** (`pibot.html`), junto con el arranque en blanco, «nueva» y REC FIJO: sacar el arte.
- **Comprobado en el PC:** el firmware compila; el simulador pasa todas sus pruebas. **Por ver en GitHub:** la
  flash y la RAM que quedan libres.
- **Resultado en GitHub (commit ba83e33):** app 556 700 de 581 564 bytes (quedan ~24 KB; antes ~10 KB), RAM 87 088 de
  94 208 (quedan ~7 KB; antes ~1,6 KB), pool 345 960 de 360 448 (quedan ~14 KB). Sacar el arte liberó 14,7 KB de flash.

## Hito 5, paso 5: la pantalla roja al apretar LFO (arreglo técnico) · versión 0.47
Primera prueba en el FM-1 de Carlo (FM-1 con chip nuevo; de JAZZY a V15 oficial, Skiff 2.7.2 y luego πbot 0.46 con el
instalador de Skiff servido en localhost): πbot arranca, suena y ENV y FX abren bien, pero apretar LFO daba siempre
«SKIFF CRASH» (sonara o no). Los números: vec 00000001, pc 02033090 (dentro de `fm1_main`, donde quedó la UI de πbot),
emu 0, dbg 00000010 (bit 4: lectura AXI inválida, `fm1_guard.h`), rets 0201E87A (`pb_grp`+0x16): una lectura de una
dirección que no existe, justo después de `pb_grp`.
- La causa: `PB_PP_LFO` decía 2 grupos de 4 perillas, pero sólo inicializaba la primera casilla; las otras 7 tenían el
  rótulo en 0 (puntero nulo). `pb_signature` recorre las casillas de la página en cada cuadro y leía `l[0]` de esas:
  en el FM-1 leer la dirección 0 es un error de bus; en el simulador (WebAssembly) la dirección 0 existe y vale 0, por
  eso ninguna prueba lo vio.
- El arreglo: las ocho casillas de cada LFO con rótulo "" (`PB_PS_ROW`), y toda lectura de un rótulo de casilla pasa
  por `pb_ps_on` (nulo o "" = sin perilla).
- Prueba nueva: `web_pb_pp_nulls` cuenta las casillas sin rótulo de FX, ENV y LFO; con el código de antes daba 14 y
  fallaba, ahora 0.
- No era la biblioteca de float (compiler-rt): ENV y FX la usan y funcionan en el aparato.
- **Por ver en el FM-1:** que LFO abra y module. El riesgo que queda: otro puntero nulo leído en un lugar que las
  pruebas no recorren (en el simulador no falla).

## 0.48: el acorde que suena, en el encabezado (decidido con Carlo)
Al sacar las visuales (0.46) el nombre del acorde dejó de verse en todas partes: sólo el arte lo mostraba. Carlo eligió
mostrarlo en el encabezado de todas las pantallas (entre tres opciones: el encabezado, grande en HOME, o las dos).
- `pibot_ui.c` `pb_now_chord`: el de la blanca apretada (la última; con sus negras), si no el de la canción que suena
  («N.C.» si calla), si no el del generador. Nada sonando: no se muestra.
- `pb_head` lo dibuja en verde (letra grande), a la derecha, antes de lo de la derecha (BPM, vuelta…). El contexto
  (nombre de la canción, de la sección) se acorta para dejarle sitio; si ni así cabe, lo de la derecha se oculta. La
  mascota pasa por detrás. `pb_signature` lo incluye: la pantalla se redibuja cuando cambia.
- Simulador: `web_pb_now_chord`. Pruebas: con la 5ª blanca dice G; sonando la canción, su acorde (G7); sin nada
  sonando, vacío.
- **Pendiente en el prototipo.**
- Versión 0.48.

## 0.49: el compás es de cada sección (pedido por Carlo)
Carlo quiere que 4/4, 3/4 o 6/8 sea una propiedad de la sección, no de la canción. En el mismo cambio del formato se
deja lugar para las maneras de tocar por sección y por acorde (la idea aprobada: ARP A..L), que se usan en 0.50.
- Núcleo: `pv_prog` suma `meter` (su compás) y `arp` (su manera, 0..11); `pv_chord` suma `arp` (0: la de su sección,
  1..12: A..L). `pv_song.meter` pasa a ser el compás que toman las secciones nuevas (`pv_prog_add`); copiar una sección
  copia el suyo. El reproductor mide cada acorde, cada vuelta y la batería con el compás de la sección que suena
  (`pv_pmeter`). `pv_song_set_meter` pone uno en todas. Pruebas del núcleo: 200 (3 nuevas: una sección en 3/4 seguida
  de una en 4/4; sección nueva; copia).
- Se edita en **SEQ, la sección, K4 «Compás»** (con el aviso de las baterías que no existen en ese compás). Sale de
  GLO (P1, grupo 2, K3 queda vacío). El último compás elegido es el de las secciones nuevas. La sección dice abajo
  «3/4 · base … por acorde»; si alguna batería calla, lo dice en naranja.
- El metrónomo cuenta desde el comienzo de la vuelta de la sección que suena: al pasar a otro compás, empieza de
  nuevo. La cuenta de entrada, la audición de la batería, el LOOP, la LFO y la vista del ARP usan el compás de lo que
  suena, o de la sección abierta en SEQ, o de la sección de la parte elegida (`pb_meter`). El total de HOME suma los
  compases de cada parte en el suyo. El generador suena en el compás de la parte elegida y su sección nueva lo guarda.
- Guardado, versión 8: la canción más grande (1546 → 1762 bytes) y las 12 maneras del ARP con su ritmo. Las versiones
  1 a 7 se pasan al leer (`pb_store_old`): cada sección con el compás que tenía la canción, todo en la manera A, el
  ARP guardado en las 12. El LOOP se ata con la firma de la canción como estaba guardada, así no se pierde.
- Simulador: `web_pb_prog_meter`, `web_pb_llen`, `web_pb_store_v7_test`. Pruebas: K4 en la sección la pasa a 3/4 y las
  otras siguen en 4/4; PLAY mide la vuelta en compases de 12 semicorcheas; GLO ya no cambia el compás; un registro de
  la versión 7 se lee entero.
- Memoria (estimada, sin armar el firmware): ~2,7 KB más de pool (la canción está en `pb`, el registro, 8 pasos de
  deshacer y su copia) y ~330 bytes más de RAM (las 12 maneras). Había ~14 KB de pool y ~7 KB de RAM libres.
- **Pendiente en el prototipo.**
- Versión 0.49.

## 0.50: 12 maneras de tocar, por sección y por acorde (decidido con Carlo)
La idea aprobada el 2026-12-14, con las decisiones de Carlo: 12 maneras (A..L), todas iguales al empezar (bloque), y él
las arma. Cada una es un ARP completo (modo, repite o paso, rango, largo y el detalle de su modo).
- **ARP** es una grilla de las 12: una fila por letra con modo, repite/paso, rango y largo (7 a la vista, con barra).
  La letra va en verde si alguna sección o acorde la usa. ▶ marca la que suena. Abajo, el compás de la elegida y quién
  la usa («Verso, Coro · 2 acordes», o «sin usar»). **K1 elige la manera** (antes era el modo); K2 modo, K3 repite/paso,
  K4 rango; grupo 2: K2 largo. P2 detalle: la letra grande y el compás; K2..K4 el detalle del modo, grupo 2 K2 humano.
- **SEQ:** la sección, grupo 2, K3 «Toque»: su manera (A..L). Un acorde, grupo 2, K4 «Toque»: «secc. X» (sigue a la
  sección) o su propia manera; el bloque del acorde muestra esa letra arriba a la derecha.
- **Qué manera suena:** con la canción, la del acorde o la de su sección (los acordes de una modulación, la de la
  sección). Con la canción detenida (teclado y generador): en ARP, la que se edita (así se escucha lo que se arma); en
  SEQ, la del acorde elegido o la de la sección; si no, la de la sección de la parte elegida.
- REC escribe los acordes nuevos siguiendo a la sección (0); REC FIJO conserva la manera del acorde que reemplaza.
- `pibot_app.c`: `pb_arps[12]`, `pb_aw` (la que suena), `pb_as` es esa. `pa_acc_of`. Guardado: ya en la versión 8
  (0.49).
- Simulador: `web_pb_way`, `web_pb_arow`, `web_pb_aw`, `web_pb_pl_idx`, `web_pb_pc_arp`, `web_pb_prog_arp`. Pruebas: K1
  elige B, K2 la edita sin tocar A; en ARP la blanca suena con B (baja); en SEQ el acorde 1 en B suena con B y los
  demás con A; la sección en C suena con C. Las pruebas del ARP de antes giran K2 en vez de K1.
- Textos nuevos en inglés: Toque (Style), Manera (Way), una vez, sin usar, secc.
- **Pendiente en el prototipo.**
- Versión 0.50.

## 0.51: ritmos en Repite (decidido con Carlo)
Carlo pidió que el Repite del ARP pueda tener patrones rítmicos, de una lista fija (no casillas editables).
- **Repite (P1, K3, en bloque y rasgueo):** una vez · 1/4 · 1/8 · 1/8T · 1/16 · 1/16T · 1/32 · y después 8 ritmos:
  charleston, tresillo, contratiempo, 2 y 4, bossa, clave, galope, sincopado. Cada uno está escrito para cada compás
  (`PB_RHY`, en semicorcheas; X fuerte, x normal): en 3/4 «2 y 4» es «2 y 3»; en 6/8 tresillo es «hemiola», «2 y 4»
  es «2º pulso» y clave es «campana» (la de 12/8). El nombre sale en el compás de lo que suena o se edita.
- Cada golpe toca el acorde (en bloque, o rasgueado alternando dirección) y dura hasta el siguiente golpe por el
  largo (K2 del grupo 2). El swing retrasa la corchea de atrás; humano y bajo como antes.
- Con la canción, el ritmo sigue el compás de la sección (desde el comienzo de su vuelta), no el comienzo de cada
  acorde. Con el teclado, empieza al tocar.
- Guardado: `pb_arpset.rhy` ya estaba en la versión 8 (0.49).
- Simulador: `web_pb_rhy`, `web_pb_undo_clear`. Pruebas: después de 1/32 viene charleston; con la blanca golpea en la
  1ª y la 7ª semicorchea de cada compás (0 6 16 22 32); galope es el 7º; vuelve a «una vez». La prueba del LOOP que
  cuenta pasos de deshacer empieza con el deshacer vacío (antes dependía de cuántos pasos dejaban las anteriores).
- **Por oír en el FM-1:** si los ritmos suenan bien con cada sonido; si alguno de 3/4 o 6/8 no convence, se cambia.
- **Pendiente en el prototipo.**
- Versión 0.51.

## 0.52: REC TIEMPO, grabar cuándo se toca cada acorde (decidido con Carlo)
Carlo pidió un modo de grabar en SEQ que registre el tiempo en que se aprieta cada acorde, con metrónomo, en corcheas.
- **REC en SEQ:** apagado → REC → REC FIJO → **REC TIEMPO** → apagado. El encabezado dice «REC TIEMPO». Al entrar con
  la canción sonando, se detiene: el próximo PLAY es la toma. Sin PLAY, las blancas sólo suenan.
- **La toma:** PLAY vacía la sección y cuenta (la entrada de GLO; al menos un compás). Después graba con el metrónomo
  siempre (aunque esté apagado en GLO); la sección no suena, sólo lo que tocas. Cada blanca empieza un acorde en su
  corchea (redondeada: un poco antes cuenta para esa corchea); en la misma corchea, reemplaza al anterior. Las negras
  lo cambian como en REC. Lo tocado antes del primer acorde queda como silencio (N.C.). En pantalla: «cuenta: N»,
  «grabando · compás N», y el último acorde crece mientras suena.
- **Termina** con REC, con STOP, con el acorde 17 («máximo 16 acordes») o si cambias de sección. El último acorde dura
  hasta el final del compás en que paraste. Si no tocaste nada, la sección vuelve a como estaba. Toda la toma es un
  solo paso de SEL + REC (deshacer).
- **Tiempos exactos (núcleo):** `pv_prog.flags` con `PV_PG_EXACT`. En una sección así los largos son semicorcheas
  reales (base × mul / 4), sin ajustarlos a los tiempos de la métrica (`pv_layout` en 3/4 y 6/8 movería los comienzos).
  La toma queda con base 8 (mul = corcheas) o, si todo cae en negras, base 16. Se puede editar después como cualquier
  sección. 201 pruebas del núcleo (una nueva: 3/4 exacto).
- Guardado: `flags` entra en la versión 8 (todavía no publicada); las de antes lo leen en 0.
- Simulador: `web_pb_tk`, `web_pb_undo_n`, `web_pb_prog_base`, `web_pb_prog_flags`. Pruebas: el ciclo de REC con cuatro
  pasos; sin PLAY no escribe; PLAY cuenta con la sección vacía y luego graba con clics; silencio 1 · I 4 · IV 1 · VI
  hasta el final del compás 2 (corcheas), con el reemplazo en la misma corchea; un paso de deshacer que la devuelve;
  REC termina la toma y detiene; dos acordes de un compás quedan en base 16, ×1.
- **Por probar en el FM-1:** que la cuenta y el metrónomo se oigan bien; si la tolerancia de la corchea se siente justa.
- **Pendiente en el prototipo.**
- Versión 0.52.

## 0.53: GLO teclas, la ayuda memoria del teclado (decidido con Carlo)
Carlo pidió una pantalla que muestre cómo están ordenados los acordes en las teclas. Eligió una página en GLO y sólo
grados (no nombres de acordes).
- **GLO P4 «teclas»** (entre primeros pasos y acerca de; GLO ahora tiene 5 páginas): las 27 teclas dibujadas en dos
  filas como están en el FM-1 (fa a fa; fa# a sol). En cada blanca, su grado en la tonalidad de lo que tocas (en menor,
  i ii° III…): I a vii°, después las séptimas (IM7 ii7 … viiø7; «maj7» se escribe «M7» para que quepa), iv y ♭VI
  prestados. Sobre cada negra, lo que agrega: 7, 9, sus4, inv1, inv2, 6/9, #11, sus2, abierto, sostén, prestado (en
  dos líneas alternadas para que quepan). Lo que mantienes apretado se ilumina. Sin perillas.
- Simulador: la vuelta de GLO tiene 5 páginas; la página muestra los grados y las negras; tocando en ella suena (V + 7
  = G7). La prueba de inglés recorre las 5 páginas.
- Arreglo: la primera compilación del firmware no enlazó (`strstr` no existe en el FM-1: πbot trae sólo las funciones
  de C que usa, en `pibot_libc.c`; el simulador sí la tiene y no lo notó). El cambio de «maj7» se hace con `strncmp`.
- **Pendiente en el prototipo.**
- Versión 0.53.

## 0.54: pulido de UX sin cambiar gestos (fase 1 del plan de mejora)
Del análisis de UX y UI (documento «πbot en el FM-1: análisis de UX y UI», pestaña «Plan de mejora»), la fase 1: lo
que se puede arreglar sin cambiar ningún gesto. Carlo pidió empezarla.
- **Un nombre por idea.** En SEQ la perilla de la manera del ARP dice «Manera» (antes «Toque»), como en ARP. El aviso
  de la cuenta dice «cuenta: 1 compás» (antes «entrada»), como su perilla en GLO.
- **El modo del teclado a la vista.** Con el teclado en melodía, un borde de 3 px de su color (el de la etiqueta
  MELODÍA) alrededor de toda la pantalla, en todas, encima de todo. Si soltar SEL apaga REC, el aviso lo dice:
  «teclado: melodía · REC apagado».
- **Duraciones legibles.** En las secciones de REC TIEMPO (tiempos exactos), los bloques y la perilla Durac. dicen el
  largo real («2 tiempos», «½ tiempo») en vez de «×0.25». La base de la sección dice lo que dura un acorde ×1 en su
  métrica (`pb_base_len`): en 3/4, «1 compás», no «4 tiempos». `pb_dur`: «½ tiempo» (antes «0½ tiempos») y en 6/8
  sin «,0».
- **Formas cortas en vez de «…».** Si un texto no cabe, `pb_clip` primero abrevia palabras conocidas (`PB_SHORT`, en
  los dos idiomas: comp., tpos., Secc., shoeg., p-pong, ens., charl., contrat., «nueva:» → «+»…) y sólo si aun así no
  cabe, corta con «…». Arreglo de paso: el corte ya no parte un carácter de dos bytes (salía «??» en los bloques
  angostos con «½»).
- **Avisar antes de vaciar.** REC TIEMPO dice «PLAY: vacía la sección, cuenta y graba».
- **Lo no guardado, a la vista.** Un punto naranja de 4 px en el margen izquierdo del encabezado, a la altura del
  nombre de la pantalla, mientras haya cambios que el autoguardado todavía no guardó (se guardan solos tras 3 s
  quietos y en silencio). `pb_unsaved` (pibot_store.c).
- **La pantalla pivote, en palabras.** Abajo, debajo de «C→G · pivote Am D7 · al final», una línea dice qué hace el
  puente: «Am: vi en C y ii en G», «D7: el V7 de G», «Am7 D7: el ii-V de G», «cambia de tonalidad sin acorde puente»
  o «la nota común sostiene el cambio».
- Arreglo: GLO decía «P4/4» desde la 0.53 (son 5 páginas): ahora «P4/5».
- Simulador: `web_pb_unsaved`; `web_pb_clipped` (los textos que se cortan, para revisar). Pruebas nuevas: el borde
  de melodía (píxeles), el aviso de REC apagado, el punto aparece con un cambio y se va al guardarse, GLO P4/5, la
  pivote en palabras, ningún valor grande cortado con «…», los largos reales en una sección de REC TIEMPO y la base
  de 3/4. Las pruebas que buscaban «Toque» y «entrada» se actualizaron.
- **Por probar en el FM-1:** si el borde y el punto se ven a distancia de tocar; si las formas cortas se entienden.
- **Pendiente en el prototipo.**
- Versión 0.54.

## 0.55: REC de un toque (fase 2 del plan de mejora)
Fase 2 del plan de mejora. Carlo eligió REC de un toque, SEL sin cambios y el camino corto de captura para más
adelante. Se hace en el simulador; Carlo instala en el FM-1 una sola vez, al final, cuando todo esté listo.
- **REC de un toque.** En SEQ, REC prende y apaga (antes: apagado → REC → FIJO → TIEMPO, hasta tres toques para
  apagarlo). Vuelve en el último modo usado (`pb.recm`), también al abrir SEQ con REC desde otra pantalla. Mientras
  REC está prendido, **K4 elige el modo**: avanza (REC) · fijo · tiempo, en todos los grupos y también en «+», que no
  tenía perillas. Mientras tanto K4 deja de ser Invers., Compás o Manera; con REC apagado vuelve a lo suyo. Elegir
  tiempo con la sección sonando la detiene, como antes (el PLAY siguiente cuenta y graba). `pb_rec_set`.
  Carlo preguntó si el modo no se podía dejar configurado antes, en vez de elegirlo «mientras graba». Se aclaró que
  REC prendido no graba: deja las blancas listas para escribir, y nada cambia hasta tocar una. Elegir el modo con K4
  justo después de prender REC es, en la práctica, elegirlo antes. Un ajuste en GLO quedaría lejos de donde se usa,
  y con REC apagado K4 ya tiene otro uso. Carlo lo dejó así.
- **Mantener = página anterior: probado y sacado.** Se hizo que los botones de pantalla, mantenidos medio segundo en
  su pantalla, fueran a la página anterior. Para distinguirlo del toque, la página tenía que cambiar al soltar y no
  al apretar. Carlo no se convenció: las pantallas tienen de 2 a 5 páginas y pasarse cuesta poco. Se sacó; los
  botones vuelven a cambiar de página al apretarlos, como en la 0.54. Queda `pb_page_btn`, que junta lo que hacía
  cada botón.
- **GLO P1 se llama «tempo y tono».** Antes se llamaba «canción», igual que P1 de HOME, y eran cosas distintas: en
  HOME, la canción con sus partes; en GLO, sus ajustes (tempo, transponer, al terminar, cuenta, nombres). Carlo lo
  notó al ver el mapa de páginas y eligió «tempo y tono» (en inglés, «tempo & key»). Si la lista de páginas no cabe
  en el encabezado, se ve sólo la actual, como antes.
- Pruebas: las de REC FIJO y REC TIEMPO eligen el modo con K4; nuevas: REC apaga desde cualquier modo, vuelve en el
  último, K4 no pasa de avanza ni lo apaga, el pie dice «REC avanza/fijo/tiempo».
- **Pendiente en el prototipo.**
- Versión 0.55.

## 0.56: la grilla del ARP con diferencias (fase 4 del plan de mejora)
La grilla de las 12 maneras (A–L) se veía toda igual: había que recorrerla para saber qué manera usa el coro o cuál
se había cambiado. Ahora cada fila dice eso sin moverse.
- **Quién la usa.** A la izquierda de la letra, una franja con el color del tipo de sección que la usa (verso, coro,
  puente…), el mismo color de la lista de HOME. Si la usan varios tipos, la franja se parte en trozos, uno por tipo.
  Cuenta la sección entera y también un acorde que eligió esa manera (el color es el de la sección del acorde).
  `pb_way_roles`.
- **Las que nadie usa:** sin franja y con la letra en gris (antes la letra usada iba en el color de acento).
- **Lo de fábrica en gris, lo cambiado en blanco.** Cada columna (modo, Repite o Paso, rango, largo) compara con la
  manera de fábrica (`PB_ARP0`). El modo también se ve en blanco si cambió algo de su página de detalle. `pb_way_diff`.
- Abajo sigue la línea con los nombres de las secciones de la manera elegida («Verso, Coro · 2 acordes»).
- Pruebas: la franja de A tiene el color de una sección; una manera sin usar no tiene franja y su letra es gris; la
  de fábrica se ve en gris; al cambiar el modo, el modo pasa a blanco y el paso y el largo siguen en gris; al
  volver, gris otra vez. Capturas 56a y 56b.
- **Por probar en el FM-1:** si la franja de 4 píxeles y el gris se distinguen a distancia de tocar.
- **Pendiente en el prototipo.**
- Versión 0.56.

## 0.57: SELECT sin nombres, barras a todo el ancho
Carlo vio que, al girar SELECT, los nombres de los grupos aparecían centrados sobre K2, K3 y K4, y se leían como
rótulos de esas perillas («sección» sobre K2, «modo» sobre K3, «borrar» sobre K4 en HOME). Además no decían qué era
cada grupo: eran el rótulo de la primera perilla del grupo, en minúsculas («transp», «instr.», «tiempo»). Se le
propusieron nombres nuevos y dejarlos siempre a la vista; prefirió sacarlos.
- **Sin nombres de grupo.** Al girar SELECT ya no aparece la franja «SELECT nombre · nombre». Lo que cambia se ve en
  el pie, que muestra las perillas del grupo nuevo. Se van `pb_grp_name` y `pl_grp_label`; `pb_footer_legend` sólo
  arma la leyenda.
- **Barras a todo el ancho.** Las barras de los grupos van de borde a borde del pie (antes sólo sobre K2–K4), la
  activa en verde; al girar SELECT, las otras se aclaran, como antes.
- La línea de abajo de cada pantalla (la ayuda, «total … compases», «sin usar» del ARP) ya no queda tapada al girar
  SELECT.
- Quedan las ayudas que dicen qué hace SELECT en esa pantalla («SELECT filtro», «SELECT envíos»).
- Pruebas: al girar SELECT no aparecen nombres; las barras llegan de x 4 a x 234. Captura 57.
- **Pendiente en el prototipo.**
- Versión 0.57.

## 0.58: sin el marco de la melodía
El informe «SELECT en FX, ENV y EDIT, y el modo melodía» mostró que el marco verde de la 0.54 confundía: su verde se
parecía al de lo activo, y EDIT P3 mostraba a la vez el marco de la melodía y la etiqueta BATERÍA. Carlo decidió
sacarlo: «es confuso y es necesario explicarlo, eso no es lo que queremos».
- **Sin marco.** Con el teclado en melodía la pantalla ya no lleva el borde de 3 píxeles. El modo del teclado lo
  siguen diciendo la etiqueta «MELODÍA» del encabezado en HOME y SEQ, y el aviso de SEL al cambiarlo.
- Prueba: con el teclado en melodía no hay borde. Captura 58.
- **Pendiente en el prototipo.**
- Versión 0.58.

## 0.59: el teclado toca acordes, melodía o bajo
Sin el marco (0.58), Carlo pidió más etiquetas y que el teclado tocara también el bajo: «el teclado toca los 4»,
y después aclaró que el loop no es un modo sino un secuenciador sobre la canción. Quedan tres modos. Es el primer
paso del bajo con figuras (0.60): una figura grabada que se aplica a los acordes, como el ARP.
- **SEL recorre tres modos:** acordes → melodía → bajo → acordes. El aviso dice «teclado: bajo». La luz de SEL se
  enciende en melodía y en bajo. El panel de SEL mantenido dice a cuál pasa al soltarlo.
- **La etiqueta del teclado, siempre.** En HOME y SEQ, arriba siempre dice qué toca el teclado: ACORDES, MELODÍA o
  BAJO, cada una con su color. Antes sólo aparecía MELODÍA.
- **El bajo en el teclado:** una nota a la vez (la nueva corta a la anterior), desde Fa1 (la primera tecla) hasta
  Sol3; el bajo de los acordes (Do2–Si2) queda en el medio. Suena en la pista del bajo (o con los acordes, si EDIT
  P4 lo dejó ahí). La escala fija vale igual. SEL + OCT± mueve la octava del bajo (−1..+1, no se guarda), aparte de
  la de la melodía. El loop no graba el bajo.
- **EDIT P4 (bajo):** el teclado pasa a bajo, para oír lo que ajustas (antes pasaba a acordes, que tocaban su bajo).
  Con el teclado en bajo, EDIT abre en P4.
- ENV, con el teclado en bajo, sigue editando los acordes: elegir el instrumento en ENV es la decisión 2 del informe
  «SELECT en FX, ENV y EDIT».
- Encabezado: si el nombre de la página no cabe entero (la etiqueta del teclado y un silencio de SEL + SEQ), no se
  muestra; queda «P1/4».
- Pruebas: SEL pasa a bajo y lo dice, la etiqueta BAJO, la luz de SEL, la primera tecla es Fa1, una tecla corta a la
  anterior, SEL + OCT+ mueve sólo la octava del bajo, y SEL otra vez vuelve a acordes con su etiqueta. EDIT P4 pone el
  teclado en bajo. Captura 29b.
- **Pendiente en el prototipo.**
- Versión 0.59.

## 0.60: líneas de bajo, una segunda grilla en el ARP
Carlo quería que el bajo funcionara «más como ARP»: una figura grabada que se aplica a los acordes y se mueve según el
acorde que suena, guardada por grados de la escala. Un primer intento la puso dentro del «Bajo» de cada manera del ARP,
y no se entendía («¿no son independientes?»). Lo que él imaginaba eran dos grillas: maneras de tocar los acordes y
líneas de bajo, cada una propiedad del acorde. Así quedó.
- **ARP P3 «líneas»:** la grilla de las 8 líneas de bajo (1–8), como la de maneras: K1 elige la línea, la franja de
  color dice qué secciones la usan, y cada fila dibuja su compás (cada nota a su altura). Abajo dice quién la usa.
  ARP otra vez recorre patrón → detalle → líneas. Arriba, la etiqueta BAJO. En esta página, con el teclado en acordes,
  la blanca toca con la línea elegida, para escucharla.
- **Grabar:** REC en ARP P3, o con el teclado en bajo desde cualquier página (menos LOOP), graba en la línea elegida
  en P3 (si hace falta, pasa el teclado a bajo). Con la canción detenida, cuenta (la entrada de GLO, al menos un
  compás) y graba un compás con el metrónomo. Con la canción sonando, espera al próximo compás. Cada nota queda en
  su corchea (lo tocado un poco antes es de esa corchea) y dura hasta que se suelta o empieza otra. REC otra vez
  termina antes; cambiar de modo de teclado también. Mientras dura, arriba dice REC BAJO en rojo, la fila se dibuja
  en rojo a medida que se graba y el ARP no toca su bajo. Al terminar avisa «línea 1 grabada» (y «· sin usar» si
  nadie la usa todavía) o «línea 1: nada grabado».
- **Por grados:** cada nota se guarda como grado (y alteración) desde la fundamental del acorde que suena en ese
  momento. Sin acorde, desde la tónica. Una línea do-mi-sol grabada sobre C, en Am toca la-do-mi.
- **Elegirla, como la manera:** en SEQ, la sección tiene «Bajo» en el grupo 2 (K4, al lado de Manera): no o 1–8.
  Cada acorde tiene «Bajo» en el grupo 3 (K3): la de su sección (secc. 2), no, o 1–8. Un acorde con línea propia
  la muestra en violeta arriba a la derecha (un guion si es «no»), al lado de la letra de su manera.
- **Cómo suena:** en lugar del bajo sostenido de la manera (que sigue ahí, en el detalle: no · sí · −8va, para los
  acordes sin línea), en la pista del bajo y en su mismo registro (La1–Sol#2). Va alineada al compás de la sección.
  Un acorde que empieza a mitad del compás toma la línea desde ahí; si en ese punto una nota seguía sonando, la
  vuelve a tocar en el acorde nuevo. En 3/4 y 6/8 la línea tiene 6 corcheas. En rasgueo, con línea, el rasgueo no
  toca su propio bajo.
- **Las maneras pasan de 12 a 8 (A–H),** como pidió Carlo. En las canciones guardadas, lo que usaba I–L vuelve a A.
- **Guardado:** la línea de cada sección y de cada acorde va en el mismo byte que su manera (con 8 maneras sobran 4
  bits): la canción no crece y no gasta RAM (el deshacer guarda copias de la canción). Las líneas grabadas van al
  final del registro (versión 9). Las canciones de la versión 8 se leen igual, sin líneas.
- **Arreglo (núcleo):** el generador dejaba sin valor el byte de la manera de sus acordes; al pasar una progresión
  generada a la canción, algunos acordes tocaban con una manera al azar (desde la 0.49). Ahora sale en 0, y al leer
  una canción de antes de la 0.60 se borran los bits de la línea (no existían). Prueba nueva en el núcleo (202).
- La toma no es un paso del deshacer. Una línea no se puede borrar todavía (se regraba encima).
- Pruebas: la toma cuenta y graba con el metrónomo en la línea 1; queda por grados (tónica 2 corcheas, quinta,
  octava) y avisa que nadie la usa; ARP P3 muestra la grilla y K1 elige; en P3 la blanca toca con la línea; con la
  canción, en cada acorde que empieza con el compás suena su fundamental y en la corchea 4 su quinta, sin el bajo
  sostenido; al parar calla; se guarda y se lee, y un registro de la versión 8 se lee sin líneas; en SEQ la sección
  elige la línea 1 y un acorde «no»: ese acorde suena con su bajo sostenido y los demás con la línea. Capturas 29c y
  38e.
- **Pendiente en el prototipo.**
- Versión 0.60.

## 0.61: borrar una línea de bajo, y deshacer las tomas
Lo que quedó pendiente de la 0.60, con los gestos de siempre (acordado con Carlo).
- **Borrar una línea:** en ARP P3 «líneas», K2 «Borrar» sí y OCT+ la borra (OCT− o mover K1, no). Antes de
  confirmar dice «OCT+ borra la línea 2» y quién la usa («la usan: Verso, Coro», o «nadie la usa»). Se puede borrar
  aunque esté en uso: las secciones y acordes conservan su número y, mientras la línea esté vacía, suenan con el bajo
  sostenido de su manera; si se graba de nuevo en ella, la vuelven a tocar. Una línea vacía no se puede borrar
  (K2 queda en gris).
- **Deshacer:** SEL + REC deshace la última toma de bajo o el último borrado, cada uno un paso, como una toma de REC
  TIEMPO. No gasta RAM: el paso va en el lugar que el deshacer ya reserva para una canción entera.
- **SEL + REC durante la toma la cancela** («toma cancelada»): la línea queda como estaba.
- Pruebas: K2 «Borrar» dice qué hace OCT+ y quién la usa; OCT+ la borra; SEL + REC la devuelve; REC en ARP P3 graba
  en la línea elegida; SEL + REC durante la toma la cancela; otra toma graba y SEL + REC la deshace sin tocar la
  otra línea. Captura 29d.
- **Pendiente en el prototipo.**
- Versión 0.61.

## 0.62: EDIT es un mezclador; el filtro y el drive pasan a FX
Idea de Carlo: en EDIT, el mezclador de la página 5, y con SELECT ir de canal en canal para editar con las perillas lo
de cada uno, volumen incluido (acordado: sólo volumen y sonido, en una página; el teclado se presta; los cinco canales
de hoy; el filtro y el drive a FX).
- **EDIT, una página:** los cinco canales del mezclador (acordes, bajo, batería, loop, melodía) con su volumen; SELECT
  elige uno (resaltado, y su nombre en la etiqueta). Arriba, su sonido (familia · variante, con * si está editado).
  **K1 su volumen** (de a 1 dB; con SEL, de a 0,5); **K2–K4 su sonido:** las tres primeras macros; la batería: kit,
  tono, caída; el loop, sólo el volumen (suena con el sonido de la melodía). PRESETS y ALGORITHM cambian el sonido del
  canal elegido (en el loop, nada). EDIT otra vez: el canal siguiente.
- **La cuarta macro sale de la pantalla** (no había lugar con el volumen en K1): Ruido (ANALOG), Grosor (FM6),
  Volumen (SAMPLE: ya está en K1), Leslie (WHEEL), Grave (PHASE), Barrido (LOFI), Va hacia (VOICE), Posición (PHYS),
  Resonan. (GLIDE LEAD), Golpe (Metales), Ondula (Metal FM). Quedan como las dejó el preset.
- **El teclado se presta:** en acordes, bajo o melodía, el teclado toca ese canal; batería y loop lo dejan como está.
  Al salir de EDIT vuelve el de antes, salvo que se haya cambiado a mano (soltar SEL) o que el botón que sacó de EDIT lo
  cambie. Al entrar, EDIT abre en el canal que toca el teclado.
- **FX P5 «filtro»** (después de master, así el orden de las otras no cambia): K1 Instr. (acordes o melodía), K2 Tipo,
  K3 Corte, K4 Reson.; SELECT: K2 Drive. Es el mismo INSERT FILTR de Skiff que estaba en EDIT, con su curva.
- Arreglo técnico: el grupo de SELECT de cada página de FX, ENV y LFO se guardaba en una tabla de 3 por familia y FX
  ya tenía 4 páginas (la de master pisaba la de ENV P1, sin efecto porque ambas tienen un grupo). Ahora 5.
- Pruebas: el bloque de EDIT reescrito (canales con SELECT, volumen en K1, macros en K2–K4, batería, loop, bajo con los
  acordes con candado, el teclado prestado y devuelto, y cambiado a mano se queda); FX P5 (el corte lo enciende, la
  melodía aparte, el drive, la variante lo conserva); las de GLIDE LEAD, VOX PAD, Metales y Metal FM con las macros en
  su lugar nuevo. Capturas 39d–39h, 40, 41, 41b.
- **Pendiente en el prototipo.**
- Versión 0.62.

## 0.63: ENV elige su instrumento con una perilla (también el bajo)
Decisión 2 del informe. Idea de Carlo: «un knob que dice a dónde va». Antes ENV editaba siempre lo que tocaba el
teclado, sin poder elegir.
- **SELECT 2 en las dos páginas de ENV: K2 «Instr.»** (acordes → melodía → bajo, en loop), como los envíos de FX y la
  LFO. La etiqueta del encabezado dice cuál. ENV abre en el que toca el teclado (el bajo, si el teclado está en bajo).
- **El teclado no cambia** (Carlo prefirió esto a prestarlo como en EDIT): para escucharlo, SEL.
- **El bajo tiene ENV:** amplitud y filtro de su pista, como los otros; cada familia de bajo recuerda la suya al ir y
  volver con PRESETS. Si el bajo suena con los acordes no tiene pista propia: ENV lo dice y las perillas van con
  candado.
- En ENV, PRESETS y ALGORITHM cambian el sonido del instrumento de ENV (antes, el del teclado, que era el mismo).
- **Guardado, versión 10:** la canción lleva también la pista del bajo, así que su envolvente y sus macros (EDIT) siguen
  igual al encender. Antes las macros del bajo volvían a las de fábrica al apagar. Las canciones de la 9 se leen igual
  (el bajo, con lo de fábrica de su familia). Ocupa 300 bytes más en el pool y en la flash (cabe en el objeto del
  almacén).
- Pruebas: abre en acordes; K2 recorre melodía y bajo sin tocar el teclado; el ataque del bajo se mueve en su pista y
  no en la de los acordes; PRESETS cambia el bajo y al volver vuelve su envolvente; el bajo con los acordes, con
  candado; el guardado de la 10 lleva el bajo y uno de la 9 se lee; al encender otra vez, el bajo editado sigue igual.
  Capturas 34d–34f.
- **Pendiente en el prototipo.**
- Versión 0.63.

## Después de la 0.63: el prototipo queda congelado
Acordado con Carlo: el prototipo de navegador no se pone al día con lo de la 0.48 en adelante, porque era trabajo
doble. La referencia es el simulador del firmware (el mismo código que corre en el FM-1). Este historial sigue
anotando cada cambio. Las notas «Pendiente en el prototipo» de las versiones anteriores ya no aplican. Lo próximo es
instalar πbot en el FM-1 y probarlo ahí más seguido.

## 0.64: REC mantenido, la lista de todo lo que se graba
Idea de Carlo: elegir el modo de REC manteniéndolo apretado y tocando una de las primeras teclas blancas, con una
pantalla que muestre los modos. Acordado: la lista tiene todo lo que se graba, y elegir empieza a grabar. Es también
el atajo para capturar una idea que estaba pendiente.
- **REC mantenido (más de un tercio de segundo):** la pantalla muestra cinco teclas blancas numeradas: 1 acordes ·
  agrega, 2 acordes · fijo, 3 acordes · a tiempo, 4 melodía (en el loop), 5 línea de bajo (la elegida en ARP P3). Lo
  que ya está grabando se ve en verde.
- **La blanca elige y empieza a grabar donde corresponde:** 1–3 abren SEQ (la sección de la parte elegida, o la que ya
  estaba abierta) con REC en ese modo; 4 va a LOOP grabando, con el teclado en melodía; 5 va a ARP P3 y arma la toma de
  la línea de bajo con su cuenta. Funciona desde cualquier pantalla. Lo que estaba grabando termina.
- **Las teclas apretadas con REC mantenido no suenan ni escriben**, tampoco al soltarlas después.
- **Soltar REC sin tecla: nada.** Un toque corto de REC hace lo de siempre (ahora al soltarlo, no al apretarlo).
  SEL + REC sigue siendo deshacer.
- **Se quitó K4 «Modo» de REC en SEQ:** una sola forma de elegir. La etiqueta sigue diciendo el modo (REC FIJO, REC
  TIEMPO).
- Pruebas: la lista aparece; la blanca 2 elige FIJO sin sonar ni escribir (ni al soltar REC ni al soltar la tecla);
  la 3 TIEMPO; la 1 avanza; soltar sin tecla no cambia nada; desde HOME, la 4 graba en LOOP y la 5 arma la toma del
  bajo y apaga el REC del loop. Las pruebas de REC FIJO y REC TIEMPO usan la lista en vez de K4. Capturas 18a, 18c, 18d.
- Versión 0.64.

## 0.65: sin generador; el bajo por defecto es la nota grave del acorde
Ideas de Carlo (evaluadas juntas, primer paso del orden acordado). πbot es para capturar ideas propias; el generador
de progresiones no servía a eso.
- **Se quitó el generador (SAVE P3).** SAVE tiene dos páginas: canciones y plantillas. El firmware y el simulador ya
  no compilan `core/pivot_gen.c`; el archivo y sus pruebas siguen en `core/` porque el prototipo congelado los usa
  (el núcleo no cambió). La ayuda de GLO «primeros pasos» dice «SAVE P2 plantillas de estructura».
- **La línea de bajo por defecto, «nota»:** cada acorde sin línea toca su nota grave sostenida (con inversión, la de
  la inversión: C/E toca E). Es lo que ya sonaba sin línea, con el «Bajo» de la manera en «sí»; ahora no depende de
  la manera. En SEQ, el «Bajo» de la sección dice «nota» (antes «no») y el del acorde «nota» o «secc. n.» (antes
  «no» y «secc. no»). Las líneas 1–8 siguen igual. Rasgueo sigue tocando el bajo dentro de su barrida.
- **Se quitó el «Bajo» de la manera (ARP detalle, K3: no, sí, −8va).** La perilla queda libre («—») y la ayuda dice
  que el bajo va con su línea. Se pierden «no» (una manera sin bajo) y «−8va». Los guardados viejos se leen igual; lo
  que tenían ahí se ignora.
- Pruebas: SAVE da la vuelta en dos páginas; con PLAY cada acorde sin línea lleva su grave sostenida y al parar se
  calla; ARP detalle muestra Acento y Swing, sin «Bajo». Las pruebas que usaban la parte del generador usan una parte
  de prueba I vi IV V (`web_pb_test_part`, sólo del simulador); la de «insertar una parte en medio» se quitó, porque
  sólo el generador insertaba en medio. Captura 65.
- Versión 0.65.

## Después de la 0.65: la versión en el aparato
- GLO «acerca de» decía «v?» en el FM-1: el firmware del aparato (`tools/build.py`) nunca recibió `PIBOT_VERSION`;
  sólo el simulador la recibía. Ahora el aparato la toma de `pibot/VERSION`, como el simulador. Llega con la próxima
  versión.

## 0.66: la manera es de cada acorde; «—» es bloque una vez
Paso 2 de las ideas de Carlo: sacar la manera de la sección.
- **Cada acorde elige su manera: «—» o A..H.** «—» es fija, bloque una vez (la de fábrica), y no se edita: no ocupa
  ninguna de las ocho. Antes, un acorde sin manera propia seguía la de su sección.
- **SEQ, la sección, K3 «Manera» cambia todos sus acordes de una vez** (el gesto para «aplicar a toda la sección»).
  Dice la manera si todos la comparten y «varias» si no; girar desde «varias» parte de la más usada.
- **Un acorde nuevo (REC) toma la manera del anterior**, así una sección en B sigue en B al agregar acordes. En REC
  TIEMPO, igual dentro de la toma.
- **Con la canción detenida, fuera de SEQ y ARP**, la tecla suena con la manera más usada en la sección de la parte
  elegida (antes: la de la sección).
- **ARP:** la franja de color y «quién la usa» cuentan sólo los acordes.
- **Guardado versión 11** (mismo tamaño que la 10). Al leer una de la 10 o anterior, la manera de cada sección pasa a
  sus acordes que la seguían, salvo que sea igual a la de fábrica (entonces «—» suena igual). La canción suena como
  antes.
- Pruebas: SEQ K3 en la sección pone C en todos sus acordes y suenan con C; un acorde distinto da «varias»; desde
  «varias», −3 vuelve todo a «—»; al tocar, los acordes sin manera suenan con «—»; una canción de la versión 10 con
  la sección en B (cambiada) pasa B a sus acordes, y en A (de fábrica) los deja en «—».
- Versión 0.66.

## 0.67: ARP P4, la línea de bajo paso a paso
Paso 3 de las ideas de Carlo: una pantalla para editar en detalle una línea de bajo.
- **ARP tiene cuatro páginas:** patrón, detalle, líneas y (nueva) **línea**: la elegida en P3, un compás en corcheas.
  Cada nota es una barra a su altura (por grado, sobre C, con C1, C2 y C3 marcados) y tan larga como dura. En
  cada acorde la línea se toca desde su fundamental, como siempre.
- **K1 Paso** elige la corchea. **K2 Nota**, **K3 Largo** y **K4 Alter.** cambian la nota que suena en ella (aunque
  haya empezado antes): K2 sube o baja por grados (C1 a D4 sobre C), K3 el largo (1/8 a 1; «—» la vuelve silencio),
  K4 bemol o sostenido. Sobre un silencio, K2 o K3 ponen la fundamental. Una línea vacía o corta se completa con
  silencios al editarla.
- **La blanca toca la línea que se edita**, como en P3, y una flecha marca el paso que suena. REC graba en ella,
  como en P3. **SEL + REC deshace**; girar la misma perilla en el mismo paso, seguido, es un solo paso.
- **Arreglo:** el encabezado decía «P1/3» en SAVE (que desde la 0.65 tiene dos páginas). Ahora el número de páginas
  sale de la misma lista que usa cada botón.
- Pruebas: en la línea 8 vacía, K2 pone C2 y completa el compás; K2 +2 da E2; K3 +1 la alarga a 1/4; desde el paso 2,
  K4 −1 la baja a Eb2 y SEL + REC lo deshace; K3 sobre un silencio pone la fundamental y −1 la quita; alargar y
  acortar dejan silencios detrás; la blanca toca la línea 8; ARP da la vuelta en cuatro páginas; SAVE dice P1/2.
  Captura 67.
- Versión 0.67.

## 0.68: FX P6, la matriz de envíos
Paso 4 de las ideas de Carlo: una página con los canales en un eje y los efectos en el otro.
- **FX tiene seis páginas:** delay, reverb, mod., master, filtro y (nueva) **envíos**. Filas: acordes, bajo,
  batería, melodía (el loop la sigue, como antes). Columnas: delay, reverb, mod. Cada casilla dice cuánto manda ese
  canal a ese efecto (en %; «·» nada), con una barrita.
- **Navegación en dos dimensiones (sólo en matrices, como se acordó):** K1 el efecto (columna), K2 el canal (fila),
  K3 cuánto (de a 3 %; con SEL, fino). **OCT+ lo prende o lo apaga:** al apagar recuerda lo que mandaba y al
  prender lo devuelve (o la mitad, si nunca mandó).
- **El bajo tiene envíos** (antes, los de su preset y nada más). Cambiar el sonido del bajo los conserva una vez que
  se tocaron (o si vienen de la canción). Con el bajo sonando con los acordes, su fila va con «—» y no se edita.
  Congelar la reverb (SEL + FX) también corta el envío del bajo y lo devuelve al soltarla.
- **Las páginas de cada efecto quedan con sus propiedades:** ya no tienen el grupo SELECT 2 (Instr., Envío). Abajo
  siguen las barras de cuánto manda cada canal, sólo para ver; la ayuda dice «envíos: FX P6».
- Pruebas: P6 abre con K1 Efecto, K2 Canal, K3 Envío; K3 sube el envío de los acordes al delay; melodía → reverb sube
  y el loop la sigue; bajo → reverb: OCT+ apaga y vuelve a lo que mandaba. Las del grupo de envíos de cada efecto se
  cambiaron por éstas; la de las barras de SELECT (0.57) usa FX filtro, que sigue con dos grupos. Captura 68.
- Versión 0.68.

## 1.0: la primera versión para publicar
Igual a la 0.83 en todo lo que se toca. Cambia lo que hace falta para publicarla en The Firmware Hub:
- **Identidad propia: `FM-1_314159`** (antes `FM-1_700`, la de las compilaciones de prueba de Skiff). Es la misma en
  todas las versiones (`tools/build.py`, `PIBOT_PRODUCT`).
- **README propio**, en inglés; el de Skiff queda en `SKIFF.md`.
- **`fmhub.json`**: la ficha del sitio, con la imagen `pibot/docs/card.png` (la pantalla de arranque).

## 0.83: open y sustain, con un toque (idea de Carlo)
- **Un toque** en la negra (menos de 330 ms, sin que ninguna blanca se apriete ni se suelte entre medio) la deja puesta;
  otro la quita. **Mantenida** con una blanca, como siempre. SEL + sustain sigue siendo el pedal.
- **Siempre a la vista:** etiqueta OPEN, SUST u OPEN·SUST (con REC o un silencio, O, S, O·S), aviso al cambiar, y la
  tecla iluminada en GLO keys. Sólo con el teclado en acordes.
- **Sostén puesto:** el acorde sigue hasta el siguiente; lo cortan otro toque, PLAY, STOP y el pánico. Cambiar de teclado
  lo quita (nada queda sonando); abierto queda, porque no suena solo. Al encender, nada puesto; no se guarda.
- Encabezado: lo de la derecha (tempo, vuelta) ya no se encima con las etiquetas: si no cabe, cede.
- Versión 0.83.

## 0.82: la batería en el encabezado (pedido por Carlo)
- **Una pila y el porcentaje**, a la derecha del encabezado, sólo cuando queda menos del 50 %; de a 5, gris, naranja
  desde 20 % y rosado desde 10 %; al final, «<5%».
- **Es un estimado.** El FM-1 sólo da un voltaje (ADC, canal 3). Se usan los umbrales de fábrica de sus barritas:
  591 = 50 %, 561 = 22 %, 531 = 5 %; entre ellos, en línea recta. Falta compararlo con una descarga real.
- El promedio de Skiff (song.batt_raw) divide enteros y al bajar se queda hasta 31 puntos arriba (media batería): πbot
  lleva el suyo, en 1/256. Un margen de 5 % al subir, para que no parpadee en el borde.
- Conectado por USB a un computador no se muestra: el voltaje es el de la carga.
- Donde no cabe, cede (HOME P3, y HOME P1 sonando); en 10 % o menos, cede lo de la derecha (nunca el acorde).
- Pruebas: simulador, con una batería de mentira (web_pb_bat_set).
- Versión 0.82.

## 0.81: textos y avisos
Seis arreglos chicos (2026-12-25): tres propuestas de la auditoría y tres errores de texto que aparecieron al rehacer el
manual con los nombres en inglés.
- **«chord 2/4»**: SEQ mostraba «chord /4», sin el número (desde la 0.77: el texto en inglés es una letra más corto).
- El mapa del FM-1 decía «ways A–G»: son **A–H**. La ayuda de GLO «Names» hablaba de los acordes: son los **nombres de
  las secciones**.
- **REC desde la melodía o el bajo** devuelve el teclado a acordes: ahora lo dice («keyboard: chords · REC on»).
- **OCT+ donde no hay nada que hacer** lo dice, y dónde está la octava («nothing to do · octave: SEL + OCT+»). OCT−
  sigue callado.
- **Los sus con 6 o invertidos**: «C6/9sus4» e «I6/9sus4» (salían «Csus46/9», «Isus46/9»); invertidos, «Isus4(6)» e
  «Isus4(64)» (salían «Isus46», «Isus464»).
- Pruebas: núcleo 262, simulador 607. Las capturas del manual se rehacen con pibot/tools/manual_shots.mjs.
- Versión 0.81.

## 0.80: las notas pegadas (la auditoría)
Carlo pidió auditar el firmware entero (2026-12-22). Una prueba al azar en el simulador (miles de toques, giros, teclas
y PLAY, y cada 50 acciones: soltar todo, detener y ver qué sigue con la tecla apretada) encontró tres causas de notas
pegadas; la primera es la que Carlo vio en el FM-1 con la 0.78 (algo seguía sonando hasta tocar otro acorde).
- **El sostén (o un color) soltado en otro teclado.** Si una negra se aprieta en acordes y se suelta después de cambiar
  de teclado (SEL a melodía, REC, EDIT), los acordes nunca se enteraban: el sostén quedaba prendido (el acorde que se
  soltaba seguía sonando hasta el siguiente, como en el FM-1) y una 7ª, sus4 o novena seguía en todos los acordes.
  Ahora cambiar de teclado (pb_keys_off) también suelta lo de las negras.
- **Una nota del bajo y la misma nota de los acordes.** Quién encendió cada nota (para que la canción no corte la de
  una tecla) se anotaba sólo por número de nota: un sol del teclado del bajo, en su pista, le quitaba el suyo al sol de
  la canción en la pista de acordes, que después nadie apagaba. Ahora una tabla por pista (256 B de RAM, del pool).
- **La nota del bajo se apagaba en otra pista.** Se apagaba en la pista que valía al soltarla: si entre medio el bajo
  pasaba de «With chords» (pista de acordes) a un sonido propio, quedaba sonando. Ahora cada tecla recuerda la suya.
- El número de cada encendido (16 bits) al dar la vuelta (con un ARP rápido, cada media hora) pasaba por 0xFFFF, la
  marca del bajo sostenido, y por 0, «de nadie»: ahora los salta (pa_nid).
- Lo que parecía pegado y no lo era: «EP · ISOTOPE» tiene una cola de más de 6 s; se apaga sola.
- Para las pruebas, el simulador cuenta las voces con la tecla apretada (web_pb_gated), sin confundirlas con colas.
- Pruebas: simulador 592 (las cuatro nuevas fallan sin el arreglo); la prueba al azar, 24.000 acciones sin notas pegadas.
- Versión 0.80.

## 0.79: las teclas de la melodía siguen la escala
Carlo, ya con la 0.78 en el FM-1 (2026-12-22): «la escala de la melodía no está acorde con la progresión de acordes
que tengo grabada»; propuso que en las teclas de SEQ mantenido se pueda hacer que siga la escala de la sección. La causa:
el teclado de la melodía era cromático (las blancas, siempre las notas de do mayor) y desde la 0.75 cambiar el tono de
una parte es fácil (SEQ mantenido, K2 y K3), así que la progresión quedaba en otro tono y las blancas no.
- **Keys: piano o scale** para la melodía y el bajo. En «scale» las blancas tocan la escala de lo que suena (pb_key:
  sonando, la sección que suena; en SEQ, la de la sección) desde su tónica, la primera en o sobre el fa de abajo; las
  negras, de a cinco por octava, las cinco notas fuera de la escala, en orden (en do mayor quedan como un piano que
  empieza en do).
- Se cambia con **K4 en GLO › teclas** (SEQ mantenido), que muestra cada nota, y en la fila de GLO ajustes, que pasa de
  «Scale lock» a **«Melody keys»**. «Scale lock» (correr cada nota a la más cercana de la escala) se va: una canción
  guardada con él puesto queda en «scale».
- El mapa (GLO mantenido) explica las teclas según el modo.
- Pendiente de lo que Carlo vio en el FM-1: algo queda sonando después de tocar la canción y las teclas, hasta tocar
  otro acorde. No se repite en el simulador (canciones de fábrica, acordes, melodía, bajo, sostén; sólo quedan las
  colas de los platillos): falta saber qué suena.
- Pruebas: simulador 588 (piano de entrada; scale en D mayor y D menor, las negras, el bajo, sonando la tónica de la
  sección que suena; K4 vuelve a piano).
- Versión 0.79.

## 0.78: GLO mantenido, el mapa del FM-1
Carlo (2026-12-22): «al dejar presionado GLO sale una imagen donde muestra el FM-1 y una explicación para todos sus
botones». De tres formas de recorrerlas eligió «tocar para saber».
- **GLO mantenido (350 ms, como SEQ y REC) abre el mapa**: el FM-1 dibujado con la disposición de Skiff
  (web/panel.js, «wide», a 21/100): las cuatro perillas de la izquierda, OCT− y OCT+, la pantalla, K1–K4, los doce
  botones (REC en rojo) y las dos filas de teclas.
- **Lo que se aprieta o se gira se ilumina en verde y se explica abajo** (su nombre y dos líneas), sin hacer lo suyo:
  SEQ no abre SEQ, PLAY no toca, SEL no cambia el teclado, ALGORITHM no cambia el sonido. **K1 recorre los 24
  controles**; el pie dice «Control» y cuál. Las teclas siguen sonando y se explican según el teclado (acordes: grado
  y colores; melodía o bajo: notas). Al abrir, la presentación: «Press or turn any control to see what it does».
- **GLO cierra** el mapa; la pantalla queda donde estaba. El toque corto de GLO ahora actúa al soltarlo (si se
  mantiene, es el mapa), igual que SEQ.
- Pruebas: simulador 581 (abre sólo al mantener; SEQ, PLAY, SEL, ALGORITHM, K3 se explican sin actuar; K1 recorre los
  24 y nada se corta; blanca y negra; GLO cierra; el toque corto, como antes). Manual: GLO mantenido, con captura.
- Versión 0.78.

## 0.77: el firmware, sólo en inglés
Carlo (2026-12-22): «Prefiero dejar solo inglés como el lenguaje del firmware»; de las dos formas (fijar el inglés y
dejar el código en español, o reescribir el código en inglés y quitar el traductor) eligió la segunda, «mejor ahora».
- **Los textos del código, en inglés.** Cada texto entre comillas de pibot/app y de core (pivot_core.c, pivot_drum.c)
  se reemplazó por el inglés que mostraba el modo English (el traductor de la 0.76, pasado por el simulador), con
  arreglos a mano donde el traductor armaba frases a medias («× in la song», «off: filter como el sound»,
  «phase: meter (alineada a la song)»): ahora dicen «× in the song», «off: the sound's own filter», «phase: bar
  (aligned to the song)». Las palabras que cambiaban según la pantalla quedan escritas en su lugar: Tone (FX), Tune
  (el kit), Key (HOME, teclas), At end (GLO), Based on / Author / Code / Thanks (acerca de).
- **Fuera el traductor**: pibot_i18n.c, gen_strings.py y el diccionario generado (unas 600 palabras y 111
  plantillas), pb_tr y la pantalla como contexto (pb_tr_ctx). `strings.json` queda para el prototipo, que no cambia.
- **GLO ajustes: sin la fila Idioma** (8 filas). El byte que la guardaba sigue en el formato (el bit 5, ahora 0 y sin uso).
- **Los nombres al azar de las canciones, sólo en inglés** (The / A / An, adjetivo, sustantivo); las listas en
  español, fuera. SAVE: las letras de la grilla, C D B L.
- **Las canciones guardadas antes** traen sus secciones con nombre en español: al leerlas, «Verso», «Coro», «Puente»
  (con su número) pasan a «Verse», «Chorus», «Bridge», y la canción «Nueva» a «New». Los nombres al azar de antes
  («La ola verde») no cambian: son nombres.
- Detalles: «1ª/2ª/3ª» y «7ª/9ª» pasan a 1st/2nd/3rd y 7th/9th; el macro de resonancia del motor se llama «Peak» (en
  inglés coincidía con «Reson.» del filtro de FX, que es otro); las abreviaturas para que un texto quepa, sólo las
  inglesas. Cuatro textos tenían el largo del español escrito a mano («nueva: », «modula », «vuelta », «pivote »):
  arreglados.
- Pruebas: core 250 (los nombres de sección en inglés); simulador 567. Las pruebas del idioma se cambiaron por una que
  recorre todas las pantallas, páginas, grupos y perillas y falla si ve un texto en español, y otra que lee una
  canción guardada con «Coro 2» y «Nueva». Un recorrido de 498 pantallas comparado con el inglés de la 0.76: igual,
  salvo las frases a medias de arriba.
- Versión 0.77.

## 0.76: espacio en la flash; copiar una línea de bajo; notas largas en el loop
Lista de dudas de Carlo (2026-12-22), puntos que pedían espacio (quedaban 432 B).
- **El diccionario del inglés, sólo con lo que el firmware muestra.** `gen_strings.py` deja fuera las palabras de
  strings.json que no aparecen dentro de ningún texto entre comillas de pibot/app, pibot/core o firmware/src: 214 de 809,
  del prototipo (el generador, la interpretación, sonidos que ya no existen). Unos 8 KB. strings.json no cambia (el
  prototipo lo usa entero); las plantillas entran todas. La prueba de inglés que recorre todas las pantallas sigue sin
  textos sin traducir. Una prueba pedía la traducción de «OCT+ guarda · OCT− vuelve», que el firmware ya no dice: fuera.
- **ARP P3, grupo 2: K2 «Copiar»** (sí y OCT+): la línea elegida se copia en la primera libre, que queda elegida, para
  variarla en P4. La pantalla dice adónde («OCT+ la copia en la línea 3») o que no hay libre. SEL + REC lo deshace.
  ARP P3 pasa a tener dos grupos, como P1, P2 y P4.
- **Loop: una nota puede durar hasta el final de la vuelta siguiente** (Carlo: «quería una nota más larga pero había un
  tope»). K4 Duración y K3 Posición ya no la cortan al final de su vuelta; el apagado de cada nota se programa aparte
  (pl_tick) y nada lo corta al cambiar de vuelta. En el rollo, la nota llega hasta el borde con una marca; en la rueda,
  hasta el final de su vuelta. Las duraciones de un segundo o más se escriben en segundos («2.4s»): «10000ms» no cabía.
  Al grabar, una nota mantenida todavía termina con su vuelta (se alarga después con K4).
- Pruebas: simulador 573 (copiar, el aviso, el deshacer; la nota hasta dos vueltas y no más, el deshacer).
- Versión 0.76.

## 0.75: «abierto» se ve y se cambia en SEQ; SEQ mantenido: las teclas con tono y modo; HOME dice SEL + K1
Lista de dudas de Carlo (2026-12-22), punto 1: «SEQ: OPEN no se guarda en el acorde al grabar».
- **El acorde sí se grababa con «abierto»**, pero no se veía en ninguna parte, y **K3 Tipo** (SEQ, el acorde) lo
  borraba: `pv_chord_set_type` sólo conservaba «prestado». También borraba 6/9, 11/#11 y el pedal (SEL + sostén).
  Ahora el tipo cambia la calidad, la 7ª y la 9ª, y conserva prestado, 6ª, 11/#11, abierto y pedal. El power chord sí
  se va al elegir un tipo (el tipo devuelve la tercera).
- **SEQ dice «abierto»** junto a la duración del acorde elegido («1 compás · abierto»). El pedal ya se veía en el
  nombre («/C»).
- **SEQ, el acorde, grupo 3, K4 «Abierto»** (sí/no): el voicing abierto sin volver a grabar el acorde (Carlo intentó
  reescribir uno como abierto en SEQ y no había cómo).
- **Mantener SEQ abre GLO › teclas**, y ahí **K2 Tono y K3 Modo** cambian la tonalidad de la parte elegida (la de HOME
  P1; desde SEQ, la primera parte que usa la sección abierta). Carlo sólo tocaba en C: el teclado toca en la tonalidad
  de la parte, pero cambiarla estaba en HOME, lejos de la vista de las teclas; ahora se prueba otra tonalidad y se oye
  antes de grabar. SEL + REC lo deshace. SEQ hace su toque al soltarlo (como REC); mantenido (350 ms) abre las teclas,
  que quedan abiertas para tocar con las dos manos. SEQ en «+» lo dice: «SEQ mantenido: las teclas».
- **HOME P1 dice «SEL + K1 la mueve»** en lugar de «total» con una parte elegida y la canción detenida (Carlo no sabía
  que SEL mantenido tiene atajos).
- Pruebas: núcleo 250 (el tipo conserva los colores; el power chord se va); simulador 568: REC con «abierto» lo graba,
  SEQ lo dice, K3 Tipo no lo borra; K4 Abierto; SEQ mantenido desde HOME y desde SEQ (sin pasar de sección); K2 y K3
  en teclas, el teclado en el tono nuevo, SEL + REC deshace; los avisos de HOME y de SEQ. Capturas 18e-seq-abierto,
  75-home-sel-k1, 75-teclas-tono-modo, 75-seq-abierto-k4.
- Versión 0.75.

## 0.74: el menor con dominante; 11/#11; power chord; la novena se queda; breakbeat
Pedido de Carlo (2026-12-18), tras una revisión de la armonía.
- **En menor, las blancas 15 y 16** dan **IV mayor** (préstamo dórico: F en Cm; con 7, F7) y **V7** (menor armónico:
  G7 en Cm; con sus4, G7sus4). La blanca del v sigue dando v menor (es parte del estilo). En mayor y lidio, iv y bVI
  como antes. Tabla aprobada por Carlo para los otros modos (criterio: si el v del modo es menor, una de las dos da V7):
  **dórico** bVI (del eólico; con 7, bVImaj7) y V7; **frigio** I mayor (frigio dominante, cadencia andaluza; con 7, I7)
  y V7; **mixolidio** iv y V7 (con 9, la 9ª del modo). `pv_palette_chord` recibe el modo (el prototipo congelado pasa
  el suyo o mayor).
- **REC TIEMPO:** la ayuda de la toma decía «REC o STOP: termina», pero el FM-1 no tiene STOP: ahora dice «REC o PLAY:
  termina» (PLAY otra vez para el transporte y termina la toma).
- **La negra «#11» se llama «11/#11».** El sonido ya era así (11 sobre menores y semidisminuidos, #11 sobre mayores y
  dominantes; el nombre del acorde ya decía «(11)» o «(#11)»): cambió sólo el rótulo.
- **El recorte de voces no quita los colores pedidos** (9, 6, 11/#11). Antes, en un sonido de pocas voces, la novena se
  iba después de la fundamental de arriba. Ahora, tras la nota que dobla al bajo, la quinta y la fundamental de arriba,
  se van las más agudas que no sean colores; sólo si no queda otra, las de arriba.
- **sus2 + sus4 juntas: power chord** (fundamental, quinta y octava, sin tercera; «G5», romano «V5»).
- **GLO › teclas:** con una negra apretada, las blancas dicen qué dan con ella (con 7, las séptimas; con prestado, los
  acordes prestados). Con prestado, la ayuda dice «prestado: los grados del modo menor» (o mayor); sin negras, «mantén
  una negra: ves qué dan las blancas».
- **Batería: breakbeat** (el estilo 14, sólo 4/4; Ulrich Schnauss temprano): A break clásico de dos compases, B con
  semicorcheas, C medio tiempo para pads, D picado de dos compases con redoble de caja en fuerte; kit Lo-fi, platillo al
  entrar. Las canciones guardadas no cambian (va al final).
- Documentos: COMO_FUNCIONA.md (límites al día, sin el generador, SEL en tres teclados, la pista del bajo, EDIT
  mezclador), PLAN.md (sin el generador; pendientes: negra «tercera», nota fija arriba, 5/4 y 7/8, bajo independiente,
  pedal de dominante, aproximación, dim7) y MANUAL.md (prestado en mayor y en menor, REC TIEMPO termina con REC o PLAY).
- Pruebas: núcleo 246 (menor, dórico, frigio, mixolidio, 11/#11, power chord, breakbeat); simulador: la novena con 4 voces (VOX LEAD), GLO teclas
  con prestado, en menor, dórico y mixolidio; la última blanca suena V7 en menor; en frigio la 15 es el I mayor.
  Capturas 74.
- Versión 0.74.

## 0.73: ocho canciones guardadas, en una grilla; nombre al azar
Pedido de Carlo: guardar más de una canción (unas 8), como una grilla de lugares que muestre qué tiene cada uno; sin
escribir nombres: al guardar, uno al azar (como una tragamonedas), que siempre empieza con un artículo.
- **SAVE › canciones es una grilla de 8 lugares** (antes: guardar · nueva · la guardada). Cada lugar dice su número,
  ▶ si la que suena viene de ahí, y cuatro cuadritos con el color de su instrumento si los tiene: acordes, batería, bajo
  (una línea con notas, en uso en algún acorde) y loops (A B J L; en inglés C D B L). Uno vacío dice «libre».
- **K1 el lugar, K2 la acción** (Abrir, Guardar, Borrar, Nueva); OCT+ la hace. La línea de ayuda dice qué va a pasar.
  Guardar encima de otra canción o borrar: OCT+ dos veces (el primero pregunta; girar una perilla lo suelta). Guardar en
  el lugar de donde vino la que suena: sin preguntar (guarda los cambios).
- **El nombre, en tres ruedas** bajo la grilla: al guardar en un lugar que no es el suyo, la canción recibe un nombre al
  azar (artículo, sustantivo y adjetivo que concuerdan: «La lluvia verde»; en inglés artículo, adjetivo, sustantivo:
  «A happy sea») y las ruedas giran y se paran una a una. Debajo, sus partes y su tempo.
- **SEL + SAVE** guarda en su lugar; si la canción no tiene (una nueva), en el primero libre, con nombre («guardada en
  1: …»). Sin lugares libres lo dice. Entrar a SAVE pone el marco en el lugar de la que suena.
- **Dónde:** el lugar 1 es el de la guardada de antes (sigue ahí). Los lugares 2 a 8 van en la flash de los samples
  propios de Skiff, USR2 y USR3 (0xB4000.., storage.c OBJ_PB_SLOT0): cada uno, la canción y su loop con su copia A/B,
  como todo el almacén. Con πbot sólo queda USR1 para samples: el editor no escribe ni borra USR2 y USR3
  (eng_sample.c, editor.c). Un sample viejo que hubiera ahí no se lee como canción; se pisa al guardar en ese lugar.
- El autoguardado recuerda de qué lugar viene la que suena (en el byte del candado: el registro sigue en la versión 13).
- **Flash:** la primera compilación no cabía en el FM-1 (1012 bytes de más; a la 0.72 le quedaban 3,5 KB). El enlace del
  firmware no quita las funciones que nadie llama: las 5 canciones de fábrica del núcleo (1,8 KB) iban dentro sin usarse.
  El firmware compila el núcleo con PV_NO_FACTORY (tools/build.py); el simulador y las pruebas las siguen teniendo. Las
  palabras de los nombres van en una cadena por lista, sin un puntero por palabra.
- Versión 0.73.

## 0.72: la línea de bajo como el rollo; «Oír»
Pedido de Carlo: editar el bajo con el detalle de la melodía, y escuchar las líneas sin PLAY.
- **Las líneas son de semicorcheas** (antes corcheas) y de **1 o 2 compases** (ARP P3, K4 «Comp.»; al pasar a 2, el
  segundo repite el primero para variarlo). Cada nota tiene su **fuerza**. Siguen siendo por grados desde la
  fundamental de cada acorde, y de a una nota (la nueva corta a la anterior). Con la canción, una de dos compases
  corre entera a lo largo de la sección.
- **ARP P4 «línea» es un rollo, como el de la melodía:** K1 la nota, K2 su altura (con SEL, la alteración), K3 dónde
  empieza (entre la anterior y la que sigue; «1.2.3» = compás, tiempo, semicorchea), K4 cuánto dura. SELECT: K2 la
  fuerza, K3 borrarla, K4 una nueva; OCT+ lo hace (la nueva va después de la elegida, a su altura, una corchea).
  Abajo: «nota 2/5: Eb2 · 1.2.3 · 1/8 · fuerza 102».
- **REC graba en semicorcheas** (a la más cercana), los compases de la línea.
- **ARP P3, K3 «Oír»:** la línea elegida suena sola, en loop, sin PLAY, sobre el acorde de la última blanca (el I si
  no tocaste ninguna); otra blanca cambia el acorde y la línea lo sigue. El encabezado dice «oyendo». Sigue en P4
  mientras editas; se apaga al salir de ARP.
- **Guardar:** el registro de la canción no tenía lugar (le quedaban 84 bytes de 3840). Las líneas van empaquetadas
  (la fuerza en 15 niveles, 4 bits) donde estaban los parámetros de la pista del loop, que desde Port 38 se copian de
  la melodía en cada cuadro y nadie leía, más las líneas en corcheas y una cola. Formato 13; las canciones de antes se
  leen y sus líneas pasan a semicorcheas (cada corchea, dos: suenan igual).
- Pruebas: la toma en semicorcheas; el rollo (nueva, altura, duración, posición con tope, alteración, deshacer,
  fuerza y su guardado en 4 bits, borrar); «Oír» (suena sin PLAY, sigue a la blanca, calla, se apaga al salir); los
  compases; una canción de la 12. Capturas 72, 72b y 72c.
- Versión 0.72.

## 0.71: la etiqueta del teclado siempre; inglés de fábrica; SEQ y GLO teclas
Pedidos de Carlo al probar la 0.70.
- **La etiqueta del teclado (ACORDES, MELODÍA, BAJO) está en todas las pantallas**, como en HOME. Antes, en EDIT,
  ENV, LFO y ARP la etiqueta decía qué se editaba (o nada en FX, GLO y SAVE) y no se sabía qué sonaba al tocar. Lo
  que se edita lo dicen la página y sus perillas (EDIT: el canal en el encabezado; ENV y LFO: K2 en SELECT 2; ARP:
  «líneas»). La toma (REC, REC BAJO…) va en una segunda etiqueta, al lado, y ya no tapa la del teclado.
- **De fábrica, la pantalla en inglés.** Una canción guardada sigue con su idioma (GLO, la fila Idioma).
- **SEQ: la manera y la línea de bajo del acorde elegido van abajo**, a la derecha bajo «acorde 1/4»: «bajo 3 ·
  manera B» (la línea en violeta, la manera en el color de ARP). Antes iban arriba en cada cuadro («3A») y se
  montaban sobre el nombre del acorde.
- **GLO teclas, en melodía y en bajo: cada tecla dice su nota** (F3, F#3… en melodía; F1… en bajo, con su octava y
  la escala fija si está puesta). En acordes, como antes: grados y colores.
- Pruebas: las de la etiqueta pasan a esperar la del teclado; inglés de fábrica (las pruebas siguen en español);
  GLO teclas en melodía y en bajo; SEQ «manera B». Capturas 38c, 71 y 71b.
- Versión 0.71.

## 0.70: LFO P3 «canales», la matriz
Paso 6 de las ideas de Carlo, el último: una matriz para las LFO. Se pensó como «parámetros × LFO», pero Skiff da a
cada pista sólo dos fuentes de LFO (mod.c: MS_PB1 y MS_PB2), una por LFO de πbot, y cada destino necesita su forma
de mover el parámetro; una LFO con varios destinos a la vez pide cambiar el motor de modulación de Skiff. Se hizo
**canales × LFO**: a qué canales va cada LFO, con su destino.
- **LFO tiene tres páginas:** LFO 1, LFO 2 y **canales**. Filas: acordes, bajo, batería y melodía (la melodía
  mueve también el loop, como antes). Columnas: LFO 1 y LFO 2. Cada casilla marcada dice el destino de esa LFO
  («volumen», «corte»…), gris si su profundidad es 0; «·» si no va a ese canal.
- **K1** la LFO, **K2** el canal, **OCT+** marca o quita (con un aviso: «LFO 1 → bajo: sí»), **K3 Prof.** y
  **K4 Dest.** de la LFO elegida. Abajo, su forma y velocidad («seno a 1/4») o «apagada».
- **El bajo tiene LFO** (antes no): si va aparte. Con el bajo sonando con los acordes la fila tiene candado («—»).
- La batería con «afinación»: la casilla dice «sin afin.» en naranja y no la toca (como antes en P1/P2).
- **SELECT 2 K2** en LFO 1 y 2 ahora se llama «Canales» y recorre acordes, melodía, batería, bajo y todos; otras
  combinaciones se arman en la matriz y ahí dice «2 canales», «3 canales».
- **Canciones guardadas:** formato 12. Las de la 11 (y 10) se leen: «todos» pasa a acordes + melodía + batería, sin
  el bajo, que entonces no tenía LFO; suenan igual.
- Pruebas: la página y su pie; OCT+ en el bajo (la LFO llega a su pista); la batería con afinación marcada pero sin
  tocarla; quitar; una canción de la 11. La prueba de la mascota que compara la franja con la pantalla entera ahora
  salta el borde del parpadeo (el último cuadro es de hasta 15 ms antes del reloj; en el aparato se ve un cuadro
  después). Capturas 70 y 70b.
- Versión 0.70.

## 0.69: GLO ajustes, una lista
Paso 5 de las ideas de Carlo: GLO P1 y P2 unidas en una lista de una dimensión.
- **GLO tiene cuatro páginas:** ajustes, primeros pasos, teclas y acerca de (antes cinco: tempo y tono, e
  interpretación, iban aparte).
- **Ajustes es una lista de 9 filas:** Tempo, Transponer, Al terminar, Cuenta, Nombres, Metrónomo, Escala fija,
  Octava melodía e Idioma de pantalla. **K1 «Fila»** elige (resaltada) y **K2** cambia su valor (el pie dice el
  nombre corto y el valor: «Cuenta 1 comp.»). Debajo, en una línea, qué hace la fila elegida. Un solo grupo.
- Los valores y lo que hacen no cambiaron (los de sí/no cambian a cada paso; el tempo, de a 1). El mockup aprobado
  decía «SEL fino»; no hizo falta: el tempo ya va de a 1 BPM.
- Pruebas: la lista con sus 9 filas y P1/4; Tempo, Transponer, Al terminar, Cuenta (con su ayuda abajo) y
  Metrónomo por K1 y K2; el idioma, en la última fila; GLO da la vuelta en cuatro páginas; teclas dice P3/4.
  Captura 21.
- Versión 0.69.
