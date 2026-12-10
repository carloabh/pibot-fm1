#!/bin/sh
# El simulador de navegador con πbot (PIBOT=1): el de Skiff (web/emu/felucca_web.c) con las teclas y la canción de
# πbot (pibot/app/pibot_app.c) y su núcleo (pibot/core). Sale en build/pibot/ (la página carga ../panel.js, como /emu/).
#   sh pibot/tools/build_emu.sh          después de generar build/gen (./build.sh, o build.py generate())
# Con emcc (Emscripten, como web/emu/build.sh): el .wasm de la página. Sin emcc (o con PIBOT_ZIG=1), con zig (WASI,
# ZIG=ruta): un .wasm para las pruebas en Node (pibot/tests/emu_test.mjs), que le dan las funciones de WASI; la
# página no las da.
set -e
cd "$(dirname "$0")/../.."
[ -f build/gen/felucca_tables.h ] || { echo "pibot emu: falta build/gen"; exit 1; }
VERSION=$(sed -n 's/^#define FELUCCA_VERSION "\([^"]*\)".*/\1/p' firmware/src/felucca.c)
PIBOT_VERSION=$(tr -d ' \r\n' < pibot/VERSION)
OUT=build/pibot
mkdir -p "$OUT/fonts"
# la fuente de Skiff con las letras de πbot (á é í ó ú ñ ¿ ¡ × ∞), antes que la de build/gen
[ build/pibot-gen/ui_fonts.h -nt pibot/tools/gen_font.py ] || "${PYTHON:-python3}" pibot/tools/gen_font.py build/pibot-gen/ui_fonts.h
# (Port 31) los textos en inglés: del diccionario del prototipo (pibot/i18n/strings.json) a un encabezado C
"${PYTHON:-python3}" pibot/tools/gen_strings.py pibot/i18n/strings.json build/pibot-gen/pibot_strings.h
# el navegador corre un núcleo; el FM-1, dos (16 voces, CPU2_DEFAULT): el simulador cuenta las voces del FM-1
set -- -O2 -ffp-contract=off -std=gnu99 -w -DPIBOT=1 -DVOICES_1CORE=16u "-DFELUCCA_VERSION=\"$VERSION\"" "-DPIBOT_VERSION=\"$PIBOT_VERSION\"" \
    -Ibuild/pibot-gen -Ibuild/gen -Ifirmware/src -Ipibot/core \
    web/emu/felucca_web.c pibot/core/pivot_core.c pibot/core/pivot_gen.c pibot/core/pivot_drum.c
if command -v emcc >/dev/null 2>&1 && [ -z "$PIBOT_ZIG" ]; then
    emcc "$@" --no-entry -sSTANDALONE_WASM -sSTACK_SIZE=1048576 -sINITIAL_MEMORY=33554432 -sFILESYSTEM=0 \
        -o "$OUT/felucca.wasm"
else
    STUB=build/pibot-wasistub
    mkdir -p "$STUB/sys"
    # hostsim.c incluye <sys/wait.h> y usa fork/pipe en sus pruebas; el simulador nunca los llama
    cat > "$STUB/sys/wait.h" <<'EOF'
#ifndef WASI_WAIT_STUB
#define WASI_WAIT_STUB
static inline int pipe(int *f) { (void)f; return -1; }
static inline int fork(void) { return -1; }
static inline int waitpid(int p, int *s, int o) { (void)p; (void)s; (void)o; return -1; }
#define WIFEXITED(s) 1
#define WEXITSTATUS(s) 0
#endif
EOF
    "${ZIG:-zig}" cc --target=wasm32-wasi -I"$STUB" "$@" \
        -mexec-model=reactor -Wl,--export-dynamic -Wl,--initial-memory=33554432 -Wl,-z,stack-size=1048576 \
        -o "$OUT/felucca.wasm"
fi
# (Port 29) el pie de la página: el de πbot (pibot/web/footer.html: πbot, su versión pibot/VERSION y su autor, con los
# créditos de Skiff, Felucca y X0X); sin los enlaces a las páginas de Skiff que este sitio no tiene (Install, Editor,
# Learn)
awk -v F=pibot/web/footer.html '/<footer>/ { while ((getline l < F) > 0) print l; skip = 1 } !skip { print } /<\/footer>/ { skip = 0 }' \
    web/emu/index.html |
sed -e "s/@VERSION@/$VERSION/g" -e "s/@PREVIEW@/ (preview)/g" -e "s/@PIBOT_VERSION@/$PIBOT_VERSION/g" \
    -e 's/const STORE = "skiff-emu-flash"/const STORE = "pibot-emu-flash"/' \
    -e 's|<title>Try Skiff</title>|<title>πbot (Skiff)</title>|' > "$OUT/index.html"
grep -q '"pibot-emu-flash"' "$OUT/index.html" || { echo "pibot emu: no cambió la clave de guardado de la página"; exit 1; }
grep -q "πbot $PIBOT_VERSION" "$OUT/index.html" || { echo "pibot emu: no cambió el pie de la página"; exit 1; }
if grep -q -e 'webapp/' -e '\.\./learn/' "$OUT/index.html"; then echo "pibot emu: quedan enlaces a páginas de Skiff"; exit 1; fi
cp web/emu/worklet.js "$OUT/"
cp web/panel.js build/
cp web/emu/fonts/DotGothic16-subset.woff web/emu/fonts/OFL.txt "$OUT/fonts/"
echo "pibot emu: $OUT ($(wc -c < "$OUT/felucca.wasm" | tr -d ' ') B wasm, $VERSION)"
