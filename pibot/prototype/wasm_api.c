/* Capa delgada que expone el núcleo a JavaScript (WASM, sin libc).
 * En el firmware esta capa se reemplaza por la de la plataforma (teclas, pantalla, MIDI). */
#include "../core/pivot_core.h"

#define EXPORT __attribute__((visibility("default")))

void *memcpy(void *d, const void *s, unsigned long n) {
    unsigned char *a = d; const unsigned char *b = s;
    while (n--) *a++ = *b++;
    return d;
}
void *memset(void *d, int v, unsigned long n) {
    unsigned char *a = d;
    while (n--) *a++ = (unsigned char)v;
    return d;
}

static pv_song song;
static pv_player pl;
static pv_voice_state pvs;
static uint8_t prev_notes[PV_MAX_NOTES + 1];
static char sb[8][48];
static int sbi = 0;
static char *nb(void) { sbi = (sbi + 1) % 8; sb[sbi][0] = 0; return sb[sbi]; }
static pv_key K(int t, int m) { pv_key k; k.tonic = (uint8_t)(((t % 12) + 12) % 12); k.mode = (uint8_t)(((m % PV_NMODES) + PV_NMODES) % PV_NMODES); return k; }
static int okp(int p) { return p >= 0 && p < song.nprog; }
static int okt(int i) { return i >= 0 && i < song.npart; }

/* ---- canción ---- */
EXPORT int  w_factory_count(void) { return pv_factory_count(); }
EXPORT void w_factory_load(int i) { pv_player_stop(&pl); pv_factory_load(i, &song); }
EXPORT const char *w_song_name(void) { return song.name; }
EXPORT int  w_bpm(void) { return song.bpm; }
EXPORT void w_set_bpm(int b) { if (b < 30) b = 30; if (b > 240) b = 240; song.bpm = (uint8_t)b; }
EXPORT int  w_end_stop(void) { return song.end_stop; }
EXPORT void w_set_end_stop(int v) { song.end_stop = (uint8_t)(v ? 1 : 0); }
EXPORT void w_transpose_all(int d) { pv_song_transpose(&song, d); }
EXPORT int  w_nprog(void) { return song.nprog; }
EXPORT int  w_npart(void) { return song.npart; }
EXPORT const char *w_role_name(int r) { return pv_role_label(song.naming, (uint8_t)r); }
EXPORT int  w_naming(void) { return song.naming; }
/* métrica de la canción */
EXPORT int  w_meter(void) { return song.meter; }
EXPORT void w_set_meter(int m) { song.meter = (uint8_t)(m < 0 ? 0 : m >= PV_NMETER ? PV_NMETER - 1 : m); }
EXPORT int  w_meter_count(void) { return PV_NMETER; }
EXPORT const char *w_meter_name(int m) { return pv_meter_name(m); }
EXPORT int  w_bar(void) { return pv_meter_bar(song.meter); }
EXPORT void w_set_naming(int v) { pv_song_set_naming(&song, (uint8_t)v); }
EXPORT const char *w_key_name(int t, int m) { char *b = nb(); pv_key_name(K(t, m), b); return b; }

/* ---- banco de progresiones ---- */
EXPORT const char *w_prog_name(int p) { return okp(p) ? song.prog[p].name : ""; }
EXPORT int  w_prog_role(int p) { return okp(p) ? song.prog[p].role : 0; }
EXPORT void w_prog_set_role(int p, int r) { if (okp(p)) pv_prog_set_role(&song, p, (uint8_t)(((r % PV_NROLES) + PV_NROLES) % PV_NROLES)); }
EXPORT int  w_prog_base(int p) { return okp(p) ? song.prog[p].base : 16; }
EXPORT void w_prog_step_base(int p, int d) {
    if (!okp(p)) return;
    int i = 0; while (i < PV_NBASE - 1 && PV_BASES[i] < song.prog[p].base) i++;
    i += d; if (i < 0) i = 0; if (i >= PV_NBASE) i = PV_NBASE - 1;
    song.prog[p].base = PV_BASES[i];
}
EXPORT int  w_prog_n(int p) { return okp(p) ? song.prog[p].n : 0; }
EXPORT int  w_prog_len(int p) { return okp(p) ? pv_prog_steps(song.meter, &song.prog[p]) : 0; }   /* semicorcheas reales, en la métrica */
EXPORT int  w_prog_ktonic(int p) { return pv_prog_context_key(&song, p).tonic; }
EXPORT int  w_prog_kmode(int p) { return pv_prog_context_key(&song, p).mode; }
EXPORT int  w_prog_uses(int p) { int n = 0; for (int i = 0; i < song.npart; i++) if (song.part[i].prog == p) n++; return n; }

