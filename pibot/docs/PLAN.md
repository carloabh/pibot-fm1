# πbot en el FM-1: plan del port

πbot existe hoy como prototipo de navegador (`prototype/pibot.html`, v4.65). El núcleo musical está en C99 sin memoria
dinámica (`core/`, 246 pruebas). El firmware se construye sobre **Skiff** (fork de Felucca, GPL-3.0-only):
de Skiff se toma lo resuelto en el aparato (hardware, cargador, motores, efectos, flash, simulador) y se reemplaza su
secuenciador y su interfaz por los de πbot.

## Por qué Skiff
- Pantalla de 240×240, la misma para la que se diseñó toda la interfaz de πbot.
- Segundo núcleo: 8 voces con uno, 16 con dos. πbot lo necesita (ver prueba abajo).
- Reconoce el chip de flash nuevo (UC25HQ80) desde 2.2.
- Motor DRUM con mapa GM, buses de chorus, delay y reverb, simulador en el navegador, pruebas en el computador.
- Su DESIGN.md comparte la filosofía de πbot: cada pantalla rotula sus controles; HOME mantenido muestra el mapa.
- Alternativa si Skiff se vuelve difícil de seguir: Felucca (el upstream; 8 voces).

## Lo ya probado (`port/pibot_skiff.c`)
- El núcleo de πbot compila junto a Skiff sin choques.
- El reproductor de πbot toca con los motores de Skiff: acordes en la pista 1, bajo en la 2, batería en la 4 (DRUM, GM).
  (Así era esa primera prueba. En el firmware la pista 2 es la melodía y el bajo va en la 3: `pibot_app.c`.)
- Demo con EP FM6 + bajo analógico + rock: sin recortes. Con un núcleo, 8 de 8 voces todo el tiempo (roba notas).
  Con el segundo núcleo (simulado, `-DC1_HOST`, `C1_MASK=auto`): máximo 11 de 16.
- El simulador de Skiff compila sin Emscripten con clang + wasi-libc (`tools/build_emu_wasi.sh`).

## Hitos
1. **Simulador con πbot (navegador).** Una opción de compilación `PIBOT=1` reemplaza la interfaz y el secuenciador
   de Skiff por `pibot/app/`:
   - reloj de semicorcheas propio que llama a `pv_player_tick`, enganchado donde Skiff avanza su secuenciador;
   - teclas → teclado de acordes de πbot (blancas = grados, negras = colores), notas a la pista 1 y el bajo a la 3;
   - HOME P1 (lista de partes) dibujada con el sistema de dibujo de Skiff (`gfx.c`, sus fuentes y paletas);
   - PLAY toca la canción; batería de πbot por la pista 4.
2. **Pantallas de πbot**, en este orden: SEQ (con REC paso a paso), HOME P2 pivote, HOME P3 batería, SAVE,
   GLO, SEL mantenido, HOME P4 loop (Port 30: melodía grabada por gajo o toma, pista 5, 2 voces), idioma español/inglés (Port 31, GLO P2). Las reglas de diseño están en `prototype/HISTORIAL.md` (v4.50: tres reglas) y en el
   prototipo mismo, que es la referencia de comportamiento.
3. **Sonido.** Cada instrumento de πbot a un motor y preset de Skiff (tabla abajo); FX de πbot a los buses de
   Skiff; LFO y ENV a su matriz de modulación donde se pueda; segundo núcleo encendido por defecto.
4. **Guardar.** La canción de πbot (1546 bytes) en los sectores de proyecto de Skiff; autoguardado. El loop va en
   un objeto aparte por canción (hasta 3696 bytes).
5. **Aparato.** Compilación real con el toolchain de JieLi (Docker en Mac), instalación con el instalador de Skiff,
   pruebas en el FM-1: carga de CPU (MENU › INFO de Skiff), voces, guardado, vuelta a V15.
6. **Publicación.** Repositorio público GPL-3.0 con créditos a Skiff y Felucca, GitHub Actions que compila el
   paquete, envío a The Firmware Hub (exige prueba en un FM-1 real).

## Sonidos: de πbot a Skiff (Port 21 y 22; detalle en `COMO_FUNCIONA.md`)
| πbot | Skiff |
|---|---|
| Piano | SAMPLE PIANO (de fábrica), LOFI PIANO, FM6 GLASS KEYS, PHASE SOFT KEYS |
| EP | FM6 TINE EP, ANALOG SINE KEY, FM6 ISOTOPE |
| Pad | ANALOG SOFT PAD / SUNSET PAD, FM6 PAD |
| Órgano | WHEEL JAZZ PERC / GOSPEL / FULL ORGAN, FM6 FM ORGAN |
| Cuerdas | ANALOG STRINGS / PWM STR / DARK STRINGS, PHASE PD STRINGS |
| Pluck | ANALOG SYNTH PLUCK, FM6 NYLON PICK / FM MARIMBA, SAMPLE KOTO |
| Campana | FM6 GLASS BELL / GRAVE BELL, SAMPLE MUSIC BOX, PHASE PD BELL |
| Drone | ANALOG WIND SWEEP, FM6 DARK MATTER |
| Viento | SAMPLE FLUTE (melodía de fábrica) / SAX, WHEEL SOFT FLUTE / CLARINET, ANALOG SYNTH BRASS |
| Solista | ANALOG NEON LEAD / SAW LEAD, LOFI PULSE LD, VOICE VOX LEAD |
| Bajo (pista 3, EDIT canal «bajo») | FM6 PICK BASS (de fábrica), PHYS UPRIGHT; ANALOG SUB / SQR / NIGHT BASS, LOFI TRI BASS; FM6 FM BASS / DARK MATTER, PHASE PD BASS; WHEEL PEDAL BASS; o con los acordes |
| Loop (pista 5, HOME P4) | (Port 38) el mismo instrumento de la melodía: su pista es una copia de la pista 2; PRESETS/ALGORITHM en LOOP cambian los dos |
| Batería | DRUM (kits de Skiff); los 14 estilos curados de πbot mandan las notas GM |

## Decisiones abiertas
- Nombre e identidad del paquete (Skiff usa FM-1_7XY; Felucca 9XY): pedir uno propio o coordinar con illuminus5.
- ¿πbot como fork de Skiff, o como modo dentro de Skiff (una pantalla/app más)? Lo segundo comparte mantenimiento
  pero depende de que el autor lo acepte.
- ~~Qué hacer con el arte ASCII~~: decidido en el hito 5 (Carlo): se saca del firmware (~11 KB de flash, 8 KB de RAM y pool).

## Pendientes (anotados el 2026-12-18; no se hacen por ahora)
- **Negra «tercera»:** cambia la calidad del acorde (mayor ↔ menor); tercera + 7 = dominante secundaria (V/V, V/vi…).
  Necesita liberar una negra: la candidata es «abierto», que pasaría a ser un ajuste por sección o por manera en ARP.
- **Nota fija arriba:** una voz aguda que se mantiene mientras cambian los acordes.
- **Compases 5/4 y 7/8.** Cada estilo de batería necesitaría sus ritmos en esas métricas.
- **El bajo:** slash chords / bajo independiente (F/G, ii7/V), pedal de dominante (además del de tónica) y
  aproximación al acorde siguiente (la última nota de la línea se acerca a la próxima fundamental por semitono o por
  quinta).
- **Modulación enarmónica por dim7:** un puente de un solo acorde para saltos lejanos.
