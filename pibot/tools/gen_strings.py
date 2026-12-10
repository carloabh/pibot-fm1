#!/usr/bin/env python3
"""(Port 31) Los textos de pantalla en inglés para el firmware: de pibot/i18n/strings.json (el mismo diccionario del
prototipo, v4.61) a un encabezado C.
  python3 pibot/tools/gen_strings.py pibot/i18n/strings.json build/pibot-gen/pibot_strings.h
- PB_TRW: los pares (español, inglés) de «words», ordenados por sus bytes UTF-8 (strcmp), para buscar por bisección.
  Una clave «pantalla|texto» gana sobre la general (pibot_ui.c pb_tr_ctx da la pantalla).
- PB_TRT: las plantillas [español, inglés] con {} por cada parte variable, en el orden en que el prototipo las prueba:
  de la expresión regular más larga a la más corta (estable), como TPL en index.src.html."""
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


words = sorted(d["words"].items(), key=lambda kv: kv[0].encode("utf-8"))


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
print("pibot strings: %d palabras, %d plantillas -> %s" % (len(words), len(tpl), out))