static pv_chord *PC(int p, int i) { return &song.prog[p].ch[i]; }
EXPORT const char *w_pc_name(int p, int i, int t, int m) { char *b = nb(); pv_chord_name(K(t, m), PC(p, i), b); return b; }
EXPORT const char *w_pc_roman(int p, int i, int t, int m) { char *b = nb(); pv_roman(K(t, m), PC(p, i), b); return b; }
EXPORT int  w_pc_fn(int p, int i, int t, int m) { return pv_function(K(t, m), PC(p, i)); }
EXPORT int  w_pc_mul(int p, int i) { return PC(p, i)->mul; }
EXPORT int  w_pc_len(int p, int i) { return okp(p) ? pv_chord_steps(song.meter, &song.prog[p], i) : 4; }
EXPORT void w_pc_step_mul(int p, int i, int d) {
    if (!okp(p) || i < 0 || i >= song.prog[p].n) return;
    int k = 0; while (k < PV_NMUL - 1 && PV_MULS[k] < PC(p, i)->mul) k++;
    k += d; if (k < 0) k = 0; if (k >= PV_NMUL) k = PV_NMUL - 1;
    PC(p, i)->mul = PV_MULS[k];
}
EXPORT const char *w_type_name(int t) { return pv_type_name(t); }
EXPORT int  w_ntypes(void) { return PV_NTYPES; }
EXPORT int  w_pc_type(int p, int i) { return pv_chord_type(PC(p, i)); }
EXPORT void w_pc_step_type(int p, int i, int d) {
    if (!okp(p) || i < 0 || i >= song.prog[p].n) return;
    int t = pv_chord_type(PC(p, i)); if (t < 0) t = 0; else t = (t + d + PV_NTYPES) % PV_NTYPES;
    pv_chord_set_type(PC(p, i), t);
}
EXPORT int  w_pc_inv(int p, int i) { return PC(p, i)->inv; }
EXPORT int  w_pc_ntones(int p, int i) { return pv_chord_ntones(PC(p, i)); }
EXPORT void w_pc_step_inv(int p, int i, int d) {
    if (!okp(p) || i < 0 || i >= song.prog[p].n) return;
    int n = pv_chord_ntones(PC(p, i)), v = (PC(p, i)->inv + d + n) % n;
    PC(p, i)->inv = (int8_t)v;
}
EXPORT void w_pc_delete(int p, int i) {
    if (!okp(p) || i < 0 || i >= song.prog[p].n) return;
    for (int j = i; j < song.prog[p].n - 1; j++) song.prog[p].ch[j] = song.prog[p].ch[j + 1];
    song.prog[p].n--;
}
EXPORT int  w_pc_move(int p, int i, int d) {
    if (!okp(p) || i < 0 || i >= song.prog[p].n) return i;
    int j = i + (d > 0 ? 1 : -1);
    if (j < 0 || j >= song.prog[p].n) return i;
    pv_chord t = song.prog[p].ch[i]; song.prog[p].ch[i] = song.prog[p].ch[j]; song.prog[p].ch[j] = t;
    return j;
}
EXPORT int  w_pc_deg(int p, int i) { return PC(p, i)->deg; }
EXPORT void w_pc_step_deg(int p, int i, int d) {
    if (!okp(p) || i < 0 || i >= song.prog[p].n) return;
    pv_chord *c = PC(p, i); c->deg = (uint8_t)(((c->deg + d) % 7 + 7) % 7); c->alt = 0;
    if (c->inv >= pv_chord_ntones(c)) c->inv = 0;
}
EXPORT int  w_prog_add(int role) { return pv_prog_add(&song, (uint8_t)role); }
EXPORT int  w_prog_variant(int p) { return pv_prog_variant(&song, p); }
EXPORT int  w_prog_delete(int p) { return pv_prog_delete(&song, p); }
EXPORT int  w_rec_append(int p, int white, int mods, int inv) {
    if (!okp(p) || song.prog[p].n >= PV_MAX_CHORDS) return -1;
    pv_palette_chord((uint8_t)white, (uint16_t)mods, (int8_t)inv, PV_MAJOR, PC(p, song.prog[p].n));
    return song.prog[p].n++;
}

