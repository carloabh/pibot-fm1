// El simulador con πbot (build/pibot/felucca.wasm, pibot/tools/build_emu.sh) en Node, como lo corre la página.
//   node pibot/tests/emu_test.mjs [build/pibot/felucca.wasm] [CARPETA_CAPTURAS]
// Comprueba: arranca; una blanca toca un acorde de πbot (≥ 3 notas, el bajo en el grado de la tonalidad); una negra con
// la blanca apretada cambia el acorde sin re-atacar (sólo entran las notas nuevas); inv1 cambia el bajo; una negra sola
// no suena; el sostén mantiene el acorde al soltar la blanca y lo apaga al soltarse; PLAY toca la canción (acordes y
// batería) y STOP la detiene. Con CARPETA_CAPTURAS guarda la pantalla en PNG.
// El .wasm de zig (WASI) pide funciones de WASI: aquí se le dan vacías (el simulador no las usa).
import fs from "fs";
import zlib from "zlib";

const wasmPath = process.argv[2] || "build/pibot/felucca.wasm", shots = process.argv[3];
const bytes = fs.readFileSync(wasmPath);
const B = { PLAY: 10 };
const WHITE = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26];   // posición de cada blanca (semitonos desde F3)
const BLACK = [1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25];                       // 7, 9, sus4, inv1, inv2, 6/9, #11, sus2, abierto, sostén, prest.
let fails = 0;
const check = (what, ok, info = "") => { console.log(`pibot: ${what.padEnd(64)} ${ok ? "ok" : "FAIL"} ${info}`); if (!ok) fails++; };

const wasi = new Proxy({}, { get: () => () => 0 });
const { instance } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: wasi, env: wasi });
const ex = instance.exports, mem = ex.memory;
if (ex._initialize) ex._initialize();
ex.web_nor_erase();
ex.web_boot();

let peak = 0;
const render = (ms) => {
  const n = Math.round(ms * ex.web_sample_rate() / 1000);
  peak = 0;
  for (let k = 0; k < n; k += 128) {
    const m = Math.min(128, n - k);
    ex.web_render(m);
    const l = new Float32Array(mem.buffer, ex.web_out_l(), m), r = new Float32Array(mem.buffer, ex.web_out_r(), m);
    for (let i = 0; i < m; i++) peak = Math.max(peak, Math.abs(l[i]), Math.abs(r[i]));
  }
  return peak;
};
let keys = 0;
const keyDown = (pos) => { keys |= 1 << pos; ex.web_keys(keys); };
const keyUp = (pos) => { keys &= ~(1 << pos); ex.web_keys(keys); };
const last = () => { const p = ex.web_pb_last(), b = new Uint8Array(mem.buffer, p, 9); return Array.from(b.slice(1, 1 + b[0])); };
const png = (name) => {
  if (!shots) return;
  const fb = new Uint16Array(mem.buffer, ex.web_screen(), 240 * 240), raw = Buffer.alloc(240 * (1 + 240 * 3));
  for (let y = 0; y < 240; y++) {
    raw[y * 721] = 0;
    for (let x = 0; x < 240; x++) {
      const v = fb[y * 240 + x], c = ((v & 0xFF) << 8) | (v >> 8), o = y * 721 + 1 + x * 3;   // el panel recibe el byte alto primero
      raw[o] = ((c >> 11) & 31) * 255 / 31; raw[o + 1] = ((c >> 5) & 63) * 255 / 63; raw[o + 2] = (c & 31) * 255 / 31;
    }
  }
  const crc = (buf) => { let c = ~0; for (const b of buf) { c ^= b; for (let k = 0; k < 8; k++) c = (c >>> 1) ^ (0xEDB88320 & -(c & 1)); } return ~c >>> 0; };
  const chunk = (t, d) => { const h = Buffer.alloc(8), f = Buffer.alloc(4); h.writeUInt32BE(d.length); h.write(t, 4); f.writeUInt32BE(crc(Buffer.concat([h.subarray(4), d]))); return Buffer.concat([h, d, f]); };
  const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(240); ihdr.writeUInt32BE(240, 4); ihdr[8] = 8; ihdr[9] = 2;
  fs.mkdirSync(shots, { recursive: true });
  fs.writeFileSync(`${shots}/${name}.png`, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", ihdr), chunk("IDAT", zlib.deflateSync(raw)), chunk("IEND", Buffer.alloc(0))]));
};

// ---- arranque
{
  const fb = new Uint16Array(mem.buffer, ex.web_screen(), 240 * 240);
  png("00-encendido");
  check("Port 42: al encender, sin la portada de Skiff (la pantalla lisa hasta el logo de πbot)", fb.every((v) => v === fb[0]));
}
render(1500);
check("arranca en silencio", peak < 0.01, `pico ${peak.toFixed(3)}`);
check("al encender: la pantalla de arranque", ex.web_pb_boot() === 1);
png("0-arranque");
render(1300);
check("a los 2,6 s se va sola", ex.web_pb_boot() === 0);
png("1-inicio");
// (Port 37) el comienzo limpio: una sección vacía (Verso) en C, sin batería; PLAY no toca acordes. Las pruebas que
// siguen usan la demo de fábrica (SAVE › canciones 1), cargada como la carga SAVE
{ const cs0 = (p) => { const m = new Uint8Array(mem.buffer); let e = p; while (m[e]) e++; return Buffer.from(m.subarray(p, e)).toString("utf8"); };
check("al encender por primera vez: canción «Nueva», una sección vacía en C, sin batería", cs0(ex.web_pb_song_name()) === "New" && ex.web_pb_npart() === 1 && ex.web_pb_tonic() === 0 && (ex.web_pb_part_drum(0) & 31) === 0, `${cs0(ex.web_pb_song_name())} ${ex.web_pb_npart()} partes`); }
keyDown(WHITE[0]); render(300);
{ const c0 = last(); check("… y la 1ª blanca ya toca C (el teclado no necesita canción)", c0.length >= 3 && c0[0] % 12 === 0, JSON.stringify(c0)); }
keyUp(WHITE[0]); render(600);
ex.web_pb_factory(0); render(200);

// ---- una blanca: el acorde del grado I de la tonalidad de la parte
const tonic = ex.web_pb_tonic();
keyDown(WHITE[0]);
render(300);
const c1 = last();
check("la 1ª blanca toca un acorde (≥ 3 notas)", c1.length >= 3, JSON.stringify(c1));
check("su bajo es la tónica de la parte", c1.length && c1[0] % 12 === tonic, `tónica ${tonic}`);
check("suena", peak > 0.02, `pico ${peak.toFixed(3)}`);

// ---- con la blanca apretada, la negra «7» suma la séptima sin re-atacar
let ons = ex.web_pb_ons();
keyDown(BLACK[0]);
render(200);
const c7 = last(), added = c7.filter((x) => !c1.includes(x)).length;
check("«7» con la blanca: el acorde cambia", c7.length > c1.length || added > 0, JSON.stringify(c7));
check("«7» no re-ataca: sólo entran las notas nuevas", ex.web_pb_ons() - ons === added, `${ex.web_pb_ons() - ons} encendidas, ${added} nuevas`);
keyUp(BLACK[0]);
render(200);
check("soltar «7» vuelve al acorde base", JSON.stringify(last()) === JSON.stringify(c1), JSON.stringify(last()));

// ---- inv1 cambia el bajo
keyDown(BLACK[3]);
render(200);
const ci = last();
check("inv1 con la blanca: otro bajo", ci.length && ci[0] % 12 !== c1[0] % 12, JSON.stringify(ci));
keyUp(BLACK[3]);
keyUp(WHITE[0]);
render(2500); render(500);
check("al soltar, se apaga", peak < 0.05, `pico ${peak.toFixed(3)}`);
check("0.48: sin nada sonando, el encabezado no muestra acorde", new Uint8Array(mem.buffer)[ex.web_pb_now_chord()] === 0);

// ---- una negra sola no suena
ons = ex.web_pb_ons();
keyDown(BLACK[1]);
render(300);
check("una negra sola no suena", ex.web_pb_ons() === ons);
keyUp(BLACK[1]);
render(100);

// ---- el sostén
keyDown(BLACK[9]);
keyDown(WHITE[4]);
render(200);
keyUp(WHITE[4]);
render(600);
check("sostén: el acorde sigue al soltar la blanca", peak > 0.02, `pico ${peak.toFixed(3)}`);
png("2-sosten");
{ const m = new Uint8Array(mem.buffer), p = ex.web_pb_now_chord(); let e = p; while (m[e]) e++;
  const nm = Buffer.from(m.subarray(p, e)).toString("utf8");
  check("0.48: el encabezado muestra el acorde de la blanca (G, el V de C)", nm === "G", nm); }
keyUp(BLACK[9]);
render(2500); render(500);
check("al soltar el sostén, se apaga", peak < 0.05, `pico ${peak.toFixed(3)}`);

// ---- (Port 21) el teclado en la práctica: un acorde a la vez, gracia de los modificadores, voces
const chordVoices = () => ex.web_pb_voices(4);
keyDown(WHITE[0]); render(300);
const cI = last();
keyDown(WHITE[4]); render(300);
const cV = last();
check("legato: la blanca nueva manda (otro acorde)", cV.length >= 3 && cV[0] !== cI[0], JSON.stringify(cV));
check("legato: un solo acorde sonando, no dos encimados", chordVoices() <= cV.length, `${chordVoices()} voces, el acorde ${cV.length}`);
keyUp(WHITE[4]); render(300);
check("al soltar la nueva vuelve la que sigue apretada", JSON.stringify(last().slice(0, 1)) === JSON.stringify(cI.slice(0, 1)) && chordVoices() > 0, JSON.stringify(last()));
keyUp(WHITE[0]); render(2500); render(500);
check("y al soltarla, silencio", peak < 0.05, `pico ${peak.toFixed(3)}`);
keyDown(WHITE[0]); render(300); keyDown(WHITE[4]); render(300);
ons = ex.web_pb_ons();
keyUp(WHITE[4]); render(30); keyUp(WHITE[0]); render(300);
check("soltar las dos casi juntas: la anterior no vuelve a sonar (sin fantasma)", ex.web_pb_ons() === ons, `${ex.web_pb_ons() - ons} encendidas`);
render(2500);
keyDown(BLACK[0]); render(100);
ons = ex.web_pb_ons();
keyDown(WHITE[0]); render(6);
check("con la negra ya apretada, la blanca suena sin esperar la gracia", ex.web_pb_ons() > ons, `${ex.web_pb_ons() - ons} encendidas en 6 ms (la gracia es 12)`);
keyUp(WHITE[0]); keyUp(BLACK[0]); render(2500);
ons = ex.web_pb_ons();
keyDown(WHITE[0]); render(4); keyDown(BLACK[0]); render(300);
const cg = last();
check("gracia: la «7» 4 ms después entra en el acorde", cg.length === c7.length, JSON.stringify(cg));
check("gracia: sin re-atacar (cada nota una vez)", ex.web_pb_ons() - ons === cg.length, `${ex.web_pb_ons() - ons} encendidas`);
keyUp(WHITE[0]); keyUp(BLACK[0]); render(2500);
keyDown(BLACK[3]); keyDown(WHITE[0]); render(300);
ons = ex.web_pb_ons();
keyUp(BLACK[3]); render(20); keyUp(WHITE[0]); render(300);
check("soltar inv1 y la blanca casi juntas: sin notas fantasma", ex.web_pb_ons() === ons, `${ex.web_pb_ons() - ons} encendidas`);
render(2500);
keyDown(BLACK[3]); keyDown(BLACK[4]); keyDown(WHITE[7]); render(300);
const c3 = last();
keyUp(BLACK[4]); render(300);
const c31 = last();
keyUp(BLACK[3]); render(300);
const c30 = last();
check("inv1 + inv2 en una séptima: la tercera inversión (otro bajo)", c3[0] % 12 !== c31[0] % 12 && c3[0] % 12 !== c30[0] % 12, `${c3[0]} ${c31[0]} ${c30[0]}`);
check("soltar inv2 con inv1 apretada deja la primera (no la fundamental)", c31[0] % 12 !== c30[0] % 12, `${c31[0]} ${c30[0]}`);
keyUp(WHITE[7]); render(2500);
check("16 voces, como el FM-1 con dos núcleos", ex.web_pb_voices(3) === 16);
ex.web_pb_snd_set(0, 1, 0); render(300);       // EP (FM6: 6 voces)
const k0 = ex.web_pb_voices(1) + ex.web_pb_voices(2);
for (const b of [0, 1, 6, 8]) keyDown(BLACK[b]);
keyDown(WHITE[0]); render(400);
const cf = last();
check("FM6: un acorde 7 9 #11 abierto cabe en sus 6 voces (se eligen; el bajo en su pista)", cf.length - 1 <= 6 && chordVoices() === cf.length - 1 && ex.web_pb_voices(6) === 1, `${JSON.stringify(cf)} · ${chordVoices()} voces`);
check("FM6: ninguna voz quitada al azar", ex.web_pb_voices(1) + ex.web_pb_voices(2) === k0, `${ex.web_pb_voices(1) + ex.web_pb_voices(2) - k0}`);
keyUp(WHITE[0]); for (const b of [0, 1, 6, 8]) keyUp(BLACK[b]);
render(2500);
{ // (0.74) con pocas voces (VOX LEAD: VOICE, 4), la novena pedida no se quita: se van la quinta y las más agudas que no
  // son colores (antes la novena se iba después de la fundamental)
  ex.web_pb_snd_set(0, 9, 3); render(300);
  for (const b of [0, 1, 5, 6]) keyDown(BLACK[b]);
  keyDown(WHITE[0]); render(400);
  const cv = last(), up = cv.slice(1).map((x) => x % 12);
  check("0.74: 7 9 6/9 #11 con 4 voces: quedan la 9ª, la 6ª y la #11 (los colores pedidos)", up.length <= 4 && up.includes(2) && up.includes(9) && up.includes(6), JSON.stringify(cv));
  keyUp(WHITE[0]); for (const b of [0, 1, 5, 6]) keyUp(BLACK[b]);
  render(2500);
}
ex.web_pb_snd_set(0, 0, 0); render(300);

// ---- (Port 22) las canciones de fábrica traen batería; la fuerza sigue la energía de la parte
for (let s = 0; s < 5; s++) { ex.web_pb_factory(s); check(`canción de fábrica ${s}: con batería en todas sus partes`, Array.from({ length: ex.web_pb_npart() }, (_, i) => ex.web_pb_part_drum(i) & 31).every((d) => d > 0)); }
ex.web_pb_factory(0); render(100);

// ---- PLAY: la canción de fábrica, acordes y batería
ex.web_pb_test_drums(2);   // (todas las partes con rock, para que la prueba no dependa de la canción)
const ch0 = ex.web_pb_chords(), h0 = ex.web_pb_hits();
ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0);
render(4000);
check("PLAY: Skiff corre", ex.web_playing() === 1);
check("PLAY: la canción toca acordes", ex.web_pb_chords() - ch0 >= 1, `${ex.web_pb_chords() - ch0} acordes en 4 s`);
check("PLAY: la batería toca", ex.web_pb_hits() - h0 > 4, `${ex.web_pb_hits() - h0} golpes`);
check("PLAY: suena", peak > 0.05, `pico ${peak.toFixed(3)}`);
check("PLAY: verso con energía media, el acorde en el primer tiempo con acento (106 %)", ex.web_pb_dyn() === 106, `${ex.web_pb_dyn()}`);
{ const m = new Uint8Array(mem.buffer), p = ex.web_pb_now_chord(); let e = p; while (m[e]) e++;
  const nm = Buffer.from(m.subarray(p, e)).toString("utf8");
  check("0.48: sonando la canción, el encabezado muestra su acorde", nm.length > 0 && /^[A-G]/.test(nm), nm); }
png("3-play");
ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0);
const h1 = ex.web_pb_hits();
render(2500); render(500);
check("STOP: para", ex.web_playing() === 0 && ex.web_pb_hits() === h1);
check("STOP: se apaga", peak < 0.05, `pico ${peak.toFixed(3)}`);

// ---- HOME P1: K1 elige la parte (su tonalidad manda en el teclado), K3 el tono, K4 las vueltas; PLAY desde la elegida
const EN = { K1: 3, K2: 4, K3: 5, K4: 6 };
const turn = (role, n) => { for (let i = 0; i < Math.abs(n); i++) { ex.web_enc(role, Math.sign(n)); render(40); } };
render(500);
check("HOME: arranca en la parte 1", ex.web_pb_row() === 0);
turn(EN.K1, 1);
check("K1: la parte 2 (Coro en G) manda en el teclado", ex.web_pb_row() === 1 && ex.web_pb_tonic() === 7, `fila ${ex.web_pb_row()} tónica ${ex.web_pb_tonic()}`);
turn(EN.K1, -2);
check("K1 sin fin: de la 1ª hacia atrás, la fila +", ex.web_pb_row() === 4, `fila ${ex.web_pb_row()}`);
turn(EN.K1, 1);
turn(EN.K3, 2);
check("K3: el tono de la parte sube 2 (C → D)", ex.web_pb_tonic() === 2, `tónica ${ex.web_pb_tonic()}`);
png("4-k3");
turn(EN.K3, -2);
const l0 = ex.web_pb_loops(0);
turn(EN.K4, 1);
check("K4: una vuelta más", ex.web_pb_loops(0) === l0 + 1, `${l0} → ${ex.web_pb_loops(0)}`);
turn(EN.K4, -1);
turn(EN.K1, 2);
ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0);
render(1000);
check("PLAY desde la parte elegida (3, Puente)", ex.web_pb_play_part() === 2, `suena la ${ex.web_pb_play_part() + 1}`);
png("5-play-puente");
ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0);
render(500);

// ---- HOME P1: grupos de SELECT, bloqueo, borrar, agregar, mover, avisos
const BB = { SEL: 1, EDIT: 4, OCTDN: 12, OCTUP: 13 };
const tap = (b) => { ex.web_buttons(1 << b); render(60); ex.web_buttons(0); render(60); };
const cstr = (p) => { const m = new Uint8Array(mem.buffer); let e = p; while (m[e]) e++; return Buffer.from(m.subarray(p, e)).toString("utf8"); };
// (Port 44) los textos que dibuja la pantalla entera ahora (en español, antes de traducir)
const seenTexts = () => { ex.web_pb_seen_redraw(); const a = []; for (let i = 0; ex.web_pb_seen(i); i++) a.push(cstr(ex.web_pb_seen(i))); return a; };
turn(EN.K1, -10); turn(EN.K1, 0);
while (ex.web_pb_row() !== 0) turn(EN.K1, 1);
turn(0, 1);                                                         // SELECT: grupo 2
check("SELECT: grupo 2 (modo · bloqueo)", ex.web_pb_grp() === 1);
png("6-select");
turn(EN.K2, 1);
check("grupo 2, K2: el modo cambia (mayor → menor)", ex.web_pb_part_mode(0) === 1, `modo ${ex.web_pb_part_mode(0)}`);
turn(EN.K2, -1);
turn(EN.K3, 1);
check("grupo 2, K3: bloquea la parte", ex.web_pb_part_locked(0) === 1);
turn(0, -1);
const t0 = ex.web_pb_part_tonic(0);
turn(EN.K3, 1);
check("bloqueada: K3 no cambia el tono", ex.web_pb_part_tonic(0) === t0);
png("7-bloqueada");
turn(0, 1); turn(EN.K3, -1); turn(0, -1);
check("desbloqueada", ex.web_pb_part_locked(0) === 0);
// agregar: la fila "+", K2 la 2ª sección existente, OCT+
const n0 = ex.web_pb_npart();
while (ex.web_pb_row() !== n0) turn(EN.K1, 1);
turn(EN.K2, 1);
render(1600);
check("Port 44: en la fila «+», «OCT+ agrega»", seenTexts().includes("OCT+ adds"), seenTexts().filter((t) => t.includes("OCT")).join(" | "));
png("8-agregar");
tap(BB.OCTUP);
check("+ y OCT+: agrega una parte al final", ex.web_pb_npart() === n0 + 1 && ex.web_pb_row() === n0, `${n0} → ${ex.web_pb_npart()}`);
check("la parte nueva usa la sección elegida", ex.web_pb_part_prog(n0) === 1, `sección ${ex.web_pb_part_prog(n0)}`);
// mover: SEL + K1
const pmoved = ex.web_pb_part_prog(n0);
ex.web_buttons(1 << BB.SEL); render(40); ex.web_enc(EN.K1, -1); render(60); ex.web_buttons(0); render(60);
check("SEL + K1: mueve la parte un lugar arriba", ex.web_pb_row() === n0 - 1 && ex.web_pb_part_prog(n0 - 1) === pmoved, `fila ${ex.web_pb_row()}`);
check("aviso «parte movida»", cstr(ex.web_pb_toast()) === "part moved", cstr(ex.web_pb_toast()));
// borrar: grupo 3, K2 sí, OCT+
turn(0, 2);
check("SELECT: grupo 3 (borrar)", ex.web_pb_grp() === 2);
turn(EN.K2, 1);
check("Port 44: borrar dice «OCT+ borra la parte · OCT− no»", seenTexts().includes("OCT+ deletes the part · OCT− no") && !seenTexts().includes("total"));
render(3000);                                    // (Port 44) sin el aviso de antes encima, para la captura
png("9-borrar");
tap(BB.OCTUP);
check("borrar con OCT+: vuelve a las partes de antes", ex.web_pb_npart() === n0, `${ex.web_pb_npart()} partes`);
turn(0, 1);

// ---- HOME P2 (pivote) y P3 (batería): HOME pasa de página, en loop
const HOMEB = 6;
const PB_LOOP_SCR = 3;   // (Port 30) HOME P4; desde aquí SEQ 4, GLO 5, SAVE 6, EDIT 7, PAR 8, ARP 9
while (ex.web_pb_row() !== 0) turn(EN.K1, 1);
tap(HOMEB);
check("HOME: pasa a P2 pivote", ex.web_pb_scr() === 1);
png("11-p2-flash");
render(1600);
png("12-p2");
const st0 = (ex.web_pb_part_flags(0) & 0x70) >> 4;
turn(EN.K2, 1);
check("P2 K2: cambia el estilo de modulación", ((ex.web_pb_part_flags(0) & 0x70) >> 4) === (st0 + 1) % 7, `estilo ${(ex.web_pb_part_flags(0) & 0x70) >> 4}`);
const tr0 = ex.web_pb_mod_trans(0);
turn(EN.K3, tr0 < 4 ? 1 : -1);
check("P2 K3: cambia el tipo y el estilo queda en personal", ex.web_pb_mod_trans(0) !== tr0 && ((ex.web_pb_part_flags(0) & 0x70) >> 4) === 0, `tipo ${tr0} → ${ex.web_pb_mod_trans(0)}`);
png("13-p2-tipo");
tap(HOMEB);
check("HOME otra vez: P3 batería", ex.web_pb_scr() === 2);
render(1600);
png("14-p3-sin");
const hA = ex.web_pb_hits();
turn(EN.K2, 2);
check("P3 K2: elige un estilo de batería", (ex.web_pb_part_drum(0) & 0x1F) !== 0, `estilo ${ex.web_pb_part_drum(0) & 0x1F}`);
render(3500);
check("P3: con la canción detenida se escucha un compás", ex.web_pb_hits() - hA > 2, `${ex.web_pb_hits() - hA} golpes`);
check("Port 44: P3 con batería: «OCT+ copia a todas» arriba", seenTexts().includes("OCT+ copies to all"));
png("15-p3");
tap(BB.OCTUP);
let all = true; for (let i = 0; i < ex.web_pb_npart(); i++) all = all && ex.web_pb_part_drum(i) === ex.web_pb_part_drum(0);
check("P3 OCT+: esta batería en todas las partes", all);
ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0);
render(1500);
png("16-p3-play");
ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0);
render(300);
tap(HOMEB);
check("HOME otra vez: P4 loop", ex.web_pb_scr() === PB_LOOP_SCR, `pantalla ${ex.web_pb_scr()}`);
tap(HOMEB);
check("HOME otra vez: vuelve a P1", ex.web_pb_scr() === 0);

// ---- SEQ: la sección de la parte, sus acordes en el tiempo; REC escribe con el teclado
const SEQB = 9, RECB = 11, SELMASK = 1 << BB.SEL;
// (0.64) REC mantenido: la lista; la blanca i (1..5) elige y empieza a grabar
const recPick = (i) => { ex.web_buttons(1 << RECB); render(420); keyDown(WHITE[i - 1]); render(60); keyUp(WHITE[i - 1]); render(60); ex.web_buttons(0); render(60); };
while (ex.web_pb_row() !== 0) turn(EN.K1, 1);
const sp = ex.web_pb_part_prog(0), sn = ex.web_pb_prog_n(sp);
tap(SEQB);
check("SEQ: abre la sección de la parte, en «+»", ex.web_pb_scr() === 4 && ex.web_pb_sprog() === sp && ex.web_pb_csel() === sn, `sección ${ex.web_pb_sprog()}, cursor ${ex.web_pb_csel()}/${sn}`);
render(1600);
png("17-seq");
tap(RECB);
check("REC: enciende la escritura", ex.web_pb_rec() === 1);
keyDown(WHITE[4]); render(60);
check("REC + blanca en «+»: agrega el acorde al final", ex.web_pb_prog_n(sp) === sn + 1 && ex.web_pb_pc_deg(sp, sn) === 4 && ex.web_pb_csel() === sn + 1, `${ex.web_pb_prog_n(sp)} acordes, grado ${ex.web_pb_pc_deg(sp, sn)}`);
keyDown(BLACK[0]); render(60);
keyUp(BLACK[0]); render(30); keyUp(WHITE[4]); render(60);
check("REC: la negra después de la blanca lo reescribe con «7» (y soltarla no lo borra)", ex.web_pb_pc_ntones(sp, sn) === 4, `${ex.web_pb_pc_ntones(sp, sn)} notas`);
png("18-seq-rec");
turn(EN.K1, -2);
const d0 = ex.web_pb_pc_deg(sp, sn - 1);
keyDown(WHITE[1]); render(60); keyUp(WHITE[1]); render(60);
check("REC + blanca sobre un acorde: lo reemplaza y pasa al siguiente", ex.web_pb_pc_deg(sp, sn - 1) === 1 && ex.web_pb_csel() === sn && ex.web_pb_prog_n(sp) === sn + 1, `grado ${d0} → ${ex.web_pb_pc_deg(sp, sn - 1)}`);
// (Port 45) REC FIJO, reemplaza el acorde elegido y se queda en él; (0.64) se elige manteniendo REC (la blanca 2)
check("0.64: REC prendido: K4 ya no es su modo", cstr(ex.web_pb_foot(3)) !== "REC=moves on", cstr(ex.web_pb_foot(3)));
{
  const k0 = ex.web_pb_pc_deg(sp, sn), n0 = ex.web_pb_prog_n(sp);
  ex.web_buttons(1 << RECB); render(420);
  check("0.64: REC mantenido: la lista de lo que se graba", seenTexts().includes("record what?") && seenTexts().includes("chords · fixed") && seenTexts().includes("bass line 1"), seenTexts().slice(-8).join("|"));
  png("18a-rec-lista");
  const o0 = ex.web_pb_ons();
  keyDown(WHITE[1]); render(60);
  check("0.64: la blanca 2 elige REC FIJO y no suena ni escribe", ex.web_pb_rec() === 2 && ex.web_pb_prog_n(sp) === n0 && ex.web_pb_pc_deg(sp, sn) === k0 && ex.web_pb_ons() === o0, `${ex.web_pb_rec()} ons ${o0} → ${ex.web_pb_ons()}`);
  ex.web_buttons(0); render(60);
  check("0.64: soltar REC con la blanca apretada: sigue sin sonar", ex.web_pb_ons() === o0);
  keyUp(WHITE[1]); render(60);
  check("0.64: … ni al soltarla (y no escribe)", ex.web_pb_ons() === o0 && ex.web_pb_prog_n(sp) === n0 && ex.web_pb_pc_deg(sp, sn) === k0);
}
check("Port 45, 0.64: REC FIJO (en el encabezado); soltar REC no lo apaga", ex.web_pb_rec() === 2 && cstr(ex.web_pb_tag()) === "REC HOLD", `${ex.web_pb_rec()} ${cstr(ex.web_pb_tag())}`);
keyDown(WHITE[2]); render(60); keyUp(WHITE[2]); render(60);
check("Port 45: REC FIJO + blanca: reemplaza el acorde y se queda", ex.web_pb_pc_deg(sp, sn) === 2 && ex.web_pb_csel() === sn && ex.web_pb_prog_n(sp) === sn + 1, `grado ${ex.web_pb_pc_deg(sp, sn)}, cursor ${ex.web_pb_csel()}`);
keyDown(WHITE[5]); render(60); keyUp(WHITE[5]); render(60);
check("Port 45: REC FIJO, otra blanca: lo reemplaza otra vez, en el mismo lugar", ex.web_pb_pc_deg(sp, sn) === 5 && ex.web_pb_csel() === sn && ex.web_pb_prog_n(sp) === sn + 1);
keyDown(WHITE[4]); render(60); keyDown(BLACK[0]); render(60); keyUp(BLACK[0]); render(30); keyUp(WHITE[4]); render(60);
check("Port 45: REC FIJO con negra: el «7» entra, y se queda", ex.web_pb_pc_deg(sp, sn) === 4 && ex.web_pb_pc_ntones(sp, sn) === 4 && ex.web_pb_csel() === sn);
check("Port 45: REC FIJO dice qué hace la blanca", seenTexts().includes("white key: replaces, stays"));
render(1600);
png("18b-seq-rec-fijo");
{ // (0.75) «abierto» se graba, se ve en SEQ, y K3 Tipo ya no lo borra (ni a los otros colores)
  keyDown(BLACK[8]); render(30); keyDown(WHITE[4]); render(80); keyUp(WHITE[4]); render(30); keyUp(BLACK[8]); render(60);
  check("0.75: REC con «abierto»: queda en el acorde", (ex.web_pb_pc_ext(sp, sn) & 32) !== 0, `ext ${ex.web_pb_pc_ext(sp, sn)}`);
  render(400);
  check("0.75: SEQ dice «abierto» en el acorde elegido", seenTexts().some((t) => t.includes("open")), seenTexts().slice(-6).join("|"));
  png("18e-seq-abierto");
  while (ex.web_pb_grp() !== 0) turn(0, 1);
  turn(EN.K3, 1); render(60);
  check("0.75: K3 Tipo (7ª) no borra «abierto»", (ex.web_pb_pc_ext(sp, sn) & 32) !== 0 && (ex.web_pb_pc_ext(sp, sn) & 1) !== 0, `ext ${ex.web_pb_pc_ext(sp, sn)}`);
  turn(EN.K3, -1); render(60);
}
recPick(3);
check("0.52, 0.64: REC mantenido + blanca 3: REC TIEMPO", ex.web_pb_rec() === 3 && cstr(ex.web_pb_tag()) === "REC TIME", cstr(ex.web_pb_tag()));
tap(RECB);
check("0.55: REC otra vez, en cualquier modo: apaga la escritura", ex.web_pb_rec() === 0);
tap(RECB);
check("0.55: REC: vuelve en el último modo (tiempo)", ex.web_pb_rec() === 3);
recPick(1);
check("0.64: blanca 1: REC (avanza)", ex.web_pb_rec() === 1, `${ex.web_pb_rec()}`);
ex.web_buttons(1 << RECB); render(420); ex.web_buttons(0); render(60);
check("0.64: REC mantenido y soltado sin tecla: nada cambia", ex.web_pb_rec() === 1 && ex.web_pb_scr() === 4, `${ex.web_pb_rec()}`);
tap(RECB);
check("REC otra vez: apaga la escritura", ex.web_pb_rec() === 0);
keyDown(WHITE[2]); render(60); keyUp(WHITE[2]); render(60);
check("sin REC la blanca sólo suena", ex.web_pb_prog_n(sp) === sn + 1 && ex.web_pb_pc_deg(sp, sn) === 4);
const m0 = ex.web_pb_pc_mul(sp, sn);
turn(EN.K2, 1);
check("K2: la duración del acorde", ex.web_pb_pc_mul(sp, sn) > m0, `${m0} → ${ex.web_pb_pc_mul(sp, sn)}`);
ex.web_buttons(SELMASK); render(60);
ex.web_enc(EN.K1, -1); render(60);
ex.web_buttons(0); render(60);
check("SEL + K1: mueve el acorde", ex.web_pb_pc_deg(sp, sn - 1) === 4 && ex.web_pb_csel() === sn - 1, `cursor ${ex.web_pb_csel()}`);
turn(0, 2);
turn(EN.K2, 1);
tap(BB.OCTUP);
check("SELECT 3 + K2 + OCT+: borra el acorde", ex.web_pb_prog_n(sp) === sn, `${ex.web_pb_prog_n(sp)} acordes`);
turn(0, 1);
const cA = ex.web_pb_chords();
ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0);
render(1500);
check("PLAY en SEQ: toca sólo la sección", ex.web_pb_solo() === sp && ex.web_pb_chords() > cA, `solo ${ex.web_pb_solo()}`);
png("19-seq-play");
ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0);
render(300);
{ // (0.49) el compás es de cada sección: SEQ, la sección elegida (K1 al comienzo), K4
  const other = [...Array(ex.web_pb_nprog()).keys()].find((p) => p !== sp);
  for (let i = 0; i < 30 && ex.web_pb_csel() !== -1; i++) turn(EN.K1, -1);
  turn(EN.K4, 1);
  check("0.49: SEQ, la sección, K4: su compás pasa a 3/4", ex.web_pb_prog_meter(sp) === 1 && ex.web_pb_meter() === 1, `${ex.web_pb_prog_meter(sp)}`);
  check("0.49: … las demás secciones siguen en 4/4", ex.web_pb_prog_meter(other) === 0, `${ex.web_pb_prog_meter(other)}`);
  check("0.49: … y lo dice abajo", seenTexts().some((t) => t.startsWith("3/4 · base")), seenTexts().filter((t) => t.includes("base")).join("|"));
  check("0.54: … y la base dice lo que dura en 3/4 (un compás de 3/4, no «4 tiempos»)", ex.web_pb_prog_base(sp) !== 16 || seenTexts().includes("3/4 · base 1 bar per chord"), seenTexts().filter((t) => t.includes("base")).join("|"));
  png("19b-seq-compas");
  ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0);
  render(400);
  check("0.49: PLAY en SEQ: la vuelta se mide en compases de 3/4 (12 semicorcheas)", ex.web_pb_llen() > 0 && ex.web_pb_llen() % 12 === 0, `vuelta ${ex.web_pb_llen()}`);
  ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0);
  render(300);
  turn(EN.K4, -1);
  check("0.49: K4 atrás: vuelve a 4/4", ex.web_pb_prog_meter(sp) === 0);
  turn(EN.K1, 1); }
