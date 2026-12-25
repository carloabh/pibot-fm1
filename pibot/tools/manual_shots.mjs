// Las capturas de pibot/docs/MANUAL.md, sacadas del simulador (build/pibot/felucca.wasm, pibot/tools/build_emu.sh).
//   node pibot/tools/manual_shots.mjs [CARPETA] [FILTRO]
// CARPETA: dónde quedan (sin ella, pibot/docs/manual). FILTRO: sólo las escenas cuyo nombre lo contiene.
// Cada escena parte de un simulador recién encendido. Junto a cada captura imprime el pie (K1–K4) y los textos que
// dibuja la pantalla: de ahí salen los nombres del manual.
import fs from "fs";
import zlib from "zlib";

const out = process.argv[2] || "pibot/docs/manual", only = process.argv[3] || "";
const mod = new WebAssembly.Module(fs.readFileSync("build/pibot/felucca.wasm"));
const WHITE = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26], BLACK = [1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25];
const FX = 0, SEL = 1, ENV = 2, LFO = 3, EDIT = 4, GLO = 5, HOME = 6, SAVE = 7, ARP = 8, SEQ = 9, PLAY = 10, REC = 11, DN = 12, UP = 13;
const SELECT = 0, ALGO = 1, PRESETS = 2, K1 = 3, K2 = 4, K3 = 5, K4 = 6;
fs.mkdirSync(out, { recursive: true });