/* un modificador que llega después de la blanca reescribe el acorde recién grabado (conserva su duración) */
EXPORT void w_rec_replace(int p, int i, int white, int mods, int inv) {
    if (!okp(p) || i < 0 || i >= song.prog[p].n) return;
    uint8_t mul = PC(p, i)->mul;
    pv_palette_chord((uint8_t)white, (uint16_t)mods, (int8_t)inv, PV_MAJOR, PC(p, i));
    PC(p, i)->mul = mul;
}

/* ---- estructura ---- */
EXPORT int  w_part_prog(int i) { return okt(i) ? song.part[i].prog : 0; }
EXPORT void w_part_set_prog(int i, int p) { if (okt(i) && okp(p)) song.part[i].prog = (uint8_t)p; }
EXPORT int  w_part_tonic(int i) { return okt(i) ? song.part[i].key.tonic : 0; }
EXPORT int  w_part_mode(int i) { return okt(i) ? song.part[i].key.mode : 0; }
EXPORT void w_part_set_key(int i, int t, int m) { if (okt(i)) song.part[i].key = K(t, m); }
EXPORT int  w_part_loops(int i) { return okt(i) ? song.part[i].loops : 0; }
EXPORT void w_part_set_loops(int i, int l) { if (l < 0) l = 0; if (l > 32) l = 32; if (okt(i)) song.part[i].loops = (uint8_t)l; }
static void setflag(int i, uint8_t f, int v) { if (okt(i)) { if (v) song.part[i].flags |= f; else song.part[i].flags &= (uint8_t)~f; } }
EXPORT int  w_part_locked(int i) { return okt(i) ? song.part[i].flags & PV_PF_LOCK : 0; }
EXPORT void w_part_set_locked(int i, int v) { setflag(i, PV_PF_LOCK, v); }
EXPORT int  w_part_v7(int i) { return okt(i) ? !(song.part[i].flags & PV_PF_NOV7) : 1; }
EXPORT void w_part_set_v7(int i, int v) { setflag(i, PV_PF_NOV7, !v); }
EXPORT int  w_part_place(int i) { return okt(i) ? (song.part[i].flags & PV_PF_PLACE) >> PV_PF_PLACE_SH : 0; }
EXPORT void w_part_set_place(int i, int v) { if (okt(i)) { v = v < 0 ? 0 : v >= PV_NPL ? PV_NPL - 1 : v; song.part[i].flags = (uint8_t)((song.part[i].flags & ~PV_PF_PLACE) | (v << PV_PF_PLACE_SH)); } }
/* batería de la parte */
EXPORT int  w_part_drum(int i) { return okt(i) ? song.part[i].drum & PV_DRUM_STYLE : 0; }
EXPORT void w_part_set_drum(int i, int v) { if (okt(i)) { v = v < 0 ? 0 : v > pv_drum_count() ? pv_drum_count() : v; song.part[i].drum = (uint8_t)((song.part[i].drum & ~PV_DRUM_STYLE) | v); } }
EXPORT int  w_part_dseed(int i) { return okt(i) ? song.part[i].dseed : 0; }
EXPORT void w_part_set_dseed(int i, int v) { if (okt(i)) song.part[i].dseed = (uint8_t)(((v % PV_DRUM_NVAR) + PV_DRUM_NVAR) % PV_DRUM_NVAR); }
EXPORT int  w_part_dfill(int i) { return okt(i) ? !(song.part[i].drum & PV_DRUM_NOFILL) : 0; }
EXPORT void w_part_set_dfill(int i, int on) { if (okt(i)) { if (on) song.part[i].drum &= ~PV_DRUM_NOFILL; else song.part[i].drum |= PV_DRUM_NOFILL; } }
EXPORT int  w_drum_count(void) { return pv_drum_count(); }
EXPORT const char *w_drum_name(int s) { return pv_drum_name(s); }
EXPORT int  w_drum_kit(int s) { return pv_drum_kit(s); }
EXPORT int  w_drum_swing(int s) { return pv_drum_swing_m(s, song.meter); }
EXPORT int  w_drum_avail(int s, int m) { return pv_drum_avail(s, m); }
EXPORT int  w_drum_swing_m(int s, int m) { return pv_drum_swing_m(s, m); }
static const char *dpat_s;
EXPORT int  w_drum_pat(int s, int m, int v, int voice) { return pv_drum_pattern(s, m, v, voice, &dpat_s); }
EXPORT const char *w_drum_pat_s(void) { return dpat_s ? dpat_s : ""; }
static uint8_t dvel[PV_NDV];
EXPORT int  w_p_drum(void) { return pv_player_drum(&pl, dvel); }     /* llamar después de w_tick */
EXPORT int  w_p_drum_style(void) {
    if (!pl.playing) return 0;
    if (pl.solo >= 0) { for (int i = 0; i < song.npart; i++) if (song.part[i].prog == pl.solo) return song.part[i].drum & PV_DRUM_STYLE; return 0; }
    return song.part[pl.part].drum & PV_DRUM_STYLE;
}
EXPORT uint8_t *w_drum_vel(void) { return dvel; }
EXPORT int  w_p_lpos(void) { return pl.lpos; }
EXPORT int  w_drum_preview(int s, int seed, int lpos, int llen, int fill) { return pv_drum_hits_m(s, seed, 0, song.meter, lpos, llen, fill, lpos == 0, dvel); }
EXPORT int  w_drum_preview_e(int s, int seed, int e, int lpos, int llen, int fill) { return pv_drum_hits_m(s, seed, e, song.meter, lpos, llen, fill, lpos == 0, dvel); }
EXPORT int  w_drum_preview_m(int s, int seed, int e, int m, int lpos, int llen, int fill, int start) { return pv_drum_hits_m(s, seed, e, m, lpos, llen, fill, start, dvel); }
EXPORT int  w_part_denergy(int i) { return okt(i) ? (song.part[i].drum & PV_DRUM_ENERGY) >> PV_DRUM_ESHIFT : 0; }
EXPORT void w_part_set_denergy(int i, int e) { if (okt(i)) { e = e < 0 ? 0 : e > 2 ? 2 : e; song.part[i].drum = (uint8_t)((song.part[i].drum & ~PV_DRUM_ENERGY) | (e << PV_DRUM_ESHIFT)); } }
EXPORT int  w_part_style(int i) { return okt(i) ? (song.part[i].flags & PV_PF_STYLE) >> PV_PF_STYLE_SH : 0; }
EXPORT void w_part_set_style(int i, int v) { if (okt(i)) { v = v < 0 ? 0 : v >= PV_NMS ? PV_NMS - 1 : v; song.part[i].flags = (uint8_t)((song.part[i].flags & ~PV_PF_STYLE) | (v << PV_PF_STYLE_SH)); } }
/* deja el estilo en personal copiando sus parámetros efectivos, para seguir ajustando a mano */
EXPORT void w_part_personalize(int i) {
    if (!okt(i) || !(song.part[i].flags & PV_PF_STYLE)) return;
    pv_modspec M = pv_mod_spec(&song, i); pv_part *P = &song.part[i];
    P->trans = M.trans; P->pivot_pick = -1;
    P->flags = (uint8_t)((P->flags & ~(PV_PF_STYLE | PV_PF_PLACE | PV_PF_NOV7)) | (M.place << PV_PF_PLACE_SH) | (M.v7 ? 0 : PV_PF_NOV7));
}
EXPORT int  w_mod_trans(int i) { return okt(i) ? pv_mod_spec(&song, i).trans : 0; }
EXPORT int  w_mod_v7(int i) { return okt(i) ? pv_mod_spec(&song, i).v7 : 1; }
EXPORT int  w_mod_place(int i) { return okt(i) ? pv_mod_spec(&song, i).place : 0; }
EXPORT int  w_mod_pedal(int i) { return okt(i) ? pv_mod_pedal(&song, i) : -1; }
EXPORT int  w_mod_before(int i, int m) { return okt(i) ? pv_mod_before(&song, i, m) : m; }
EXPORT int  w_part_trans(int i) { return okt(i) ? song.part[i].trans : 0; }
EXPORT void w_part_set_trans(int i, int t) { if (okt(i)) song.part[i].trans = (uint8_t)(t < 0 ? 0 : t >= PV_NTR ? PV_NTR - 1 : t); }
EXPORT int  w_part_pick(int i) { return okt(i) ? song.part[i].pivot_pick : -1; }
EXPORT void w_part_set_pick(int i, int p) { if (okt(i)) song.part[i].pivot_pick = (int8_t)p; }
EXPORT int  w_part_add(int p, int t, int m, int at) { return pv_part_add(&song, p, K(t, m), at); }
EXPORT int  w_part_add_role(int r, int t, int m, int at) { return pv_part_add_role(&song, (uint8_t)r, K(t, m), at); }
EXPORT void w_part_delete(int i) { pv_part_delete(&song, i); }
EXPORT int  w_part_move(int i, int d) { return pv_part_move(&song, i, d); }