const np0 = ex.web_pb_nprog();
for (let i = 0; i < 20 && ex.web_pb_sprog() !== 255; i++) tap(SEQB);
check("SEQ otra vez: recorre las secciones hasta «+ nueva»", ex.web_pb_sprog() === 255);
png("20-seq-nueva");
tap(RECB);
check("REC en «+ nueva»: pide crearla primero", cstr(ex.web_pb_toast()) === "first create the section: OCT+", cstr(ex.web_pb_toast()));
tap(BB.OCTUP);
check("OCT+: crea la sección nueva", ex.web_pb_nprog() === np0 + 1 && ex.web_pb_sprog() === np0);
tap(HOMEB);
check("HOME en SEQ: vuelve a la canción", ex.web_pb_scr() === 0 && ex.web_pb_rec() === 0);
{ // (0.64) REC mantenido desde HOME: la melodía (LOOP grabando) y la línea de bajo (ARP P3, la toma)
  recPick(4);
  check("0.64: blanca 4: LOOP, grabando la melodía; el teclado en melodía", ex.web_pb_scr() === 3 && (ex.web_pl(5) & 1) === 1 && ex.web_pb_mel() === 1, `${ex.web_pb_scr()} ${ex.web_pl(5)} ${ex.web_pb_mel()}`);
  png("18c-rec-melodia");
  recPick(5);
  check("0.64: blanca 5: ARP P3, la toma de la línea de bajo; el REC del loop se apagó", ex.web_pb_scr() === 9 && (ex.web_pb_bt() & 1) === 1 && ex.web_pb_mel() === 2 && (ex.web_pl(5) & 1) === 0, `${ex.web_pb_scr()} ${ex.web_pb_bt().toString(16)} ${ex.web_pl(5)}`);
  png("18d-rec-bajo");
  tap(RECB); render(60);                                  // REC: termina la toma
  check("0.64: REC termina la toma", (ex.web_pb_bt() & 1) === 0);
  ex.web_pb_set_mel(0); tap(HOMEB); render(60);
}
tap(RECB);
check("REC desde HOME: abre la sección escribiendo", ex.web_pb_scr() === 4 && ex.web_pb_rec() === 1 && ex.web_pb_csel() === 0);
{ // (Port 45) REC FIJO en «+»: agrega y queda elegido el acorde nuevo; la blanca siguiente lo reemplaza
  const sq = ex.web_pb_sprog(), n1 = ex.web_pb_prog_n(sq);
  recPick(2);
  for (let i = 0; i < 20 && ex.web_pb_csel() !== n1; i++) turn(EN.K1, 1);   // a «+»
  keyDown(WHITE[3]); render(60); keyUp(WHITE[3]); render(60);
  check("Port 45: REC FIJO en «+»: agrega y se queda en el acorde nuevo", ex.web_pb_prog_n(sq) === n1 + 1 && ex.web_pb_csel() === n1 && ex.web_pb_pc_deg(sq, n1) === 3, `${ex.web_pb_prog_n(sq)} acordes, cursor ${ex.web_pb_csel()}`);
  keyDown(WHITE[5]); render(60); keyUp(WHITE[5]); render(60);
  check("Port 45: … y la blanca siguiente lo reemplaza", ex.web_pb_prog_n(sq) === n1 + 1 && ex.web_pb_pc_deg(sq, n1) === 5);
  recPick(3);
  check("0.52, 0.64: REC mantenido + blanca 3: REC TIEMPO (en el encabezado)", ex.web_pb_rec() === 3 && cstr(ex.web_pb_tag()) === "REC TIME", `${ex.web_pb_rec()} ${cstr(ex.web_pb_tag())}`);
  check("0.52: REC TIEMPO dice qué hace PLAY", seenTexts().includes("PLAY: clears the section, counts in, records"));
  const nA = ex.web_pb_prog_n(sq);
  keyDown(WHITE[2]); render(60); keyUp(WHITE[2]); render(60);
  check("0.52: REC TIEMPO sin PLAY: la blanca no escribe", ex.web_pb_prog_n(sq) === nA);
  { // la toma: PLAY cuenta (al menos un compás) y graba en corcheas; el último acorde, hasta el final del compás
    const s16 = 15000 / (ex.web_pb_bpm() & 255), e8 = 2 * s16, bar8 = ex.web_pb_prog_meter(sq) === 0 ? 8 : 6;
    ex.web_pb_undo_clear();
    ex.web_buttons(1 << B.PLAY); render(20); ex.web_buttons(0);
    const c0 = ex.web_pb_tk() >> 8;
    check("0.52: PLAY: cuenta, con la sección vacía", (ex.web_pb_tk() & 255) === 1 && ex.web_pb_prog_n(sq) === 0 && seenTexts().some((x) => x.startsWith("count-in: ")), `${ex.web_pb_tk() & 255}`);
    let w = 0;
    while ((ex.web_pb_tk() & 255) === 1 && w < 20000) { render(5); w += 5; }
    check("0.52: … y después graba, con el metrónomo", (ex.web_pb_tk() & 255) === 2 && (ex.web_pb_tk() >> 8) - c0 >= 4, `${w} ms, ${(ex.web_pb_tk() >> 8) - c0} clics`);
    let t = 0;                                                   // ms desde el comienzo de la toma (± 5 ms)
    const at = (ms) => { if (ms > t) render(ms - t); t = Math.max(t, ms); };
    at(e8 * 1 - 20); keyDown(WHITE[0]); render(40); keyUp(WHITE[0]); t += 40;            // corchea 1, un poco antes
    at(e8 * 5 + 30); keyDown(WHITE[3]); render(40); keyUp(WHITE[3]); t += 40;            // corchea 5, un poco después
    at(e8 * 6 + 0.3 * s16); keyDown(WHITE[4]); render(20); keyUp(WHITE[4]); t += 20;     // corchea 6…
    at(e8 * 6 + 0.7 * s16); keyDown(WHITE[5]); render(20); keyUp(WHITE[5]); t += 20;     // … la misma: la reemplaza
    check("0.52: grabando, el acorde crece y el encabezado dice el compás", seenTexts().includes("recording · bar 1"));
    png("20b-seq-rec-tiempo");
    at(e8 * (bar8 + 3)); ex.web_buttons(1 << B.PLAY); render(20); ex.web_buttons(0); render(200);
    const ds = [0, 1, 2, 3].map((i) => ex.web_pb_pc_mul(sq, i)), ncs = [0, 1, 2, 3].map((i) => (ex.web_pb_pc_deg(sq, i) >> 4) & 3);
    const dg = [1, 2, 3].map((i) => ex.web_pb_pc_deg(sq, i) & 7);
    check("0.52: STOP termina: silencio, I, IV, VI; en corcheas, el último hasta el final del compás 2", ex.web_pb_prog_n(sq) === 4 && (ex.web_pb_tk() & 255) === 0 && ex.web_pb_prog_base(sq) === 8 &&
          ds.join() === `1,4,1,${2 * bar8 - 6}` && ncs.join() === "2,0,0,0" && dg.join() === "0,3,5", `n ${ex.web_pb_prog_n(sq)}, base ${ex.web_pb_prog_base(sq)}, ${ds.join()} · ${ncs.join()} · ${dg.join()}`);
    check("0.52: la sección queda con tiempos exactos", ex.web_pb_prog_flags(sq) === 1 && ex.web_playing() === 0);
    check("0.54: sus bloques y su perilla dicen el largo real (2 tiempos), sin «×»", seenTexts().includes("2 beats") && !seenTexts().some((t) => t.startsWith("\u00d7")), seenTexts().filter((t) => /tiempo|×/.test(t)).join("|"));
    png("20c-seq-rec-tiempo-largos");
    check("0.52: toda la toma es un paso del deshacer", ex.web_pb_undo_n() === 1, `${ex.web_pb_undo_n()}`);
    ex.web_buttons(SELMASK | 1 << 11); render(60); ex.web_buttons(SELMASK); render(60); ex.web_buttons(0); render(60);
    check("0.52: SEL + REC: la sección vuelve a como estaba", ex.web_pb_prog_n(sq) === nA && ex.web_pb_prog_flags(sq) === 0, `${ex.web_pb_prog_n(sq)}`);
    // en compases enteros la base sube: dos acordes de un compás, base 16 (un compás) y ×1
    ex.web_buttons(1 << B.PLAY); render(20); ex.web_buttons(0);
    while ((ex.web_pb_tk() & 255) === 1) render(5);
    t = 0;
    keyDown(WHITE[1]); render(30); keyUp(WHITE[1]); t += 30;
    at(e8 * bar8 - 10); keyDown(WHITE[4]); render(30); keyUp(WHITE[4]); t += 30;
    at(e8 * (bar8 + 2)); tap(RECB);
    render(300);
    check("0.52: REC termina la toma; compases enteros: base de un compás", ex.web_pb_rec() === 0 && ex.web_pb_prog_n(sq) === 2 && ex.web_playing() === 0 &&
          ex.web_pb_prog_base(sq) === 16 && ex.web_pb_pc_mul(sq, 0) === bar8 / 2 && ex.web_pb_pc_mul(sq, 1) === bar8 / 2, `n ${ex.web_pb_prog_n(sq)} base ${ex.web_pb_prog_base(sq)} ${ex.web_pb_pc_mul(sq, 0)},${ex.web_pb_pc_mul(sq, 1)} playing ${ex.web_playing()}`);
    ex.web_buttons(SELMASK | 1 << 11); render(60); ex.web_buttons(SELMASK); render(60); ex.web_buttons(0); render(60);
  }
  check("0.55: REC terminó la toma y quedó apagado", ex.web_pb_rec() === 0);
}
tap(HOMEB);

// ---- (Port 40) N.C.: en SEQ, K3 del grupo 2 (Suena): sí › bajo › N.C.; la sección N.C. en el «+» de HOME
{
  const ncOf = (p, i) => (ex.web_pb_pc_deg(p, i) >> 4) & 3;
  while (ex.web_pb_row() !== 0) turn(EN.K1, -1);
  const p0 = ex.web_pb_part_prog(0), n0c = ex.web_pb_prog_n(p0), dg = ex.web_pb_pc_deg(p0, 0) & 7;
  tap(SEQB);
  turn(EN.K1, -n0c);
  for (let i = 0; i < 3 && !cstr(ex.web_pb_foot(1)).startsWith("Degree="); i++) turn(0, 1);
  check("Port 40: SEQ grupo 2: K2 Grado y K3 Suena (de partida, sí)", ex.web_pb_csel() === 0 && cstr(ex.web_pb_foot(2)) === "Plays=yes" && ncOf(p0, 0) === 0, `${cstr(ex.web_pb_foot(1))} ${cstr(ex.web_pb_foot(2))}`);
  turn(EN.K3, 1);
  check("Port 40: K3: sólo bajo (el grado queda)", ncOf(p0, 0) === 1 && (ex.web_pb_pc_deg(p0, 0) & 7) === dg && cstr(ex.web_pb_foot(2)) === "Plays=bass", cstr(ex.web_pb_foot(2)));
  png("50-seq-nc-bajo");
  turn(EN.K2, 1);
  check("Port 40: K2 cambia el grado y el acorde sigue en sólo bajo", ncOf(p0, 0) === 1 && (ex.web_pb_pc_deg(p0, 0) & 7) === (dg + 1) % 7);
  turn(EN.K2, -1);
  turn(EN.K3, 1);
  check("Port 40: K3: N.C. (silencio)", ncOf(p0, 0) === 2 && cstr(ex.web_pb_foot(2)) === "Plays=N.C.", cstr(ex.web_pb_foot(2)));
  turn(EN.K3, 1);
  check("Port 40: K3 no pasa de N.C.", ncOf(p0, 0) === 2);
  png("51-seq-nc");
  // PLAY en SEQ: el primer acorde (N.C.) no suena; ni acordes ni bajo
  const c0 = ex.web_pb_chords();
  ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0); render(250);
  const cv1 = chordVoices(), bv1 = ex.web_pb_voices(6);
  check("Port 40: N.C. suena en silencio (sin acordes ni bajo)", ex.web_pb_chords() > c0 && cv1 === 0 && bv1 === 0, `acordes ${cv1} bajo ${bv1}`);
  png("52-seq-nc-play");
  ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0); render(1500);
  turn(EN.K3, -1);
  ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0); render(250);
  const cv2 = chordVoices(), bv2 = ex.web_pb_voices(6);
  check("Port 40: sólo bajo: suena el bajo, sin acordes", cv2 === 0 && bv2 === 1, `acordes ${cv2} bajo ${bv2}`);
  ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0); render(1500);
  turn(EN.K3, -1);
  check("Port 40: K3 atrás: suena otra vez", ncOf(p0, 0) === 0);
  ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0); render(250);
  check("Port 40: … y se oyen sus acordes", chordVoices() > 0, `${chordVoices()}`);
  ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0); render(1500);
  turn(0, 2);
  tap(HOMEB);
  // HOME: «+» › K2 hasta «nueva: N.C.» › OCT+
  const np = ex.web_pb_npart(), nprg = ex.web_pb_nprog();
  while (ex.web_pb_row() !== np) turn(EN.K1, 1);
  for (let i = 0; i < 30 && !cstr(ex.web_pb_foot(1)).endsWith("N.C."); i++) turn(EN.K2, 1);
  check("Port 40: HOME «+»: la última opción es «nueva: N.C.»", cstr(ex.web_pb_foot(1)).endsWith("N.C."), cstr(ex.web_pb_foot(1)));
  png("53-home-nueva-nc");
  tap(BB.OCTUP);
  check("Port 40: OCT+: la parte N.C. (una vuelta, sin batería, la tonalidad de la anterior)",
        ex.web_pb_npart() === np + 1 && ex.web_pb_nprog() === nprg + 1 && cstr(ex.web_pb_prog_name(nprg)) === "N.C." &&
        ex.web_pb_part_loops(np) === 1 && (ex.web_pb_part_drum(np) & 31) === 0 && ex.web_pb_part_tonic(np) === ex.web_pb_part_tonic(np - 1),
        `${cstr(ex.web_pb_prog_name(nprg))} vueltas ${ex.web_pb_part_loops(np)} batería ${ex.web_pb_part_drum(np) & 31}`);
  png("54-home-parte-nc");
  turn(0, 2); turn(EN.K2, 1); tap(BB.OCTUP); turn(0, 1);
  check("Port 40: … y se borra como cualquier parte", ex.web_pb_npart() === np, `${ex.web_pb_npart()}`);
}

// ---- GLO: (0.69) ajustes, una lista: K1 la fila, K2 su valor (tempo, transponer, final, cuenta, nombres, metrónomo,
// escala fija, octava de la melodía, idioma)
const GLOB = 5;
const gloRow = (name) => { turn(EN.K1, -9); for (let i = 0; i < 9 && cstr(ex.web_pb_foot(0)) !== `Row=${name}`; i++) turn(EN.K1, 1); return cstr(ex.web_pb_foot(0)) === `Row=${name}`; };
tap(GLOB);
render(100);
check("GLO: abre ajustes, una lista de 8 filas (P1/4)", ex.web_pb_scr() === 5 && ex.web_pb_gpage() === 0 && seenTexts().includes("P1/4") && ["Tempo", "Transpose", "At the end", "Count", "Names", "Metronome", "Melody keys", "Melody octave"].every((t) => seenTexts().includes(t)), seenTexts().slice(0, 24).join("|"));
const bpm0 = ex.web_pb_bpm() & 255;
gloRow("Tempo"); turn(EN.K2, 3);
check("GLO Tempo, K2: el tempo de πbot y el de Skiff", (ex.web_pb_bpm() & 255) === bpm0 + 3 && (ex.web_pb_bpm() >> 8) === bpm0 + 3 && cstr(ex.web_pb_foot(1)).startsWith("Tempo="), `${bpm0} → ${ex.web_pb_bpm() & 255} ${cstr(ex.web_pb_foot(1))}`);
const pt0 = ex.web_pb_part_tonic(1);
gloRow("Transp"); turn(EN.K2, 2);
check("GLO Transponer, K2: transpone todas las partes", ex.web_pb_part_tonic(1) === (pt0 + 2) % 12);
const es0 = ex.web_pb_end_stop();
gloRow("At end"); turn(EN.K2, 1);
check("GLO Al terminar, K2: se detiene / repite", ex.web_pb_end_stop() !== es0);
turn(EN.K2, -1);
gloRow("Count"); turn(EN.K2, 1); render(100);
check("GLO Cuenta, K2: entrada de 1 compás; abajo, qué hace", ((ex.web_pb_click() >> 1) & 3) === 1 && seenTexts().includes("count-in bars before playing"));
png("21-glo");
tap(10); render(300);
check("PLAY con entrada: cuenta un compás antes de empezar", (ex.web_pb_click() & 8) && !(ex.web_pb_click() & 16) && cstr(ex.web_pb_toast()) === "count-in: 1 bar", cstr(ex.web_pb_toast()));
render(Math.round(240000 / (ex.web_pb_bpm() & 255)));
check("… y después la canción", (ex.web_pb_click() & 16) && !(ex.web_pb_click() & 8));
tap(10); render(200);
turn(EN.K2, -1);
gloRow("Transp"); turn(EN.K2, -2);                        // deja la canción como estaba
const ck0 = ex.web_pb_click();
gloRow("Metro"); turn(EN.K2, 1);
check("GLO Metrónomo, K2: el metrónomo", (ex.web_pb_click() & 1) !== (ck0 & 1), `click ${ck0} → ${ex.web_pb_click()}`);
png("23-glo-interp");
turn(EN.K2, 1);
gloRow("Tempo");
tap(HOMEB);
check("HOME en GLO: vuelve a la canción", ex.web_pb_scr() === 0);

// ---- SAVE: canciones, plantillas ((0.65) sin generador)
const SAVEB = 7;
tap(SAVEB);
check("SAVE: abre canciones", ex.web_pb_scr() === 6 && ex.web_pb_spage() === 0);
render(1600);
// (0.73) ocho lugares en una grilla: K1 el lugar (da la vuelta), K2 la acción; la ayuda dice qué hace OCT+
check("0.73: canciones: 8 lugares (K1 da la vuelta)", (() => { const s0 = ex.web_pb_scur(); turn(EN.K1, 8); return ex.web_pb_scur() === s0; })(), `${ex.web_pb_scur()}`);
while (ex.web_pb_scur() !== 0) turn(EN.K1, 1);
{ const want = ["empty: nothing to open", "OCT+ saves what plays here", "empty: nothing to delete", "OCT+ starts blank · OCT− back"], got = [];
  for (let a = 0; a < 4; a++) { while ((ex.web_pb_sact() & 255) !== a) turn(EN.K2, 1); render(100); got.push(seenTexts().find((t) => t.startsWith("OCT+") || t.startsWith("empty:")) || ""); }
  check("0.73: K2 la acción (Abrir, Guardar, Borrar, Nueva); la ayuda dice qué hace OCT+ en un lugar libre", JSON.stringify(got) === JSON.stringify(want), got.join(" | ")); }
check("0.73: K2 dice la acción en el pie", cstr(ex.web_pb_foot(1)) === "Action=New", cstr(ex.web_pb_foot(1)));
render(100);
png("24-canciones");
tap(BB.OCTUP);
check("OCT+ en «nueva»: la canción en blanco (una sección vacía, C mayor, 90 BPM, sin batería)",
  ex.web_pb_scr() === 0 && cstr(ex.web_pb_song_name()) === "New" && ex.web_pb_npart() === 1 && ex.web_pb_part_drum(0) === 0 &&
  cstr(ex.web_pb_toast()) === "song: New", `${cstr(ex.web_pb_song_name())} · ${ex.web_pb_npart()} partes · ${cstr(ex.web_pb_toast())}`);
tap(SAVEB); tap(SAVEB);
check("SAVE otra vez: plantillas", ex.web_pb_spage() === 1);
render(1600);
turn(EN.K1, 1);
png("25-plantillas");
const nBefore = ex.web_pb_npart();
tap(BB.OCTUP);
check("OCT+: aplica la plantilla", ex.web_pb_scr() === 0 && cstr(ex.web_pb_toast()).startsWith("template "), `${nBefore} → ${ex.web_pb_npart()} partes · ${cstr(ex.web_pb_toast())}`);
tap(SAVEB); tap(SAVEB); tap(SAVEB);
check("(0.65) SAVE tiene 2 páginas: la tercera vuelta es canciones", ex.web_pb_spage() === 0, `${ex.web_pb_spage()}`);
render(100);
check("(0.67) el encabezado de SAVE dice P1/2", seenTexts().includes("P1/2"), seenTexts().slice(0, 4).join("|"));
tap(HOMEB);
const npg = ex.web_pb_npart();
check("(0.65) una parte de prueba (I vi IV V) tras la elegida, en lugar de la del generador", ex.web_pb_test_part() >= 0 && ex.web_pb_npart() === npg + 1);

