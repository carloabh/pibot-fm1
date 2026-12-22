#!/usr/bin/env python3
"""(Port 31) Los textos de pantalla en inglés para el firmware: de pibot/i18n/strings.json (el mismo diccionario del
prototipo, v4.61) a un encabezado C.
  python3 pibot/tools/gen_strings.py pibot/i18n/strings.json build/pibot-gen/pibot_strings.h
- PB_TRW: los pares (español, inglés) de «words», ordenados por sus bytes UTF-8 (strcmp), para buscar por bisección.
  Una clave «pantalla|texto» gana sobre la general (pibot_ui.c pb_tr_ctx da la pantalla).
- PB_TRT: las plantillas [español, inglés] con {} por cada parte variable, en el orden en que el prototipo las prueba:
  de la expresión regular más larga a la más corta (estable), como TPL en index.src.html.
- (0.76) Sólo entran las palabras que el firmware puede mostrar: las que aparecen dentro de algún texto entre comillas
  del código de πbot (pibot/app, pibot/core) o de Skiff (firmware/src). El resto es del prototipo (el generador, la
  interpretación, sonidos que ya no existen) y ocupaba unos 8 KB de flash. strings.json no cambia: el prototipo lo usa
  entero. Las plantillas entran todas."""
import json
import re
import sys
from pathlib import Path

src, out = Path(sys.argv[1]), Path(sys.argv[2])
d = json.loads(src.read_text(encoding="utf-8"))


def c_str(s):
    b = s.encode("utf-8")
    o, prev_hex = [], False
    for ch in b:
        if ch in (0x22, 0x5C):
            o.append("\\" + chr(ch))
            prev_hex = False
        elif 0x20 <= ch < 0x7F and not (prev_hex and chr(ch) in "0123456789abcdefABCDEF"):
            o.append(chr(ch))
            prev_hex = False
        else:
            o.append("\\x%02X" % ch)
            prev_hex = True
    return '"' + "".join(o) + '"'


ROOT = Path(__file__).resolve().parents[2]


def c_literals():                                # los textos entre comillas del firmware, sin comentarios; "a" "b" juntos
    lit = re.compile(r'"((?:[^"\\\n]|\\.)*)"((?:\s*"(?:[^"\\\n]|\\.)*")*)')
    one = re.compile(r'"((?:[^"\\\n]|\\.)*)"')

    def dec(t):
        b, i = bytearray(), 0
        while i < len(t):
            if t[i] == "\\" and i + 1 < len(t):
                n = t[i + 1]
                if n == "x":
                    j, h = i + 2, ""
                    while j < len(t) and len(h) < 2 and t[j] in "0123456789abcdefABCDEF":
                        h, j = h + t[j], j + 1
                    b.append(int(h, 16))
                    i = j
                    continue
                b += {"n": b"\n", "t": b"\t", "0": b"\0"}.get(n, n.encode("utf-8"))
                i += 2
                continue
            b += t[i].encode("utf-8")
            i += 1
        return b.decode("utf-8", "replace")

    out = []
    files = [*sorted((ROOT / "pibot" / "app").glob("*.c")), *sorted((ROOT / "pibot" / "core").glob("*.c")),
             *sorted((ROOT / "firmware" / "src").glob("*.[ch]"))]
    for f in files:
        t = f.read_text(encoding="utf-8", errors="replace")
        t = re.sub(r"/\*.*?\*/", " ", t, flags=re.S)
        t = re.sub(r"//[^\n]*", " ", t)
        for m in lit.finditer(t):
            out.append("".join(dec(x) for x in one.findall(m.group(0))))
    return "\n".join(out)


blob = c_literals()
every = d["words"].items()
kept = {k: v for k, v in every if (k.split("|", 1)[1] if "|" in k[1:] else k) in blob}
words = sorted(kept.items(), key=lambda kv: kv[0].encode("utf-8"))


def re_src(a):                                   # como el prototipo: '^' + escapado + '$', {} → (.+?)
    return "^" + re.sub(r"[.*+?^$()|\[\]\\]", lambda m: "\\" + m.group(0), a).replace("{}", "(.+?)") + "$"


tpl = sorted(d["templates"], key=lambda t: -len(re_src(t[0])))
L = ["/* generado por pibot/tools/gen_strings.py desde pibot/i18n/strings.json: no editar */",
     "static const struct { const char *es, *en; } PB_TRW[] = {"]
L += ["    {%s, %s}," % (c_str(a), c_str(b)) for a, b in words]
L += ["};", "static const struct { const char *es, *en; } PB_TRT[] = {"]
L += ["    {%s, %s}," % (c_str(a), c_str(b)) for a, b in tpl]
L += ["};", "#define PB_NTRW (sizeof PB_TRW / sizeof PB_TRW[0])", "#define PB_NTRT (sizeof PB_TRT / sizeof PB_TRT[0])", ""]
out.parent.mkdir(parents=True, exist_ok=True)
out.write_text("\n".join(L), encoding="utf-8")
print("pibot strings: %d palabras (%d del prototipo, fuera), %d plantillas -> %s" % (len(words), len(every) - len(words),
                                                                                      len(tpl), out))