/* ---- paleta y preview (tonalidad explícita) ---- */
static pv_chord pchord; static pv_key pkey;
EXPORT int w_preview(int t, int m, int white, int mods, int inv) {
    pkey = K(t, m);
    pv_palette_chord((uint8_t)white, (uint16_t)mods, (int8_t)inv, (uint8_t)m, &pchord);
    return pv_voice(pkey, &pchord, &pvs, prev_notes);
}
EXPORT uint8_t *w_preview_notes(void) { return prev_notes; }
EXPORT const char *w_preview_name(void) { char *b = nb(); pv_chord_name(pkey, &pchord, b); return b; }
EXPORT const char *w_preview_roman(void) { char *b = nb(); pv_roman(pkey, &pchord, b); return b; }
EXPORT int w_preview_fn(void) { return pv_function(pkey, &pchord); }
EXPORT const char *w_palette_roman(int t, int m, int white) { pv_chord c; pv_palette_chord((uint8_t)white, 0, 0, (uint8_t)m, &c); char *b = nb(); pv_roman(K(t, m), &c, b); return b; }
EXPORT const char *w_palette_name(int t, int m, int white) { pv_chord c; pv_palette_chord((uint8_t)white, 0, 0, (uint8_t)m, &c); char *b = nb(); pv_chord_name(K(t, m), &c, b); return b; }
EXPORT int w_snap(int t, int m, int note) { return pv_snap(K(t, m), (uint8_t)note); }