// ---- SEL: un toque cambia el teclado (acordes ↔ melodía); mantenido es SHIFT
tap(BB.SEL);
check("SEL (toque): teclado de melodía", ex.web_pb_mel() === 1 && cstr(ex.web_pb_toast()) === "keyboard: melody", cstr(ex.web_pb_toast()));
render(100);
check("melodía: la luz de SEL encendida", (ex.web_lit_buttons() >> BB.SEL & 1) === 1, ex.web_lit_buttons().toString(2));
keyDown(6); render(60);
check("melodía: cada tecla su nota (la 7.ª tecla, Si3 = 59)", last().length === 1 && last()[0] === 59, JSON.stringify(last()));
keyUp(6); render(60);
ex.web_buttons(SELMASK); render(400);
png("28-sel-mantenido");
ex.web_buttons(SELMASK | 1 << BB.OCTUP); render(60); ex.web_buttons(SELMASK); render(60);
ex.web_buttons(0); render(60);
check("SEL + OCT+: octava de la melodía, y soltar SEL no cambia el teclado", ex.web_pb_oct() === 1 && ex.web_pb_mel() === 1, `octava ${ex.web_pb_oct()}`);
keyDown(0); render(60); keyUp(0); render(60);
check("melodía una octava arriba (Fa4 = 65)", last()[0] === 65, JSON.stringify(last()));
png("29-melodia");
// (0.59) SEL recorre acordes → melodía → bajo: el bajo toca de a una nota, F1 + semitonos, en la pista del bajo
tap(BB.SEL);
check("0.59: SEL otra vez: teclado de bajo, y lo dice", ex.web_pb_mel() === 2 && cstr(ex.web_pb_toast()) === "keyboard: bass", cstr(ex.web_pb_toast()));
check("0.59: … arriba, la etiqueta BAJO", cstr(ex.web_pb_tag()) === "BASS", cstr(ex.web_pb_tag()));
check("0.59: bajo: la luz de SEL encendida", (ex.web_lit_buttons() >> BB.SEL & 1) === 1);
keyDown(0); render(60);
check("0.59: bajo: la primera tecla es Fa1 (29)", last().length === 1 && last()[0] === 29, JSON.stringify(last()));
keyDown(7); render(60);
check("0.59: bajo: otra tecla corta la anterior (de a una)", last()[0] === 36 && ex.web_pb_melnote(0) === 0 && ex.web_pb_melnote(7) === 36, `${ex.web_pb_melnote(0)} ${ex.web_pb_melnote(7)}`);
keyUp(7); keyUp(0); render(60);
ex.web_buttons(SELMASK | 1 << BB.OCTUP); render(60); ex.web_buttons(SELMASK); render(60); ex.web_buttons(0); render(60);
keyDown(0); render(60); keyUp(0); render(60);
check("0.59: SEL + OCT+ en bajo: la octava del bajo (Fa2 = 41); la de la melodía no cambia", last()[0] === 41 && ex.web_pb_oct() === 1 && ex.web_pb_mel() === 2, `${last()[0]} oct ${ex.web_pb_oct()}`);
ex.web_buttons(SELMASK | 1 << BB.OCTDN); render(60); ex.web_buttons(SELMASK); render(60); ex.web_buttons(0); render(60);
png("29b-bajo");
{ // (0.60) las líneas de bajo: con el teclado en bajo, REC cuenta un compás y graba uno en la línea elegida (ARP P3; aquí
  // la 1), en corcheas, por grados desde el acorde que suena (aquí nada: desde la tónica). Cada sección y cada acorde la
  // elige, como la manera; la canción la transpone a cada acorde
  const K = ex.web_pb_key(), T = K & 15, ARPB0 = 8;
  const bassKey = (T + 7) % 12, n0 = 29 + bassKey, d0 = n0 - (36 + T > 44 ? 24 + T : 36 + T) >= 0 ? 0 : -7;   // la tónica más grave
  const code = (d) => 2 + (d + 24) * 3 + 1;
  tap(RECB);
  check("0.60: bajo + REC: la toma de la línea 1 cuenta, y lo dicen la etiqueta y el aviso", (ex.web_pb_bt() & 15) === 1 && (ex.web_pb_bt() >> 4 & 15) === 0 && cstr(ex.web_pb_tag()) === "REC BASS" && cstr(ex.web_pb_toast()) === "line 1: counts in, records 1 bar", `${ex.web_pb_bt() & 15} ${cstr(ex.web_pb_tag())} · ${cstr(ex.web_pb_toast())}`);
  const s16 = 15000 / (ex.web_pb_bpm() & 255), e8 = 2 * s16, c0 = ex.web_pb_bt() >>> 18;   // (0.72) len: 6 bits
  let w = 0;
  while ((ex.web_pb_bt() & 15) === 1 && w < 20000) { render(5); w += 5; }
  const len = ex.web_pb_bt() >> 12 & 63;
  check("0.60, 0.72: … y graba un compás en semicorcheas, con el metrónomo", (ex.web_pb_bt() & 15) === 2 && (ex.web_pb_bt() >>> 18) - c0 >= 3 && (len === 16 || len === 12), `${w} ms, ${(ex.web_pb_bt() >>> 18) - c0} clics, ${len} semicorcheas`);
  let t = 0;
  const at = (ms) => { if (ms > t) render(ms - t); t = Math.max(t, ms); };
  at(10); keyDown(bassKey);                                   // corchea 0: la tónica, dos corcheas
  at(e8 * 2 + 10); keyUp(bassKey);
  at(e8 * 4 - 15); keyDown(bassKey + 7);                      // corchea 4 (un poco antes): la quinta, una
  at(e8 * 5 + 10); keyUp(bassKey + 7);
  at(e8 * (len / 2 - 1) + 10); keyDown(bassKey + 12);         // la última corchea: la octava, sostenida hasta el final
  while ((ex.web_pb_bt() & 15) && t < 20000) at(t + 10);
  keyUp(bassKey + 12); render(60);
  const st = [...Array(len).keys()].map((k) => ex.web_pb_fig(0, k));
  const want = Array(len).fill(0);                            // (0.72) en semicorcheas: cada corchea, dos
  want[0] = code(d0); want[1] = want[2] = want[3] = 1; want[8] = code(d0 + 4); want[9] = 1;
  want[len - 2] = code(d0 + 7); want[len - 1] = 1;
  check("0.60: la línea 1: tónica (2 corcheas), quinta, octava; por grados", ex.web_pb_fig(0, 32) === len && st.join() === want.join(), `${st.join()} / ${want.join()}`);
  check("0.60: … el aviso dice que nadie la usa todavía; la etiqueta vuelve a BAJO", cstr(ex.web_pb_toast()) === "line 1 recorded · unused" && cstr(ex.web_pb_tag()) === "BASS", `${cstr(ex.web_pb_toast())} · ${cstr(ex.web_pb_tag())}`);
  // ARP P3: la grilla de líneas, la 1 dibujada
  tap(ARPB0); tap(ARPB0); tap(ARPB0);
  render(100);
  check("0.60: ARP P3 «líneas»: la grilla de bajo, K1 «Línea», la 1 sin usar", ex.web_pb_arp(5) === 2 && cstr(ex.web_pb_tag()) === "BASS" && seenTexts().includes("lines") && seenTexts().includes("Line") && seenTexts().includes("unused") && seenTexts().includes("empty"),
        seenTexts().slice(0, 14).join("|"));
  png("29c-arp-lineas");
  turn(EN.K1, 1);
  check("0.60: K1 elige la línea 2", (ex.web_pb_bt() >> 8 & 15) === 1);
  turn(EN.K1, -1);
  tap(BB.SEL);                                                // el teclado en acordes: la blanca toca la línea elegida
  keyDown(WHITE[0]); let heard = 0;
  for (let i = 0; i < 60; i++) { render(10); if (ex.web_pb_fnote() & 255) heard++; }
  keyUp(WHITE[0]); render(200);
  check("0.60: en ARP P3 la blanca suena con la línea elegida (para escucharla)", heard > 0 && ex.web_pb_mel() === 0, `${heard}`);
  tap(BB.SEL); tap(BB.SEL);
  tap(HOMEB); render(100);
  // la canción: todas las secciones con la línea 1. En cada acorde que empieza con el compás suena su fundamental, y en
  // la corchea 4 su quinta; el bajo sostenido no suena
  const np = ex.web_pb_nprog(), lines0 = [...Array(np).keys()].map((i) => ex.web_pb_prog_line(i));
  for (let i = 0; i < np; i++) ex.web_pb_prog_line_set(i, 1);
  tap(10); render(100);
  const seen = [];
  let lastCur = -1, okRoot = 0, badRoot = 0, sus = 0, roots = new Set(), fifth = new Set();
  for (let i = 0; i < 900; i++) {
    render(10);
    const f = ex.web_pb_fnote(), fn = f & 255, cur = f >> 8 & 255, pos = f >> 16 & 255;
    if (f >>> 24) sus++;
    if (pos >= 8 && pos <= 9 && fn) fifth.add(`${cur}:${fn - cur}`);
    if (cur !== lastCur && fn) {
      lastCur = cur;
      if (pos <= 1) { if (fn === cur + (d0 ? -12 : 0)) { okRoot++; roots.add(cur); } else badRoot++; }
      seen.push(`${cur}:${pos}:${fn}`);
    }
  }
  tap(10); render(300);
  for (let i = 0; i < np; i++) ex.web_pb_prog_line_set(i, lines0[i]);
  check("0.60: con la canción, la línea sigue a cada acorde (su fundamental en el compás)", okRoot >= 2 && roots.size >= 2 && !badRoot && !sus, `${okRoot} bien, ${badRoot} mal, sostenido ${sus} · ${seen.slice(0, 8).join(" ")}`);
  const fv = [...fifth].map((x) => +x.split(":")[1] - (d0 ? -12 : 0));
  check("0.60: … y en la corchea 4, la quinta de ese acorde (por grados: 7 o 6 semitonos)", fv.length >= 2 && fv.every((v) => v === 7 || v === 6), [...fifth].join(" "));
  check("0.60: al parar, la línea calla", (ex.web_pb_fnote() & 255) === 0);
  // guardar y leer: las líneas se guardan; un registro de la versión 8 se lee sin ellas
  const g9 = ex.web_pb_fig_store(0), g8 = ex.web_pb_fig_store(1);
  check("0.60: se guardan con la canción (versión 9)", (g9 & 255) === len && (g9 >> 8 & 255) === want[0] && (g9 >>> 16) === 0, g9.toString(16));
  check("0.60: una canción de la versión 8 se lee, sin líneas", g8 === 0, g8.toString(16));
  check("0.60: (el teclado sigue en bajo)", ex.web_pb_mel() === 2);
  // (0.61) borrar una línea (ARP P3, K2 «Borrar» y OCT+) y deshacerlo; la toma es un paso del deshacer; SEL + REC
  // durante la toma la cancela
  const selRec = () => { ex.web_buttons(SELMASK | 1 << RECB); render(60); ex.web_buttons(SELMASK); render(60); ex.web_buttons(0); render(60); };
  tap(ARPB0); tap(ARPB0); tap(ARPB0); render(60);
  turn(EN.K2, 1);
  check("0.61: K2 «Borrar» sí: dice qué hace OCT+ y quién la usa", seenTexts().includes("OCT+ deletes line 1") && seenTexts().includes("nobody uses it"), seenTexts().filter((x) => /OCT|usa/.test(x)).join("|"));
  png("29d-arp-borrar-linea");
  tap(BB.OCTUP);
  check("0.61: OCT+ la borra (queda vacía) y lo dice", ex.web_pb_fig(0, 32) === 0 && cstr(ex.web_pb_toast()) === "line 1 deleted", cstr(ex.web_pb_toast()));
  selRec();
  check("0.61: SEL + REC: vuelve, como estaba", ex.web_pb_fig(0, 32) === len && ex.web_pb_fig(0, 0) === want[0] && cstr(ex.web_pb_toast()).startsWith("undone"), `${ex.web_pb_fig(0, 32)} ${cstr(ex.web_pb_toast())}`);
  turn(EN.K1, 1);
  tap(RECB);
  check("0.61: REC en ARP P3: graba en la línea elegida (la 2)", (ex.web_pb_bt() & 15) === 1 && (ex.web_pb_bt() >> 4 & 15) === 1 && cstr(ex.web_pb_toast()) === "line 2: counts in, records 1 bar", cstr(ex.web_pb_toast()));
  render(300); selRec();
  check("0.61: SEL + REC durante la toma: la cancela, la línea sigue vacía", (ex.web_pb_bt() & 15) === 0 && ex.web_pb_fig(1, 32) === 0 && cstr(ex.web_pb_toast()) === "take cancelled", cstr(ex.web_pb_toast()));
  tap(RECB);
  w = 0; while ((ex.web_pb_bt() & 15) === 1 && w < 20000) { render(5); w += 5; }
  render(10); keyDown(bassKey); render(100); keyUp(bassKey);
  w = 0; while ((ex.web_pb_bt() & 15) && w < 20000) { render(10); w += 10; }
  render(60);
  check("0.61: … otra toma graba la línea 2", ex.web_pb_fig(1, 32) === len && ex.web_pb_fig(1, 0) === code(d0), `${ex.web_pb_fig(1, 32)} ${ex.web_pb_fig(1, 0)}`);
  selRec();
  check("0.61: SEL + REC deshace la toma: la línea 2 vacía otra vez; la 1 sigue", ex.web_pb_fig(1, 32) === 0 && ex.web_pb_fig(0, 32) === len);
  { // (0.76) copiar una línea: grupo 2, K2 «Copiar» sí, OCT+: a la primera libre (la 2), que queda elegida; SEL + REC la deshace
    turn(EN.K1, -1); ex.web_enc(0, 1); render(80);
    const g2 = ex.web_pb_grp(), f1 = cstr(ex.web_pb_foot(1));
    turn(EN.K2, 1); render(100);
    check("0.76: ARP P3, grupo 2, K2 «Copiar» sí: dice adónde", g2 === 1 && f1 === "Copy=no" && seenTexts().includes("OCT+ copies it to line 2"), `${g2} ${f1} · ${seenTexts().filter((x) => /OCT|copia/.test(x)).join("|")}`);
    png("76-arp-copiar-linea");
    tap(BB.OCTUP); render(100);
    const same = Array.from({ length: 33 }, (_, k) => k).every((k) => ex.web_pb_fig(1, k) === ex.web_pb_fig(0, k));
    check("0.76: OCT+ la copia en la línea 2 (igual), la elige y lo dice", same && ex.web_pb_fig(1, 32) === len && cstr(ex.web_pb_toast()) === "line 1 copied to 2", cstr(ex.web_pb_toast()));
    selRec();
    check("0.76: SEL + REC deshace la copia: la línea 2 vacía", ex.web_pb_fig(1, 32) === 0 && ex.web_pb_fig(0, 32) === len);
    ex.web_enc(0, 1); render(80);
  }
  turn(EN.K1, -1);
  tap(HOMEB); render(100);
  check("0.61: (el teclado en bajo)", ex.web_pb_mel() === 2);
}
tap(BB.SEL);
check("SEL otra vez (después del bajo): teclado de acordes, con su etiqueta", ex.web_pb_mel() === 0 && cstr(ex.web_pb_tag()) === "CHORDS", cstr(ex.web_pb_tag()));
ex.web_buttons(SELMASK); render(60);
keyDown(BLACK[9]); render(60);
check("SEL + sostén: pedal con el bajo en la tónica", cstr(ex.web_pb_toast()) === "pedal + bass on the tonic", cstr(ex.web_pb_toast()));
keyUp(BLACK[9]); render(60);
ex.web_buttons(SELMASK | 1 << B.PLAY); render(60); ex.web_buttons(0); render(60);
check("SEL + PLAY: pánico", cstr(ex.web_pb_toast()) === "panic: all silent" && ex.web_pb_mel() === 0, cstr(ex.web_pb_toast()));
render(100);
check("acordes: la luz de SEL apagada", (ex.web_lit_buttons() >> BB.SEL & 1) === 0, ex.web_lit_buttons().toString(2));

// ---- (0.62) EDIT: el mezclador. SELECT elige el canal (acordes, bajo, batería, loop, melodía); K1 su volumen, K2–K4 su
// sonido (las tres primeras macros; la batería: kit, tono, caída); PRESETS y ALGORITHM cambian el sonido del canal; el
// teclado toca el canal (acordes, bajo, melodía) y vuelve al de antes al salir de EDIT
const EDITB = 4, PRESETS = 2, ALGO = 1;
const selc = (d) => { ex.web_enc(0, d); render(80); }, chan = () => ex.web_pb_mv(6);
const ftxt = () => [0, 1, 2, 3].map((k) => cstr(ex.web_pb_foot(k))).join(" | ");
render(1800);
tap(EDITB);
check("EDIT: el mezclador, en el canal de los acordes (Piano, PIANO de SAMPLE)", ex.web_pb_scr() === 7 && chan() === 0 && cstr(ex.web_pb_tag()) === "CHORDS" && ex.web_pb_snd(0) === 0x000 && (ex.web_pb_trk_sound(0) & 0xFFFF) === 0x0004, ex.web_pb_trk_sound(0).toString(16));
check("0.62: K1 es el volumen; K2–K4, las tres primeras macros del sonido", cstr(ex.web_pb_foot(0)) === "Volume=0 dB" && cstr(ex.web_pb_foot(1)).startsWith("Bright=") && ex.web_pb_grp() === 0, ftxt());
turn(PRESETS, 1);
check("PRESETS: la familia siguiente (EP: FM6 TINE EP), polifónica", ex.web_pb_snd(0) === 0x100 && (ex.web_pb_trk_sound(0) & 0xFFFF) === 0x000C && cstr(ex.web_pb_toast()) === "chords: EP · TINE EP", `${ex.web_pb_trk_sound(0).toString(16)} · ${cstr(ex.web_pb_toast())}`);
turn(ALGO, 1);
check("ALGORITHM: la variante (SINE KEY de ANALOG)", ex.web_pb_snd(0) === 0x101 && (ex.web_pb_trk_sound(0) & 0xFFFF) === 0x0500);
render(300);
keyDown(WHITE[0]); render(400);
png("30-edit");
keyUp(WHITE[0]); render(60);
check("los acordes suenan con el sonido nuevo", ex.web_pb_ons() > 0);
selc(-1);
check("SELECT atrás: la melodía (da la vuelta), y el teclado pasa a melodía", chan() === 4 && cstr(ex.web_pb_tag()) === "MELODY" && ex.web_pb_mel() === 1 && ex.web_pb_snd(1) === 0x800);
turn(PRESETS, -1); turn(PRESETS, 1);
check("PRESETS en la melodía: vuelve a Viento (FLUTE de SAMPLE)", ex.web_pb_snd(1) === 0x800 && (ex.web_pb_trk_sound(1) & 0xFFFF) === 0x0204);
// (Port 38) el loop suena con el instrumento de la melodía: su pista (la 5) es una copia de la de la melodía
check("Port 38: el loop tiene el sonido de la melodía (FLUTE de SAMPLE en la pista 5)", ex.web_pl(23) === (ex.web_pb_trk_sound(1) & 0xFFFF), `${ex.web_pl(23).toString(16)} ${ex.web_pb_trk_sound(1).toString(16)}`);
{
  keyDown(WHITE[2]); render(200);
  const lv = ex.web_pb_voices(8), mv = ex.web_pb_voices(5);
  keyUp(WHITE[2]); render(600);
  check("Port 38: en EDIT melodía el teclado suena en la pista de la melodía", lv === 0 && mv === 1, `loop ${lv} melodía ${mv}`);
  const f0 = cstr(ex.web_pb_foot(1));
  turn(EN.K2, -3); render(60);
  const ed = cstr(ex.web_pb_foot(1)), same = () => Array.from({ length: 150 }, (_, i) => i).every(i => i % 148 === 0 || ex.web_pb_tp(1, i) === ex.web_pb_tp(4, i));   // (Port 41: menos el volumen, P_LEVEL 0)
  check("Port 38: la macro editada en la melodía también queda en el loop", ed !== f0 && same(), ed);
  png("39a-edit-melodia-editada");
  ex.web_buttons(SELMASK); render(60); ex.web_enc(ALGO, 1); render(80); ex.web_buttons(0); render(60);
  check("v4.65: SEL + ALGORITHM devuelve las macros de fábrica (la variante no cambia)", cstr(ex.web_pb_foot(1)) === f0 && ed !== f0 && ex.web_pb_snd(1) === 0x800 && same() && cstr(ex.web_pb_toast()).startsWith("factory:"), `${f0} → ${ed} → ${cstr(ex.web_pb_foot(1))} · ${cstr(ex.web_pb_toast())}`);
}
selc(-1);
{
  const s1 = ex.web_pb_snd(1);
  turn(PRESETS, 1); turn(ALGO, 1);
  check("0.62: el loop: sólo su volumen (PRESETS y ALGORITHM, nada); el teclado sigue en melodía", chan() === 3 && cstr(ex.web_pb_tag()) === "MELODY" && cstr(ex.web_pb_foot(1)) === "=" && ex.web_pb_snd(1) === s1 && ex.web_pb_mel() === 1, ftxt());
  png("39h-edit-loop");
}
selc(-1);
check("EDIT batería (kit del estilo); (0.71) la etiqueta sigue siendo la del teclado", ex.web_pb_scr() === 7 && chan() === 2 && ex.web_pb_edit(0) === 0 && cstr(ex.web_pb_tag()) === "MELODY", cstr(ex.web_pb_tag()));
turn(EN.K2, 1);
check("EDIT batería K2: kit Acústica (STD de Skiff) para todas las partes", ex.web_pb_edit(0) === 1 && ex.web_pb_edit(3) === 0 && cstr(ex.web_pb_toast()) === "drums: Acoustic", cstr(ex.web_pb_toast()));
turn(PRESETS, 1);
check("PRESETS en la batería: el kit siguiente (808: KIT 80)", ex.web_pb_edit(0) === 2 && ex.web_pb_edit(3) === 4, `${ex.web_pb_edit(3)}`);
const tn0 = ex.web_pb_edit(5);
turn(EN.K3, 2);
check("EDIT batería K3: el tono de la batería", ex.web_pb_edit(5) === tn0 + 8, `${tn0} → ${ex.web_pb_edit(5)}`);
png("39-edit-bateria");
turn(PRESETS, -2);
check("PRESETS atrás: el kit del estilo otra vez", ex.web_pb_edit(0) === 0);
// (Port 22) el bajo en su pista; (0.59) el teclado pasa a bajo para escucharlo
selc(-1);
check("EDIT bajo (de fábrica: Cuerda, PICK BASS de FM6, en la pista 3); el teclado toca el bajo", chan() === 1 && ex.web_pb_mel() === 2 && ex.web_pb_bass() === (1 << 16 | 0x100) && (ex.web_pb_trk_sound(2) & 0xFFFF) === 0x0C0C, `${ex.web_pb_bass().toString(16)} ${ex.web_pb_trk_sound(2).toString(16)}`);
png("39b-edit-bajo");
keyDown(WHITE[0]); render(300);
check("el bajo suena en su pista y los acordes sin él", ex.web_pb_voices(6) === 1 && chordVoices() === last().length - 1, `bajo ${ex.web_pb_voices(6)} acordes ${chordVoices()} de ${last().length}`);
keyUp(WHITE[0]); render(2000);
turn(PRESETS, -1);
check("PRESETS: «con los acordes» (como antes: sin pista propia)", ex.web_pb_bass() === 0 && cstr(ex.web_pb_toast()) === "bass: With chords", cstr(ex.web_pb_toast()));
png("39c-edit-bajo-acordes");
keyDown(WHITE[0]); render(300);
check("… el bajo vuelve a sonar con los acordes", ex.web_pb_voices(6) === 0 && chordVoices() === last().length, `bajo ${ex.web_pb_voices(6)} acordes ${chordVoices()}`);
keyUp(WHITE[0]); render(2000);
turn(PRESETS, 2); turn(ALGO, 1);
check("PRESETS y ALGORITHM: Sintético, SQR BASS", ex.web_pb_bass() === (1 << 16 | 0x201) && cstr(ex.web_pb_toast()) === "bass: Synth · SQR BASS", cstr(ex.web_pb_toast()));
turn(ALGO, -1); turn(PRESETS, -1);
check("de vuelta al de fábrica", ex.web_pb_bass() === (1 << 16 | 0x100));
// (Port 41) la mezcla: el volumen de cada pista respecto del de fábrica, en pasos de 0,5 dB (P_LEVEL de Skiff); (0.62) K1
{
  const lv = (t) => ex.web_pb_tp(t, 0), mx = (c) => ex.web_pb_mx(c), MX = { CH: 0, BA: 1, DR: 2, LO: 3, ME: 4 };
  check("… de fábrica todo a 0 dB; el loop a −2 dB (la fuerza al 80 % de antes)", [0, 1, 2, 4].every((c) => mx(c) === 0) && mx(MX.LO) === -4 && ex.web_pl(8) === -4,
        `${[0, 1, 2, 3, 4].map(mx)}`);
  selc(-1);
  check("SELECT: los acordes otra vez; el teclado vuelve a acordes", chan() === 0 && ex.web_pb_mel() === 0 && cstr(ex.web_pb_foot(0)) === "Volume=0 dB", ftxt());
  const c0 = lv(0), b0 = lv(2), d0 = lv(3), s0 = ex.web_pb_snd(0);
  turn(EN.K1, -2);
  check("K1: los acordes, de a 1 dB (dos pasos de LEVEL)", mx(MX.CH) === -4 && lv(0) === c0 - 4 && cstr(ex.web_pb_foot(0)) === "Volume=−2 dB", cstr(ex.web_pb_foot(0)));
  ex.web_buttons(SELMASK); render(60); ex.web_enc(EN.K1, -1); render(60); ex.web_buttons(0); render(60);
  check("SEL + K1: de a 0,5 dB", mx(MX.CH) === -5 && lv(0) === c0 - 5 && cstr(ex.web_pb_foot(0)) === "Volume=−2.5 dB", cstr(ex.web_pb_foot(0)));
  selc(1); turn(EN.K1, 2); selc(1); turn(EN.K1, -3); selc(1); turn(EN.K1, 1);
  render(100);
  check("bajo +2 dB, batería −3 dB, loop −1 dB (en su pista: el de fábrica de la melodía más el suyo)",
        mx(MX.BA) === 4 && lv(2) === b0 + 4 && mx(MX.DR) === -6 && lv(3) === d0 - 6 && mx(MX.LO) === -2 && lv(4) === lv(1) - 2,
        `${[0, 1, 2, 3, 4].map(mx)} · ${[0, 1, 2, 3, 4].map(lv)}`);
  check("… y el teclado quedó en bajo (la batería y el loop no lo cambian)", ex.web_pb_mel() === 2);
  png("39d-edit-mezcla");
  selc(1);
  check("SELECT: la melodía", chan() === 4 && cstr(ex.web_pb_foot(0)) === "Volume=0 dB" && ex.web_pb_mel() === 1, ftxt());
  const m0 = lv(1);
  turn(EN.K1, 1); render(100);
  check("K1: la melodía +1 dB; el loop no se mueve con ella", mx(MX.ME) === 2 && lv(1) === m0 + 2 && lv(4) === m0 - 2, `${lv(1)} ${lv(4)}`);
  png("39e-edit-mezcla-melodia");
  selc(-2);
  turn(EN.K1, -30);
  check("debajo de −24 dB, apagada (LEVEL 0)", mx(MX.DR) === -128 && lv(3) === 0 && cstr(ex.web_pb_foot(0)) === "Volume=off", ftxt());
  png("39f-edit-mezcla-apagada");
  turn(EN.K1, 1);
  check("… y vuelve desde −24 dB", mx(MX.DR) === -48 && lv(3) === d0 - 48);
  turn(EN.K1, 31);
  check("hasta +6 dB, no más", mx(MX.DR) === 12 && lv(3) === d0 + 12, `${mx(MX.DR)}`);
  turn(EN.K1, -9);
  // cambiar de sonido conserva la mezcla
  selc(-2); turn(PRESETS, 1);
  check("Port 41: otro preset de acordes, con su volumen de fábrica, y la mezcla se conserva", mx(MX.CH) === -5 && ex.web_pb_snd(0) !== s0, `${mx(MX.CH)}`);
  turn(PRESETS, -1);
  turn(ALGO, 1);
  check("… y de vuelta (la misma variante), el mismo LEVEL de antes", lv(0) === c0 - 5 && ex.web_pb_snd(0) === s0, `${lv(0)} ${c0} ${ex.web_pb_snd(0).toString(16)}`);
  selc(2);
  check("la batería: K1 Volumen, el mismo de la mezcla, en dB", cstr(ex.web_pb_foot(0)) === "Volume=−3 dB", cstr(ex.web_pb_foot(0)));
  turn(EN.K1, 1);
  check("… y lo mueve", mx(MX.DR) === -4, `${mx(MX.DR)}`);
  selc(-1); turn(PRESETS, -1);                          // el bajo con los acordes: su volumen no se mueve
  turn(EN.K1, 2); turn(EN.K2, 2);
  check("el bajo con los acordes: K1 con candado («acordes»), no cambia; sin macros", mx(MX.BA) === 4 && cstr(ex.web_pb_foot(0)) === "Volume=chords" && cstr(ex.web_pb_foot(1)) === "=", ftxt());
  png("39g-edit-mezcla-bajo-acordes");
  turn(PRESETS, 1);
  check("el bajo propio otra vez, con su +2 dB", ex.web_pb_bass() === (1 << 16 | 0x100) && lv(2) === b0 + 4, `${lv(2)} ${b0}`);
}
selc(-1);
check("los acordes otra vez: vuelve el teclado a acordes", ex.web_pb_mel() === 0 && ex.web_pb_scr() === 7 && chan() === 0);
const mk0 = ex.web_pb_edit(4);
turn(EN.K2, -3);
check("EDIT K2: la macro Brillo (el corte de ANALOG)", ex.web_pb_edit(4) === mk0 - 12, `${mk0} → ${ex.web_pb_edit(4)}`);
png("40-edit-macros");
turn(ALGO, -1);
tap(EDITB);
check("0.62: EDIT otra vez: el canal siguiente (el bajo), con el teclado", chan() === 1 && ex.web_pb_mel() === 2);
tap(HOMEB);
check("0.62: al salir de EDIT, el teclado vuelve al de antes (acordes)", ex.web_pb_scr() === 0 && ex.web_pb_mel() === 0);
ex.web_pb_set_mel(1); render(60);
tap(EDITB);
check("0.62: con el teclado en melodía, EDIT llega a la melodía", chan() === 4 && ex.web_pb_mel() === 1);
selc(1); selc(1);
ex.web_buttons(SELMASK); render(60); ex.web_buttons(0); render(60);
tap(HOMEB);
check("0.62: si el teclado se cambió a mano (SEL) en EDIT, se queda así al salir", ex.web_pb_mel() === 0, `${ex.web_pb_mel()}`);
check("HOME a la canción", ex.web_pb_scr() === 0);

// ---- SEL + SEQ: silencio rápido (sin acordes → sin batería → todo)
render(500);
ex.web_buttons(SELMASK | 1 << 9); render(60); ex.web_buttons(SELMASK); render(60); ex.web_buttons(0); render(60);
check("SEL + SEQ: sin acordes (el corte de Skiff en la pista 1)", (ex.web_pb_mix() & 15) === 1 && ((ex.web_pb_mix() >> 4) & 255) === 5, cstr(ex.web_pb_toast()));
keyDown(WHITE[0]); render(100);
const pkMute = render(400);
keyUp(WHITE[0]); render(800);
check("… y los acordes no se oyen", pkMute < 0.03, `pico ${pkMute.toFixed(3)}`);
png("42-sin-acordes");
ex.web_buttons(SELMASK | 1 << 9); render(60); ex.web_buttons(SELMASK); render(60); ex.web_buttons(0); render(60);
check("SEL + SEQ otra vez: sin batería", (ex.web_pb_mix() & 15) === 2 && ((ex.web_pb_mix() >> 4) & 255) === 8);
ex.web_buttons(SELMASK | 1 << 9); render(60); ex.web_buttons(SELMASK); render(60); ex.web_buttons(0); render(60);
check("SEL + SEQ otra vez: suena todo", (ex.web_pb_mix() & 0xFFF) === 0 && cstr(ex.web_pb_toast()) === "everything plays");
keyDown(WHITE[0]); render(100);
const pkOn = render(400);
keyUp(WHITE[0]); render(800);
check("… y los acordes vuelven", pkOn > 0.01, `pico ${pkOn.toFixed(3)}`);
// ---- (hito 5) en el FM-1 leer un puntero nulo es un error de bus (la pantalla roja al apretar LFO); aquí no falla
check("hito 5: FX, ENV y LFO: ninguna casilla de perilla sin rótulo (puntero nulo)", ex.web_pb_pp_nulls() === 0, `${ex.web_pb_pp_nulls()} nulas`);
// ---- (hito 5) sin visuales al tocar: la pantalla sigue a la vista con las teclas apretadas
{
  keyDown(WHITE[2]); render(700);
  const held = seenTexts();
  png("43-tocando-sin-arte");
  keyUp(WHITE[2]); render(300);
  check("hito 5: al tocar, la pantalla no se tapa (sin visuales)", held.includes("HOME") && held.includes("Loops") && !held.some((t) => t.startsWith("FIG.")), `${held.length} textos`);
}

// ---- SEL + FX: congela la reverb
const rs0 = ex.web_pb_mix() >> 16;
ex.web_buttons(SELMASK | 1 << 0); render(60); ex.web_buttons(SELMASK); render(60); ex.web_buttons(0); render(60);
check("SEL + FX: congela la reverb (sin envíos, cola al máximo)", ((ex.web_pb_mix() >> 12) & 1) === 1 && (ex.web_pb_mix() >> 16) === 127, cstr(ex.web_pb_toast()));
ex.web_buttons(SELMASK | 1 << 0); render(60); ex.web_buttons(SELMASK); render(60); ex.web_buttons(0); render(60);
check("SEL + FX otra vez: la suelta, como estaba", ((ex.web_pb_mix() >> 12) & 1) === 0 && (ex.web_pb_mix() >> 16) === rs0, cstr(ex.web_pb_toast()));

// ---- guardar (hito 4): SAVE > canciones > guardar; la guardada; el autoguardado
check("hay flash en el simulador", ex.web_pb_flash_ok() === 1);
render(4000);                                                        // lo que cambió arriba, autoguardado
check("autoguardado: la canción quieta 3 s se guarda sola", ex.web_pb_auto_ok() === 1 && cstr(ex.web_pb_rec_name()) === cstr(ex.web_pb_song_name()), cstr(ex.web_pb_rec_name()));
// (0.73) ocho lugares: guardar en uno libre le pone un nombre al azar (con su artículo: la tragamonedas); encima de otra
// canción o borrar, OCT+ dos veces; abrir; SEL + SAVE en su lugar o en el primero libre
const myParts = ex.web_pb_npart();
const toSave = () => { tap(7); while (ex.web_pb_spage() !== 0) tap(7); render(60); };
const slotAct = (i, a) => { while (ex.web_pb_scur() !== i) turn(EN.K1, 1); while ((ex.web_pb_sact() & 255) !== a) turn(EN.K2, 1); render(60); };
const ART_ES = /^(The|A|An) \S+ \S+$/;
toSave();
slotAct(2, 1);                                                       // el lugar 3, Guardar
const fw0 = ex.web_flash_writes_count();
tap(BB.OCTUP);
const nm1 = cstr(ex.web_pb_song_name());
check("0.73: guardar en un lugar libre: un nombre al azar que empieza con artículo", (ex.web_pb_slot(2) & 1) === 1 && ex.web_flash_writes_count() > fw0 &&
  ART_ES.test(nm1) && cstr(ex.web_pb_slot_name(2)) === nm1 && ex.web_pb_slot_cur() === 2, `${nm1} · ${ex.web_pb_slot(2)}`);
check("0.73: … la tragamonedas gira", ex.web_pb_rolling() === 1);
render(250);
png("73-guardar-girando");
render(1600);
check("0.73: … y se para, con el nombre", ex.web_pb_rolling() === 0 && nm1.split(" ").every((w) => seenTexts().includes(w)), seenTexts().join("|"));
check("0.73: el lugar dice sus partes y su tempo", (ex.web_pb_slot(2) >> 8 & 255) === myParts && seenTexts().some((t) => t.startsWith(`${myParts} parts · `) && t.endsWith(" BPM")),
  seenTexts().filter((t) => t.includes("parts")).join("|"));
png("73-canciones");
slotAct(2, 3); tap(BB.OCTUP);                                        // Nueva: en blanco, de ningún lugar
check("0.73: «Nueva»: la canción en blanco no viene de ningún lugar", cstr(ex.web_pb_song_name()) === "New" && ex.web_pb_slot_cur() === 255, `${ex.web_pb_slot_cur()}`);
toSave(); slotAct(5, 1); tap(BB.OCTUP); render(1800);
const nm2 = cstr(ex.web_pb_song_name());
check("0.73: otra en el lugar 6, con otro nombre; la que suena es esa", ART_ES.test(nm2) && nm2 !== nm1 && ex.web_pb_slot_cur() === 5 && (ex.web_pb_slot(5) >> 8 & 255) === 1, nm2);
slotAct(2, 0); tap(BB.OCTUP);                                        // Abrir el lugar 3
check("0.73: abrir el lugar 3: su canción, su nombre", cstr(ex.web_pb_song_name()) === nm1 && ex.web_pb_npart() === myParts && ex.web_pb_slot_cur() === 2 &&
  cstr(ex.web_pb_toast()) === `song: ${nm1}`, cstr(ex.web_pb_toast()));
toSave();
check("0.73: al entrar a SAVE, el marco en el lugar de la que suena", ex.web_pb_scur() === 2, `${ex.web_pb_scur()}`);
slotAct(2, 1); tap(BB.OCTUP);
check("0.73: guardar en su mismo lugar: sin preguntar, el mismo nombre", cstr(ex.web_pb_toast()) === "saved" && cstr(ex.web_pb_slot_name(2)) === nm1 && ex.web_pb_rolling() === 0,
  `${cstr(ex.web_pb_toast())} · ${cstr(ex.web_pb_slot_name(2))}`);
slotAct(5, 1);
const fw1 = ex.web_flash_writes_count();
tap(BB.OCTUP); render(100);
check("0.73: guardar encima de otra: el primer OCT+ pregunta (nada se escribe)", (ex.web_pb_sact() >> 8) === 1 && ex.web_flash_writes_count() === fw1 &&
  cstr(ex.web_pb_slot_name(5)) === nm2 && seenTexts().includes("OCT+ again to replace it"), seenTexts().filter((t) => t.startsWith("OCT+")).join("|"));
