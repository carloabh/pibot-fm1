#!/usr/bin/env python3
"""Las fuentes de Skiff (tools/gen_aa_font.py, preset barlow-condensed) con las letras que πbot escribe: vocales con
acento, ñ, ¿ ¡ × ° ø ª º ½ (Latin-1, por su código), ∞ — – − › (códigos 0x87, 0x97, 0x96, 0x95, 0x9B en el firmware; pibot/app/pibot_ui.c pb_txt convierte el
UTF-8 a estos códigos). Sólo para la compilación de πbot: Skiff sigue con las suyas.
  python3 pibot/tools/gen_font.py build/pibot-gen/ui_fonts.h
Sin Raqm (Pillow en Windows), los rasgos tipográficos que pide gen_aa_font se omiten: sirve para probar en local; en
GitHub (con Raqm) la fuente sale como la de Skiff más las letras nuevas."""
import importlib.util
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("gen_aa_font", ROOT / "tools" / "gen_aa_font.py")
sys.path.insert(0, str(ROOT / "tools"))
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)

ES = "áéíóúñÁÉÍÓÚÑ¿¡×°øªº½∞—–−›"
g.EXTRAS = g.EXTRAS + [ord(c) for c in ES]
g.CODE = {**g.CODE, 0x221E: 0x87, 0x2014: 0x97, 0x2013: 0x96, 0x2212: 0x95, 0x203A: 0x9B}

from PIL import ImageFont, features                   # noqa: E402
if not features.check("raqm"):
    for name in ("getlength", "getbbox", "getmask", "getmask2"):
        orig = getattr(ImageFont.FreeTypeFont, name)

        def wrap(self, *a, _o=orig, **k):
            k.pop("features", None)
            if k.get("layout_engine") is None:
                k.pop("layout_engine", None)
            return _o(self, *a, **k)
        setattr(ImageFont.FreeTypeFont, name, wrap)

# (Port 34, v4.65) una cara chica, X, sólo con K y los dígitos: el «K1» del pie va chico y el rótulo a su lado, así
# caben 7 letras sin encoger
_preset = g.preset


def preset_x(name):
    faces = _preset(name)
    md = faces[0][1]
    return faces + [("X", md, 10, (48, 57), [ord("K")], 0.0, g.PHASES)]


g.preset = preset_x

out = sys.argv[1] if len(sys.argv) > 1 else "build/pibot-gen/ui_fonts.h"
Path(out).parent.mkdir(parents=True, exist_ok=True)
sys.argv = [sys.argv[0], out, "--preset", "barlow-condensed"]
g.main()