/* ---- destinos y pivotes ---- */
static pv_key dests[6];
EXPORT int w_dest_count(int t, int m) { return pv_destinations(K(t, m), dests); }
EXPORT const char *w_dest_name(int t, int m, int k) { pv_destinations(K(t, m), dests); char *b = nb(); pv_key_name(dests[k], b); return b; }
EXPORT int w_dest_tonic(int t, int m, int k) { pv_destinations(K(t, m), dests); return dests[k].tonic; }
EXPORT int w_dest_mode(int t, int m, int k) { pv_destinations(K(t, m), dests); return dests[k].mode; }

static pv_pivot pivs[49]; static pv_key pa, pb2;
EXPORT int w_pivots(int i) {
    if (!okt(i)) return 0;
    int next = i + 1 < song.npart ? i + 1 : 0;
    pa = song.part[i].key; pb2 = song.part[next].key;
    return pv_find_pivots(pa, pb2, pivs);
}
EXPORT const char *w_pivot_name(int i) { pv_chord c = {pivs[i].deg_a, 0, PV_Q_AUTO, 0, 0, 4}; char *b = nb(); pv_chord_name(pa, &c, b); return b; }
EXPORT const char *w_pivot_roman_a(int i) { pv_chord c = {pivs[i].deg_a, 0, PV_Q_AUTO, 0, 0, 4}; char *b = nb(); pv_roman(pa, &c, b); return b; }
EXPORT const char *w_pivot_roman_b(int i) { pv_chord c = {pivs[i].deg_b, 0, PV_Q_AUTO, 0, 0, 4}; char *b = nb(); pv_roman(pb2, &c, b); return b; }
EXPORT int w_pivot_fn_a(int i) { return pivs[i].fn_a; }
EXPORT int w_pivot_fn_b(int i) { return pivs[i].fn_b; }
EXPORT const char *w_pa_name(void) { char *b = nb(); pv_key_name(pa, b); return b; }
EXPORT const char *w_pb_name(void) { char *b = nb(); pv_key_name(pb2, b); return b; }