png("73b-reemplazar");
turn(EN.K1, 1); turn(EN.K1, -1);
check("0.73: … girar una perilla lo suelta", (ex.web_pb_sact() >> 8) === 0);
tap(BB.OCTUP); tap(BB.OCTUP); render(1800);
const nm3 = cstr(ex.web_pb_slot_name(5));
check("0.73: … el segundo la reemplaza, con otro nombre (es otra canción)", ART_ES.test(nm3) && nm3 !== nm2 && nm3 !== nm1 && ex.web_pb_slot_cur() === 5 &&
  (ex.web_pb_slot(5) >> 8 & 255) === myParts && cstr(ex.web_pb_slot_name(2)) === nm1, `${nm3}`);
slotAct(5, 2); tap(BB.OCTUP); render(100);
check("0.73: borrar: el primer OCT+ pregunta", (ex.web_pb_slot(5) & 1) === 1 && seenTexts().includes("OCT+ again to delete it"));
tap(BB.OCTUP); render(100);
check("0.73: … el segundo lo deja libre; la que suena ya no tiene lugar", (ex.web_pb_slot(5) & 1) === 0 && ex.web_pb_slot_cur() === 255 && cstr(ex.web_pb_toast()) === "deleted",
  `${ex.web_pb_slot(5)} · ${ex.web_pb_slot_cur()}`);
png("73c-borrada");
tap(HOMEB);
ex.web_buttons(SELMASK | 1 << 7); render(60); ex.web_buttons(0); render(60);
const nm4 = cstr(ex.web_pb_song_name());
check("0.73: SEL + SAVE sin lugar: en el primero libre (el 1), con nombre", ex.web_pb_slot_cur() === 0 && ART_ES.test(nm4) && cstr(ex.web_pb_toast()) === `saved in 1: ${nm4}`,
  cstr(ex.web_pb_toast()));
ex.web_buttons(SELMASK | 1 << 7); render(60); ex.web_buttons(0); render(60);
check("0.73: SEL + SAVE otra vez: en su lugar, el mismo nombre", cstr(ex.web_pb_toast()) === "saved" && cstr(ex.web_pb_song_name()) === nm4);
{                                                                    // lo que tiene cada lugar: acordes, batería, bajo, loop
  ex.web_pb_factory(0); render(100);                                 // la Demo pivote: acordes y batería, sin líneas de bajo
  for (let f = 0; f < 8; f++) ex.web_pb_fig_put(f, 0);
  toSave(); slotAct(3, 1); tap(BB.OCTUP); render(1800);
  const h0 = ex.web_pb_slot(3) >> 1 & 15;
  ex.web_pb_fig_put(2, 2 + 47 * 3); ex.web_pb_prog_line_set(0, 3);   // la línea 3, con una nota, en la primera sección
  tap(BB.OCTUP); render(100);
  const h1 = ex.web_pb_slot(3) >> 1 & 15;
  check("0.73: el lugar dice lo que tiene: acordes y batería; con una línea de bajo en uso, también el bajo", h0 === 3 && h1 === 7, `${h0} → ${h1}`);
  check("0.73: en la grilla, C D B L", ["C", "D", "B", "L"].every((l) => seenTexts().includes(l)));
  slotAct(4, 3); tap(BB.OCTUP); toSave(); slotAct(4, 1); tap(BB.OCTUP); render(400);
  const en = cstr(ex.web_pb_slot_name(4));
  check("0.73: el nombre al azar: The / A / An, adjetivo, sustantivo", /^(The|A|An) \S+ \S+$/.test(en), en);
  png("73d-canciones-en"); render(1600);
  tap(HOMEB);
}
{                                                                    // al encender: los lugares siguen, y de cuál viene la que suena
  tap(7); while (ex.web_pb_spage() !== 0) tap(7); slotAct(2, 0); tap(BB.OCTUP); render(4000);
  const nor = new Uint8Array(mem.buffer, ex.web_nor(), ex.web_nor_size()).slice();
  const { instance: i2 } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: wasi, env: wasi });
  const e2 = i2.exports;
  if (e2._initialize) e2._initialize();
  e2.web_nor_erase();
  new Uint8Array(e2.memory.buffer, e2.web_nor(), e2.web_nor_size()).set(nor);
  e2.web_boot(); e2.web_pb_slots_scan();
  const nm = (p) => { const m = new Uint8Array(e2.memory.buffer); let q = p; while (m[q]) q++; return Buffer.from(m.subarray(p, q)).toString("utf8"); };
  check("0.73: al encender, los lugares siguen y la que suena viene del lugar 3", e2.web_pb_slot_cur() === 2 && nm(e2.web_pb_slot_name(2)) === nm1 &&
    [0, 2, 3, 4].every((i) => (e2.web_pb_slot(i) & 1) === 1) && [1, 5, 6, 7].every((i) => (e2.web_pb_slot(i) & 1) === 0), `${e2.web_pb_slot_cur()} ${nm(e2.web_pb_slot_name(2))}`);
}
tap(HOMEB);

// ---- FX · ENV · LFO: parámetros de Skiff
const FXB = 0, ENVB = 2, LFOB = 3, PATK = ex.web_pid(0), PLRATE = ex.web_pid(1), PDLY = ex.web_pid(2), GDMIX = ex.web_pid(3);
tap(FXB);
check("FX: delay", ex.web_pb_scr() === 8);
const dm0 = ex.web_g(GDMIX);
turn(EN.K4, -2);
check("FX delay K4: el tono (COLOR) del delay de Skiff", ex.web_g(GDMIX) < dm0, `${dm0} → ${ex.web_g(GDMIX)}`);
png("32-fx-delay");
tap(FXB);
check("FX otra vez: reverb", ex.web_pb_scr() === 8);
png("33-fx-reverb");
tap(FXB);
png("33b-fx-modulacion");
tap(FXB);
check("FX cuarta vez: master (P4/4)", ex.web_pb_scr() === 8 && ex.web_pb_lfo(8) === 3);
turn(EN.K1, 5);
check("FX master K1: filtro DJ = la perilla FILTER de Skiff (perf_k)", ex.web_pb_mst(0) === 20 && ex.web_pb_mst(4) === 40, `${ex.web_pb_mst(0)} ${ex.web_pb_mst(4)}`);
turn(EN.K2, 10); turn(EN.K3, 10); turn(EN.K4, 5);
keyDown(WHITE[0]);
const pkM = render(400);
keyUp(WHITE[0]); render(300);
check("FX master: saturación, compresión y brillo suenan (sin desbordes)", ex.web_pb_mst(1) === 40 && ex.web_pb_mst(2) === 40 && ex.web_pb_mst(3) === 20 && pkM > 0.01 && pkM < 1.01, `${pkM}`);
png("33c-fx-master");
turn(EN.K1, -5); turn(EN.K2, -10); turn(EN.K3, -10); turn(EN.K4, -5);
check("FX master en 0: nada", ex.web_pb_mst(0) === 0 && ex.web_pb_mst(4) === 0 && ex.web_pb_mst(1) === 0);
// (0.62) FX P5: el filtro de cada instrumento (antes en EDIT): K1 de cuál, K2 tipo, K3 corte, K4 resonancia; SELECT: drive
{
  const foot = (k) => cstr(ex.web_pb_foot(k)), ALGO = 1;
  tap(FXB);
  check("0.62: FX quinta vez: el filtro (P5/5), de los acordes, apagado (abierto)", ex.web_pb_scr() === 8 && ex.web_pb_lfo(8) === 4 && foot(0) === "Instr.=chords" && ex.web_pb_edit(1) === 0 && foot(2) === "Cutoff=open", [0, 1, 2, 3].map(foot).join(" | "));
  turn(EN.K3, -8);
  check("filtro K3: el corte lo enciende y baja", ex.web_pb_edit(1) === 1 && ex.web_pb_edit(2) === 127 - 32, `${ex.web_pb_edit(2)}`);
  turn(EN.K4, 10);
  png("41-fx-filtro");
  turn(EN.K1, 1);
  check("K1: el de la melodía, aparte (apagado)", foot(0) === "Instr.=melody" && foot(2) === "Cutoff=open" && ex.web_pb_edit(1) === 1, foot(0));
  turn(EN.K1, 1);
  check("… y K1 vuelve a los acordes", foot(0) === "Instr.=chords" && foot(2) !== "Cutoff=open", foot(2));
  turn(0, 1);
  const dr0 = foot(1);
  turn(EN.K2, 3);
  check("SELECT: el drive (K2), del mismo instrumento", dr0.startsWith("Drive=") && foot(1) !== dr0 && foot(0) === "Instr.=chords", `${dr0} → ${foot(1)}`);
  png("41b-fx-drive");
  turn(EN.K2, -3); turn(0, -1);
  turn(ALGO, 1);
  check("otra variante: el filtro propio sigue", ex.web_pb_edit(1) === 1 && ex.web_pb_edit(2) === 127 - 32);
  turn(ALGO, -1);
}
tap(FXB);
{ // (0.68) FX P6: la matriz de envíos (canales × efectos). K1 el efecto, K2 el canal, K3 cuánto, OCT+ prende o apaga
  const PREV = ex.web_pid(2) + 1, BASS = 2, MEL = 1, LOOPT = 4, CH = 0;   // P_REV va después de P_DLY (core.h); pistas: pibot_app.c
  render(100);
  check("0.68: FX P6 «envíos»: K1 Efecto · K2 Canal · K3 Envío", ex.web_pb_lfo(8) === 5 && cstr(ex.web_pb_foot(0)).startsWith("Effect=delay") && cstr(ex.web_pb_foot(1)) === "Channel=chords", `${cstr(ex.web_pb_foot(0))} ${cstr(ex.web_pb_foot(1))}`);
  const d0 = ex.web_tp(CH, PDLY);
  turn(EN.K3, 3);
  check("0.68: K3: el envío de los acordes al delay sube", ex.web_tp(CH, PDLY) > d0, `${d0} → ${ex.web_tp(CH, PDLY)}`);
  turn(EN.K3, -3);
  turn(EN.K1, 1); turn(EN.K2, 3);
  const m0 = ex.web_tp(MEL, PREV);
  turn(EN.K3, 2); render(60);
  check("0.68: melodía → reverb: sube, y el loop la sigue", cstr(ex.web_pb_foot(1)) === "Channel=melody" && ex.web_tp(MEL, PREV) > m0 && ex.web_tp(LOOPT, PREV) === ex.web_tp(MEL, PREV), `${m0} → ${ex.web_tp(MEL, PREV)} loop ${ex.web_tp(LOOPT, PREV)}`);
  turn(EN.K3, -2);
  turn(EN.K2, -2); render(60);
  const b0 = ex.web_tp(BASS, PREV);
  tap(BB.OCTUP); render(60);
  const b1 = ex.web_tp(BASS, PREV);
  tap(BB.OCTUP); render(60);
  check("0.68: bajo → reverb: OCT+ lo prende o apaga, y vuelve a lo que mandaba", cstr(ex.web_pb_foot(1)) === "Channel=bass" && (b0 ? b1 === 0 : b1 > 0) && ex.web_tp(BASS, PREV) === (b0 ? b0 : ex.web_tp(BASS, PREV)) && ex.web_tp(BASS, PREV) !== b1, `${b0} → ${b1} → ${ex.web_tp(BASS, PREV)}`);
  png("68-fx-envios");
  turn(EN.K1, -1); turn(EN.K2, -1);
}
tap(FXB);
check("FX otra vez: vuelve al delay", ex.web_pb_lfo(8) === 0);
// los efectos que escribió πbot: cinta, shimmer, pre-delay, ensamble. Cada uno: suena distinto, sin desbordes
const energy = (ms) => {
  const n = Math.round(ms * ex.web_sample_rate() / 1000); let e = 0, pk = 0;
  for (let k = 0; k < n; k += 128) {
    const m = Math.min(128, n - k); ex.web_render(m);
    const l = new Float32Array(mem.buffer, ex.web_out_l(), m), r = new Float32Array(mem.buffer, ex.web_out_r(), m);
    for (let i = 0; i < m; i++) { e += l[i] * l[i] + r[i] * r[i]; pk = Math.max(pk, Math.abs(l[i]), Math.abs(r[i])); }
  }
  return [e, pk];
};
const hit = () => { keyDown(WHITE[0]); const a = energy(250); keyUp(WHITE[0]); const b = energy(1800); render(2500); return [a[0] + b[0], Math.max(a[1], b[1]), b[0]]; };
const fxt0 = [0, 1, 2, 3].map(i => ex.web_pb_fxt(i));
check("FX: los tipos de fábrica, como los de Skiff (estéreo · sala · chorus · sin pre)", fxt0.join() === "1,0,0,0" && ex.web_pb_fxt(4) === 0, fxt0.join());
turn(0, -1);                                   // (el delay quedó en SELECT 2: los envíos)
const dBase = hit();
turn(EN.K1, 2);
check("FX delay K1: cinta = MONO de Skiff + la cinta de πbot", ex.web_pb_fxt(0) === 3 && ex.web_pb_fxt(5) === 0 && (ex.web_pb_fxt(4) & 1) === 1);
png("32b-fx-cinta");
const dTape = hit();
check("cinta: suena distinto, sin desbordes", Math.abs(dTape[0] - dBase[0]) > dBase[0] * 0.001 && dTape[1] < 1.01 && isFinite(dTape[0]), `${dBase[0].toFixed(2)} → ${dTape[0].toFixed(2)} pico ${dTape[1].toFixed(3)}`);
turn(EN.K1, -2);
tap(FXB);
turn(EN.K1, 3);
check("FX reverb K1: shimmer = HALL + el transpositor", ex.web_pb_fxt(1) === 3 && ex.web_pb_fxt(6) === 2 && (ex.web_pb_fxt(4) & 2) === 2);
keyDown(WHITE[0]); render(250); keyUp(WHITE[0]);
let shMax = 0, shPk = 0;
for (let i = 0; i < 40; i++) { shPk = Math.max(shPk, render(40)); shMax = Math.max(shMax, ex.web_pb_fxt(8)); }
check("shimmer: la cola transpuesta vuelve a entrar a la reverb, sin dispararse", shMax > 5 && shMax <= 8000 && shPk < 1.01, `vuelta ${shMax} pico ${shPk.toFixed(3)}`);
render(2500);
const rShim = hit();
const late = energy(4000);
check("shimmer: se apaga solo (no queda sonando)", late[1] < 0.02, `${late[1]}`);
turn(EN.K3, 25);
check("FX reverb K3: pre-delay 180 ms", ex.web_pb_fxt(3) === 100 && (ex.web_pb_fxt(4) >> 8) === 7938, `${ex.web_pb_fxt(4) >> 8}`);
png("33d-fx-shimmer-pre");
const rPre = hit();
check("pre-delay: suena distinto, sin desbordes", Math.abs(rPre[0] - rShim[0]) > rShim[0] * 0.001 && rPre[1] < 1.01, `${rShim[0].toFixed(2)} → ${rPre[0].toFixed(2)}`);
turn(EN.K3, -25); turn(EN.K1, -3);
check("reverb de vuelta: sala, sin pre", ex.web_pb_fxt(1) === 0 && ex.web_pb_fxt(3) === 0 && (ex.web_pb_fxt(4) & 2) === 0);
tap(FXB);
turn(0, 1); const mS0 = ex.web_tp(0, ex.web_pid(2)); turn(EN.K2, 0); turn(0, -1);
const mBase = hit();
turn(EN.K1, 3);
check("FX modulación K1: ensamble = CHORUS + tres voces de πbot", ex.web_pb_fxt(2) === 3 && ex.web_pb_fxt(7) === 0 && (ex.web_pb_fxt(4) & 4) === 4);
png("33e-fx-ensamble");
const mEns = hit();
check("ensamble: suena distinto, sin desbordes", Math.abs(mEns[0] - mBase[0]) > 0 && mEns[1] < 1.01 && isFinite(mEns[0]), `${mBase[0].toFixed(3)} → ${mEns[0].toFixed(3)}`);
turn(EN.K1, -3);
tap(FXB); tap(FXB); tap(FXB); tap(FXB);        // (0.62) master, filtro, (0.68) envíos, delay
check("FX: de vuelta al delay, todo como estaba", ex.web_pb_lfo(8) === 0 && ex.web_pb_fxt(4) === 0);
tap(ENVB);
const at0 = ex.web_tp(0, PATK);
turn(EN.K1, 5);
check("ENV K1: el ataque del instrumento activo (acordes)", ex.web_tp(0, PATK) === at0 + 20, `${at0} → ${ex.web_tp(0, PATK)}`);
png("34-env");
check("ENV P1: la curva (ADSR) en pantalla", ex.web_pb_scr() === 8);
tap(ENVB);
const PEG2A = ex.web_pid(4), PEG2R = ex.web_pid(5), PREL = ex.web_pid(6);
check("ENV otra vez: P2 filtro, apagado de entrada", ex.web_pb_fenv(0) === 0, `${ex.web_pb_fenv(0)}`);
png("34b-env-filtro-apagado");
turn(EN.K1, 10);
check("ENV P2 K1: Cantidad enciende ENV 2 → corte en la matriz", ex.web_pb_fenv(0) === 30 && ex.web_tp(0, PEG2R) === ex.web_tp(0, PREL), `${ex.web_pb_fenv(0)}`);
const ea0 = ex.web_tp(0, PEG2A);
turn(EN.K2, 3);
check("ENV P2 K2: el ataque del filtro (ENV 2)", ex.web_tp(0, PEG2A) === ea0 + 12, `${ea0} → ${ex.web_tp(0, PEG2A)}`);
png("34c-env-filtro");
const atFam = ex.web_tp(0, PATK);
turn(PRESETS, 1);
const atOther = ex.web_tp(0, PATK);
turn(PRESETS, -1);
check("ENV: cada familia guarda la suya (otra familia y vuelta)", ex.web_tp(0, PATK) === atFam && ex.web_pb_fenv(0) === 30, `${atFam} · ${atOther} → ${ex.web_tp(0, PATK)} · ${ex.web_pb_fenv(0)}`);
turn(EN.K1, -10);
check("ENV P2 K1 a cero: apagado, la matriz libre", ex.web_pb_fenv(0) === 0 && ex.web_tp(0, ex.web_pid(7)) === 0);
// (0.63) ENV elige su instrumento: SELECT 2, K2 «Instr.» (acordes, melodía, bajo); el teclado no cambia
{
  const foot = (k) => cstr(ex.web_pb_foot(k)), tag = () => cstr(ex.web_pb_tag()), tp = (t) => ex.web_tp(t, PATK);
  check("0.63: ENV abre en el que toca el teclado (acordes), con su etiqueta", ex.web_pb_envi() === 0 && tag() === "CHORDS", tag());
  turn(0, 1);
  check("0.63: SELECT 2: K2 «Instr.» = acordes (K1 vacía)", ex.web_pb_grp() === 1 && foot(1) === "Instr.=chords" && foot(0) === "=", `${foot(0)} ${foot(1)}`);
  turn(EN.K2, 1);
  check("K2: la melodía; el teclado sigue en acordes (y su etiqueta)", ex.web_pb_envi() === 1 && tag() === "CHORDS" && foot(1) === "Instr.=melody" && ex.web_pb_mel() === 0, `${tag()} ${foot(1)}`);
  turn(EN.K2, 1);
  check("K2: el bajo", ex.web_pb_envi() === 2 && tag() === "CHORDS" && foot(1) === "Instr.=bass", `${tag()} ${foot(1)}`);
  png("34d-env-instr-bajo");
  turn(0, -1); tap(ENVB);                                       // ENV P1, amplitud (el instrumento se queda)
  const ba0 = tp(2), ca0 = tp(0);
  turn(EN.K1, 3);
  check("0.63: ENV bajo K1: el ataque de la pista del bajo (la 3), no el de los acordes", ex.web_pb_envi() === 2 && ex.web_pb_lfo(8) === 0 && tp(2) === ba0 + 12 && tp(0) === ca0, `${ba0} → ${tp(2)} · ${ca0} → ${tp(0)}`);
  png("34e-env-bajo");
  turn(PRESETS, 1);
  const bOther = ex.web_pb_bass();
  turn(PRESETS, -1);
  check("ENV bajo: PRESETS cambia el bajo; al volver a su familia, su envolvente", bOther !== (1 << 16 | 0x100) && ex.web_pb_bass() === (1 << 16 | 0x100) && tp(2) === ba0 + 12, `${bOther.toString(16)} ${tp(2)}`);
  const sv = ex.web_pb_fig_store(0);
  check("0.63: el guardado lleva la pista del bajo (versión 10)", sv < 0xFFFFFFF0 && ex.web_pb_tb(PATK) === ba0 + 12, `${ex.web_pb_tb(PATK)}`);
  const s9 = ex.web_pb_fig_store(9);
  check("0.63: uno de la versión 9 se lee, sin la pista del bajo (queda la de fábrica)", s9 < 0xFFFFFFF0 && ex.web_pb_tb(PATK) === 0, `${s9.toString(16)} ${ex.web_pb_tb(PATK)}`);
  turn(PRESETS, -1);
  turn(EN.K1, 2);
  check("0.63: el bajo con los acordes: ENV con candado, no cambia nada", ex.web_pb_bass() === 0 && foot(0) === "Attack=—", foot(0));
  png("34f-env-bajo-acordes");
  turn(PRESETS, 1);
  turn(EN.K1, -3);
  check("… el bajo propio otra vez, y su ataque de antes", ex.web_pb_bass() === (1 << 16 | 0x100) && tp(2) === ba0, `${tp(2)} ${ba0}`);
  turn(0, 1); turn(EN.K2, 1); turn(0, -1);
  check("ENV de vuelta en acordes", ex.web_pb_envi() === 0);
}
tap(LFOB);
const PB1 = 12;
check("LFO: P1 LFO 1, apagada, sin lugar en la matriz", ex.web_pb_scr() === 8 && ex.web_pb_lfo(8) === 0 && ex.web_pb_lfo(2) === 0 && ex.web_mslot(0, PB1) === -1);
png("35-lfo-apagada");
turn(EN.K3, 4); render(50);
check("LFO K3: profundidad 20 → PB1 → corte (AMT 36) en los acordes", ex.web_pb_lfo(2) === 20 && ex.web_mslot(0, PB1) === (2 * 256 + 36), `${ex.web_mslot(0, PB1)}`);
const lsrc = new Set(), lph = [];
for (let i = 0; i < 12; i++) { render(80); lsrc.add(ex.web_pb_lfo(6)); lph.push(ex.web_pb_lfo(7)); }
check("LFO: la fuente se mueve (±20% de seno)", lsrc.size > 4 && Math.max(...lsrc) <= 6554 && Math.min(...lsrc) >= -6554, [...lsrc].join(" "));
turn(EN.K2, 4);
check("LFO K2: velocidad 1/4", ex.web_pb_lfo(1) === 8);
render(300);
png("35-lfo");
turn(EN.K4, 1);
check("LFO K4: volumen → AMP con AMT −64", ex.web_pb_lfo(3) === 1 && ex.web_mslot(0, PB1) === (4 * 256 + (256 - 64)), `${ex.web_mslot(0, PB1)}`);
turn(0, 1);
turn(EN.K2, 1);
check("LFO SELECT 2 K2: melodía; los acordes sueltan su lugar", ex.web_pb_lfo(4) === 2 && ex.web_mslot(0, PB1) === -1 && ex.web_mslot(1, PB1) === (4 * 256 + 192));
turn(EN.K3, 1);
check("LFO SELECT 2 K3: fase acorde (\"nota\" con la melodía)", ex.web_pb_lfo(5) === 2);
png("35b-lfo-grupo2");
tap(LFOB);
check("LFO otra vez: P2 LFO 2", ex.web_pb_lfo(8) === 1);
png("35c-lfo2");
tap(LFOB);
{ // (0.70) LFO P3 «canales»: filas acordes, bajo, batería, melodía; columnas LFO 1 y 2. OCT+ marca o quita
  const foot = (i) => cstr(ex.web_pb_foot(i));
  render(60);
  check("0.70: LFO P3 «canales»: K1 LFO · K2 Canal · K3 Prof. · K4 Dest.", ex.web_pb_lfo(8) === 2 && foot(0) === "LFO=LFO 1" && foot(1) === "Channel=chords" && foot(2) === "Depth=20", [0, 1, 2, 3].map(foot).join(" | "));
  turn(EN.K2, 1);
  tap(BB.OCTUP); render(60);
  check("0.70: bajo: OCT+ lo marca; la LFO 1 mueve el volumen del bajo y de la melodía", ex.web_pb_lfo(4) === 10 && ex.web_mslot(2, PB1) === (4 * 256 + 192) && ex.web_mslot(1, PB1) === (4 * 256 + 192), `${ex.web_pb_lfo(4)} ${ex.web_mslot(2, PB1)}`);
  png("70-lfo-canales");
  turn(EN.K2, 1); turn(EN.K4, 1); tap(BB.OCTUP); render(60);
  check("0.70: batería con afinación: marcada, pero no la toca", ex.web_pb_lfo(4) === 14 && ex.web_pb_lfo(3) === 2 && ex.web_mslot(3, PB1) === -1 && ex.web_mslot(2, PB1) !== -1, `${ex.web_pb_lfo(4)} ${ex.web_pb_lfo(3)} ${ex.web_mslot(3, PB1)}`);
  png("70b-lfo-bateria-sin-afin");
  tap(BB.OCTUP); turn(EN.K4, -1); turn(EN.K2, -1); tap(BB.OCTUP); turn(EN.K2, -1); render(60);
  check("0.70: … y quitados, otra vez sólo la melodía", ex.web_pb_lfo(4) === 2 && ex.web_pb_lfo(3) === 1 && ex.web_mslot(2, PB1) === -1, `${ex.web_pb_lfo(4)} ${ex.web_pb_lfo(3)}`);
}
tap(LFOB);
check("0.70: LFO otra vez: vuelve a P1", ex.web_pb_lfo(8) === 0);
turn(0, -1);
turn(EN.K3, -4); render(50);
check("LFO a 0: apagada, la matriz libre", ex.web_pb_lfo(2) === 0 && ex.web_mslot(1, PB1) === -1);
const ARPB = 8;
tap(ARPB);
check("ARP: patrón, en bloque (el acorde entero)", ex.web_pb_scr() === 9 && ex.web_pb_arp(0) === 0 && ex.web_pb_arp(5) === 0);
png("36-arp");
turn(EN.K2, 2);
check("ARP K2: arriba (0.50: K1 elige la manera)", ex.web_pb_arp(0) === 2);
keyDown(WHITE[0]);
const arpSeen = [];
for (let i = 0; i < 16; i++) { render(60); const a = ex.web_pb_arpn(); if (a && a !== arpSeen[arpSeen.length - 1]) arpSeen.push(a); }
const asc = arpSeen.slice(0, 3).every((n, i, v) => !i || n > v[i - 1]);
check("ARP arriba: la blanca mantenida sube nota por nota", arpSeen.length >= 3 && asc, arpSeen.join(" "));
keyUp(WHITE[0]); render(200);
const an0 = ex.web_pb_arpn(); render(400);
check("ARP: al soltar, no enciende más", ex.web_pb_arpn() === an0);
tap(ARPB);
check("ARP otra vez: detalle", ex.web_pb_arp(5) === 1);
turn(EN.K2, 1);
png("37-arp-detalle");
turn(EN.K2, -1);
const allWays = (w) => { for (let p = 0; p < ex.web_pb_nprog(); p++) for (let i = 0; i < ex.web_pb_prog_n(p); i++) ex.web_pb_pc_arp_set(p, i, w); };
allWays(1);                                                     // (0.66) los acordes, con la manera A (si no, «—»)
tap(10); render(200);
const songArp = new Set();
for (let i = 0; i < 20; i++) { render(50); songArp.add(ex.web_pb_arpn()); }
png("38-arp-cancion");
tap(10); render(300);
allWays(0);
check("ARP arriba con la canción: el acorde de la canción se arpegia", songArp.size >= 3, [...songArp].join(" "));
tap(ARPB); tap(ARPB); tap(ARPB);                                // (0.60) detalle → líneas → (0.67) línea → patrón
turn(EN.K2, -2);
check("ARP K2 atrás: bloque otra vez", ex.web_pb_arp(0) === 0);
{ // (0.50) las 12 maneras: K1 elige cuál se edita (y con cuál suena el teclado aquí); cada una es aparte
  turn(EN.K1, 1);
  check("0.50: ARP K1: la manera B", ex.web_pb_arow() === 1);
  turn(EN.K2, 3);
  check("0.50: ARP K2 edita sólo B (abajo); A sigue en bloque", ex.web_pb_arp(0) === 3 && ex.web_pb_way(0, 0) === 0, `B ${ex.web_pb_arp(0)} A ${ex.web_pb_way(0, 0)}`);
  keyDown(WHITE[0]); render(400);
  check("0.50: en ARP, la blanca suena con la manera que se edita (B)", ex.web_pb_aw() === 1, `${ex.web_pb_aw()}`);
  const dn = []; for (let i = 0; i < 16; i++) { render(60); const a = ex.web_pb_arpn(); if (a && a !== dn[dn.length - 1]) dn.push(a); }
  { let dw = 0, up = 0; for (let i = 1; i < dn.length; i++) (dn[i] < dn[i - 1] ? dw++ : up++);
    check("0.50: … y B baja nota por nota", dn.length >= 4 && dw >= 2 * up, dn.join(" ")); }
  keyUp(WHITE[0]); render(300);
  png("38b-arp-grilla");
  // SEQ: el primer acorde de la sección de la 1ª parte toca con B; los demás siguen a la sección (A)
  tap(HOMEB);
  tap(SEQB);
  for (let i = 0; i < 20 && !(ex.web_pb_sprog() < 255 && ex.web_pb_prog_n(ex.web_pb_sprog()) >= 3); i++) tap(SEQB);   // una con acordes
  const sq = ex.web_pb_sprog();
  for (let i = 0; i < 30 && ex.web_pb_csel() !== 0; i++) turn(EN.K1, -1);
  turn(0, 1); turn(EN.K4, 2);
  check("0.50: SEQ, un acorde, grupo 2 K4 «Manera»: la manera B", ex.web_pb_pc_arp(sq, 0) === 2 && seenTexts().includes("Way"), `${ex.web_pb_pc_arp(sq, 0)}`);
  png("38c-seq-toque");
  check("0.71: SEQ: la manera del acorde, abajo a la derecha (no en el cuadro)", seenTexts().includes("way B"), seenTexts().filter((t) => /manera|bajo/.test(t)).join(" | "));
  keyDown(WHITE[0]); render(200);
  check("0.50: en SEQ la blanca suena con la manera del acorde elegido", ex.web_pb_aw() === 1);
  keyUp(WHITE[0]); render(300);
  ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0);
  const seen = new Set(); for (let i = 0; i < 80; i++) { render(50); const k = ex.web_pb_pl_idx(); if (k !== 255) seen.add(`${k}:${ex.web_pb_aw()}`); }
  ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0); render(300);
  check("0.50: PLAY: el acorde 1 suena con B, los otros con (0.66) «—», la fija", seen.has("0:1") && [...seen].some((t) => !t.startsWith("0:") && t.endsWith(":8")) && ![...seen].some((t) => !t.startsWith("0:") && t.endsWith(":1")), [...seen].join(" "));
  turn(EN.K4, -2);
  for (let i = 0; i < 30 && ex.web_pb_csel() !== -1; i++) turn(EN.K1, -1);
  check("0.66: SEQ, la sección, K3 «Manera»: «—» si todos sus acordes son «—»", seenTexts().includes("—"), seenTexts().slice(-8).join("|"));
  turn(EN.K3, 3);
  { const nq = ex.web_pb_prog_n(sq); let allC = nq > 0; for (let i = 0; i < nq; i++) allC = allC && ex.web_pb_pc_arp(sq, i) === 3;
    check("0.66: SEQ, la sección, K3 «Manera» +3: todos sus acordes con C", allC && ex.web_pb_prog_arp(sq) === 0, `${[...Array(nq).keys()].map((i) => ex.web_pb_pc_arp(sq, i)).join(",")}`); }
  ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0); render(800);
  check("0.50: … y sus acordes suenan con C", ex.web_pb_aw() === 2, `${ex.web_pb_aw()}`);
  ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0); render(300);
  for (let i = 0; i < 30 && ex.web_pb_csel() !== 0; i++) turn(EN.K1, 1);
  turn(EN.K4, 1); for (let i = 0; i < 30 && ex.web_pb_csel() !== -1; i++) turn(EN.K1, -1);
  render(100);
  check("0.66: un acorde con D y los otros con C: la sección dice «varias»", seenTexts().includes("mixed"), seenTexts().slice(-8).join("|"));
  turn(EN.K3, -3);
  { const nq = ex.web_pb_prog_n(sq); let all0 = true; for (let i = 0; i < nq; i++) all0 = all0 && ex.web_pb_pc_arp(sq, i) === 0;
    check("0.66: K3 desde «varias» (la más usada, C) −3: todos «—» otra vez", all0, `${[...Array(nq).keys()].map((i) => ex.web_pb_pc_arp(sq, i)).join(",")}`); }
  { // (0.60) la línea de bajo de la sección (grupo 2 K4) y de un acorde (grupo 3 K3): la 1 de la sección suena; el
    // acorde 1 con «no» calla la línea y vuelve el bajo sostenido de su manera
    turn(EN.K4, 1);
    check("0.60: SEQ, la sección, grupo 2 K4 «Bajo»: la línea 1", ex.web_pb_prog_line(sq) === 1 && seenTexts().includes("Bass"), `${ex.web_pb_prog_line(sq)}`);
    for (let i = 0; i < 30 && ex.web_pb_csel() !== 0; i++) turn(EN.K1, 1);
    turn(0, 1); turn(EN.K3, 1);
    check("0.60: SEQ, un acorde, grupo 3 K3 «Bajo»: (0.65) nota", ex.web_pb_pc_line(sq, 0) === 1 && seenTexts().includes("Bass"), `${ex.web_pb_pc_line(sq, 0)}`);
    png("38e-seq-linea");
    ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0);
    const ls = new Set(); for (let i = 0; i < 100; i++) { render(40); const k = ex.web_pb_pl_idx(), f = ex.web_pb_fnote(); if (k !== 255) ls.add(`${k}:${(f & 255) ? "L" : (f >>> 24) ? "S" : "-"}`); }
    ex.web_buttons(1 << B.PLAY); render(60); ex.web_buttons(0); render(300);
    check("0.60: PLAY: el acorde 1 con su bajo sostenido; los otros, con la línea de la sección", ls.has("0:S") && !ls.has("0:L") && [...ls].some((x) => !x.startsWith("0:") && x.endsWith(":L")), [...ls].join(" "));
    turn(EN.K3, -1); turn(0, -2);
    for (let i = 0; i < 30 && ex.web_pb_csel() !== -1; i++) turn(EN.K1, -1);
    turn(0, 1); turn(EN.K4, -1);
    check("0.60: (la sección y el acorde, como estaban)", ex.web_pb_prog_line(sq) === 0 && ex.web_pb_pc_line(sq, 0) === 0);
  }
  turn(0, -1);
  tap(ARPB); turn(EN.K2, -3); turn(EN.K1, -1); }
{ // (0.51) los ritmos de Repite: después de 1/32 vienen los ritmos; charleston golpea en 1 y en el «y» del 2
  turn(EN.K1, 2);
  turn(EN.K3, 7);
  check("0.51: ARP K3 Repite: después de 1/32, los ritmos (charleston)", ex.web_pb_rhy() === 1 && ex.web_pb_arp(2) === 0 && seenTexts().includes("charleston"), `${ex.web_pb_rhy()}`);
  png("38d-arp-ritmo");
  const s16 = 15000 / (ex.web_pb_bpm() & 255);                 // ms por semicorchea
  let ons = ex.web_pb_ons(); const at = [];
  keyDown(WHITE[0]);
  for (let t = 0; t < 34 * s16; t += 10) { render(10); const o = ex.web_pb_ons(); if (o > ons) { at.push(Math.round(t / s16)); ons = o; } }
  keyUp(WHITE[0]); render(400);
  const ps = [...new Set(at.map((x) => x % 16))].sort((a, b) => a - b);
  check("0.51: charleston con la blanca: golpes sólo en 1 y en la 7ª semicorchea, dos por compás", at.length >= 4 && at.length <= 6 && ps.join() === "0,6", `${at.join(" ")}`);
  turn(EN.K3, 6);
  check("0.51: … galope es el 7º ritmo", ex.web_pb_rhy() === 7 && seenTexts().includes("gallop"));
  turn(EN.K3, -13);
  check("0.51: K3 atrás: una vez", ex.web_pb_rhy() === 0 && ex.web_pb_arp(2) === 0);
  turn(EN.K1, -2); }
