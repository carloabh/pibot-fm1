# pibot-fw-kit

Todo lo necesario para seguir el port de πbot al M-VAVE FM-1 en VS Code con Claude Code.

## Primeros pasos
1. En GitHub, haz un fork de https://github.com/illuminus5/skiff (por ejemplo `pibot-fm1`) y clónalo.
2. Copia esta carpeta dentro del fork como `pibot/` (CLAUDE.md queda en `pibot/CLAUDE.md`; puedes copiarlo
   también a la raíz para que Claude Code lo lea al abrir el proyecto).
3. Abre el fork en VS Code y pídele a Claude Code: "Lee pibot/CLAUDE.md y pibot/docs/PLAN.md y empieza el hito 1".

## Probar lo que hay
- Núcleo: `cc -std=c99 -Wall -O1 -o /tmp/tc pibot/tests/test_core.c pibot/core/*.c && /tmp/tc`
- Prototipo: abre `pibot/prototype/pibot.html` en Chrome.
- πbot sonando con Skiff: ver el comentario al inicio de `pibot/port/pibot_skiff.c` (necesita `build/gen`).
- Simulador de Skiff: `BUILDING.md` de Skiff (con Emscripten) o `pibot/tools/build_emu_wasi.sh` (sin él).