static pv_chord brc[3]; static pv_key brk[3];
EXPORT int w_bridge(int i) { return okt(i) ? pv_modulation(&song, i, brc, brk) : 0; }
EXPORT const char *w_bridge_name(int i) { char *b = nb(); pv_chord_name(brk[i], &brc[i], b); return b; }

/* ---- plantillas ---- */
EXPORT int w_tpl_count(void) { return pv_template_count(); }
EXPORT const char *w_tpl_name(int t) { return pv_template_name(t); }
EXPORT int w_tpl_n(int t) { const pv_tpl_item *it; return pv_template_items(t, &it); }
EXPORT int w_tpl_role(int t, int j) { const pv_tpl_item *it; int n = pv_template_items(t, &it); return j < n ? it[j].role : 0; }
EXPORT int w_tpl_loops(int t, int j) { const pv_tpl_item *it; int n = pv_template_items(t, &it); return j < n ? it[j].loops : 0; }
EXPORT int w_tpl_semis(int t, int j) { const pv_tpl_item *it; int n = pv_template_items(t, &it); return j < n ? it[j].semis : 0; }
EXPORT int w_tpl_apply(int t, int tonic, int mode) { pv_player_stop(&pl); return pv_template_apply(&song, t, K(tonic, mode)); }

/* ---- reproductor ---- */
EXPORT void w_play(int from) { pv_player_start(&pl, &song, (uint8_t)from); }
EXPORT void w_play_solo(int p, int t, int m) { pv_player_start_solo(&pl, &song, (uint8_t)p, K(t, m)); }
EXPORT int  w_p_solo(void) { return pl.solo; }
EXPORT int  w_p_prog(void) { return pl.solo >= 0 ? pl.solo : song.part[pl.part].prog; }
EXPORT void w_stop(void) { pv_player_stop(&pl); }
EXPORT int  w_tick(void) { return pv_player_tick(&pl); }
EXPORT int  w_playing(void) { return pl.playing; }
EXPORT int  w_p_part(void) { return pl.part; }
EXPORT int  w_p_loop(void) { return pl.loop; }
EXPORT int  w_p_idx(void) { return pl.idx; }
EXPORT int  w_p_pos(void) { return pl.pos; }
EXPORT int  w_p_len(void) { return pl.len; }
EXPORT int  w_p_bridge(void) { return pl.in_mod != 0; }
EXPORT int  w_p_bridge_i(void) { return pl.in_mod ? pl.in_mod - 1 : 0; }
EXPORT int  w_p_bridge_n(void) { return pl.mod_n; }
EXPORT int  w_p_tonic(void) { return pl.key.tonic; }
EXPORT int  w_p_mode(void) { return pl.key.mode; }
EXPORT const char *w_p_key(void) { char *b = nb(); pv_key_name(pl.key, b); return b; }
EXPORT const char *w_p_chord(void) { char *b = nb(); pv_chord_name(pl.cur_key, &pl.cur, b); return b; }
EXPORT const char *w_p_roman(void) { char *b = nb(); pv_roman(pl.cur_key, &pl.cur, b); return b; }
EXPORT const char *w_p_chord_key(void) { char *b = nb(); pv_key_name(pl.cur_key, b); return b; }
EXPORT int  w_p_fn(void) { return pv_function(pl.cur_key, &pl.cur); }
EXPORT uint8_t *w_p_notes(void) { return pl.notes; }
EXPORT int  w_p_nnotes(void) { return pl.nnotes; }