tap(HOMEB);

// ---- deshacer (SEL + REC)
const tU = ex.web_pb_part_tonic(0), lU = ex.web_pb_loops(0);
while (ex.web_pb_row() !== 0) turn(EN.K1, 1);
turn(EN.K3, 3);                                                      // tres pasos seguidos: un cambio
render(1700);
turn(EN.K4, 1);                                                      // otro control: otro cambio
render(100);
ex.web_buttons(SELMASK | 1 << 11); render(60); ex.web_buttons(SELMASK); render(60); ex.web_buttons(0); render(60);
check("SEL + REC: deshace el último cambio (vueltas)", ex.web_pb_loops(0) === lU && ex.web_pb_part_tonic(0) === (tU + 3) % 12, cstr(ex.web_pb_toast()));
ex.web_buttons(SELMASK | 1 << 11); render(60); ex.web_buttons(0); render(60);
check("SEL + REC otra vez: el giro seguido de K3 se deshace entero", ex.web_pb_part_tonic(0) === tU, `tono ${ex.web_pb_part_tonic(0)} · ${cstr(ex.web_pb_toast())}`);
turn(EN.K3, 1);
// al encender otra vez (la misma flash en un simulador nuevo): vuelve lo último que se tocó
turn(EN.K3, 1);                                                      // (algo cambia: la canción de la parte)
render(4000);
{
  const nor = new Uint8Array(mem.buffer, ex.web_nor(), ex.web_nor_size()).slice();
  const { instance: i2 } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: wasi, env: wasi });
  const e2 = i2.exports;
  if (e2._initialize) e2._initialize();
  e2.web_nor_erase();
  new Uint8Array(e2.memory.buffer, e2.web_nor(), e2.web_nor_size()).set(nor);
  e2.web_boot();
  const nm = (() => { const m = new Uint8Array(e2.memory.buffer); let p = e2.web_pb_song_name(), q = p; while (m[q]) q++; return Buffer.from(m.subarray(p, q)).toString("utf8"); })();
  check("al encender: vuelve lo autoguardado (canción y tono de la parte)", nm === cstr(ex.web_pb_song_name()) && e2.web_pb_part_tonic(0) === ex.web_pb_part_tonic(0), `${nm}, tono ${e2.web_pb_part_tonic(0)}`);
  check("… y el bajo (EDIT P4)", e2.web_pb_bass() === ex.web_pb_bass(), `${e2.web_pb_bass().toString(16)}`);
  check("Port 41: … y la mezcla (EDIT P5), también la del bajo y la del loop", [0, 1, 2, 3, 4].every((c) => e2.web_pb_mx(c) === ex.web_pb_mx(c)) && ex.web_pb_mx(1) === 4,
        `${[0, 1, 2, 3, 4].map((c) => e2.web_pb_mx(c))} / ${[0, 1, 2, 3, 4].map((c) => ex.web_pb_mx(c))}`);
}

// ---- (Port 22) la mezcla de fábrica, escuchada: cada instrumento solo (los demás mudos), su sonoridad (la ventana de
// 200 ms más fuerte), y el limitador de Skiff casi quieto con la canción
{
  const { instance: i3 } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: wasi, env: wasi });
  const e3 = i3.exports, m3 = e3.memory;
  if (e3._initialize) e3._initialize();
  e3.web_nor_erase();
  e3.web_boot();
  let lim = 0, blocks = 0;
  const loud = (ms) => {
    const W = 8820; let n = Math.round(ms * e3.web_sample_rate() / 1000), e = 0, c = 0, best = 0;
    while (n > 0) {
      const m = Math.min(128, n); e3.web_render(m); n -= m;
      const l = new Float32Array(m3.buffer, e3.web_out_l(), m), r = new Float32Array(m3.buffer, e3.web_out_r(), m);
      for (let i = 0; i < m; i++) { e += l[i] * l[i] + r[i] * r[i]; if (++c >= W) { best = Math.max(best, e / (2 * c)); e = 0; c = 0; } }
      lim += e3.web_lim(0) > 18000; blocks++;
    }
    return 10 * Math.log10(best + 1e-12);
  };
  loud(3000);
  const solo = (cut, f) => { e3.web_pb_cut(cut); const x = f(); e3.web_pb_cut(0); loud(3000); return x; };
  const chord = solo(1 << 2, () => { e3.web_keys(1); const x = loud(1600); e3.web_keys(0); return x; });
  const bass = solo(1 << 0, () => { e3.web_keys(1); const x = loud(1600); e3.web_keys(0); return x; });
  e3.web_pb_set_mel(1); loud(50);
  const mel = solo(0, () => { e3.web_keys(1 << 12); const x = loud(1600); e3.web_keys(0); return x; });
  e3.web_pb_set_mel(0); loud(50);
  const play = (cut) => solo(cut, () => { e3.web_buttons(1 << B.PLAY); loud(60); e3.web_buttons(0); const x = loud(10000); e3.web_buttons(1 << B.PLAY); loud(60); e3.web_buttons(0); return x; });
  const sChords = play(1 << 3 | 1 << 2), sDrums = play(1 << 0 | 1 << 2);
  lim = blocks = 0;
  play(0);
  check("mezcla: la melodía (una nota) a la par del acorde o encima (−2..+4 dB)", mel - chord > -2 && mel - chord < 4, `${(mel - chord).toFixed(1)} dB`);
  check("mezcla: el bajo un poco bajo el acorde (−4..0 dB)", bass - chord > -4 && bass - chord < 0, `${(bass - chord).toFixed(1)} dB`);
  check("mezcla: la batería cerca de los acordes (−6..+1 dB)", sDrums - sChords > -6 && sDrums - sChords < 1, `${(sDrums - sChords).toFixed(1)} dB`);
  check("mezcla: el limitador de Skiff casi quieto con la canción (< 5 % del tiempo)", lim / blocks < 0.05, `${(100 * lim / blocks).toFixed(1)} %`);
}

// ---- (Port 24, 28, 32) la mascota: la carita vive en la esquina del encabezado: se transforma en un círculo y en
// 3.14159…, salta, baila con PLAY, se duerme; no está sobre el arte ----
{
  const pet = (f) => ex.web_pb_pet(f);
  const PB = { EDIT: 4, HOME: 6, SEQ: 9 };
  const ACC = 0x5E54, accTop = () => { const fb = new Uint16Array(mem.buffer, ex.web_screen(), 240 * 20); let n = 0; for (const v of fb) if (v === ACC || v === ((ACC & 0xFF) << 8 | ACC >> 8)) n++; return n; };
  const BG = 0x1082, sw = (v) => ((v & 0xFF) << 8) | (v >> 8), top = () => Uint16Array.from(new Uint16Array(mem.buffer, ex.web_screen(), 240 * 20));
  if (ex.web_pb_click() & 16) tap(B.PLAY);
  tap(PB.HOME); render(200);
  let xmin = 999, xmax = 0, over = 0;
  const seen = new Set(), shot = new Set();
  for (let i = 0; i < 300; i++) {
    render(100); xmin = Math.min(xmin, pet(0)); xmax = Math.max(xmax, pet(0)); seen.add(pet(1));
    const m = pet(1), e = pet(2);
    for (const [nm, mm, lo] of [["pet_circulo_1", 1, 300], ["pet_circulo_2", 1, 1000], ["pet_circulo_3", 1, 2400], ["pet_pi_1", 2, 300], ["pet_pi_2", 2, 1500], ["pet_pi_3", 2, 3600]])
      if (m === mm && e >= lo && !shot.has(nm)) { shot.add(nm); png(nm); }
    if (m === 2) {
      ex.web_pb_pet_off(1); ex.web_pb_redraw(); const a = top();
      ex.web_pb_pet_off(0); ex.web_pb_redraw(); const c = top();
      for (let k = 0; k < a.length; k++) if (a[k] !== c[k] && a[k] !== BG && sw(a[k]) !== BG) over++;
    }
  }
  check("mascota: siempre en su esquina (sin tocar nada, 30 s)", xmin === 224 && xmax === 224 && pet(4) === 5, `x ${xmin}..${xmax}`);
  check("mascota: se transforma en un círculo y en 3.14159…", seen.has(1) && seen.has(2), `modos ${[...seen]}`);
  check("mascota: el número no pasa por encima del texto del encabezado", over === 0, `${over} px`);
  {
    const fb = () => Uint16Array.from(new Uint16Array(mem.buffer, ex.web_screen(), 240 * 240));
    let bad = 0;
    // (0.70) el último cuadro es de hasta 15 ms antes: si el parpadeo cambió entremedio, el redibujo ya lo muestra
    const blink = (ms) => (ms % 5300) < 140, edge = () => { const t = ex.web_pb_ms() >>> 0; return blink(t) !== blink(t - 15); };
    for (let i = 0; i < 20; i++) { render(120); if (edge()) render(30); const a = fb(); ex.web_pb_redraw(); const b = fb(); for (let k = 0; k < a.length; k++) if (a[k] !== b[k]) { bad++; break; } }
    check("mascota: redibujar sólo la franja deja la pantalla como entera", bad === 0, `${bad}/20 distintas`);
  }
  render(30000);
  check("mascota: sin tocar nada 45 s, se duerme en casa", pet(1) === 3 && pet(0) === 224, `modo ${pet(1)} x ${pet(0)}`);
  png("pet_duerme");
  tap(PB.EDIT);
  check("mascota: cambiar de pantalla la despierta, y sigue donde estaba", pet(1) !== 3 && pet(0) === 224 && pet(3) < 400, `modo ${pet(1)} x ${pet(0)}`);
  tap(PB.HOME); render(400);
  keyDown(WHITE[0]); render(60);
  check("mascota: salta con un acorde", pet(3) < 100, `${pet(3)} ms`);
  render(300);
  check("hito 5: al tocar, la mascota sigue a la vista (ya no hay visuales)", accTop() > 20, `${accTop()} px`);
  png("pet_tocando");
  keyUp(WHITE[0]); render(600);
  check("… y al volver, está", accTop() > 20, `${accTop()} px`);
  const x1 = pet(0); tap(PB.SEQ); const x2 = pet(0); tap(PB.HOME);
  check("mascota: la pantalla no la mueve", Math.abs(x2 - x1) <= 4, `${x1} → ${x2}`);
  tap(B.PLAY); render(300);
  const px = pet(0); let dy = new Set(), dx = new Set();
  for (let i = 0; i < 60; i++) { render(50); dy.add(pet(6) - pet(4)); dx.add(pet(5) - pet(0)); if (i === 7) png("pet_baila"); }
  check("mascota: con PLAY se queda donde está", pet(0) === px && pet(1) === 0, `${px} → ${pet(0)}`);
  check("mascota: con PLAY baila (salta y se balancea)", dy.size >= 3 && dx.size === 2, `alturas ${[...dy]} lados ${[...dx]}`);
  tap(B.PLAY); render(200);
}

// ---- (Port 26) GLIDE LEAD (Solista, variante 5): legato, prioridad a la última, glide en ms ----
{
  const mv = (f) => ex.web_pb_mv(f);
  const PB = { EDIT: 4, HOME: 6 };
  if (ex.web_pb_click() & 16) tap(B.PLAY);
  keys = 0; ex.web_keys(0); render(300);
  ex.web_pb_snd_set(1, 9, 4); ex.web_pb_set_mel(1); render(100);
  check("lead: GLIDE LEAD en la melodía (LEG, glide 36)", mv(5) === 2 && mv(4) === 36, `voz ${mv(5)} glide ${mv(4)}`);
  const glideMs = () => { let t = 0; while (mv(1) !== mv(2) && t < 2000) { render(2); t += 2; } return t; };
  const waitKey = () => { const d = mv(2), a = mv(3); let t = 0; while (mv(2) === d && mv(3) === a && t < 30) { render(1); t++; } };   // el teclado tarda unos ms en leerse
  keyDown(12); render(300);
  const age0 = mv(3), p0 = mv(2);
  keyDown(14); waitKey();                              // un tono arriba, ligada
  const p1 = mv(2), gl = glideMs();
  check("lead: legato, 2 semitonos: el glide dura lo puesto (~118 ms)", p1 - p0 === 32 && gl > 95 && gl < 140, `${gl} ms`);
  check("lead: legato no redispara la envolvente", mv(3) === age0 && mv(0) === 1, `edad ${age0} → ${mv(3)}`);
  keyUp(14); waitKey();
  const back = mv(2), gb = glideMs();
  check("lead: al soltar, vuelve a la que sigue apretada, deslizando", back === p0 && mv(3) === age0 && gb > 95, `${back - p0} ${gb} ms`);
  keyUp(12); render(400);
  keyDown(16); waitKey();
  check("lead: nota suelta: sin glide y se redispara", mv(1) === mv(2) && mv(3) !== age0, `${mv(1) - mv(2)}`);
  keyUp(16); render(300);
  // EDIT de la melodía: Glide, Modo, Corte, Resonancia
  while (ex.web_pb_scr() !== 7 || mv(6) !== 4) tap(PB.EDIT);   // (0.62) la melodía: el canal 4
  png("lead-edit");
  turn(EN.K2, 30); render(100);
  check("lead: EDIT K2 Glide hasta 500 ms (tope 74 = 497 ms)", mv(4) === 74, `${mv(4)}`);
  keyDown(12); render(300); keyDown(24); waitKey();
  const go = glideMs();
  check("lead: una octava con glide al tope: ~497 ms", go > 460 && go < 540, `${go} ms`);
  keyUp(24); keyUp(12); render(400);
  turn(EN.K3, 1); render(100);
  check("lead: EDIT K3 Modo: siempre (MONO)", mv(5) === 1, `${mv(5)}`);
  keyDown(12); render(200); keyUp(12); render(150); const a1 = mv(3); keyDown(14); waitKey();
  check("lead: en 'siempre', desliza también entre notas sueltas (y redispara)", mv(1) !== mv(2) && mv(3) !== a1, `${mv(1) - mv(2)}`);
  keyUp(14); render(400);
  png("lead-edit-siempre");
  turn(EN.K3, -1); turn(EN.K2, -19); render(100);
  check("lead: vuelve a legato y 36", mv(5) === 2 && mv(4) === 36, `${mv(5)} ${mv(4)}`);
  ex.web_pb_set_mel(0); tap(PB.HOME);
}

// ---- (Port 27) VOX PAD (Pad, variante 4): el motor VOICE de Skiff como pad vocal ----
{
  const PB = { EDIT: 4, HOME: 6 }, id = (k) => ex.web_pb_pid(k), tp = (k) => ex.web_pb_tp(0, id(k));
  if (ex.web_pb_click() & 16) tap(B.PLAY);
  keys = 0; ex.web_keys(0); ex.web_pb_set_mel(0); render(300);
  ex.web_pb_snd_set(0, 2, 3); render(100);
  check("pad vocal: VOX PAD en los acordes (VOICE, sobre CHOIR AAH)", (ex.web_pb_trk_sound(0) & 0xFFFF) === 0x0005, ex.web_pb_trk_sound(0).toString(16));
  check("pad vocal: ataque ~300 ms, release ~2 s, vibrato 5 Hz ±10 ct que entra tarde", tp(1) === 79 && tp(2) === 105 && tp(3) === 88 && tp(4) === 90 && tp(5) === 6,
        [1, 2, 3, 4, 5].map(tp).join(" "));
  let rnd = 0;
  for (let k = 0; k < 4; k++) if (ex.web_pb_tp(0, id(6) + 3 * k) === 5 && ex.web_pb_tp(0, id(7) + 3 * k) === 1 && ex.web_pb_tp(0, id(8) + 3 * k) === 1) rnd = 1;
  check("pad vocal: desafinado entre voces (matriz RAND → PITCH)", rnd === 1);
  ex.web_pb_cut(1 << 2);
  const lvl = (ms) => { let pk = 0, n = Math.round(ms * ex.web_sample_rate() / 1000); while (n > 0) { const m = Math.min(128, n); ex.web_render(m); n -= m; const l = new Float32Array(mem.buffer, ex.web_out_l(), m); for (let i = 0; i < m; i++) pk = Math.max(pk, Math.abs(l[i])); } return pk; };
  keyDown(WHITE[0] ); keyDown(BLACK[0]); keyDown(BLACK[1]);    // un acorde de 5 notas (7, 9): se ajusta a 4
  lvl(25); const a50 = lvl(50); lvl(400); const a600 = lvl(150);   // (los primeros 25 ms: el teclado tarda en leerse)
  let vmax = 0; for (let i = 0; i < 20; i++) { lvl(20); vmax = Math.max(vmax, ex.web_pb_voices(4)); }
  check("pad vocal: el ataque es lento (a 25–75 ms, menos de la mitad que a ~600)", a50 < a600 / 2 && a600 > 0.01, `${a50.toFixed(3)} / ${a600.toFixed(3)}`);
  check("pad vocal: nunca más de 4 voces (el tope de VOICE)", vmax > 0 && vmax <= 4, `${vmax}`);
  while (ex.web_pb_scr() !== 7 || ex.web_pb_mv(6) !== 0) tap(PB.EDIT);
  png("pad-vocal-edit");
  keyUp(BLACK[1]); keyUp(BLACK[0]); keyUp(WHITE[0]);
  const t0 = lvl(600), t1 = lvl(600);
  check("pad vocal: el release es largo (aún suena 0,6–1,2 s después)", t1 > 0.002, `${t0.toFixed(4)} → ${t1.toFixed(4)}`);
  ex.web_pb_cut(0);
  ex.web_pb_lfo_set(0, 40, 0, 0);
  check("pad vocal: la LFO con destino corte se llama 'vocal' en VOICE", cstr(ex.web_pb_ldest(0)) === "vowel", cstr(ex.web_pb_ldest(0)));
  ex.web_pb_snd_set(0, 2, 0);
  check("… y 'corte' con otro motor", cstr(ex.web_pb_ldest(0)) === "cutoff", cstr(ex.web_pb_ldest(0)));
  ex.web_pb_lfo_set(0, 0, 0, 0);
  ex.web_pb_snd_set(0, 0, 0); tap(PB.HOME); render(2500);
}

// ---- (Port 29) EDIT: el corte del motor y el filtro extra no comparten nombres, en ningún sonido ----
{
  const PB = { EDIT: 4, HOME: 6 }, labels = () => [0, 1, 2, 3].map((k) => cstr(ex.web_pb_foot(k)).split("=")[0]);
  keys = 0; ex.web_keys(0); render(200);
  let bad = [], n = 0;
  for (let dest = 0; dest < 2; dest++)
    for (let fam = 0; fam < ex.web_pb_nfam(); fam++)
      for (let v = 0; v < 5; v++) {
        ex.web_pb_snd_set(dest, fam, v); render(30);
        tap(PB.HOME);
        while (ex.web_pb_scr() !== 7 || ex.web_pb_mv(6) !== dest * 4) tap(PB.EDIT);   // (0.62) acordes 0, melodía 4
        const main = labels(), filt = ["Type", "Cutoff", "Reson.", "Drive"];          // (0.62) el filtro, en FX P5
        const both = main.slice(1).filter((l) => l && filt.includes(l));
        n++;
        if (both.length) bad.push(`${dest}/${fam}/${v}: ${both}`);
      }
  check("EDIT: en ningún sonido las macros y el filtro (FX) repiten un rótulo", bad.length === 0, `${n} sonidos ${bad.slice(0, 3)}`);
  ex.web_pb_snd_set(1, 9, 4); render(30);
  while (ex.web_pb_scr() !== 7 || ex.web_pb_mv(6) !== 4) tap(PB.EDIT);
  const lm = labels(); png("edit-lead");
  tap(0); tap(0); tap(0); tap(0); tap(0); turn(EN.K1, 1); render(60);   // FX P5, la melodía
  const lf = labels(); png("fx-lead-filtro"); turn(0, 1); const ld = labels(); turn(0, -1); turn(EN.K1, 1);
  check("EDIT GLIDE LEAD: Volumen, Glide, Modo, Brillo (el motor); FX filtro: Tipo, Corte, Reson.; drive aparte", lm.join() === "Volume,Glide,Mode,Bright" && lf.join() === "Instr.,Type,Cutoff,Reson." && ld.join() === "Instr.,Drive,,", `${lm} / ${lf} / ${ld}`);
  ex.web_pb_snd_set(0, 0, 0); ex.web_pb_snd_set(1, 8, 0); ex.web_pb_set_mel(0); tap(PB.HOME);
}

// ---- (Port 29) VOX PAD: Vocal muestra la vocal ((0.62) en K3; "Va hacia", la 4.ª macro, ya no está en EDIT) ----
{
  const PB = { EDIT: 4, HOME: 6 }, foot = (k) => cstr(ex.web_pb_foot(k)), id = (k) => ex.web_pb_pid(k);
  keys = 0; ex.web_keys(0); ex.web_pb_set_mel(0); render(200);
  ex.web_pb_snd_set(0, 2, 3); render(50);
  tap(PB.HOME); while (ex.web_pb_scr() !== 7 || ex.web_pb_mv(6) !== 0) tap(PB.EDIT);
  check("VOX PAD: K3 Vocal = A", foot(2) === "Vowel=A", `${foot(2)}`);
  const seen = [];
  for (let i = 0; i < 32; i++) { turn(EN.K3, 1); const v = foot(2).split("=")[1]; if (seen[seen.length - 1] !== v) seen.push(v); }
  check("VOX PAD: girando Vocal pasa por A, A-E, E … O-U, U", seen.join(" ") === "A A-E E E-I I I-O O O-U U", seen.join(" "));
  check("… y sin TALK", ex.web_pb_tp(0, id(0) + 2) === 0);
  turn(EN.K3, -32);
  png("vox-pad-vocal");
  ex.web_pb_snd_set(0, 0, 0); tap(PB.HOME);
}

// ---- (Port 29) LFO: la etiqueta del encabezado; (0.71) siempre la del teclado (a qué va la LFO lo dice K2 «Canales») ----
{
  const PB = { LFO: 3, HOME: 6 }, tag = () => cstr(ex.web_pb_tag());
  keys = 0; ex.web_keys(0); render(200);
  ex.web_pb_set_mel(1); tap(PB.HOME);
  check("HOME con el teclado en melodía: MELODÍA", tag() === "MELODY", tag());
  tap(PB.LFO); render(100);
  ex.web_pb_lfo_set(0, 40, 0, 0); render(100);
  check("0.71: LFO 1 a los acordes, con el teclado en melodía: la etiqueta dice MELODÍA (el teclado)", ex.web_pb_scr() !== 7 && tag() === "MELODY", tag());
  png("lfo-etiqueta");
  ex.web_pb_lfo_set(0, 40, 0, 3); render(100);
  check("0.71: … a todos: sigue MELODÍA", tag() === "MELODY", tag());
  ex.web_pb_lfo_set(0, 0, 0, 0); ex.web_pb_set_mel(0); tap(PB.HOME);
}

// ---- (Port 29) la mascota nunca tapa el texto del encabezado (pasa por detrás), en ninguna pantalla ni modo ----
{
  const BTN = [6, 6, 6, 4, 3, 9, 5], BG = 0x1082, sw = (v) => ((v & 0xFF) << 8) | (v >> 8);
  const top = () => Uint16Array.from(new Uint16Array(mem.buffer, ex.web_screen(), 240 * 20));
  keys = 0; ex.web_keys(0); render(200);
  let bad = 0, tot = 0, first = "";
  for (const mel of [0, 1]) {
    ex.web_pb_set_mel(mel);
    for (let i = 0; i < 420; i++) {
      if (i % 30 === 15) tap(BTN[(i / 30 | 0) % BTN.length]);       // otra pantalla o página (con su tira de páginas)
      render(100);
      ex.web_pb_pet_off(1); ex.web_pb_redraw(); const a = top();
      ex.web_pb_pet_off(0); ex.web_pb_redraw(); const c = top();
      let over = 0; for (let k = 0; k < a.length; k++) if (a[k] !== c[k] && a[k] !== BG && sw(a[k]) !== BG) over++;
      tot++; if (over) { bad++; if (!first) first = `pantalla ${ex.web_pb_scr()} mel ${mel} x ${ex.web_pb_pet(0)}`; }
    }
  }
  check("mascota: nunca dibujada encima del texto del encabezado (pasa por detrás)", bad === 0, `${bad}/${tot} ${first}`);
  ex.web_pb_set_mel(0); tap(6);
}

