#!/bin/sh
# Compila el simulador de navegador de Skiff (web/emu) sin Emscripten: clang + wasi-libc.
# Sirve cuando no se puede instalar emsdk. Con Emscripten, usar el web/emu/build.sh original.
#   Requisitos (Ubuntu/Debian): apt install clang wasi-libc libclang-rt-18-dev-wasm32
#   Uso, desde la raíz de Skiff (después de generar build/gen, ver abajo):
#     sh pibot/tools/build_emu_wasi.sh
#     python3 -m http.server -d build 8790     # abrir http://localhost:8790/emu/
# build/gen sin el compilador de JieLi:
#     python3 -c "import importlib.util as u; s=u.spec_from_file_location('b','tools/build.py'); b=u.module_from_spec(s); s.loader.exec_module(b); b.generate()"
set -e
SYS=${WASI_SYSROOT:-/tmp/wasi}
STUB=${WASI_STUB:-/tmp/wasistub}
mkdir -p "$SYS/include" "$SYS/lib" "$STUB/sys"
[ -e "$SYS/include/wasm32-wasi" ] || ln -s /usr/include/wasm32-wasi "$SYS/include/wasm32-wasi"
[ -e "$SYS/lib/wasm32-wasi" ] || ln -s /usr/lib/wasm32-wasi "$SYS/lib/wasm32-wasi"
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
VERSION=$(sed -n 's/^#define FELUCCA_VERSION "\([^"]*\)".*/\1/p' firmware/src/felucca.c)
SRC=${EMU_SRC:-web/emu/felucca_web.c}
mkdir -p build/emu/fonts
clang --target=wasm32-wasi --sysroot="$SYS" -isystem "$STUB" -O2 -ffp-contract=off -std=gnu99 -w \
    "-DFELUCCA_VERSION=\"$VERSION\"" ${EMU_CFLAGS:-} -Ibuild/gen -Ifirmware/src -Ipibot/core \
    -mexec-model=reactor -Wl,--export-dynamic -Wl,-z,stack-size=1048576 -Wl,--initial-memory=33554432 \
    -o build/emu/felucca.wasm "$SRC" ${EMU_EXTRA:-}
sed -e "s/@VERSION@/$VERSION/g" -e "s/@PREVIEW@/ (preview)/g" web/emu/index.html > build/emu/index.html
cp web/emu/worklet.js build/emu/
cp web/panel.js build/
cp web/emu/fonts/DotGothic16-subset.woff web/emu/fonts/OFL.txt build/emu/fonts/
echo "emu: build/emu ($(wc -c < build/emu/felucca.wasm | tr -d ' ') B wasm, $VERSION)"