/* ---- guardar / cargar (bytes crudos de la canción; base para SysEx) ---- */
EXPORT void *w_song_ptr(void) { return &song; }
EXPORT int   w_song_size(void) { return (int)sizeof(song); }
EXPORT int   w_song_validate(void) {
    if (song.nprog < 1 || song.nprog > PV_MAX_PROGS || song.npart < 1 || song.npart > PV_MAX_PARTS || song.naming >= PV_NNAMING) return 0;
    for (int p = 0; p < song.nprog; p++) {
        pv_prog *P = &song.prog[p];
        if (P->n > PV_MAX_CHORDS || P->role >= PV_NROLES || !P->base) return 0;
        for (int i = 0; i < P->n; i++) if (P->ch[i].deg > 6) return 0;
        P->name[9] = 0;
    }
    for (int i = 0; i < song.npart; i++) {
        pv_part *T = &song.part[i];
        if (T->prog >= song.nprog || T->key.tonic > 11 || T->key.mode >= PV_NMODES) return 0;
        T->flags &= PV_PF_MASK; if (((T->flags & PV_PF_PLACE) >> PV_PF_PLACE_SH) >= PV_NPL) T->flags &= (uint8_t)~PV_PF_PLACE; if (((T->flags & PV_PF_STYLE) >> PV_PF_STYLE_SH) >= PV_NMS) T->flags &= (uint8_t)~PV_PF_STYLE; if (T->trans >= PV_NTR) T->trans = PV_TR_PIVOT;
        T->drum &= PV_DRUM_STYLE | PV_DRUM_NOFILL | PV_DRUM_ENERGY; if ((T->drum & PV_DRUM_ENERGY) == PV_DRUM_ENERGY) T->drum &= (uint8_t)~PV_DRUM_ENERGY; if ((T->drum & PV_DRUM_STYLE) > pv_drum_count()) T->drum &= (uint8_t)~PV_DRUM_STYLE; T->dseed &= PV_DRUM_NVAR - 1;   /* antes 0..99: queda una de las cuatro */
    }
    if (song.meter >= PV_NMETER) song.meter = PV_M44;
    song.name[15] = 0;
    return 1;
}

/* ---- generador procedural ---- */
static pv_chord gch[8]; static int gn = 0;
EXPORT int  w_gen_count(void) { return pv_gen_style_count(); }
EXPORT const char *w_gen_style_name(int s) { return pv_gen_style_name(s); }
EXPORT int  w_gen_run(int style, int role, int len, int odd, int seed, int fixed) {
    if (len > gn) for (int i = gn; i < len; i++) { pv_chord z = {0, 0, PV_Q_AUTO, 0, 0, 4}; gch[i] = z; }
    gn = pv_generate(style, (uint8_t)role, len, odd, (uint32_t)seed, (uint16_t)fixed, gch);
    return gn;
}
static pv_chord gnat[PV_MAX_CHORDS];   /* duraciones originales del estilo, para volver a "auto" o reajustar */
EXPORT int  w_gen_auto(int style, int seed) { gn = pv_generate_auto(style, (uint32_t)seed, gch); for (int i = 0; i < gn; i++) gnat[i] = gch[i]; return gn; }
/* bars 0: las del estilo · 2, 4, 6, 8: estira o encoge conservando las proporciones */
EXPORT int  w_gen_fit(int bars) { for (int i = 0; i < gn; i++) gch[i].mul = gnat[i].mul; return bars ? pv_gen_fit(gch, gn, bars) : 0; }
EXPORT int  w_gen_n(void) { return gn; }
EXPORT const char *w_gen_name(int i, int t, int m) { char *b = nb(); pv_chord_name(K(t, m), &gch[i], b); return b; }
EXPORT const char *w_gen_roman(int i, int t, int m) { char *b = nb(); pv_roman(K(t, m), &gch[i], b); return b; }
EXPORT int  w_gen_fn(int i, int t, int m) { return pv_function(K(t, m), &gch[i]); }
EXPORT int  w_gen_mul(int i) { return gch[i].mul; }
/* lo que suena cada acorde del generador en la métrica de la canción (semicorcheas) */
EXPORT int  w_gen_steps(int i) { uint16_t st[9]; if (i < 0 || i >= gn) return 4; pv_layout(song.meter, 16, gch, gn, st); return st[i + 1] - st[i]; }
static pv_voice_state gvs; static uint8_t gnotes[PV_MAX_NOTES + 1];
EXPORT int  w_gen_voice(int i, int t, int m) { if (i == 0) gvs.nup = 0; return pv_voice(K(t, m), &gch[i], &gvs, gnotes); }
EXPORT uint8_t *w_gen_notes(void) { return gnotes; }
/* manda la progresión generada al banco como sección nueva con ese rol */
EXPORT int  w_gen_commit(int role) {
    int p = pv_prog_add(&song, (uint8_t)role);
    if (p < 0) return -1;
    for (int i = 0; i < gn && i < PV_MAX_CHORDS; i++) song.prog[p].ch[i] = gch[i];
    song.prog[p].n = (uint8_t)gn;
    return p;
}