// ---- (Port 30) LOOP: una melodía grabada encima de la canción (HOME P4) ----
{
  const PB = { SEL: 1, HOME: 6, SAVE: 7, SEQ: 9, PLAY: 10, REC: 11, OCTD: 12, OCTU: 13 }, TOMA = 2, GAJO = 1;
  const pass = () => ex.web_pl(28), lpos = () => ex.web_pl(27), playing = () => (ex.web_pb_click() & 16) !== 0;
  const waitAt = (part, loop, pos) => { for (let i = 0; i < 6000; i++) { if ((pass() & 0x1FFFF) === (part | loop << 8 | 1 << 16) && lpos() >= pos) return true; render(5); } return false; };
  const slow = (role, n) => { for (let i = 0; i < Math.abs(n); i++) { ex.web_enc(role, Math.sign(n)); render(120); } };
  const selTap = (b) => { ex.web_buttons(1 << PB.SEL); render(60); ex.web_buttons(1 << PB.SEL | 1 << b); render(60); ex.web_buttons(1 << PB.SEL); render(60); ex.web_buttons(0); render(60); };
  const stop = () => { if (playing()) tap(B.PLAY); render(200); };
  const goScr = (s) => { for (let i = 0; i < 8 && ex.web_pb_scr() !== s; i++) tap(PB.HOME); };
  const grp = (g) => { for (let i = 0; i < 4 && ex.web_pb_grp() !== g; i++) { ex.web_enc(0, 1); render(80); } };
  const notes = (ty, a, b) => { const n = ex.web_pl_slot(ty, a, b), r = []; for (let i = 0; i < n; i++) r.push([0, 1, 2, 3].map((f) => ex.web_pl_note(ty, a, b, i, f))); return r; };
  const log = (k) => Array.from({ length: k }, (_, i) => ex.web_pl_log(k - 1 - i));
  const ons = () => ex.web_pl(1);
  const playFrom = (cur) => { stop(); goScr(3); if (ex.web_pl(6)) tap(PB.OCTD); ex.web_pl_set(2, cur); render(150); tap(B.PLAY); };
  stop(); keys = 0; ex.web_keys(0); ex.web_pb_set_mel(0); render(300);
  ex.web_pb_factory(0); ex.web_pb_oct_set(0); render(300);                   // la Demo pivote, sin loop, octava 0
  ex.web_pl_bpm(150);                                                          // la semicorchea: 100 ms
  check("LOOP: sin loop, nada que guardar ni tocar", ex.web_pl(0) === 0 && ex.web_pl(1) === 0);
  goScr(3);
  check("LOOP: HOME P4 es el loop (la rueda)", ex.web_pb_scr() === 3 && ex.web_pl(6) === 0, `pantalla ${ex.web_pb_scr()}`);
  check("Port 38: el loop suena con el instrumento de la melodía (pista 5 = pista 2)", ex.web_pl(23) === (ex.web_pb_trk_sound(1) & 0xFFFF), `${ex.web_pl(23).toString(16)} ${ex.web_pb_trk_sound(1).toString(16)}`);
  {
    const s0 = ex.web_pb_snd(1);
    turn(PRESETS, 1); render(100);
    check("Port 38: PRESETS en LOOP cambia el instrumento de la melodía y del loop, y lo dice", ex.web_pb_snd(1) !== s0 && ex.web_pl(23) === (ex.web_pb_trk_sound(1) & 0xFFFF) && cstr(ex.web_pb_toast()).startsWith("melody and loop: "), cstr(ex.web_pb_toast()));
    png("loop-presets");
    turn(PRESETS, -1); render(100);
    check("Port 38: … y vuelve", ex.web_pb_snd(1) === s0 && ex.web_pl(23) === (ex.web_pb_trk_sound(1) & 0xFFFF));
  }
  png("loop-rueda-vacia");

  // grabar una toma de canción: Verso, vuelta 1
  ex.web_pl_set(2, 0); render(150);
  tap(PB.REC);
  check("LOOP: REC pone el teclado en melodía y graba la toma (etiqueta REC)", ex.web_pb_mel() === 1 && (ex.web_pl(5) & 3) === 1 && cstr(ex.web_pb_tag()) === "REC", `${ex.web_pl(5)} ${cstr(ex.web_pb_tag())}`);
  const u0 = ex.web_pl(15);
  tap(B.PLAY);
  waitAt(0, 0, 4); render(50);                                                 // media semicorchea después de la 5ª
  keyDown(WHITE[7]); render(200); keyUp(WHITE[7]);                             // F4 (65), dos semicorcheas
  waitAt(0, 0, 20); keyDown(WHITE[9]); render(100); keyUp(WHITE[9]);           // A4 (69)
  waitAt(0, 0, 30); keyDown(WHITE[0]); keyDown(WHITE[2]); keyDown(WHITE[4]);   // tres a la vez: se graban dos
  render(150); png("loop-grabando");
  keyUp(WHITE[0]); keyUp(WHITE[2]); keyUp(WHITE[4]);
  waitAt(0, 1, 1); render(100);
  const T = notes(TOMA, 0, 0);
  check("LOOP: al terminar la vuelta, la toma queda (4 notas: de las tres juntas, dos)", T.length === 4, JSON.stringify(T));
  check("LOOP: la nota cae en la semicorchea que sonaba más la fracción (4 + ½ → 108 de 24avos)", T.length && T[0][0] >= 104 && T[0][0] <= 116 && T[0][2] === 65, JSON.stringify(T[0]));
  check("LOOP: su duración, la que se tuvo apretada (2 semicorcheas = 48)", T.length && T[0][1] >= 44 && T[0][1] <= 52, JSON.stringify(T[0]));
  check("LOOP: la toma guarda la tónica y el modo de la parte (C mayor)", ex.web_pl_note(TOMA, 0, 0, 0, 4) === 0);
  check("LOOP: un paso de deshacer por la vuelta grabada", ex.web_pl(15) === u0 + 1, `${u0} → ${ex.web_pl(15)}`);
  let o = ons(); waitAt(0, 1, 40);
  check("LOOP: la toma no suena en otra vuelta (Verso 2)", ons() === o, `${ons() - o}`);
  stop(); tap(PB.REC);
  check("LOOP: REC otra vez lo apaga", (ex.web_pl(5) & 1) === 0);

  // la toma suena donde se grabó, en su lugar
  playFrom(0); waitAt(0, 0, 4); o = ons();
  waitAt(0, 0, 5); render(30);
  check("LOOP: la toma suena en su vuelta, a su hora (no antes de la 5ª semicorchea)", ons() === o + 1 && ex.web_pl_log(0) === 65, `${ons() - o} ${ex.web_pl_log(0)}`);
  waitAt(0, 0, 40);
  check("LOOP: … las 4 notas", ons() === o + 4, `${ons() - o}`);
  png("loop-rueda-sonando");
  stop();

  // grabar un gajo: el Coro (en G), desde el rollo de la vuelta
  ex.web_pl_set(2, 128 * 24); render(150); tap(PB.OCTU);
  check("LOOP: OCT+ abre la vuelta como rollo (el gajo del Coro)", ex.web_pl(6) === 1 && ex.web_pl(11) === (GAJO | 1 << 8), ex.web_pl(11).toString(16));
  tap(PB.REC);
  check("LOOP: REC en el rollo graba por gajo", (ex.web_pl(5) & 3) === 3);
  tap(B.PLAY); waitAt(1, 0, 8); keyDown(WHITE[1]); render(100); keyUp(WHITE[1]);   // G3 (55)
  waitAt(1, 0, 16); keyDown(WHITE[3]); render(100); keyUp(WHITE[3]);               // B3 (59)
  waitAt(1, 1, 1); render(100);
  const G = notes(GAJO, 1, 0);
  check("LOOP: el gajo del Coro queda con sus 2 notas, grabado en G mayor", G.length === 2 && G[0][2] === 55 && G[1][2] === 59 && ex.web_pl_note(GAJO, 1, 0, 0, 4) === 7, JSON.stringify(G));
  o = ons(); waitAt(1, 1, 20);
  check("LOOP: en la vuelta en que no tocas, queda (y suena) lo que había", ons() === o + 2 && notes(GAJO, 1, 0).length === 2, `${ons() - o}`);
  png("loop-rollo");
  stop(); tap(PB.REC); tap(PB.OCTD);
  check("LOOP: OCT− vuelve a la rueda", ex.web_pl(6) === 0);

  // sigue el tono: el gajo del Coro (G) suena en el Coro en A, una segunda arriba
  playFrom(3 * 128 * 24); waitAt(3, 0, 9); render(20);
  const a1 = ex.web_pl_log(0); waitAt(3, 0, 17); render(20); const a2 = ex.web_pl_log(0);
  check("LOOP: sigue el tono: G3 y B3 grabados en G suenan A3 y C#4 en el Coro en A", a1 === 57 && a2 === 61, `${a1} ${a2}`);
  stop(); grp(0); slow(EN.K2, -1);
  check("LOOP: K2 «Sigue»: fijo", ex.web_pl(7) === 0 && cstr(ex.web_pb_foot(1)) === "Follow=fixed", cstr(ex.web_pb_foot(1)));
  playFrom(3 * 128 * 24); waitAt(3, 0, 9); render(20);
  check("LOOP: fijo: suena como se grabó (G3)", ex.web_pl_log(0) === 55, `${ex.web_pl_log(0)}`);
  stop(); grp(0); slow(EN.K2, 1);

  // donde hay toma, la toma manda sobre el gajo
  ex.web_pl_put(TOMA, 3, 0, 9, 2 * 24, 24, 81);
  playFrom(3 * 128 * 24); waitAt(3, 0, 1); o = ons(); waitAt(3, 0, 40);
  check("LOOP: en el Coro 1 (con toma) suena sólo la toma", ons() === o + 1 && ex.web_pl_log(0) === 81, `${ons() - o} ${ex.web_pl_log(0)}`);
  o = ons(); waitAt(3, 1, 20);
  check("LOOP: en el Coro 2 (sin toma) vuelve el gajo", ons() === o + 2 && ex.web_pl_log(0) === 61, `${ons() - o} ${ex.web_pl_log(0)}`);
  stop();

  // dos voces como mucho; nunca le quita las suyas a la melodía en vivo
  for (const n of [60, 64, 67, 72]) ex.web_pl_put(TOMA, 2, 1, 4 | 1 << 4, 0, 24 * 12, n);
  playFrom((2 * 128 + 64) * 24); ex.web_pb_set_mel(1); waitAt(2, 1, 0);           // (PLAY: desde la vuelta 1 de la parte)
  keyDown(WHITE[1]); keyDown(WHITE[3]); keyDown(WHITE[5]);
  let vmax = 0, mel = 9;
  for (let i = 0; i < 40; i++) { render(20); vmax = Math.max(vmax, ex.web_pl_gated(4), ex.web_pl(4)); mel = Math.min(mel, ex.web_pl_gated(1)); }
  check("LOOP: 4 notas juntas: suenan como mucho 2 (la tercera corta a la más vieja)", vmax === 2 && ex.web_pl(3) <= 2, `${vmax} pico ${ex.web_pl(3)}`);
  check("LOOP: la melodía en vivo conserva sus 3 voces", mel === 3, `${mel} (perdidas del loop: ${ex.web_pl(2)})`);
  keyUp(WHITE[1]); keyUp(WHITE[3]); keyUp(WHITE[5]); stop(); ex.web_pb_set_mel(0);

  // editar desde la rueda: K1 llega a la nota y K2–K4 pasan a «nota»
  goScr(3); ex.web_pl_set(2, 0); render(150); grp(0);
  slow(EN.K1, 1);
  check("LOOP: girando K1, al llegar a una nota K2–K4 pasan solos a «nota»", ex.web_pb_grp() === 1 && ex.web_pl(25) >= 0, `grupo ${ex.web_pb_grp()}`);
  render(600);
  check("LOOP: a más de una semicorchea, la rueda queda en el foco", ex.web_pl(24) === 24, `${ex.web_pl(24)}`);
  slow(EN.K1, 3); render(600);
  const h = ex.web_pl(25), N0 = notes(TOMA, 0, 0)[0];
  check("LOOP: el imán deja la nota justo bajo la marca", ex.web_pl(24) === N0[0] + Math.min(N0[1], 48) / 2 | 0, `${ex.web_pl(24)} ${JSON.stringify(N0)}`);
  png("loop-nota");
  ex.web_pb_undo_clear();                                         // (0.51) que el tope de 8 pasos no cuente
  const u1 = ex.web_pl(15);
  slow(EN.K2, 1); slow(EN.K3, 1); slow(EN.K4, 1);
  const N1 = notes(TOMA, 0, 0)[0];
  check("LOOP: K2 altura (un grado: F4 → G4), K3 posición (+1/24), K4 duración (+1/24)", N1[2] === 67 && N1[0] === N0[0] + 1 && N1[1] === N0[1] + 1, `${JSON.stringify(N0)} → ${JSON.stringify(N1)}`);
  check("LOOP: K3 mueve y la rueda sigue a la nota", ex.web_pl(9) === N1[0], `${ex.web_pl(9)}`);
  check("LOOP: cada perilla, un paso de deshacer", ex.web_pl(15) === u1 + 3, `${ex.web_pl(15) - u1}`);
  selTap(PB.REC); selTap(PB.REC); selTap(PB.REC);
  check("LOOP: SEL + REC deshace las tres ediciones", JSON.stringify(notes(TOMA, 0, 0)[0]) === JSON.stringify(N0), JSON.stringify(notes(TOMA, 0, 0)[0]));
  { // (0.76) K4 duración: hasta el final de la vuelta siguiente (antes, hasta el final de la suya: «había un tope»)
    const L = ex.web_pl(30);
    for (let i = 0; i < 400; i++) { ex.web_enc(EN.K4, 1); render(4); }
    render(200);
    const N2 = notes(TOMA, 0, 0)[0];
    check("0.76: LOOP K4: la nota sigue sonando en la vuelta siguiente (hasta su final, no más)", L > 0 && N2[0] + N2[1] > L && N2[0] + N2[1] <= 2 * L, `vuelta ${L} · ${JSON.stringify(N2)}`);
    png("76-loop-nota-larga");
    selTap(PB.REC);
    check("0.76: … y se deshace", JSON.stringify(notes(TOMA, 0, 0)[0]) === JSON.stringify(N0), JSON.stringify(notes(TOMA, 0, 0)[0]));
  }

  // cuantizar la vuelta (más · K4 1/16 · OCT+) y borrar una nota
  ex.web_pl_set(2, 0); render(150); slow(EN.K1, 1); grp(2); slow(EN.K4, 1);
  check("LOOP: «más» K4 Cuantiza 1/16", cstr(ex.web_pb_foot(3)) === "Quantize=1/16", cstr(ex.web_pb_foot(3)));
  tap(PB.OCTU);
  const Q = notes(TOMA, 0, 0);
  check("LOOP: OCT+ cuantiza la vuelta a 1/16 (al 100 %)", Q.every((n) => n[0] % 24 === 0), JSON.stringify(Q.map((n) => n[0])));
  selTap(PB.REC);
  check("LOOP: … y se deshace", JSON.stringify(notes(TOMA, 0, 0).map((n) => n[0])) === JSON.stringify(T.map((n) => n[0])), JSON.stringify(notes(TOMA, 0, 0).map((n) => n[0])));
  ex.web_pl_set(2, 0); render(150); slow(EN.K1, 1); grp(2); slow(EN.K3, 1); tap(PB.OCTU);
  check("LOOP: «más» K3 Borrar + OCT+ borra la nota", notes(TOMA, 0, 0).length === 3);
  selTap(PB.REC);
  check("LOOP: … y se deshace", notes(TOMA, 0, 0).length === 4);

  // guardar y cargar: el bloque del loop va con la canción
  const before = JSON.stringify([notes(TOMA, 0, 0), notes(GAJO, 1, 0), notes(TOMA, 3, 0), notes(TOMA, 2, 1)]);
  check("LOOP: guardar la canción con su loop", ex.web_pl_save() === 0 && ex.web_pl(22) > 16, `${ex.web_pl(22)} bytes`);
  tap(PB.SAVE); for (let i = 0; i < 3 && ex.web_pb_spage() !== 0; i++) tap(PB.SAVE);
  for (let i = 0; i < 12 && (ex.web_pb_sact() & 255) !== 3; i++) slow(EN.K2, 1);   // (0.73) K2: Nueva
  tap(PB.OCTU); render(200);
  check("LOOP: una canción nueva deja el loop vacío", ex.web_pl_slot(TOMA, 0, 0) < 0 && ex.web_pl_slot(GAJO, 1, 0) < 0, cstr(ex.web_pb_song_name()));
  check("LOOP: cargar la guardada trae su loop, igual", ex.web_pl_load() === 1 && JSON.stringify([notes(TOMA, 0, 0), notes(GAJO, 1, 0), notes(TOMA, 3, 0), notes(TOMA, 2, 1)]) === before);
  check("LOOP: … con su tónica y modo (el gajo, G mayor)", ex.web_pl_note(GAJO, 1, 0, 0, 4) === 7);
  ex.web_pb_slots_scan();
  check("0.73: el lugar 1 dice que tiene loop", (ex.web_pb_slot(0) >> 1 & 8) === 8, `${ex.web_pb_slot(0)}`);
  tap(PB.HOME); goScr(3);

  // las tomas siguen a su parte; los gajos, a su sección
  const t30 = JSON.stringify(notes(TOMA, 3, 0)), t21 = JSON.stringify(notes(TOMA, 2, 1)), t00 = JSON.stringify(notes(TOMA, 0, 0));
  goScr(0); for (let i = 0; i < 8 && ex.web_pb_row() !== 1; i++) slow(EN.K1, 1);
  grp(2); slow(EN.K2, 1); tap(PB.OCTU);
  check("LOOP: borrar la parte 2 (Coro G): las tomas de las partes 3 y 4 bajan una", ex.web_pb_npart() === 3 && JSON.stringify(notes(TOMA, 2, 0)) === t30 && JSON.stringify(notes(TOMA, 1, 1)) === t21 && JSON.stringify(notes(TOMA, 0, 0)) === t00,
        `${ex.web_pb_npart()} ${ex.web_pl_slot(TOMA, 2, 0)} ${ex.web_pl_slot(TOMA, 1, 1)}`);
  selTap(PB.REC);
  check("LOOP: deshacer el borrado devuelve las tomas a su parte", ex.web_pb_npart() === 4 && JSON.stringify(notes(TOMA, 3, 0)) === t30 && JSON.stringify(notes(TOMA, 2, 1)) === t21);
  goScr(0); for (let i = 0; i < 8 && ex.web_pb_row() !== 0; i++) slow(EN.K1, -1);
  ex.web_buttons(1 << PB.SEL); render(80); ex.web_enc(EN.K1, 1); render(120); ex.web_buttons(0); render(80);
  check("LOOP: mover la parte 1 (SEL + K1): su toma va con ella", ex.web_pb_part_prog(1) === 0 && JSON.stringify(notes(TOMA, 1, 0)) === t00 && ex.web_pl_slot(TOMA, 0, 0) < 0, `${ex.web_pb_part_prog(1)} ${ex.web_pl_slot(TOMA, 1, 0)}`);
  selTap(PB.REC);
  check("LOOP: … y se deshace", JSON.stringify(notes(TOMA, 0, 0)) === t00);
  goScr(0); for (let i = 0; i < 8 && ex.web_pb_row() !== 0; i++) slow(EN.K1, -1);
  ex.web_pl_put(GAJO, 2, 0, 4 | 1 << 4, 0, 24, 64);                       // un gajo en el Puente
  const g1 = JSON.stringify(notes(GAJO, 1, 0)), g2 = JSON.stringify(notes(GAJO, 2, 0));
  goScr(0); for (let i = 0; i < 8 && ex.web_pb_row() !== 0; i++) slow(EN.K1, -1);
  grp(2); slow(EN.K2, 1); tap(PB.OCTU);                                     // borrar la parte 1 (Verso): su sección queda sin uso
  tap(PB.SEQ); for (let i = 0; i < 6 && ex.web_pb_sprog() !== 0; i++) tap(PB.SEQ);
  grp(2); slow(EN.K2, 1); tap(PB.OCTU); tap(PB.HOME);
  check("LOOP: borrar la sección Verso: los gajos del Coro y del Puente siguen a su sección", ex.web_pb_nprog() === 2 && JSON.stringify(notes(GAJO, 0, 0)) === g1 && JSON.stringify(notes(GAJO, 1, 0)) === g2,
        `${ex.web_pb_nprog()} ${ex.web_pl_slot(GAJO, 0, 0)} ${ex.web_pl_slot(GAJO, 1, 0)}`);
  selTap(PB.REC); selTap(PB.REC);
  check("LOOP: … y se deshace (sección y parte)", ex.web_pb_nprog() === 3 && ex.web_pb_npart() === 4 && JSON.stringify(notes(GAJO, 1, 0)) === g1 && JSON.stringify(notes(GAJO, 2, 0)) === g2);

  // la pantalla: costo de dibujarla
  goScr(3); ex.web_pl_set(2, 0); render(800);
  let t0 = performance.now(); for (let i = 0; i < 20; i++) ex.web_pb_redraw(); const msW = (performance.now() - t0) / 20, pxW = ex.web_pl(12);
  playFrom(0); waitAt(0, 0, 6); render(50); png("loop-rueda-play");
  t0 = performance.now(); for (let i = 0; i < 20; i++) ex.web_pb_redraw(); const msP = (performance.now() - t0) / 20;
  stop(); tap(PB.OCTU); render(100); png("loop-rollo-toma");
  t0 = performance.now(); for (let i = 0; i < 20; i++) ex.web_pb_redraw(); const msR = (performance.now() - t0) / 20;
  tap(PB.OCTD);
  check("LOOP: dibujar la rueda (medida en el PC, no en el FM-1)", msW > 0, `rueda ${msW.toFixed(2)} ms (${pxW} px de arcos) · sonando ${msP.toFixed(2)} ms · rollo ${msR.toFixed(2)} ms`);
  console.log(`pibot: LOOP memoria: notas y llaves ${ex.web_pl(17)} B · reproducción y grabación ${ex.web_pl(18)} B · pantalla ${ex.web_pl(19)} B · deshacer +${ex.web_pl(20)} B · bloque en la flash ≤ ${ex.web_pl(21)} B`);

  stop(); ex.web_pl_clear(); ex.web_pl_bpm(90); ex.web_pb_set_mel(0); goScr(0);
}

// ---- (Port 31, v4.60) pulido: MELODÍA sólo donde el teclado importa, K1 siempre con nombre, palabras en español ----
{
  const PB = { FX: 0, ENV: 2, EDIT: 4, GLO: 5, HOME: 6, SAVE: 7, ARP: 8, SEQ: 9 };
  const tag = () => cstr(ex.web_pb_tag()), foot = (k) => cstr(ex.web_pb_foot(k));
  keys = 0; ex.web_keys(0); render(200);
  const where = [];
  // (0.71) la etiqueta del teclado (MELODÍA) en todas las pantallas (antes: sólo HOME y SEQ; las demás, el instrumento
  // que editaban, o nada)
  for (const [n, b, want] of [["FX", PB.FX, "MELODY"], ["ENV", PB.ENV, "MELODY"], ["ARP", PB.ARP, "MELODY"], ["GLO", PB.GLO, "MELODY"], ["SAVE", PB.SAVE, "MELODY"]]) {
    tap(PB.HOME); ex.web_pb_set_mel(1); tap(b); render(100);
    if (tag() !== want) where.push(`${n} ${tag()}`);
  }
  tap(PB.HOME); tap(PB.EDIT); render(100);
  if (ex.web_pb_mel() !== 1 || tag() !== "MELODY") where.push(`EDIT P2 ${tag()}`);
  check("0.71: la etiqueta del teclado en todas: FX, ENV, ARP, GLO, SAVE y EDIT", where.length === 0, where.join(", "));
  tap(PB.HOME); ex.web_pb_set_mel(1); render(100);
  const h = tag(); tap(PB.SEQ); render(100);
  check("v4.60: HOME y SEQ sí la muestran", h === "MELODY" && tag() === "MELODY", `${h} / ${tag()}`);
  ex.web_pb_set_mel(0); tap(PB.HOME); render(100);
  const k1 = [foot(0)];
  tap(PB.HOME); k1.push(foot(0)); tap(PB.HOME); k1.push(foot(0)); tap(PB.HOME); tap(PB.HOME);
  tap(PB.SEQ); render(100); k1.push(foot(0)); turn(EN.K1, 1); k1.push(foot(0)); tap(PB.HOME);
  tap(PB.SAVE); render(100); k1.push(foot(0)); tap(PB.HOME);
  check("v4.60: K1 con nombre: Parte (HOME P1–P3), Sección y Acorde (SEQ), (0.73) Lugar (canciones)",
    JSON.stringify([...k1.slice(0, 3), ...k1.slice(3, 5).sort(), k1[5]]) === JSON.stringify(["Part=", "Part=", "Part=", "Chord=", "Section=", "Place="]), JSON.stringify(k1));
  png("v460-pie-parte");
  tap(PB.ENV); render(100);
  const env = [0, 1, 2, 3].map((k) => foot(k).split("=")[0]);
  check("v4.60: ENV en español: Ataque, Caída, Sostén, Final", env.join(",") === "Attack,Decay,Sustain,Release", env.join(","));
  tap(PB.HOME); render(100);
}

// ---- (0.77) sólo inglés: el idioma se quitó de GLO; una canción guardada antes, con nombres en español, se lee en inglés ----
{
  const PB = { GLO: 5, HOME: 6 };
  tap(PB.HOME); tap(PB.GLO); render(100);
  const rows = []; turn(EN.K1, -9); for (let i = 0; i < 9; i++) { rows.push(cstr(ex.web_pb_foot(0))); turn(EN.K1, 1); }
  check("0.77: GLO ajustes: 8 filas, sin Idioma", new Set(rows).size === 8 && !rows.some((r) => /Lang/.test(r)), rows.join(","));
  tap(PB.HOME); render(100);
  const nmp = ex.web_pb_prog_name(0), old = cstr(nmp);
  const put = (p, t) => { const b = Buffer.from(t + "\0", "utf8"); new Uint8Array(mem.buffer, p, b.length).set(b); };
  put(nmp, "Coro 2"); put(ex.web_pb_song_name(), "Nueva");
  ex.web_pb_redraw(); render(4000);                              // el autoguardado, con los nombres de antes
  const nor = new Uint8Array(mem.buffer, ex.web_nor(), ex.web_nor_size()).slice();
  const { instance: i2 } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: wasi, env: wasi });
  const e2 = i2.exports;
  if (e2._initialize) e2._initialize();
  e2.web_nor_erase();
  new Uint8Array(e2.memory.buffer, e2.web_nor(), e2.web_nor_size()).set(nor);
  e2.web_boot();
  const cs2 = (p) => { const m = new Uint8Array(e2.memory.buffer); let e = p; while (m[e]) e++; return Buffer.from(m.subarray(p, e)).toString("utf8"); };
  check("0.77: al leer una canción de antes, «Coro 2» pasa a «Chorus 2» y «Nueva» a «New»",
    cs2(e2.web_pb_prog_name(0)) === "Chorus 2" && cs2(e2.web_pb_song_name()) === "New", `${cs2(e2.web_pb_prog_name(0))} · ${cs2(e2.web_pb_song_name())}`);
  put(nmp, old); put(ex.web_pb_song_name(), "New"); render(100);
}

// ---- (Port 33, v4.64–v4.65) GLO: tres páginas (canción, interpretación, acerca de); la lista, el pie y la ayuda salen
// de las mismas filas; K1 fijo en la página; acerca de, sin pie ----
{
  const PB = { GLO: 5, HOME: 6 };
  const foot = (k) => cstr(ex.web_pb_foot(k));
  const grp = (g) => { for (let i = 0; i < 4 && ex.web_pb_grp() !== g; i++) { ex.web_enc(0, 1); render(80); } };
  tap(PB.HOME); tap(PB.GLO); render(100);
  const p = [ex.web_pb_gpage()]; png("glo-p1");
  turn(EN.K1, -9); const t0 = foot(0), g1 = ex.web_pb_grp(); turn(EN.K1, 5); const m0 = foot(0); turn(EN.K1, -5);
  tap(PB.GLO); p.push(ex.web_pb_gpage()); render(100); png("glo-p2-pasos");
  const emptyP = [0, 1, 2, 3].every((k) => foot(k) === "=");
  tap(PB.GLO); p.push(ex.web_pb_gpage()); render(100); png("glo-p4-teclas");
  const footK = [0, 1, 2, 3].map(foot), emptyK = footK[0] === "=" && footK[1].startsWith("Key=") && footK[2].startsWith("Mode=") && footK[3] === "Keys=piano", seenK = seenTexts();
  const romK = ["I", "ii", "vii°", "IM7", "IVM7", "viiø7", "borrowed", "inv1", "sustain"].filter((x) => !seenK.includes(x));
  keyDown(WHITE[4]); keyDown(BLACK[0]); render(120); png("glo-p4-teclas-apretadas");
  const lit = cstr(ex.web_pb_now_chord()); keyUp(BLACK[0]); keyUp(WHITE[4]); render(300);
  { // (0.71) en melodía y en bajo, cada tecla dice su nota (la 1ª blanca: F3 en melodía, F1 en bajo)
    ex.web_pb_set_mel(1); render(100);
    const mel = seenTexts(); png("71-glo-teclas-melodia");
    ex.web_pb_set_mel(2); render(100);
    const bas = seenTexts(); png("71b-glo-teclas-bajo");
    ex.web_pb_set_mel(0); render(100);
    check("0.71: GLO teclas en melodía: las notas (F3, F#3, C4…), no los grados", mel.includes("F3") && mel.includes("F#3") && mel.includes("C4") && !mel.includes("IM7"), mel.slice(0, 12).join(" "));
    check("0.71: … en bajo, dos octavas abajo (F1…); en acordes, los grados otra vez", bas.includes("F1") && bas.includes("C2") && seenTexts().includes("IM7"), bas.slice(0, 12).join(" "));
  }
  { // (0.74) con una negra apretada, las blancas dicen qué dan; «prestado» lo explica; la negra «11/#11»; en menor, las
    // dos últimas blancas dan IV y V7 (la 5ª sigue en v)
    const m0 = ex.web_pb_key() >> 8;
    const idle = seenTexts();
    keyDown(BLACK[10]); render(150);
    const pr = seenTexts(); png("74-glo-teclas-prestado");
    keyUp(BLACK[10]); render(300);
    check("0.74: GLO teclas, sin negras: «11/#11» y la ayuda", idle.includes("11/#11") && idle.includes("hold a black key: see what the whites play"), idle.slice(-4).join(" | "));
    check("0.74: … con «prestado» (en mayor): bIII, iv, v, bVI, bVII y «los grados del modo menor»", m0 !== 0 || (["bIII", "iv", "v", "bVI", "bVII"].every((x) => pr.includes(x)) && pr.includes("borrowed: the degrees of the minor mode")), `${m0} · ${pr.slice(0, 18).join(" ")}`);
    tap(PB.HOME); const g0 = ex.web_pb_grp(); grp(1); turn(EN.K2, 1); render(100);
    const mm = ex.web_pb_part_mode(ex.web_pb_row());
    tap(PB.GLO); tap(PB.GLO); tap(PB.GLO); render(150);
    const mi = seenTexts(); png("74-glo-teclas-menor");
    check("0.74: en menor, GLO teclas: la 5ª blanca v, las dos últimas IV y V7", mm === 1 && mi.includes("v") && mi.includes("IV") && mi.includes("V7") && !mi.includes("bVI"), `${mm} · ${mi.slice(0, 18).join(" ")}`);
    keyDown(WHITE[15]); render(300);
    const g7 = cstr(ex.web_pb_now_chord()); keyUp(WHITE[15]); render(300);
    check("0.74: … y la última blanca suena V7", /7$/.test(g7) && !/m/.test(g7), g7);
    // tabla aprobada: dórico bVI · V7; frigio I mayor · V7; mixolidio iv · V7
    const modeTo = (d) => { tap(PB.HOME); grp(1); turn(EN.K2, d); render(100); const m = ex.web_pb_part_mode(ex.web_pb_row()); tap(PB.GLO); tap(PB.GLO); tap(PB.GLO); render(150); return m; };
    const sound = (w) => { keyDown(WHITE[w]); render(300); const s = cstr(ex.web_pb_now_chord()); keyUp(WHITE[w]); render(300); return s; };
    const md = modeTo(1), dt = seenTexts(); png("74-glo-teclas-dorico");
    check("0.74: en dórico, GLO teclas: las dos últimas bVI y V7", md === 2 && dt.includes("bVI") && dt.includes("V7"), `${md} · ${dt.slice(0, 18).join(" ")}`);
    const mp = modeTo(1), p14 = sound(14), p0 = sound(0);
    check("0.74: en frigio, la blanca 15 es el I mayor (la 1ª, el i menor)", mp === 3 && p14 + "m" === p0 && /7$/.test(sound(15)), `${mp} · ${p14} ${p0}`);
    const mx = modeTo(2), xt = seenTexts();
    check("0.74: en mixolidio, GLO teclas: las dos últimas iv y V7", mx === 5 && xt.includes("iv") && xt.includes("V7") && !xt.includes("bVI"), `${mx} · ${xt.slice(0, 18).join(" ")}`);
    tap(PB.HOME); grp(1); turn(EN.K2, -5); grp(g0); render(100);   // (HOME como estaba: las pruebas que siguen lo usan)
    tap(PB.GLO); tap(PB.GLO); tap(PB.GLO); render(100);
  }
  tap(PB.GLO); p.push(ex.web_pb_gpage()); render(100); png("glo-p5");
  const empty = [0, 1, 2, 3].every((k) => foot(k) === "=");
  tap(PB.GLO); p.push(ex.web_pb_gpage());
  check("0.53, 0.55, 0.69: GLO ajustes › primeros pasos › teclas › acerca de › ajustes", p.join() === "0,1,2,3,0", p.join());
  check("0.53, 0.75, 0.79: teclas: grados en las blancas y la función de cada negra; K2 Tono, K3 Modo, K4 Keys", emptyK && romK.length === 0, `${footK.join(" ")} · faltan: ${romK.join(" ")}`);
  check("0.53: teclas: se puede tocar mirándola (V7 suena)", /7$/.test(lit), lit);
  check("Port 37: primeros pasos: sin perillas (sin pie)", emptyP);
  check("0.69: K1 «Fila» recorre la lista: Tempo arriba, Metro la sexta; un solo grupo", t0 === "Row=Tempo" && m0 === "Row=Metro" && g1 === 0, `${t0} ${m0} ${g1}`);
  check("v4.65: GLO acerca de no tiene perillas (sin pie)", empty);
  tap(PB.HOME); render(100);
}

