# πbot: firmware de acordes para el M-VAVE FM-1

Proyecto de Carlo. Habla en español, directo y conciso. Prefiere honestidad técnica a validación.

## Qué es
πbot es un firmware de acordes y canciones para el FM-1: teclas blancas = grados de la tonalidad, negras = colores
(7, 9, sus4, inversiones, sostén…), canción por partes con modulaciones entre tonalidades, batería curada
por estilo y métrica, melodía encima. (El generador de progresiones se quitó del firmware en la 0.65; su código sigue en
`core/` para el prototipo.)

## Dónde está cada cosa
- `core/`: el núcleo musical en C99, sin malloc ni libc (acordes, voicing, partes, modulación, generador,
  batería, métrica). Es la fuente de verdad musical. Pruebas: `cc -std=c99 -Wall -O1 -o /tmp/tc tests/test_core.c
  core/pivot_core.c core/pivot_gen.c core/pivot_drum.c && /tmp/tc` (197 pruebas, deben pasar todas).
- `prototype/`: el prototipo de navegador (v4.65). `pibot.html` se abre directo; `index.src.html` es su interfaz
  (JS) y `wasm_api.c` el puente al núcleo. Quedó en la v4.65 y ya no se pone al día (0.63, acordado con Carlo): la
  referencia de comportamiento y de pantallas es el simulador del firmware (`tools/build_emu.sh`, publicado en Pages).
  `HISTORIAL.md` explica cada versión y por qué, y sigue siendo el registro de cambios.
- `i18n/`: los textos de pantalla del prototipo en español e inglés (`strings.json`, generado por `build_strings.py`).
  Desde la 0.77 el firmware está escrito directamente en inglés, sin traductor ni diccionario (más flash libre):
  los textos nuevos de pantalla se escriben en inglés en el código.
- `port/pibot_skiff.c`: la primera prueba del núcleo tocando con los motores de Skiff.
- `docs/PLAN.md`: el plan del port, hitos y decisiones abiertas.
- `tools/build_emu_wasi.sh`: compila el simulador de Skiff sin Emscripten.

## Base: Skiff
Este kit va dentro de un fork de Skiff (https://github.com/illuminus5/skiff, GPL-3.0-only), en la carpeta `pibot/`.
Leer el DESIGN.md y el BUILDING.md de Skiff antes de tocar su código. Marcar los cambios a archivos de Skiff con
"(πbot)" en un comentario, como Skiff marca los suyos sobre Felucca.

## Reglas de diseño de πbot (acordadas con Carlo)
1. Si algo existe, se ve: toda combinación, grupo o página aparece en pantalla cuando sirve.
2. El mismo gesto hace lo mismo en todas partes (OCT+ ejecuta, OCT− vuelve, SEL + K1 mueve, REC escribe).
3. Nada cambia sin que se note.
Los avisos son pequeños: una línea corta y gris; nada de mensajes grandes. Menos opciones, pero probadas.

## Cómo trabajar
- Cada cambio de sonido o de comportamiento se prueba: pruebas en C, y en el simulador con capturas.
- Lo que solo se puede verificar en el aparato (CPU, flash, chip) se dice explícitamente; Carlo prueba en su FM-1.
- No inventar parámetros de Skiff: buscarlos en su código.

## Cambios a πbot durante el port (acordado con Carlo)
- Arreglos técnicos (errores, rendimiento, memoria, adaptarse a Skiff): se hacen sin preguntar y se le cuentan a
  Carlo al final.
- Un cambio que Carlo notaría al tocar (respuesta de las teclas, qué hace un botón, qué muestra una pantalla):
  primero se le explica por qué y se le pregunta.
- Todo cambio queda anotado en `pibot/prototype/HISTORIAL.md`.
- Si se toca `pibot/core/`, las 197 pruebas tienen que seguir pasando.