function boot() {
  const wasi = new Proxy({}, { get: () => () => 0 });
  const ex = new WebAssembly.Instance(mod, { wasi_snapshot_preview1: wasi, env: wasi }).exports, mem = ex.memory;
  if (ex._initialize) ex._initialize();
  ex.web_nor_erase();
  ex.web_boot();
  let keys = 0;
  const e = { ex };
  e.wait = (ms) => { for (let n = Math.round(ms * ex.web_sample_rate() / 1000); n > 0; n -= 128) ex.web_render(Math.min(128, n)); };
  e.str = (p) => { const m = new Uint8Array(mem.buffer); let q = p; while (m[q]) q++; return Buffer.from(m.subarray(p, q)).toString("utf8"); };
  e.hold = (...b) => { ex.web_buttons(b.reduce((a, x) => a | 1 << x, 0)); e.wait(60); };
  e.tap = (b) => { e.hold(b); e.hold(); };
  e.sel = (b) => { e.hold(SEL); e.hold(SEL, b); e.hold(SEL); e.hold(); };
  e.turn = (k, n) => { for (let i = 0; i < Math.abs(n); i++) { ex.web_enc(k, Math.sign(n)); e.wait(40); } };
  e.down = (k) => { keys |= 1 << k; ex.web_keys(keys); };
  e.up = (k) => { keys &= ~(1 << k); ex.web_keys(keys); };
  e.key = (k, ms = 100) => { e.down(k); e.wait(ms); e.up(k); e.wait(60); };
  e.foot = (k) => e.str(ex.web_pb_foot(k));
  e.scr = () => ex.web_pb_scr();
  e.home = (p) => { e.tap(HOME); for (let i = 0; i < 6 && e.scr() !== p; i++) e.tap(HOME); };
  e.arp = (p) => { e.tap(ARP); for (let i = 0; i < 5 && ex.web_pb_arp(5) !== p; i++) e.tap(ARP); };
  e.glo = (p) => { e.tap(GLO); for (let i = 0; i < 5 && ex.web_pb_gpage() !== p; i++) e.tap(GLO); };
  e.grp = (g) => { for (let i = 0; i < 5 && ex.web_pb_grp() !== g; i++) e.turn(SELECT, 1); };
  e.until = (k, f, max = 60) => { for (let i = 0; i < max && !f(); i++) e.turn(k, 1); if (!f()) throw new Error("no llega: " + f); };
  e.rec = (i) => { e.hold(REC); e.wait(420); e.key(WHITE[i - 1], 60); e.hold(); };
  e.calm = () => e.wait(2600);                       // que se vayan el aviso y el resalte de la perilla
  e.shot = (name) => {
    const fb = new Uint16Array(mem.buffer, ex.web_screen(), 240 * 240).slice(), raw = Buffer.alloc(240 * 721);
    for (let y = 0; y < 240; y++) for (let x = 0; x < 240; x++) {
      const v = fb[y * 240 + x], c = (v & 255) << 8 | v >> 8, o = y * 721 + 1 + x * 3;
      raw[o] = (c >> 11 & 31) * 255 / 31; raw[o + 1] = (c >> 5 & 63) * 255 / 63; raw[o + 2] = (c & 31) * 255 / 31;
    }
    const chunk = (t, d) => { const h = Buffer.alloc(8), f = Buffer.alloc(4); h.writeUInt32BE(d.length); h.write(t, 4); f.writeUInt32BE(zlib.crc32(Buffer.concat([h.subarray(4), d]))); return Buffer.concat([h, d, f]); };
    const ih = Buffer.alloc(13); ih.writeUInt32BE(240); ih.writeUInt32BE(240, 4); ih[8] = 8; ih[9] = 2;
    fs.writeFileSync(`${out}/${name}.png`, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", ih), chunk("IDAT", zlib.deflateSync(raw)), chunk("IEND", Buffer.alloc(0))]));
    const t = []; ex.web_pb_seen_redraw(); for (let i = 0; ex.web_pb_seen(i); i++) t.push(e.str(ex.web_pb_seen(i)));
    console.log(`${name}\n  ${[0, 1, 2, 3].map(e.foot).join(" | ")}\n  ${t.join(" ¦ ")}`);
  };
  return e;
}
let bad = 0;
const scene = (names, f, demo = true) => {
  if (!names.includes(only)) return;
  const e = boot();
  try { if (demo) { e.wait(2800); e.ex.web_pb_factory(0); e.wait(200); } f(e); } catch (x) { bad++; console.log(`FALLA ${names}: ${x.stack}`); }
};

scene("00-arranque 01-home-nueva", (e) => { e.wait(1500); e.shot("00-arranque"); e.wait(1400); e.shot("01-home-nueva"); }, false);
scene("02-home-tocando", (e) => { e.tap(PLAY); e.wait(4200); e.shot("02-home-tocando"); });
scene("03-home-modo 04-home-bloqueada", (e) => {
  e.grp(1); e.calm(); e.shot("03-home-modo");
  e.turn(K3, 1); e.grp(0); e.calm(); e.turn(K3, 1); e.shot("04-home-bloqueada");
});
scene("05-home-agregar", (e) => { e.until(K1, () => e.ex.web_pb_row() === e.ex.web_pb_npart()); e.turn(K2, 1); e.calm(); e.shot("05-home-agregar"); });
scene("06-home-borrar", (e) => { e.turn(K1, 2); e.grp(2); e.turn(K2, 1); e.calm(); e.shot("06-home-borrar"); });
scene("07-sel-mantenido", (e) => { e.hold(SEL); e.wait(900); e.shot("07-sel-mantenido"); });
scene("08-pivote 09-pivote-tipo", (e) => { e.home(1); e.calm(); e.shot("08-pivote"); e.until(K3, () => e.foot(2).includes("ii–V"), 8); e.wait(300); e.shot("09-pivote-tipo"); });
scene("10-bateria 11-bateria-todas", (e) => { e.home(2); e.until(K2, () => e.foot(1).includes("shoeg")); e.calm(); e.shot("10-bateria"); e.tap(UP); e.wait(200); e.shot("11-bateria-todas"); });
scene("12-loop-rueda 13-loop-grabando", (e) => {
  e.home(3); e.ex.web_pl_set(2, 0); e.wait(150); e.tap(REC); e.tap(PLAY);
  e.wait(1500); for (const k of [7, 9, 11]) { e.key(WHITE[k], 350); e.wait(300); }
  e.down(WHITE[9]); e.wait(300); e.shot("13-loop-grabando"); e.up(WHITE[9]);
  e.tap(PLAY); e.tap(REC); e.wait(300);
  e.ex.web_pl_set(2, 0); e.tap(PLAY); e.wait(4200); e.shot("12-loop-rueda");
});
scene("14-loop-rollo", (e) => {
  e.home(3); e.ex.web_pl_set(2, 0); e.wait(150); e.tap(UP); e.tap(REC); e.tap(PLAY); e.wait(700);
  for (const k of [7, 9, 11, 9, 8]) { e.key(WHITE[k], 380); e.wait(220); }
  e.tap(PLAY); e.tap(REC); e.calm(); e.turn(K1, 1); e.wait(1800); e.shot("14-loop-rollo");
});
scene("15-rec-lista", (e) => { e.hold(REC); e.wait(500); e.shot("15-rec-lista"); });
scene("16-seq 17-seq-seccion 18-seq-manera 19-seq-bajo 20-seq-nc", (e) => {
  e.tap(SEQ); e.calm(); e.shot("16-seq");
  e.turn(K1, -e.ex.web_pb_csel() - 1); e.grp(0); e.calm(); e.shot("17-seq-seccion");
  e.turn(K1, 1); e.grp(1); e.calm(); e.turn(K4, 2); e.wait(200); e.shot("18-seq-manera");
  e.grp(2); e.calm(); e.turn(K3, 1); e.wait(200); e.shot("19-seq-bajo");
  e.turn(K1, 1); e.grp(1); e.until(K3, () => /N\.C\./.test(e.foot(2)), 4); e.calm(); e.shot("20-seq-nc");
});
scene("21-seq-nueva", (e) => { e.tap(SEQ); for (let i = 0; i < 13 && e.ex.web_pb_sprog() < e.ex.web_pb_nprog(); i++) e.tap(SEQ); e.calm(); e.shot("21-seq-nueva"); });
scene("22-seq-rec 23-seq-rec-fijo", (e) => {
  e.tap(SEQ); e.rec(1); e.down(WHITE[4]); e.wait(60); e.key(BLACK[0]); e.up(WHITE[4]); e.calm(); e.shot("22-seq-rec");
  e.turn(K1, -1); e.rec(2); e.calm(); e.shot("23-seq-rec-fijo");
});
scene("24-seq-rec-tiempo", (e) => {
  e.tap(SEQ); e.rec(3); e.tap(PLAY); for (let i = 0; i < 900 && !e.ex.web_playing(); i++) e.wait(10);
  e.wait(300); for (const [k, ms] of [[0, 1300], [3, 1000], [5, 700]]) e.key(WHITE[k], ms);
  e.down(WHITE[4]); e.wait(500); e.shot("24-seq-rec-tiempo");
});
scene("25-arp-patron 26-arp-ritmo 27-arp-detalle", (e) => {
  e.arp(0); e.turn(K1, 1); e.until(K2, () => /=up$/.test(e.foot(1)), 8); e.calm(); e.shot("25-arp-patron");
  e.turn(K1, 1); e.until(K3, () => /charl/.test(e.foot(2)), 20); e.wait(200); e.shot("26-arp-ritmo");
  e.turn(K1, -1); e.tap(ARP); e.until(K2, () => /2/.test(e.foot(1)), 6); e.wait(200); e.shot("27-arp-detalle");
});
const lines = (e) => { const c = (d) => 2 + (d + 24) * 3 + 1; e.ex.web_pb_fig_put(0, c(0)); e.ex.web_pb_fig_put(1, c(4)); };
scene("28-arp-lineas 30-arp-linea", (e) => {
  lines(e); e.arp(2); e.turn(K1, 2);
  e.tap(ARP); e.grp(1);
  for (let i = 0; i < 4; i++) { e.turn(K4, 1); e.tap(UP); e.wait(60); }
  e.grp(0);
  for (const n of [4, 2, 1]) { e.turn(K2, n); e.turn(K1, -1); }
  e.calm(); e.shot("30-arp-linea");
  e.arp(2); e.key(WHITE[0]); e.turn(K3, 1); e.calm(); e.shot("28-arp-lineas");
});
scene("29-arp-toma", (e) => { lines(e); e.arp(2); e.turn(K1, 2); e.tap(REC); e.wait(300); e.shot("29-arp-toma"); });
scene("31-edit-acordes 32-edit-bajo 33-edit-bateria 34-edit-loop", (e) => {
  e.tap(EDIT); e.until(SELECT, () => e.ex.web_pb_mv(6) === 0, 6); e.calm(); e.shot("31-edit-acordes");
  ["32-edit-bajo", "33-edit-bateria", "34-edit-loop"].forEach((n, i) => {
    e.turn(SELECT, 1); if (!i) e.until(PRESETS, () => /^Body|^Bright|=/.test(e.foot(1)), 5); e.calm(); e.shot(n);
  });
});
scene("35 36 37 38 39 40-fx", (e) => { e.tap(FX); ["35-fx-delay", "36-fx-reverb", "37-fx-modulacion", "38-fx-master", "39-fx-filtro", "40-fx-envios"].forEach((n, i) => { if (i) e.tap(FX); e.calm(); e.shot(n); }); });
scene("41-env-amplitud 42-env-filtro 43-env-instr", (e) => {
  e.tap(ENV); e.calm(); e.shot("41-env-amplitud");
  e.tap(ENV); e.turn(K1, 12); e.calm(); e.shot("42-env-filtro");
  e.grp(1); e.turn(K2, 1); e.calm(); e.shot("43-env-instr");
});
scene("44-lfo 45-lfo-grupo2 46-lfo-canales", (e) => {
  e.tap(LFO); e.turn(K3, 20); e.calm(); e.shot("44-lfo"); e.grp(1); e.calm(); e.shot("45-lfo-grupo2");
  e.tap(LFO); e.tap(LFO); e.calm(); e.shot("46-lfo-canales");
});
scene("47 48 49-glo-teclas 49b-glo-teclas-prestado 49c-glo-teclas-menor 51-glo", (e) => {
  e.glo(0); e.calm(); e.shot("47-glo-ajustes"); e.tap(GLO); e.calm(); e.shot("48-glo-pasos");
  e.tap(GLO); e.calm(); e.shot("49-glo-teclas");
  e.down(BLACK[10]); e.wait(300); e.shot("49b-glo-teclas-prestado"); e.up(BLACK[10]); e.wait(100);
  e.turn(K3, 1); e.calm(); e.shot("49c-glo-teclas-menor");
  e.tap(GLO); e.calm(); e.shot("51-glo-acerca");
});
scene("50-glo-teclas-melodia 79-teclas-escala", (e) => {
  e.ex.web_pb_set_mel(1); e.glo(2); e.calm(); e.shot("50-glo-teclas-melodia");
  e.turn(K2, 2); e.turn(K4, 1); e.calm(); e.shot("79-teclas-escala");
});
scene("52-save-canciones 53-save-guardada", (e) => {
  e.tap(SAVE); e.until(K2, () => /Save/.test(e.foot(1)), 4); e.tap(UP); e.wait(4000); e.shot("52-save-canciones");
  e.turn(K1, 2); e.tap(UP); e.wait(1900); e.shot("53-save-guardada");
});
scene("54-save-plantillas", (e) => { e.tap(SAVE); e.tap(SAVE); e.turn(K1, 1); e.calm(); e.shot("54-save-plantillas"); });
scene("55-aviso", (e) => { e.sel(SEQ); e.wait(100); e.shot("55-aviso"); });
scene("78-glo-mapa", (e) => { e.hold(GLO); e.wait(500); e.hold(); e.tap(SEQ); e.wait(200); e.shot("78-glo-mapa"); });
scene("82-bateria", (e) => { e.ex.web_pb_bat_set(588, 0); e.wait(30000); e.shot("82-bateria"); });
scene("83-open-sustain", (e) => { e.key(BLACK[8], 80); e.key(BLACK[9], 80); e.key(WHITE[0]); e.calm(); e.shot("83-open-sustain"); });
process.exitCode = bad ? 1 : 0;