// ---- (0.75) SEQ mantenido: GLO › teclas, con el tono y el modo de la parte (se oye antes de grabar); HOME dice
// «SEL + K1 la mueve»; SEQ en «+» dice lo de SEQ mantenido; el acorde, grupo 3, K4 «Abierto» ----
{
  const PB = { HOME: 6, SEQ: 9 }, SEL = 1, REC = 11;
  const hold = (b, ms) => { ex.web_buttons(1 << b); render(ms); ex.web_buttons(0); render(60); };
  const grp = (g) => { for (let i = 0; i < 4 && ex.web_pb_grp() !== g; i++) { ex.web_enc(0, 1); render(80); } };
  const undo = () => { ex.web_buttons(1 << SEL); render(60); ex.web_buttons(1 << SEL | 1 << REC); render(60); ex.web_buttons(1 << SEL); render(60); ex.web_buttons(0); render(60); };
  tap(PB.HOME); for (let i = 0; i < 5 && ex.web_pb_scr() !== 0; i++) tap(PB.HOME);
  render(100);
  for (let i = 0; i < 30 && ex.web_pb_row() !== 0; i++) turn(EN.K1, -1);
  render(100);
  check("0.75: HOME P1, con una parte elegida y detenida: «SEL + K1 la mueve»", seenTexts().includes("SEL + K1 moves it"), seenTexts().slice(-5).join("|"));
  png("75-home-sel-k1");
  const k0 = ex.web_pb_key(), t0 = k0 & 255, m0 = k0 >> 8;
  hold(PB.SEQ, 500);
  check("0.75: SEQ mantenido (desde HOME): GLO › teclas", ex.web_pb_scr() === 5 && ex.web_pb_gpage() === 2, `${ex.web_pb_scr()} ${ex.web_pb_gpage()}`);
  turn(EN.K2, 2); render(100);
  check("0.75: teclas, K2: el tono de la parte sube dos semitonos", (ex.web_pb_key() & 255) === (t0 + 2) % 12, `${t0} → ${ex.web_pb_key() & 255}`);
  keyDown(WHITE[0]); render(150); const l = last(); keyUp(WHITE[0]); render(300);
  check("0.75: … y la blanca 1 suena en el tono nuevo (antes de grabar)", l.length > 2 && l[0] % 12 === (t0 + 2) % 12, l.join(" "));
  turn(EN.K3, 1); render(100);
  check("0.75: teclas, K3: el modo de la parte", (ex.web_pb_key() >> 8) === (m0 + 1) % 6, `${m0} → ${ex.web_pb_key() >> 8}`);
  png("75-teclas-tono-modo");
  undo();
  check("0.75: SEL + REC (una vez) deshace el tono y el modo", ex.web_pb_key() === k0, `${k0} → ${ex.web_pb_key()}`);
  tap(PB.SEQ); render(100);
  check("0.75: SEQ, un toque: abre SEQ (como antes)", ex.web_pb_scr() === 4, `${ex.web_pb_scr()}`);
  check("0.75: SEQ en «+»: «SEQ mantenido: las teclas»", seenTexts().includes("hold SEQ: the keys"), seenTexts().slice(-5).join("|"));
  const sp = ex.web_pb_sprog(), n = ex.web_pb_prog_n(sp);
  if (n > 0) {
    turn(EN.K1, -1); grp(2); render(100);
    const e0 = ex.web_pb_pc_ext(sp, n - 1) & 32;
    turn(EN.K4, e0 ? -1 : 1); render(100);
    const e1 = ex.web_pb_pc_ext(sp, n - 1) & 32, f4 = cstr(ex.web_pb_foot(3));
    png("75-seq-abierto-k4");
    turn(EN.K4, e0 ? 1 : -1); render(100);
    check("0.75: SEQ, acorde, grupo 3, K4 «Abierto»: lo prende y lo apaga sin grabar", e1 !== e0 && (ex.web_pb_pc_ext(sp, n - 1) & 32) === e0 && f4.startsWith("Open="), `${e0} → ${e1} · ${f4}`);
    grp(0);
  }
  const s0 = ex.web_pb_sprog();
  hold(PB.SEQ, 500);
  check("0.75: SEQ mantenido en SEQ: las teclas, sin pasar a la sección siguiente", ex.web_pb_scr() === 5 && ex.web_pb_gpage() === 2 && ex.web_pb_sprog() === s0, `${ex.web_pb_scr()} ${ex.web_pb_sprog()}`);
  tap(PB.HOME); for (let i = 0; i < 5 && ex.web_pb_scr() !== 0; i++) tap(PB.HOME);
  render(100);
}

// ---- (0.78) GLO mantenido: el mapa del FM-1; lo que se aprieta o se gira se explica (sin hacer lo suyo); K1 recorre;
// las teclas suenan; GLO cierra; el toque corto de GLO, como antes ----
{
  const PB = { HOME: 6, GLO: 5, SEQ: 9, PLAY: 10 }, SEL = 1;
  const map = () => ex.web_pb_map() & 255, mc = () => ex.web_pb_map() >> 8;
  tap(PB.HOME); for (let i = 0; i < 5 && ex.web_pb_scr() !== 0; i++) tap(PB.HOME);
  render(100);
  const scr0 = ex.web_pb_scr(), mel0 = ex.web_pb_mel(), snd0 = ex.web_pb_snd(0), nc0 = (() => { let n = 0; while (ex.web_pb_clipped(n)) n++; return n; })();
  ex.web_buttons(1 << PB.GLO); render(200);
  check("0.78: GLO apretado un momento: todavía nada", map() === 0 && ex.web_pb_scr() === scr0);
  render(300); ex.web_buttons(0); render(60);
  check("0.78: GLO mantenido: el mapa del FM-1, con la presentación", map() === 1 && mc() === 24 && seenTexts().includes("FM-1 map") && ex.web_pb_scr() === scr0,
    `${ex.web_pb_map()} ${ex.web_pb_scr()}`);
  png("78a-mapa");
  tap(PB.SEQ); render(100);
  check("0.78: en el mapa, SEQ se explica y no se abre", map() === 1 && mc() === 19 && ex.web_pb_scr() === scr0 && seenTexts().some((t) => t.startsWith("Sections and their chords")),
    `${ex.web_pb_map()} ${ex.web_pb_scr()}`);
  png("78b-mapa-seq");
  tap(PB.PLAY); render(200);
  check("0.78: … PLAY se explica y no toca", mc() === 20 && !(ex.web_pb_click() & 16), `${mc()} ${ex.web_pb_click()}`);
  tap(SEL); render(100);
  check("0.78: … SEL se explica y no cambia el teclado", mc() === 11 && ex.web_pb_mel() === mel0, `${mc()} ${ex.web_pb_mel()}`);
  turn(ALGO, 1); render(100);
  check("0.78: … ALGORITHM se explica y no cambia el sonido", mc() === 3 && ex.web_pb_snd(0) === snd0, `${mc()} ${ex.web_pb_snd(0)}`);
  turn(EN.K3, 1); render(100);
  check("0.78: … K3 se explica", mc() === 8, `${mc()}`);
  turn(EN.K1, 1); render(100);
  check("0.78: … K1 pasa al siguiente (K4)", mc() === 9 && cstr(ex.web_pb_foot(0)) === "Control=K4", `${mc()} ${cstr(ex.web_pb_foot(0))}`);
  keyDown(WHITE[2]); render(150); const l = last(); keyUp(WHITE[2]); render(200);
  check("0.78: … una blanca suena y se explica", mc() === 22 && l.length >= 3, `${mc()} ${l}`);
  png("78c-mapa-blancas");
  keyDown(BLACK[0]); render(100); keyUp(BLACK[0]); render(100);
  check("0.78: … una negra se explica", mc() === 23, `${mc()}`);
  const seen = new Set();
  for (let i = 0; i < 24; i++) { turn(EN.K1, 1); render(60); seen.add(mc()); }
  let nc1 = 0; while (ex.web_pb_clipped(nc1)) nc1++;
  const cut = []; for (let i = nc0; i < nc1; i++) cut.push(cstr(ex.web_pb_clipped(i)));
  check("0.78: K1 recorre los 24 controles, y ninguna explicación se corta", seen.size === 24 && cut.length === 0, `${seen.size} · ${cut.join(" | ")}`);
  tap(PB.GLO); render(100);
  check("0.78: GLO cierra el mapa: la pantalla de antes", map() === 0 && ex.web_pb_scr() === scr0, `${ex.web_pb_map()} ${ex.web_pb_scr()}`);
  tap(PB.GLO); render(100);
  check("0.78: GLO, un toque: abre GLO (como antes)", map() === 0 && ex.web_pb_scr() === 5 && ex.web_pb_gpage() === 0, `${ex.web_pb_scr()} ${ex.web_pb_gpage()}`);
  tap(PB.GLO); render(100);
  check("0.78: … y otro toque, la página siguiente", ex.web_pb_gpage() === 1, `${ex.web_pb_gpage()}`);
  tap(PB.HOME); for (let i = 0; i < 5 && ex.web_pb_scr() !== 0; i++) tap(PB.HOME);
  render(100);
}

// ---- (0.79) las teclas de la melodía y el bajo: «piano» o «scale» (las blancas, la escala de la sección desde su
// tónica; las negras, las cinco notas fuera); K4 en GLO › teclas (SEQ mantenido) y la fila «Melody keys» de GLO ----
{
  const PB = { HOME: 6, SEQ: 9, PLAY: 10 }, SEL = 1, REC = 11;
  const hold = (b, ms) => { ex.web_buttons(1 << b); render(ms); ex.web_buttons(0); render(60); };
  const undo = () => { ex.web_buttons(1 << SEL); render(60); ex.web_buttons(1 << SEL | 1 << REC); render(60); ex.web_buttons(1 << SEL); render(60); ex.web_buttons(0); render(60); };
  const note = (pos) => { keyDown(pos); render(120); const n = ex.web_pb_melnote(pos); keyUp(pos); render(80); return n; };
  tap(PB.HOME); for (let i = 0; i < 5 && ex.web_pb_scr() !== 0; i++) tap(PB.HOME);
  for (let i = 0; i < 30 && ex.web_pb_row() !== 0; i++) turn(EN.K1, -1);
  render(100);
  while (ex.web_pb_mel() !== 1) tap(SEL);
  const k0 = ex.web_pb_key();
  hold(PB.SEQ, 500);
  const piano = [note(WHITE[0]), note(WHITE[1])];
  check("0.79: teclas, de entrada «piano»: la 1ª blanca es fa (53), la 2ª sol", piano.join() === "53,55" && cstr(ex.web_pb_foot(3)) === "Keys=piano", `${piano} ${cstr(ex.web_pb_foot(3))}`);
  turn(EN.K2, 2 - (k0 & 255)); turn(EN.K3, 0 - (k0 >> 8)); render(60);       // D mayor
  turn(EN.K4, 1); render(100);
  const W = WHITE.map(note), Bk = BLACK.slice(0, 5).map(note);
  check("0.79: K4 «scale», en D mayor: las blancas, D E F# G A B C# D… desde el D sobre el fa", cstr(ex.web_pb_foot(3)) === "Keys=scale" &&
    W.slice(0, 8).join() === "62,64,66,67,69,71,73,74" && W[14] === 86, `${cstr(ex.web_pb_foot(3))} · ${W.join(" ")}`);
  check("0.79: … las negras, las cinco notas fuera de la escala (D# F G# A# C)", Bk.join() === "63,65,68,70,72", Bk.join(" "));
  png("79-teclas-escala");
  turn(EN.K3, 1); render(60);                                               // D menor
  const Wm = WHITE.slice(0, 8).map(note);
  check("0.79: en D menor, las blancas siguen el modo: D E F G A Bb C D", Wm.join() === "62,64,65,67,69,70,72,74", Wm.join(" "));
  while (ex.web_pb_mel() !== 2) tap(SEL);
  const bw = [note(WHITE[0]), note(WHITE[2])];
  check("0.79: en el bajo también: la 1ª blanca, D sobre el fa de abajo", bw.join() === "38,41", bw.join(" "));
  turn(EN.K4, -1); render(60);
  check("0.79: K4 otra vez «piano»", cstr(ex.web_pb_foot(3)) === "Keys=piano" && note(WHITE[0]) === 29, cstr(ex.web_pb_foot(3)));
  turn(EN.K4, 1); render(60);
  tap(PB.HOME); for (let i = 0; i < 5 && ex.web_pb_scr() !== 0; i++) tap(PB.HOME);
  while (ex.web_pb_mel() !== 1) tap(SEL);
  ex.web_pb_factory(0); render(200);
  tap(PB.PLAY); render(1200);
  const pk = ex.web_pb_key(), n0 = note(WHITE[0]), t0 = pk & 255;
  check("0.79: sonando, la 1ª blanca es la tónica de la sección que suena", (n0 - t0) % 12 === 0, `${pk} ${n0}`);
  tap(PB.PLAY); render(300);
  undo(); undo(); render(100);
  hold(PB.SEQ, 500); turn(EN.K4, -1); render(60);
  while (ex.web_pb_mel() !== 0) tap(SEL);
  tap(PB.HOME); for (let i = 0; i < 5 && ex.web_pb_scr() !== 0; i++) tap(PB.HOME);
  render(100);
}

// ---- (0.80) notas pegadas (la auditoría): una negra que se suelta en otro teclado no deja el sostén ni su color;
// una tecla del bajo no le quita la nota a la canción en la pista de acordes; la nota del bajo se apaga en su pista ----
{
  const PB = { HOME: 6, EDIT: 4, PLAY: 10 }, SEL = 1;
  const gated = (t) => ex.web_pb_gated(t) & 255;
  const toChords = () => { for (let i = 0; i < 3 && ex.web_pb_mel() !== 0; i++) tap(SEL); };
  tap(PB.HOME); for (let i = 0; i < 5 && ex.web_pb_scr() !== 0; i++) tap(PB.HOME);
  ex.web_pb_factory(0); render(200); toChords();
  keyDown(WHITE[1]); render(150); const n3 = gated(0); keyUp(WHITE[1]); render(300);
  keyDown(BLACK[9]); render(100); tap(SEL); keyUp(BLACK[9]); render(100); toChords(); render(100);
  keyDown(WHITE[1]); render(150); keyUp(WHITE[1]); render(300);
  check("0.80: el sostén soltado en melodía no queda prendido: el acorde se apaga al soltar", gated(0) + gated(2) === 0, `${gated(0)} ${gated(2)}`);
  keyDown(BLACK[0]); render(100); tap(SEL); keyUp(BLACK[0]); render(100); toChords(); render(100);
  keyDown(WHITE[1]); render(150); const n7 = gated(0); keyUp(WHITE[1]); render(300);
  check("0.80: la 7ª soltada en melodía no queda en los acordes que siguen", n7 === n3 && gated(0) === 0, `${n3} ${n7}`);
  ex.web_pb_factory(1); render(200);
  while (ex.web_pb_mel() !== 2) tap(SEL);
  ex.web_buttons(1 << SEL); render(60); ex.web_buttons(1 << SEL | 1 << 13); render(60); ex.web_buttons(1 << SEL); render(60); ex.web_buttons(0); render(60);   // bajo +1 octava: 41..67
  {
    // (lo encontró la prueba al azar: un simulador nuevo, esta secuencia exacta (todo cuenta, también los tiempos): en la
    // toma de la línea de bajo, con la canción, la tecla 26 toca un sol 55 en la pista del bajo mientras la canción tiene
    // un sol 55 en la de acordes; antes de la 0.80 ese sol quedaba pegado al detener)
    const { instance: i2 } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: wasi, env: wasi });
    const x = i2.exports; let b2 = 0, k2 = 0;
    if (x._initialize) x._initialize(); x.web_nor_erase(); x.web_boot();
    const r2 = (ms) => { const n = Math.round(ms * x.web_sample_rate() / 1000); for (let q = 0; q < n; q += 128) x.web_render(Math.min(128, n - q)); };
    const B = (m) => { b2 = m; x.web_buttons(m); }, K = (m) => { k2 = m; x.web_keys(m); };
    const hold2 = (b, ms, key) => { B(1 << b); r2(ms); if (key >= 0) { K(1 << key); r2(80); K(0); r2(60); } B(0); r2(80); };
    r2(3000); x.web_pb_factory(1); r2(200);
    for (let q = 0; q < 3; q++) { x.web_enc(EN.K1, -1); r2(30); }
    x.web_enc(ALGO, -1); r2(30);
    hold2(11, 742, 7);                                         // REC mantenido + 5ª blanca: la toma de la línea 1
    B(1 << PB.PLAY); r2(60); B(0); r2(2959);
    B(1 << 9); r2(60); B(0); r2(60);                           // SEQ
    hold2(5, 487, -1);                                         // GLO mantenido: el mapa
    K(1 << 1); r2(187); K(0); r2(40); K(1 << 26); r2(196);
    const both = (x.web_pb_gated(0) >> 8 & 255) === 55 && (x.web_pb_gated(2) >> 8 & 255) === 55;
    K(0); r2(240);
    B(1 << 5); r2(60); B(0); r2(60);                           // cierra el mapa
    B(1 << PB.PLAY); r2(60); B(0); r2(1800);
    check("0.80: una tecla del bajo sobre la misma nota de los acordes de la canción: al detener, nada queda sonando",
      both && (x.web_pb_gated(0) & 255) + (x.web_pb_gated(2) & 255) === 0 && !(x.web_pb_click() & 16),
      `sol 55 en las dos pistas: ${both} · ${x.web_pb_gated(0) & 255} ${x.web_pb_gated(2) & 255}`);
  }
  while (ex.web_pb_mel() !== 2) tap(SEL);
  ex.web_buttons(1 << SEL); render(60); ex.web_buttons(1 << SEL | 1 << 12); render(60); ex.web_buttons(1 << SEL); render(60); ex.web_buttons(0); render(60);
  tap(PB.EDIT); render(100);
  let wc = "", down = 0;
  for (; down < 30 && !/With chords/.test(wc); down++) { turn(PRESETS, -1); wc = cstr(ex.web_pb_toast()); }
  keyDown(WHITE[3]); render(150); const on0 = gated(0);
  turn(PRESETS, 1); render(100); const snd = cstr(ex.web_pb_toast());
  keyUp(WHITE[3]); render(300);
  check("0.80: la nota del bajo con «With chords» se apaga aunque el bajo cambie de sonido (y de pista) antes de soltarla",
    /With chords/.test(wc) && on0 === 1 && gated(0) + gated(2) === 0, `${wc} → ${snd} · ${on0} → ${gated(0)} ${gated(2)}`);
  turn(PRESETS, down - 1); render(60);                       // el sonido del bajo, como estaba
  tap(PB.HOME); for (let i = 0; i < 5 && ex.web_pb_scr() !== 0; i++) tap(PB.HOME);
  toChords(); ex.web_pb_factory(0); render(200);
}

// ---- (0.81) textos y avisos: «chord 2/4» con su número; REC desde la melodía dice que el teclado vuelve a acordes; OCT+
// donde no hay nada que hacer lo dice, y donde hace algo no; el mapa, maneras A–H; GLO «Names», las secciones ----
{
  const PB = { FX: 0, ENV: 2, EDIT: 4, GLO: 5, HOME: 6, ARP: 8, SEQ: 9 }, SEL = 1, NONE = "nothing to do · octave: SEL + OCT+";
  const home = (p) => { tap(PB.HOME); for (let i = 0; i < 6 && ex.web_pb_scr() !== p; i++) tap(PB.HOME); };
  const toast = () => { render(60); return cstr(ex.web_pb_toast()); };
  const toMel = (m) => { for (let i = 0; i < 3 && ex.web_pb_mel() !== m; i++) tap(SEL); };
  home(0); toMel(0); ex.web_pb_factory(0); render(200); while (ex.web_pb_row() !== 0) turn(EN.K1, 1);
  tap(PB.SEQ); turn(EN.K1, -3); render(100);
  const c = ex.web_pb_csel() + 1, n = ex.web_pb_prog_n(ex.web_pb_sprog());
  check("0.81: SEQ dice qué acorde es («chord 2/4»)", seenTexts().includes(`chord ${c}/${n}`), seenTexts().filter((x) => /^chord/.test(x)).join("|"));
  tap(BB.OCTUP); check("0.81: OCT+ en SEQ sin nada elegido: lo dice y no borra", toast() === NONE && ex.web_pb_prog_n(ex.web_pb_sprog()) === n, toast());
  for (const m of [1, 2]) {
    home(0); toMel(m); render(100);
    if (m === 1) tap(11); else recPick(1);
    check(`0.81: REC desde ${m === 1 ? "la melodía" : "el bajo (blanca 1)"}: acordes, y lo dice`, ex.web_pb_mel() === 0 && ex.web_pb_rec() > 0 && toast() === "keyboard: chords · REC on", `${ex.web_pb_mel()} ${ex.web_pb_rec()} ${toast()}`);
    tap(11);
  }
  home(0); toMel(0); render(3000);
  for (const [nm, go] of [["HOME", () => home(0)], ["pivote", () => home(1)], ["FX delay", () => tap(PB.FX)], ["ENV", () => tap(PB.ENV)], ["EDIT", () => tap(PB.EDIT)], ["GLO", () => tap(PB.GLO)], ["ARP patrón", () => tap(PB.ARP)]]) {
    const np = ex.web_pb_npart(); go(); tap(BB.OCTUP);
    check(`0.81: OCT+ en ${nm}: dice que no hay nada que hacer`, toast() === NONE && ex.web_pb_npart() === np, toast());
    tap(SEL); toMel(0);                                          // (otro aviso, para que el siguiente no sea el de antes)
  }
  home(1); toMel(1); toMel(0); const before = toast(); tap(BB.OCTDN);
  check("0.81: OCT− sigue callado", toast() === before, toast());
  home(2); tap(BB.OCTUP); check("0.81: donde OCT+ hace algo, su propio aviso", toast() === "this drum style in every part", toast());
  home(0); while (ex.web_pb_row() !== ex.web_pb_npart()) turn(EN.K1, 1);
  toMel(1); toMel(0); { const np = ex.web_pb_npart(); tap(BB.OCTUP); check("0.81: en «+», OCT+ agrega y no dice que no hay nada", ex.web_pb_npart() === np + 1 && toast() !== NONE, toast()); }
  tap(PB.GLO); gloRow("Names"); render(60);
  check("0.81: GLO Names: habla de las secciones", seenTexts().includes("section names: Verse, or A, B"), seenTexts().slice(-8).join("|"));
  ex.web_buttons(1 << PB.GLO); render(500); ex.web_buttons(0); render(60); tap(PB.ARP); render(100);
  check("0.81: el mapa: maneras A–H", seenTexts().some((x) => x.includes("A–H")), seenTexts().slice(-6).join("|"));
  tap(PB.GLO); home(0); ex.web_pb_factory(0); render(200);
}

// ---- (0.82) la batería en el encabezado: sólo bajo 50 %, de a 5; no parpadea en el borde; con USB, no; en todas las
// pantallas cabe o cede; la mascota no la pisa ----
{
  const PB = { FX: 0, ENV: 2, LFO: 3, EDIT: 4, GLO: 5, HOME: 6, SAVE: 7, ARP: 8, SEQ: 9 };
  const to = (raw, usb = 0, ms = 40000) => { ex.web_pb_bat_set(raw, usb); render(ms); return ex.web_pb_bat(); };
  const shown = () => seenTexts().filter((x) => /^<?\d+%$/.test(x) && !x.startsWith("100"));
  tap(PB.HOME); for (let i = 0; i < 5 && ex.web_pb_scr() !== 0; i++) tap(PB.HOME);
  const est = []; for (let r = 480; r < 680; r++) est.push(ex.web_pb_bat_est(r));
  check("0.82: el estimado sube con el voltaje, de 0 a 100, sin saltos", est.every((v, i) => !i || (v >= est[i - 1] && v - est[i - 1] <= 3)) && est[0] === 0 && est.at(-1) === 100 && ex.web_pb_bat_est(591) === 50);
  check("0.82: batería llena: no se muestra", to(630) === -1 && shown().length === 0, shown().join());
  check("0.82: justo en 50 %: tampoco", to(592) === -1, `${ex.web_pb_bat()}`);
  check("0.82: bajo 50 %: «45%» en el encabezado", to(588) === 45 && shown().includes("45%"), `${ex.web_pb_bat()} ${shown()}`);
  png("82-bateria-45");
  { let ch = 0, l = ex.web_pb_bat(); for (let i = 0; i < 400; i++) { ex.web_pb_bat_set(590 + (i % 2 ? 6 : -5), 0); render(50); if (ex.web_pb_bat() !== l) ch++, l = ex.web_pb_bat(); }
    check("0.82: lectura con ruido en el borde: no parpadea", ch === 0, `${ch} cambios`); }
  check("0.82: baja lento de a 1: no se queda arriba (el filtro de Skiff, hasta 31 puntos)", (() => { for (let r = 588; r > 561; r--) to(r, 0, 1500); return to(561, 0, 20000); })() === 20, `${ex.web_pb_bat()}`);
  png("82-bateria-20");
  const over = [];
  for (const [nm, b] of Object.entries(PB)) for (let k = 0; k < 6; k++) {
    tap(b); render(1600);
    if (!seenTexts().includes("20%")) over.push(`${nm}${k}`);
  }
  check("0.82: a la vista en casi todas las pantallas (cede sólo donde no cabe)", over.length <= 4, over.join(" "));
  tap(PB.HOME); for (let i = 0; i < 5 && ex.web_pb_scr() !== 0; i++) tap(PB.HOME);
  tap(B.PLAY); render(1500); png("82-bateria-tocando");
  check("0.82: sonando: el acorde, la vuelta o la batería, sin encimarse", seenTexts().some((x) => /^[A-G]/.test(x)));
  tap(B.PLAY); render(600);
  tap(PB.SEQ); recPick(2); keyDown(WHITE[0]); render(200);
  check("0.82: grabando en SEQ con un acorde apretado: el acorde y la batería", seenTexts().includes("20%") && seenTexts().includes("REC HOLD"), seenTexts().slice(0, 8).join("|"));
  keyUp(WHITE[0]); render(100); tap(RECB); tap(PB.HOME); ex.web_pb_factory(0); render(300);
  check("0.82: casi vacía: «<5%»", to(505) === 0 && shown().includes("<5%"), `${ex.web_pb_bat()} ${shown()}`);
  png("82-bateria-vacia");
  check("0.82: conectado al computador: no se muestra", to(505, 1, 200) === -1 && shown().length === 0);
  check("0.82: cargada y desconectada: tampoco", to(630, 1) === -1 && to(630, 0) === -1);
}

// ---- (0.83) abierto y sostén: un toque los deja puestos, otro los quita; mantenidos con una blanca, como siempre ----
{
  const PB = { GLO: 5, HOME: 6, SEQ: 9, PLAY: 10 }, SEL = 1, OPEN = BLACK[8], SUS = BLACK[9];
  const lat = () => ex.web_pb_lat(), gated = () => (ex.web_pb_gated(0) & 255) + (ex.web_pb_gated(2) & 255);
  const press = (k, ms = 80) => { keyDown(k); render(ms); keyUp(k); render(120); };
  const toast = () => cstr(ex.web_pb_toast()), J = (x) => JSON.stringify(x);
  const chord = (k) => { keyDown(k); render(200); const v = last(); keyUp(k); render(300); return v; };
  const toMel = (m) => { for (let i = 0; i < 3 && ex.web_pb_mel() !== m; i++) tap(SEL); };
  tap(PB.HOME); for (let i = 0; i < 5 && ex.web_pb_scr() !== 0; i++) tap(PB.HOME);
  toMel(0); ex.web_pb_factory(0); render(200);
  const span = (v) => v.at(-1) - v[1], snd0 = ex.web_pb_snd(0);
  ex.web_pb_snd_set(0, 2, 0); render(200);                     // un Pad: el piano se apaga solo aunque se mantenga
  tap(PB.PLAY); render(300); tap(PB.PLAY); render(1500);
  const base = chord(WHITE[0]);
  check("0.83: de fábrica, nada puesto", lat() === 0 && gated() === 0);
  press(OPEN); check("0.83: un toque en open: puesto, con aviso y etiqueta", lat() === 1 && toast() === "open: on · tap again: off" && seenTexts().includes("OPEN"), `${lat()} ${toast()}`);
  png("83-open");
  const op = chord(WHITE[0]);
  check("0.83: … los acordes salen abiertos", span(op) > span(base), `${J(base)} → ${J(op)}`);
  press(OPEN); check("0.83: otro toque: quitado", lat() === 0 && toast() === "open: off" && !seenTexts().includes("OPEN"));
  keyDown(OPEN); render(60); const mo = chord(WHITE[0]); keyUp(OPEN); render(100);
  check("0.83: open con una blanca (aunque sea corto): sólo ese acorde, como siempre", lat() === 0 && span(mo) > span(base) && gated() === 0, J(mo));
  press(OPEN, 600); check("0.83: open mantenido solo: no queda puesto", lat() === 0);
  press(SUS); check("0.83: un toque en sustain: puesto", lat() === 2 && toast() === "sustain: on · tap again: off" && seenTexts().includes("SUST"), `${lat()} ${toast()}`);
  chord(WHITE[0]); render(800); const s1 = gated();
  chord(WHITE[3]); render(800); const s2 = gated();
  check("0.83: … el acorde sigue al soltar, y el siguiente lo reemplaza", s1 >= 3 && s2 >= 3 && s2 <= s1 + 1, `${s1} ${s2}`);
  press(OPEN); check("0.83: los dos: OPEN·SUST", lat() === 3 && seenTexts().includes("OPEN·SUST")); png("83-los-dos"); press(OPEN);
  press(SUS); render(200); check("0.83: otro toque en sustain: el acorde se apaga", lat() === 0 && gated() === 0, `${gated()}`);
  keyDown(SUS); render(60); chord(WHITE[0]); const m1 = gated(); keyUp(SUS); render(300);
  check("0.83: sustain mantenido con una blanca: como siempre", lat() === 0 && m1 >= 3 && gated() === 0, `${m1} ${gated()}`);
  keyDown(WHITE[0]); render(200); press(SUS); keyUp(WHITE[0]); render(400);
  check("0.83: el toque con el acorde apretado: también queda", lat() === 2 && gated() >= 3, `${lat()} ${gated()}`);
  tap(PB.PLAY); render(200); tap(PB.PLAY); render(2000);
  check("0.83: PLAY y STOP cortan el acorde que quedó; el sostén sigue puesto", lat() === 2 && gated() === 0, `${lat()} ${gated()}`);
  chord(WHITE[0]); press(OPEN); toMel(1); render(300);
  check("0.83: a melodía: el sostén se quita y el acorde se apaga; open queda", lat() === 1 && gated() === 0 && !seenTexts().includes("OPEN"), `${lat()} ${gated()}`);
  toMel(0); const back = chord(WHITE[0]); check("0.83: … y al volver a acordes, siguen abiertos", span(back) > span(base) && seenTexts().includes("OPEN"), J(back));
  press(SUS); chord(WHITE[0]);
  ex.web_buttons(1 << SEL); render(60); ex.web_buttons(1 << SEL | 1 << PB.PLAY); render(60); ex.web_buttons(1 << SEL); render(60); ex.web_buttons(0); render(300);
  check("0.83: pánico: todo callado y el sostén quitado", lat() === 1 && gated() === 0, `${lat()} ${gated()}`);
  ex.web_buttons(1 << SEL); render(60); keyDown(SUS); render(80); keyUp(SUS); render(60); ex.web_buttons(0); render(100);
  check("0.83: SEL + sustain sigue siendo el pedal: no queda puesto", lat() === 1, `${lat()}`);
  tap(PB.SEQ); recPick(1); const n = ex.web_pb_prog_n(ex.web_pb_sprog()); chord(WHITE[4]);
  check("0.83: REC con open puesto: el acorde queda abierto; la etiqueta, corta", ex.web_pb_prog_n(ex.web_pb_sprog()) === n + 1 && (ex.web_pb_pc_ext(ex.web_pb_sprog(), n) & 32) !== 0 && seenTexts().includes("O"), `${ex.web_pb_pc_ext(ex.web_pb_sprog(), n)}`);
  png("83-rec"); tap(RECB);
  tap(PB.GLO); for (let i = 0; i < 5 && ex.web_pb_gpage() !== 2; i++) tap(PB.GLO); render(1600); png("83-teclas");
  check("0.83: GLO keys lo explica", seenTexts().includes("open, sustain: tap again to turn off"));
  press(OPEN); tap(PB.HOME); ex.web_pb_factory(0); ex.web_pb_snd_set(0, snd0 >> 8, snd0 & 255); render(1500);
  check("0.83: al final, nada puesto ni sonando", lat() === 0 && gated() === 0);
}

// ---- (Port 36, v4.62/v4.63) Metales y Metal FM: dos familias al final, con sus macros propias ----
{
  const PB = { EDIT: 4, HOME: 6 };
  const foots = () => [0, 1, 2, 3].map((k) => cstr(ex.web_pb_foot(k))).join(" ");
  tap(PB.HOME); tap(PB.EDIT); render(100);
  for (let i = 0; i < 14 && ex.web_pb_snd(0) >> 8 !== 10; i++) turn(PRESETS, 1);
  for (let i = 0; i < 6 && (ex.web_pb_snd(0) & 255) !== 0; i++) turn(ALGO, -1);
  render(100); ex.web_pb_redraw();
  const f1 = foots();
  check("v4.62: PRESETS llega a Metales · Fairlight: Volumen, Brillo, Subida 1.7st, Grano 62%", ex.web_pb_snd(0) === 0xA00 && f1.startsWith("Volume=") && f1.includes(" Bright=") && f1.endsWith("Scoop=1.7st Grain=62%"), f1);
  png("42-edit-metales");
  keyDown(WHITE[3]); const pk = render(400); keyUp(WHITE[3]); render(500);
  check("v4.62: Metales suena", pk > 0.02, pk.toFixed(3));
  turn(ALGO, 2); render(100);
  check("v4.62: Stab: sin subida ni grano", foots().endsWith("Scoop=no Grain=0%"), foots());
  turn(PRESETS, 1); render(100); ex.web_pb_redraw();
  const f2 = foots();
  check("v4.63: Metal FM · Jazzy: Brillo 50%, Subida 1.5st, Vibrato 19ct", ex.web_pb_snd(0) === 0xB00 && f2.endsWith("Scoop=1.5st Vibrato=19ct") && ex.web_pb_mac(0, 1) === 8, f2);
  png("43-edit-metal-fm");
  turn(EN.K3, 3); render(60);
  const ed = foots();
  ex.web_buttons(SELMASK); render(60); ex.web_enc(ALGO, 1); render(80); ex.web_buttons(0); render(60);
  check("v4.63: K3 sube la subida; SEL + ALGORITHM la devuelve", ed.includes("Scoop=2.1st") && ex.web_pb_mac(0, 1) === 8 && (ex.web_pb_snd(0) & 255) === 0, `${ed} → ${foots()}`);
  keyDown(WHITE[3]); const pk2 = render(400); keyUp(WHITE[3]); render(500);
  check("v4.63: Metal FM suena", pk2 > 0.02, pk2.toFixed(3));
  turn(ALGO, 1); render(60);
  check("v4.63: Seca: sin vibrato", foots().endsWith("Vibrato=no"), foots());
  for (let i = 0; i < 14 && ex.web_pb_snd(0) >> 8 !== 0; i++) turn(PRESETS, 1);
  check("v4.62: … y PRESETS sigue a Piano (vuelve al principio)", ex.web_pb_snd(0) >> 8 === 0, `${ex.web_pb_snd(0).toString(16)}`);
  tap(PB.HOME); render(100);
}

// ---- (Port 35) el sonido (macros, envío, ENV: los parámetros de cada pista) va en el autoguardado; (Port 38) el loop,
// copia de la melodía ----
{
  const PB = { EDIT: 4, HOME: 6 };
  ex.web_pb_set_mel(0); tap(PB.HOME); tap(PB.EDIT); ex.web_enc(0, -1); render(100);   // (0.62) la melodía: SELECT atrás
  const isLoop = cstr(ex.web_pb_tag()) === "MELODY";
  turn(EN.K2, -5); turn(EN.K3, 4); render(100);
  tap(PB.HOME); tap(PB.EDIT); render(100); turn(EN.K2, 3); turn(EN.K4, -2);   // y las macros de acordes (el mismo error)
  ex.web_enc(0, 1); render(80); turn(EN.K3, 4);                                 // (0.63) y las del bajo
  tap(PB.HOME); render(4500);
  // web_pb_tp toma id % P_COUNT (150): 256 por pista pasa por todos
  const T = [0, 1, 3, 4, 2];                               // acordes, melodía, batería, loop; (0.63) bajo
  const lp = []; for (let i = 0; i < 1280; i++) lp.push(ex.web_pb_tp(T[i >> 8], i & 255));
  const nor = new Uint8Array(mem.buffer, ex.web_nor(), ex.web_nor_size()).slice();
  const { instance: i2 } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: wasi, env: wasi });
  const e2 = i2.exports;
  if (e2._initialize) e2._initialize();
  e2.web_nor_erase();
  new Uint8Array(e2.memory.buffer, e2.web_nor(), e2.web_nor_size()).set(nor);
  e2.web_boot();
  const lp2 = []; for (let i = 0; i < 1280; i++) lp2.push(e2.web_pb_tp(T[i >> 8], i & 255));
  const dif = lp.map((v, i) => v !== lp2[i] ? `${T[i >> 8]}/${i & 255}:${v}≠${lp2[i]}` : "").filter(Boolean);
  const { instance: i3 } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: wasi, env: wasi });
  const e3 = i3.exports;
  if (e3._initialize) e3._initialize();
  e3.web_nor_erase(); e3.web_boot();
  const ed = lp.filter((v, i) => v !== e3.web_pb_tp(T[i >> 8], i & 255)).length;
  const ed2 = lp.filter((v, i) => i >= 1024 && v !== e3.web_pb_tp(T[i >> 8], i & 255)).length;   // (0.63) del bajo
  const mirror = Array.from({ length: 150 }, (_, i) => i).every(i => i % 148 === 0 || e2.web_pb_tp(1, i) === e2.web_pb_tp(4, i));   // (Port 41: menos el volumen)
  check("Port 35: el sonido editado de la melodía (y el loop), de los acordes y (0.63) del bajo sigue igual al encender otra vez", isLoop && ed > 0 && ed2 > 0 && dif.length === 0 && mirror, `${ed} editados (${ed2} del bajo); ${dif.join(" ")}`);
}

// ---- (0.77) sólo inglés: en todas las pantallas, páginas, grupos y perillas, ningún texto en español ----
{
  const PB = { FX: 0, ENV: 2, LFO: 3, EDIT: 4, GLO: 5, HOME: 6, SAVE: 7, ARP: 8, SEQ: 9 };
  const ES = /[áéíóúñ¿¡ªº]|\b(compás|compases|sección|acordes?|bajo|melodía|batería|línea|toma|vuelta|gajo|canción|borrar|nueva|sí|una?|el|la|los|las|de|del|en|con|sin|que|para)\b/i;
  const bad = new Set(), seen = () => { ex.web_pb_seen_redraw(); for (let i = 0; ex.web_pb_seen(i); i++) { const t = cstr(ex.web_pb_seen(i)); if (ES.test(t) && t !== "Carlo Alarcón") bad.add(t); } };
  const grps = () => { for (let g = 0; g < 4; g++) { ex.web_enc(0, 1); render(120); seen(); } };
  let n0 = 0;
  for (const [b, n] of [[PB.HOME, 4], [PB.SEQ, 3], [PB.EDIT, 5], [PB.FX, 6], [PB.ENV, 2], [PB.LFO, 3], [PB.ARP, 4], [PB.GLO, 5], [PB.SAVE, 3]]) {
    tap(PB.HOME); if (b !== PB.HOME) tap(b);
    for (let i = 0; i < n; i++) { render(1600); seen(); grps(); for (const k of [EN.K1, EN.K2, EN.K3, EN.K4]) { turn(k, 1); seen(); turn(k, -1); } tap(b); n0++; }
  }
  check("0.77: en todas las pantallas, ningún texto en español", bad.size === 0 && n0 > 30, [...bad].join(" | "));
  tap(PB.HOME); render(100);
}

// ---- (0.49) una canción guardada con el formato de antes (versión 7) se lee: su compás en cada sección, su ARP en las
// 12 maneras, el loop atado con su firma de entonces
{ const r = ex.web_pb_store_v7_test();
  check("0.49: el guardado de la versión 7 se lee (compás, acordes, ARP en las 12 maneras, mezcla)", r === 0, `fallas ${r.toString(2)}`); }

// ---- (Port 29) la página: el pie es de πbot (su versión, su autor) y mantiene los créditos de Skiff, Felucca y X0X ----
{
  const page = wasmPath.replace(/felucca\.wasm$/, "index.html");
  if (fs.existsSync(page)) {
    const h = fs.readFileSync(page, "utf8"), foot = (h.match(/<footer>[\s\S]*<\/footer>/) || [""])[0];
    const ver = fs.readFileSync(new URL("../VERSION", import.meta.url), "utf8").trim();
    check("página: el pie dice πbot, su versión y su autor", foot.includes(`πbot ${ver}`) && foot.includes("Carlo Alarcon"), ver);
    check("página: con los créditos de Skiff, Felucca y X0X, y la GPL", ["Skiff", "illuminus5", "Felucca", "Leo Kuroshita", "X0X", "GPL-3.0"].every((w) => foot.includes(w)));
    check("página: sin enlaces a Install, Editor ni Learn (páginas de Skiff que no están aquí)", !/webapp\/|\.\.\/learn\//.test(h) && !/>(Install|Editor|Learn)</.test(foot));
  } else check("página: build/pibot/index.html", false, "no está");
}

// ---- (0.54) pulido: el modo del teclado a la vista, lo no guardado, la pantalla pivote en palabras, las formas cortas ----
{
  const PB = { GLO: 5, HOME: 6, SEQ: 9 }, scr = () => new Uint16Array(mem.buffer, ex.web_screen(), 240 * 240);
  const MEL = (5 << 11) | (31 << 5) | 13, sw = (v) => ((v & 0xFF) << 8) | (v >> 8), isMel = (v) => v === MEL || sw(v) === MEL;
  tap(PB.HOME); render(100);
  ex.web_pb_set_mel(1); ex.web_pb_redraw();
  const on = [scr()[1 * 240 + 120], scr()[120 * 240 + 1], scr()[238 * 240 + 120]].some(isMel);
  ex.web_pb_set_mel(0); ex.web_pb_redraw();
  check("0.58: teclado en melodía: sin borde alrededor de la pantalla (se sacó)", !on);
  tap(PB.SEQ); tap(RECB);
  ex.web_buttons(SELMASK); render(60); ex.web_buttons(0); render(60);
  check("0.54: soltar SEL con REC prendido: dice que apagó REC", ex.web_pb_mel() === 1 && ex.web_pb_rec() === 0 && cstr(ex.web_pb_toast()) === "keyboard: melody · REC off", cstr(ex.web_pb_toast()));
  png("58-melodia-sin-borde");
  ex.web_buttons(SELMASK); render(60); ex.web_buttons(0); render(60);
  tap(PB.HOME); render(4000);
  check("0.54: todo guardado: sin punto", ex.web_pb_unsaved() === 0);
  turn(EN.K4, 1); render(100);
  check("0.54: un cambio: el punto naranja de «sin guardar»", ex.web_pb_unsaved() === 1);
  png("54b-sin-guardar");
  turn(EN.K4, -1); render(4000);
  check("0.54: quieto unos segundos: se guarda y el punto se va", ex.web_pb_unsaved() === 0);
  tap(PB.GLO); tap(PB.GLO); tap(PB.GLO); render(100);
  check("0.54: GLO teclas dice P3/4 ((0.69) son cuatro páginas)", seenTexts().includes("P3/4"), seenTexts().filter((t) => /^P\d/.test(t)).join("|"));
  tap(PB.HOME); tap(PB.HOME); render(100);                      // HOME P2: pivote
  const piv = seenTexts().filter((t) => / in .+ and .+ in |: the V7 of |: the ii-V of |no bridge chord|common note carries/.test(t));
  check("0.54: pivote: debajo, el puente en palabras", ex.web_pb_scr() === 1 && piv.length > 0, piv.join("|"));
  png("54c-pivote-palabras");
  tap(PB.HOME); tap(PB.HOME); tap(PB.HOME); render(100);
  const big = []; for (let i = 0; ex.web_pb_clipped(i); i++) { const t = cstr(ex.web_pb_clipped(i)); if (t.startsWith("M ")) big.push(t); }
  check("0.54: ningún valor grande se corta con «…» (las formas cortas: shoeg., comp., Secc.…)", big.length === 0, big.join("|"));
}

// ---- (0.56) la grilla del ARP con diferencias: quién usa cada manera (franja del color de su sección), las que nadie
// usa con la letra en gris, y lo de fábrica en gris (lo cambiado en blanco)
{
  const scr = () => new Uint16Array(mem.buffer, ex.web_screen(), 240 * 240);
  const sw = (v) => ((v & 0xFF) << 8) | (v >> 8), rgb = (r, g, b) => ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
  const px = (x, y) => sw(scr()[y * 240 + x]);
  const ROLE = [[0xB4, 0xB2, 0xA9], [0x85, 0xB7, 0xEB], [0x97, 0xC4, 0x59], [0xF0, 0x99, 0x7B], [0xED, 0x93, 0xB1],
                [0x5D, 0xCA, 0xA5], [0x88, 0x87, 0x80]].map((c) => rgb(...c));
  const GRAY = rgb(0x88, 0x87, 0x80), WHITE = 0xFFFF, SELBG = rgb(0x3C, 0x34, 0x89);
  const inks = (x0, x1, y) => { const s = new Set(); for (let yy = y - 11; yy <= y + 2; yy++) for (let x = x0; x < x1; x++) s.add(px(x, yy)); return s; };
  const rowY = (i) => 38 + (i - (i >= 3 ? i - 3 : 0)) * 16;
  ex.web_pb_pc_arp_set(0, 0, 1);                                   // (0.66) un acorde de la primera sección usa A
  tap(ARPB); turn(EN.K1, -12); render(100);
  check("0.56: ARP: la manera A, que usa un acorde, lleva la franja del color de su sección", ROLE.includes(px(6, rowY(0) - 5)), px(6, rowY(0) - 5).toString(16));
  let free = -1;
  for (let i = 0; i < 7 && free < 0; i++) { if (seenTexts().includes("unused")) free = i; else turn(EN.K1, 1); }
  check("0.56: … y hay una manera sin usar entre A y G", free >= 0, `${free}`);
  if (free >= 0) {
    const y = rowY(free), L = inks(11, 22, y);
    png("56a-arp-grilla");
    check("0.56: la manera sin usar: sin franja y la letra en gris", px(6, y - 5) === SELBG && L.has(GRAY) && !L.has(WHITE), [...L].map((v) => v.toString(16)).join(" "));
    const fab = ex.web_pb_way(free, 0) === 0 && ex.web_pb_way(free, 3) === 1;
    const m0 = inks(36, 90, y);
    check("0.56: lo de fábrica se ve en gris (el modo)", fab && m0.has(GRAY) && !m0.has(WHITE), `fábrica ${fab}`);
    turn(EN.K2, 2); render(100);
    const m1 = inks(36, 90, y), st = inks(100, 150, y), gt = inks(196, 228, y);
    check("0.56: cambiar el modo: el modo en blanco; el paso y el largo, de fábrica, siguen en gris", m1.has(WHITE) && st.has(GRAY) && !st.has(WHITE) && gt.has(GRAY) && !gt.has(WHITE));
    png("56b-arp-cambiada");
    turn(EN.K2, -2); render(100);
    check("0.56: volver a bloque: el modo en gris otra vez", !inks(36, 90, y).has(WHITE));
  }
  tap(HOMEB);
}

// ---- (0.57) SELECT: sin nombres de grupo; una barra por grupo a todo el ancho, encima del pie
{
  const scr = () => new Uint16Array(mem.buffer, ex.web_screen(), 240 * 240);
  const sw = (v) => ((v & 0xFF) << 8) | (v >> 8), px = (x, y) => sw(scr()[y * 240 + x]);
  const EDITB = 4, BG = ((0x10 >> 3) << 11) | ((0x10 >> 2) << 5) | (0x12 >> 3);
  ex.web_pb_set_mel(0); tap(HOMEB); tap(0); for (let i = 0; i < 6 && ex.web_pb_lfo(8) !== 4; i++) tap(0);   // (0.68) FX filtro: dos grupos
  render(100);
  turn(0, -3); turn(0, 1); render(60);                            // SELECT girado: el grupo 2 (envíos)
  check("0.57: al girar SELECT no aparecen nombres de grupo", !seenTexts().includes("SELECT") && !seenTexts().includes("sends"), seenTexts().slice(-12).join("|"));
  check("0.57: las barras de SELECT van de borde a borde (x 4 y 234)", px(4, 205) !== BG && px(234, 205) !== BG && px(60, 205) !== BG, `${px(4, 205).toString(16)} ${px(234, 205).toString(16)}`);
  png("57-select-barras");
  turn(0, -1); render(3000); tap(HOMEB);
}

// ---- (0.65) el bajo «nota»: la nota grave sostenida en cada acorde sin línea, sin depender de la manera; ARP detalle
// sin «Bajo»; SEQ dice «nota»
{
  ex.web_pb_set_mel(0); tap(HOMEB); render(100);
  tap(10); let good = 0, bad = 0;                                    // PLAY: la canción con sus maneras de fábrica
  for (let i = 0; i < 300; i++) { render(10); const f = ex.web_pb_fnote(), cur = f >> 8 & 255, bs = f >>> 24; if (ex.web_pb_way(ex.web_pb_aw(), 0) !== 1 && cur) { if (bs === cur) good++; else bad++; } }
  tap(10); render(300);
  check("0.65: con PLAY, cada acorde sin línea lleva su nota grave sostenida", good > 50 && bad <= 3, `${good} bien, ${bad} mal`);
  check("0.65: al parar, el bajo se calla", (ex.web_pb_fnote() >>> 24) === 0);
  tap(ARPB); for (let i = 0; i < 3 && ex.web_pb_arp(5) !== 1; i++) tap(ARPB);
  turn(EN.K1, -12); render(100);
  const tx = seenTexts();
  check("0.65: ARP detalle (bloque): Acento y Swing, sin «Bajo»", ex.web_pb_arp(5) === 1 && tx.includes("Accent") && tx.includes("Swing") && !tx.includes("Bass"), tx.slice(-10).join("|"));
  png("65-arp-detalle-sin-bajo");
  tap(HOMEB);
}

// ---- (0.67, 0.72) ARP P4 «línea»: como el rollo de la melodía. K1 la nota, K2 altura, K3 posición, K4 duración;
// SELECT: K2 fuerza, K3 borrar, K4 nueva (OCT+). ARP P3: K3 «Oír» (en loop, sin PLAY) y K4 sus compases
{
  const REC = 11, code = (d, a) => 2 + (d + 24) * 3 + (a + 1), fig = (k) => ex.web_pb_fig(7, k);
  const selTap = (b) => { ex.web_buttons(1 << BB.SEL); render(60); ex.web_buttons(1 << BB.SEL | 1 << b); render(60); ex.web_buttons(1 << BB.SEL); render(60); ex.web_buttons(0); render(60); };
  const selTurn = (k, d) => { ex.web_buttons(1 << BB.SEL); render(60); turn(k, d); ex.web_buttons(0); render(60); };
  const foot = (k) => cstr(ex.web_pb_foot(k));
  ex.web_pb_set_mel(0); tap(HOMEB); tap(ARPB);
  for (let i = 0; i < 4 && ex.web_pb_arp(5) !== 2; i++) tap(ARPB);
  turn(EN.K1, 8);                                                 // la línea 8 (vacía)
  check("0.67: la línea 8 está vacía", fig(32) === 0 && (ex.web_pb_bt() >> 8 & 15) === 7, `${fig(32)}`);
  tap(ARPB); render(100);
  let tx = seenTexts();
  check("0.72: ARP otra vez: P4 «línea» (P4/4), K1 Nota · K2 Altura · K3 Posic. · K4 Durac.", ex.web_pb_arp(5) === 3 && tx.includes("line") && tx.includes("P4/4") && foot(0) === "Note=—" && foot(1) === "Pitch=—" && foot(2) === "Pos.=—" && foot(3) === "Dur.=—", [0, 1, 2, 3].map(foot).join(" | "));
  turn(0, 1); render(60);
  check("0.72: SELECT: K2 Fuerza · K3 Borrar · K4 Nueva", foot(1) === "Velocity=—" && foot(2) === "Delete=no" && foot(3) === "New=no", [0, 1, 2, 3].map(foot).join(" | "));
  turn(EN.K4, 1); render(60);
  check("0.72: K4 «Nueva» sí: dice qué hace OCT+", seenTexts().includes("OCT+ adds a note after the chosen one"));
  tap(BB.OCTUP); render(60);
  const per = fig(32);
  check("0.72: OCT+: una nota, la fundamental (C2), una corchea, al comienzo; la línea, un compás", fig(0) === code(0, 0) && fig(1) === 1 && fig(2) === 0 && (per === 16 || per === 12) && cstr(ex.web_pb_toast()) === "new note", `${fig(0)} ${fig(1)} ${fig(2)} len ${per}`);
  turn(EN.K4, 1); tap(BB.OCTUP); render(60);
  check("0.72: otra: después de la elegida (en la 3ª semicorchea), y queda elegida", fig(2) === code(0, 0) && fig(3) === 1 && foot(0) === "Note=2/2", `${fig(2)} ${foot(0)}`);
  turn(0, -1); render(60);
  turn(EN.K2, 2); render(100);
  check("0.72: K2 +2: E2 (dos grados arriba)", fig(2) === code(2, 0) && foot(1) === "Pitch=E2", `${fig(2)} ${foot(1)}`);
  turn(EN.K4, 2); render(60);
  check("0.72: K4 +2: dura 1/4 (cuatro semicorcheas)", fig(3) === 1 && fig(4) === 1 && fig(5) === 1 && fig(6) === 0 && foot(3) === "Dur.=1/4", `${[2, 3, 4, 5, 6].map(fig)} ${foot(3)}`);
  turn(EN.K3, 3); render(60);
  check("0.72: K3 +3: empieza tres semicorcheas después (1.2.2)", fig(2) === 0 && fig(5) === code(2, 0) && fig(8) === 1 && fig(9) === 0 && foot(2) === "Pos.=1.2.2", `${[2, 5, 8, 9].map(fig)} ${foot(2)}`);
  turn(EN.K3, -9); render(60);
  check("0.72: K3 atrás: se detiene donde termina la anterior", fig(2) === code(2, 0) && fig(5) === 1 && fig(6) === 0, `${[2, 5, 6].map(fig)}`);
  selTurn(EN.K2, -1); render(100);
  check("0.72: SEL + K2 −1: la alteración, Eb2", fig(2) === code(2, -1) && foot(1) === "Pitch=Eb2", `${fig(2)} ${foot(1)}`);
  png("72-linea-rollo");
  selTap(REC); render(100);
  check("0.72: SEL + REC deshace la alteración", fig(2) === code(2, 0), `${fig(2)}`);
  turn(0, 1); turn(EN.K2, 2); render(60);
  check("0.72: SELECT K2 +2: la fuerza sube dos niveles (102 → 119)", ex.web_pb_fig(7, 64 + 2) === 119 && foot(1) === "Velocity=119", `${ex.web_pb_fig(7, 66)} ${foot(1)}`);
  check("0.72: … y se guarda (4 bits)", ex.web_pb_figpk_rt(7, 2) === 119 && ex.web_pb_figpk_rt(7, 0) === 102, `${ex.web_pb_figpk_rt(7, 2)} ${ex.web_pb_figpk_rt(7, 0)}`);
  turn(EN.K1, -1); turn(EN.K3, 1); render(60);
  check("0.72: K1 la nota 1, K3 «Borrar» sí: dice qué hace OCT+", seenTexts().includes("OCT+ deletes note 1"), seenTexts().filter((x) => /OCT/.test(x)).join("|"));
  png("72b-linea-borrar");
  tap(BB.OCTUP); render(60);
  check("0.72: OCT+ la borra; queda la otra, elegida", fig(0) === 0 && fig(1) === 0 && fig(2) === code(2, 0) && foot(0) === "Note=1/1" && cstr(ex.web_pb_toast()) === "note deleted", `${[0, 1, 2].map(fig)} ${foot(0)}`);
  turn(0, -1);
  keyDown(WHITE[0]); let heard = 0; for (let i = 0; i < 60; i++) { render(10); if (ex.web_pb_fnote() & 255) heard++; } keyUp(WHITE[0]); render(200);
  check("0.67: en P4 la blanca toca la línea que se edita", heard > 0 && ex.web_pb_al() === 8, `${heard} al ${ex.web_pb_al()}`);
  // P3: «Oír» y los compases
  tap(ARPB); check("0.67: ARP otra vez: vuelve a patrón (cuatro páginas)", ex.web_pb_arp(5) === 0);
  tap(ARPB); tap(ARPB); render(100);
  check("0.72: ARP P3: K3 «Oír» no · K4 «Comp.» 1", foot(2) === "Hear=no" && foot(3) === "Bars=1", [0, 1, 2, 3].map(foot).join(" | "));
  keyDown(WHITE[3]); render(100); keyUp(WHITE[3]); render(300);           // la última blanca: el IV
  turn(EN.K3, 1); render(200);
  let on = 0, notes = new Set();
  for (let i = 0; i < 120; i++) { render(10); const f = ex.web_pb_fnote() & 255; if (f) { on++; notes.add(f); } }
  check("0.72: «Oír» sí: la línea suena sola, sin PLAY ni teclas, y lo dice el encabezado", (ex.web_pb_hear() & 1) === 1 && on > 0 && !(ex.web_pb_click() & 16) && seenTexts().includes("hearing"), `${ex.web_pb_hear().toString(16)} ${on} ${[...notes]}`);
  png("72c-lineas-oir");
  const ivRoot = [...notes][0];
  keyDown(WHITE[0]); render(150); keyUp(WHITE[0]); render(400);
  const n2 = new Set(); for (let i = 0; i < 120; i++) { render(10); const f = ex.web_pb_fnote() & 255; if (f) n2.add(f); }
  check("0.72: … la blanca cambia el acorde (I en vez de IV) y la línea lo sigue, sin parar", (ex.web_pb_hear() & 1) === 1 && n2.size > 0 && ![...n2].includes(ivRoot), `${ivRoot} → ${[...n2]}`);
  turn(EN.K4, 1); render(60);
  check("0.72: K4 «Compases» 2: el segundo compás repite el primero", fig(33) === 2 && fig(32) === 2 * per && fig(per + 2) === fig(2) && fig(per + 2) === code(2, 0), `${fig(33)} ${fig(32)} ${fig(per + 2)}`);
  turn(EN.K4, -1); render(60);
  check("0.72: … y de vuelta a 1", fig(33) === 1 && fig(32) === per, `${fig(33)} ${fig(32)}`);
  turn(EN.K3, -1); render(300);
  let after = 0; for (let i = 0; i < 60; i++) { render(10); if (ex.web_pb_fnote() & 255) after++; }
  check("0.72: «Oír» no: calla", (ex.web_pb_hear() & 1) === 0 && after === 0, `${ex.web_pb_hear().toString(16)} ${after}`);
  turn(EN.K3, 1); render(100); tap(HOMEB); render(200);
  check("0.72: al salir de ARP, «Oír» se apaga", (ex.web_pb_hear() & 0x101) === 0, ex.web_pb_hear().toString(16));
  turn(EN.K1, -8);
}
// ---- (0.72) una canción de la versión 12: sus líneas en corcheas pasan a semicorcheas (cada corchea, dos)
{
  const r = ex.web_pb_v12_fig();
  check("0.72: versión 12: una línea de 4 corcheas (nota, sigue, silencio, nota) → 8 semicorcheas", r === (8 | 1 << 8 | 0 << 16 | 1 << 24), r.toString(16));
}

// ---- (0.66) una canción de la versión 10: la manera de la sección pasa a sus acordes (si no es la de fábrica)
{
  const n0 = ex.web_pb_prog_n(0), n1 = ex.web_pb_prog_n(1), r = ex.web_pb_v10_way();
  let ok0 = n0 > 0; for (let i = 0; i < Math.min(n0, 8); i++) ok0 = ok0 && ((r >>> (4 * i)) & 15) === 2;
  let ok1 = true; for (let i = 0; i < n1; i++) ok1 = ok1 && ex.web_pb_pc_arp(1, i) === 0;
  check("0.66: versión 10: la sección en B (cambiada) pasa B a sus acordes", ok0 && ex.web_pb_prog_arp(0) === 0, r.toString(16));
  check("0.66: … y la sección en A (de fábrica) deja sus acordes en «—» (suena igual)", ok1, `${n1}`);
  for (let p = 0; p < 2; p++) for (let i = 0; i < ex.web_pb_prog_n(p); i++) ex.web_pb_pc_arp_set(p, i, 0);
}

// ---- (0.70) una canción de la versión 11: «todos» en la LFO pasa a acordes + melodía + batería (sin el bajo: suena igual)
{
  const r = ex.web_pb_v11_lfo();
  check("0.70: versión 11: LFO 1 «todos» → 7, LFO 2 «melodía» → 2", r === (7 | 2 << 8), r.toString(16));
}

if (process.env.PB_CUTS) { const c = []; for (let i = 0; ex.web_pb_clipped(i); i++) c.push(cstr(ex.web_pb_clipped(i))); console.log("CORTES\n" + c.join("\n")); }
console.log(fails ? `pibot: ${fails} FALLAN` : "pibot: todo ok");
process.exit(fails ? 1 : 0);
