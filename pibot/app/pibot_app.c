/* πbot dentro de Skiff (PIBOT=1): las teclas tocan acordes de πbot y PLAY toca la canción de πbot.
 * Se incluye después de tests/hostsim.c (web/emu/felucca_web.c): usa las pistas, los motores y el reloj de Skiff.
 *   pista 1 (trk[0]): los acordes, con el bajo, como en el prototipo (todas las notas al instrumento de acordes)
 *   pista 2 (trk[1]): la melodía (SEL: el teclado toca notas), ANALOG SYNTH PLUCK (el Pluck del prototipo)
 *   pista 4 (trk[3]): la batería de πbot (DRUM de Skiff, mapa GM)
 * Teclado (prototipo, index.src.html): 16 blancas = grados (pv_palette_chord), 11 negras = colores. Las negras
 * solas no suenan; con una blanca apretada cambian el acorde en vivo sin re-atacar (sólo entran y salen las notas que
 * cambian). Negras 4 y 5 invierten; la 10 (sostén) sostiene: el acorde sigue al soltar la blanca, una blanca nueva lo
 * reemplaza, al soltar el sostén se apaga.
 * pibot_block corre una vez por bloque de audio, donde Skiff lee su teclado (seq.c events_block). */
#include "pivot_core.h"

#define PB_CHORD_TRK 0u
#define PB_MEL_TRK 1u
#define PB_DRUM_TRK 3u
#define PB_VEL_MEL 100u                      /* prototipo: noteOn(n, 100) en la melodía */
#define PB_VEL_LIVE 85u                      /* prototipo: noteOn(x, 85) al tocar, 90 al reproducir */
#define PB_VEL_PLAY 90u

/* las 27 teclas del FM-1 (F3..G5) por semitono desde F3: las negras como BLACK_NOTE del prototipo; las blancas, el
 * resto, en orden (el WHITE_NOTE del prototipo es la escala de la melodía, no la posición de la tecla) */
static const uint8_t PB_WHITE_NOTE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t PB_BLACK_NOTE[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
/* negras: 7, 9, sus4, inv1, inv2, 6/9, #11, sus2, abierto, sostén, prestado */
static const uint16_t PB_BLACK_MOD[11] = {PV_MOD_SEV, PV_MOD_NINE, PV_MOD_SUS, 0, 0, PV_MOD_SIX, PV_MOD_ELEV,
                                          PV_MOD_SUS2, PV_MOD_OPEN, PV_MOD_PED, PV_MOD_PAR};
#define PB_PEDAL_KEY 9
static const uint8_t PB_GM[PV_NDV] = {36, 38, 42, 46, 51, 39, 41, 45, 49};   /* bombo caja hh abierto ride aro tom tom platillo */

typedef struct {
    uint8_t on, white;                       /* la blanca que lo tocó */
    int8_t rec;                              /* REC: el acorde que escribió en la sección (pb.sprog), o -1 */
    uint8_t n, notes[PV_MAX_NOTES + 1];
} pb_held_t;

static struct {
    pv_song song;
    pv_player pl;
    pv_voice_state vs;                       /* conducción de voces de lo que se toca (w_preview del prototipo) */
    uint8_t part;                            /* la parte elegida: su tonalidad, de ahí arranca PLAY */
    int8_t kind[27], idx[27];                /* por tecla: 'w' o 'b' y su índice */
    uint32_t prev;                           /* las teclas del bloque anterior */
    uint16_t mods;
    int8_t inv;
    uint8_t pedal;
    pb_held_t held[27];                      /* por tecla blanca apretada (o sostenida) */
    uint8_t sus[27];                         /* teclas blancas soltadas con el sostén apretado: siguen sonando */
    uint8_t playing;
    uint32_t acc;                            /* muestras desde la última semicorchea */
    uint8_t up[PV_MAX_NOTES + 1], nup;       /* el acorde que suena de la canción */
    uint8_t dr[PV_NDV];
    /* SEQ (pibot_ui.c): la sección abierta; ahí PLAY la toca sola y, con REC, la blanca escribe */
    uint8_t nostart;                         /* πbot paró: no arrancar hasta que Skiff pare (pb_stop_now) */
    /* el teclado: acordes o melodía (SEL); SEL mantenido (shift) lo pone pibot_ui.c */
    uint8_t mel, lock, shift, shift_used, ped_tonic, ped_toast;
    int8_t oct;                              /* octava de la melodía, -2..+2 */
    uint8_t melnote[27];                     /* la nota que suena por tecla (0: ninguna) */
    uint8_t seq, seqnew, sprog, rec, full;   /* full: REC no pudo agregar (máximo 16 acordes) */
    int8_t csel;                             /* -1 la sección, 0..n-1 un acorde, n "+" */
    /* para las pruebas (pibot/tests/emu_test.mjs, web_pb_* en felucca_web.c) */
    uint8_t last[1 + PV_MAX_NOTES + 1];      /* el último acorde tocado o cambiado: [n, notas...] */
    uint32_t ons, chords, hits;              /* notas encendidas en la pista 1, acordes de la canción, golpes */
} pb;

/* seqKey del prototipo: la tonalidad de la parte desde la que se entró, si usa esta sección; si no, la de la primera
 * parte que la usa. Así la misma blanca suena igual en HOME, en SEQ y al reproducir esa parte */
static pv_key pb_seq_key(void)
{
    if (pb.song.part[pb.part].prog == pb.sprog)
        return pb.song.part[pb.part].key;
    return pv_prog_context_key(&pb.song, pb.sprog);
}
static pv_key pb_key(void)                   /* ctxKey del prototipo: sonando, la que suena; en SEQ, la de la sección */
{
    if (pb.playing)
        return pb.pl.key;
    if (pb.seq && !pb.seqnew)
        return pb_seq_key();
    return pb.song.part[pb.part].key;
}

/* REC en SEQ (w_rec_append / w_rec_replace del prototipo): sobre un acorde lo reemplaza conservando su duración y pasa
 * al siguiente; sobre "+" agrega al final */
static void pb_rec_write(pb_held_t *h)
{
    pv_prog *P = &pb.song.prog[pb.sprog];
    h->rec = -1;
    if (!pb.rec || !pb.seq || pb.seqnew)
        return;
    if (pb.csel < 0)
        pb.csel = 0;
    if (pb.csel >= P->n) {
        if (P->n >= PV_MAX_CHORDS) {
            pb.full = 1;
            return;
        }
        pv_palette_chord(h->white, pb.mods, pb.inv, &P->ch[P->n]);
        h->rec = (int8_t)P->n++;
        pb.csel = (int8_t)P->n;
    } else {
        uint8_t mul = P->ch[pb.csel].mul;
        pv_palette_chord(h->white, pb.mods, pb.inv, &P->ch[pb.csel]);
        P->ch[pb.csel].mul = mul;
        h->rec = pb.csel++;
    }
}
/* un modificador que llega después de la blanca reescribe el acorde recién grabado (conserva su duración); al soltar
 * la negra no se borra: lo guardado es el último con modificador */
static void pb_rec_rewrite(const pb_held_t *h)
{
    pv_prog *P = &pb.song.prog[pb.sprog];
    uint8_t mul;
    if (h->rec < 0 || h->rec >= P->n || !pb.rec || !pb.seq)
        return;
    mul = P->ch[h->rec].mul;
    pv_palette_chord(h->white, pb.mods, pb.inv, &P->ch[h->rec]);
    P->ch[h->rec].mul = mul;
}

/* (ARP) una nota de los acordes o de la melodía: con el ARP del instrumento encendido (P_AMODE) entra en su lista de
 * notas, como una tecla de Skiff (seq.c arp_add; in_key 0: la nota tal cual); si no, suena. Al soltar sale de la lista y
 * se apaga (input_off hace lo mismo: la nota pudo empezar con el ARP apagado) */
static void pb_on(uint32_t ti, uint32_t n, uint32_t vel)
{
    track_t *t = &trk[ti];
    if (t->p[P_AMODE]) {
        in_key = 0;
        arp_add(t, n);
    } else
        trk_note_on(t, n, vel);
}
static void pb_off(uint32_t ti, uint32_t n)
{
    track_t *t = &trk[ti];
    arp_remove(t, n);
    trk_note_off(t, n);
}

static void pb_notes_off(pb_held_t *h)
{
    uint32_t i;
    for (i = 0; i < h->n; i++)
        pb_off(PB_CHORD_TRK, h->notes[i]);
    h->n = 0;
    h->on = 0;
}

/* el acorde de la blanca con los modificadores de ahora; sólo entran y salen las notas que cambian */
static void pb_voice(pb_held_t *h, int fresh)
{
    pv_chord c;
    uint8_t ns[PV_MAX_NOTES + 1];
    uint32_t n, i, j;
    pv_palette_chord(h->white, pb.mods, pb.inv, &c);
    n = (uint32_t)pv_voice(pb_key(), &c, &pb.vs, ns);
    for (i = 0; !fresh && i < h->n; i++) {
        for (j = 0; j < n && ns[j] != h->notes[i]; j++)
            ;
        if (j == n)
            pb_off(PB_CHORD_TRK, h->notes[i]);
    }
    for (j = 0; j < n; j++) {
        for (i = 0; !fresh && i < h->n && h->notes[i] != ns[j]; i++)
            ;
        if (fresh || i == h->n) {
            pb_on(PB_CHORD_TRK, ns[j], PB_VEL_LIVE);
            pb.ons++;
        }
    }
    memcpy(h->notes, ns, n);
    h->n = (uint8_t)n;
    h->on = 1;
    pb.last[0] = (uint8_t)n;
    memcpy(pb.last + 1, ns, n);
}

static void pb_revoice(int released)
{
    uint32_t k;
    for (k = 0; k < 27u; k++)
        if (pb.held[k].on && !pb.sus[k]) {
            pb_voice(&pb.held[k], 0);
            if (!released)
                pb_rec_rewrite(&pb.held[k]);
        }
}

static void pb_release_sustained(void)
{
    uint32_t k;
    for (k = 0; k < 27u; k++)
        if (pb.sus[k]) {
            pb.sus[k] = 0;
            pb_notes_off(&pb.held[k]);
        }
}

static void pb_recalc_mods(uint32_t cur)
{
    uint32_t k;
    pb.mods = 0;
    for (k = 0; k < 27u; k++)
        if (((cur >> k) & 1u) && pb.kind[k] == 'b' && ((uint32_t)pb.idx[k] != PB_PEDAL_KEY || pb.ped_tonic))
            pb.mods |= PB_BLACK_MOD[(uint32_t)pb.idx[k]];
}

static void pb_key_down(uint32_t k, uint32_t cur)
{
    uint32_t i = (uint32_t)pb.idx[k];
    if (pb.kind[k] == 'b') {
        if (i == PB_PEDAL_KEY) {             /* el sostén sostiene; con SEL, además deja el bajo en la tónica */
            pb.pedal = 1;
            if (pb.shift) {
                pb.shift_used = 1;
                pb.ped_tonic = 1;
                pb.ped_toast = 1;
                pb_recalc_mods(cur);
                pb_revoice(0);
            }
            return;
        }
        if (PB_BLACK_MOD[i])
            pb_recalc_mods(cur);
        else
            pb.inv = (int8_t)(i - 2u);       /* negras 4 y 5: inv1, inv2 */
        pb_revoice(0);                       /* con una blanca apretada, el modificador la cambia en el acto */
        return;
    }
    pb_release_sustained();                  /* una blanca nueva reemplaza lo sostenido */
    if (pb.held[k].on)
        pb_notes_off(&pb.held[k]);
    pb.held[k].white = (uint8_t)i;
    pb_voice(&pb.held[k], 1);
    pb_rec_write(&pb.held[k]);
}

static void pb_key_up(uint32_t k, uint32_t cur)
{
    uint32_t i = (uint32_t)pb.idx[k];
    if (pb.kind[k] == 'b') {
        if (i == PB_PEDAL_KEY) {
            pb.pedal = 0;
            if (pb.ped_tonic) {
                pb.ped_tonic = 0;
                pb_recalc_mods(cur);
            }
        } else if (PB_BLACK_MOD[i])
            pb_recalc_mods(cur);
        else
            pb.inv = 0;
        pb_revoice(1);
        if (i == PB_PEDAL_KEY)
            pb_release_sustained();
        return;
    }
    pb.held[k].rec = -1;
    if (!pb.held[k].on)
        return;
    if (pb.pedal) {                          /* sostén apretado: sigue sonando */
        pb.sus[k] = 1;
        return;
    }
    pb_notes_off(&pb.held[k]);
}

/* melodía: cada tecla, su nota (F3 + semitonos, por la octava); con la escala fija, a la escala de la tonalidad */
static void pb_mel_keys(uint32_t cur, uint32_t ch)
{
    uint32_t k;
    for (k = 0; k < 27u; k++) {
        if (!((ch >> k) & 1u))
            continue;
        if ((cur >> k) & 1u) {
            int32_t n = 53 + (int32_t)k + 12 * pb.oct;
            if (pb.lock)
                n = pv_snap(pb_key(), (uint8_t)n);
            if (pb.melnote[k])
                pb_off(PB_MEL_TRK, pb.melnote[k]);
            pb.melnote[k] = (uint8_t)n;
            pb_on(PB_MEL_TRK, (uint32_t)n, PB_VEL_MEL);
            pb.ons++;
            pb.last[0] = 1;
            pb.last[1] = (uint8_t)n;
        } else if (pb.melnote[k]) {
            pb_off(PB_MEL_TRK, pb.melnote[k]);
            pb.melnote[k] = 0;
        }
    }
}
/* soltar todo lo que suena desde el teclado (al cambiar de modo, pánico) */
static void pb_keys_off(void)
{
    uint32_t k;
    for (k = 0; k < 27u; k++) {
        pb.sus[k] = 0;
        if (pb.held[k].on)
            pb_notes_off(&pb.held[k]);
        pb.held[k].rec = -1;
        if (pb.melnote[k]) {
            pb_off(PB_MEL_TRK, pb.melnote[k]);
            pb.melnote[k] = 0;
        }
    }
}
static void pb_set_mel(uint32_t on)
{
    pb_keys_off();
    pb.mel = (uint8_t)on;
}

static void pb_keys(void)
{
    uint32_t cur = fm1_in.notes & ((1u << 27) - 1u), ch = cur ^ pb.prev, k;
    if (!ch)
        return;
    if (kb_boot_hold) {                      /* bajo la pantalla de inicio las teclas no suenan (seq.c) */
        pb.prev = cur;
        return;
    }
    if (pb.mel) {
        pb_mel_keys(cur, ch);
        pb.prev = cur;
        return;
    }
    for (k = 0; k < 27u; k++)                /* primero las negras: el modificador vale para la blanca del mismo bloque */
        if (((ch >> k) & 1u) && pb.kind[k] == 'b')
            ((cur >> k) & 1u) ? pb_key_down(k, cur) : pb_key_up(k, cur);
    for (k = 0; k < 27u; k++)
        if (((ch >> k) & 1u) && pb.kind[k] == 'w')
            ((cur >> k) & 1u) ? pb_key_down(k, cur) : pb_key_up(k, cur);
    pb.prev = cur;
}

/* ------------------------------------------------------------ la canción --- */
static void pb_song_off(void)
{
    uint32_t i;
    for (i = 0; i < pb.nup; i++)
        pb_off(PB_CHORD_TRK, pb.up[i]);
    pb.nup = 0;
    for (i = 0; i < PV_NDV; i++)
        if (pb.dr[i]) {
            trk_note_off(&trk[PB_DRUM_TRK], PB_GM[i]);
            pb.dr[i] = 0;
        }
}

static void pb_tick(void)
{
    uint8_t vel[PV_NDV];
    uint32_t i;
    int ev = pv_player_tick(&pb.pl), m;
    if (ev & PV_EV_STOP) {                   /* la canción terminó (FINAL: detiene): Skiff para también */
        pb_song_off();
        pb.playing = 0;
        transport_req = 2;
        return;
    }
    if (ev & PV_EV_CHORD) {                  /* acorde nuevo: suelta el anterior, toca el nuevo (playNotes) */
        for (i = 0; i < pb.nup; i++)
            pb_off(PB_CHORD_TRK, pb.up[i]);
        for (i = 0; i < pb.pl.nnotes; i++)
            pb_on(PB_CHORD_TRK, pb.up[i] = pb.pl.notes[i], PB_VEL_PLAY);
        pb.nup = pb.pl.nnotes;
        pb.last[0] = pb.nup;
        memcpy(pb.last + 1, pb.up, pb.nup);
        pb.chords++;
    }
    for (i = 0; i < PV_NDV; i++)
        if (pb.dr[i]) {
            trk_note_off(&trk[PB_DRUM_TRK], PB_GM[i]);
            pb.dr[i] = 0;
        }
    m = pv_player_drum(&pb.pl, vel);
    for (i = 0; i < PV_NDV; i++)
        if (m & (1 << i)) {
            trk_note_on(&trk[PB_DRUM_TRK], PB_GM[i], vel[i]);
            pb.dr[i] = 1;
            pb.hits++;
        }
}

/* PLAY y STOP son los de Skiff (song.playing): πbot sigue su transporte */
static void pb_transport(uint32_t n)
{
    uint32_t s16 = beat_samples() / 4u;      /* muestras por semicorchea (la negra de Skiff: múltiplo de 24) */
    if (!song.playing)
        pb.nostart = 0;
    if (song.playing && !pb.playing && !pb.nostart) {
        if (pb.seq && !pb.seqnew)            /* en SEQ, PLAY toca la sección sola, en loop (w_play_solo) */
            pv_player_start_solo(&pb.pl, &pb.song, pb.sprog, pb_seq_key());
        else
            pv_player_start(&pb.pl, &pb.song, pb.part);
        pb.playing = 1;
        pb.acc = s16;                        /* la primera semicorchea en este bloque */
    } else if (!song.playing && pb.playing) {
        pv_player_stop(&pb.pl);
        pb_song_off();
        pb.playing = 0;
    }
    if (!pb.playing)
        return;
    pb.acc += n;
    while (pb.playing && pb.acc >= s16) {
        pb.acc -= s16;
        pb_tick();
    }
}

/* al elegir una batería con la canción detenida se escucha un compás (drumAudition del prototipo: 180 ms después del
 * último cambio, para no tocar cada paso de la perilla) */
static struct {
    uint8_t on, style, seed, en, i;
    int32_t wait;                            /* muestras hasta empezar */
    uint32_t acc;
} pb_aud;
static void pb_audition(uint32_t style, uint32_t seed, uint32_t en)
{
    if (pb.playing || !style)
        return;
    pb_aud.style = (uint8_t)style;
    pb_aud.seed = (uint8_t)seed;
    pb_aud.en = (uint8_t)en;
    pb_aud.i = 0;
    pb_aud.wait = (int32_t)(FS * 180u / 1000u);
    pb_aud.on = 1;
}
static void pb_aud_block(uint32_t n)
{
    uint32_t s16 = beat_samples() / 4u, bar = (uint32_t)pv_meter_bar(pb.song.meter), v;
    if (!pb_aud.on)
        return;
    if (pb.playing) {
        pb_aud.on = 0;
        return;
    }
    if (pb_aud.wait > 0) {
        pb_aud.wait -= (int32_t)n;
        if (pb_aud.wait > 0)
            return;
        pb_aud.acc = s16;
    } else
        pb_aud.acc += n;
    while (pb_aud.on && pb_aud.acc >= s16) {
        uint8_t vel[PV_NDV];
        int m;
        pb_aud.acc -= s16;
        for (v = 0; v < PV_NDV; v++)
            if (pb.dr[v]) {
                trk_note_off(&trk[PB_DRUM_TRK], PB_GM[v]);
                pb.dr[v] = 0;
            }
        if (pb_aud.i >= bar) {
            pb_aud.on = 0;
            break;
        }
        m = pv_drum_hits_m(pb_aud.style, pb_aud.seed, pb_aud.en, pb.song.meter, pb_aud.i, (int)(4u * bar), 0,
                           pb_aud.i == 0, vel);
        for (v = 0; v < PV_NDV; v++)
            if (m & (1 << v)) {
                trk_note_on(&trk[PB_DRUM_TRK], PB_GM[v], vel[v]);
                pb.dr[v] = 1;
                pb.hits++;
            }
        pb_aud.i++;
    }
}

/* PLAY y STOP desde πbot (cargar una canción, el generador): para ya, y no vuelve a arrancar hasta que Skiff haya parado
 * (transport_req se atiende después; sin esto pb_transport arrancaría de nuevo con song.playing todavía en 1) */
static void pb_stop_now(void)
{
    if (song.playing || seq_counting())
        transport_req = 2;
    if (pb.playing) {
        pv_player_stop(&pb.pl);
        pb_song_off();
        pb.playing = 0;
    }
    pb.nostart = 1;
}

/* el generador (SAVE P3, genPreview del prototipo): la progresión generada en loop, con un ritmo del estilo; PLAY la
 * prende y la apaga. Toca en la tonalidad de la parte elegida */
static const uint8_t PB_GEN_DRUM[] = {1, 2, 3, 4, 5, 7, 7, 6, 8, 9, 10};   /* rap con rap, jazz con jazz… */
static struct {
    pv_chord ch[8], nat[8];                  /* lo generado; nat: las duraciones del estilo (para volver a "estilo") */
    uint8_t n, style, bars, drums;
    uint16_t seed;
    uint8_t on, i;                           /* sonando: el acorde */
    uint16_t pos, dpos, st[9];               /* semicorchea en el acorde / en el loop; dónde empieza cada acorde */
    uint32_t acc;
    pv_voice_state vs;
    uint8_t up[PV_MAX_NOTES + 1], nup;
} pb_gen;

static void pb_gen_layout(void) { pv_layout(pb.song.meter, 16, pb_gen.ch, pb_gen.n, pb_gen.st); }
static uint32_t pb_gen_ds(void)
{
    uint32_t d = pb_gen.style < sizeof PB_GEN_DRUM ? PB_GEN_DRUM[pb_gen.style] : 1u;
    return pv_drum_avail((int)d, pb.song.meter) ? d : 9u;   /* rap no existe en 3/4 ni 6/8: neo soul */
}
static void pb_gen_notes_off(void)
{
    uint32_t i;
    for (i = 0; i < pb_gen.nup; i++)
        pb_off(PB_CHORD_TRK, pb_gen.up[i]);
    pb_gen.nup = 0;
    for (i = 0; i < PV_NDV; i++)
        if (pb.dr[i]) {
            trk_note_off(&trk[PB_DRUM_TRK], PB_GM[i]);
            pb.dr[i] = 0;
        }
}
static void pb_gen_stop(void)
{
    if (!pb_gen.on)
        return;
    pb_gen.on = 0;
    pb_gen_notes_off();
}
static void pb_gen_start(void)
{
    pb_stop_now();
    pb_gen_notes_off();
    pb_gen_layout();
    pb_gen.i = 0;
    pb_gen.pos = pb_gen.dpos = 0;
    pb_gen.vs.nup = 0;
    pb_gen.acc = beat_samples() / 4u;
    pb_gen.on = pb_gen.n != 0;
}
/* recalcula (step 0) o pasa a la siguiente / la anterior (step ±1), saltando las que suenan igual que la que estaba */
static void pb_gen_run(int step)
{
    static const uint8_t BARS[5] = {0, 2, 4, 6, 8};
    pv_chord before[8];
    uint32_t bn = pb_gen.n, t, i;
    memcpy(before, pb_gen.ch, sizeof before);
    for (t = 0; t < 20u; t++) {
        if (step)
            pb_gen.seed = (uint16_t)((pb_gen.seed + 10000 + step) % 10000);
        pb_gen.n = (uint8_t)pv_generate_auto(pb_gen.style, pb_gen.seed, pb_gen.ch);
        for (i = 0; i < pb_gen.n; i++)
            pb_gen.nat[i] = pb_gen.ch[i];
        if (BARS[pb_gen.bars % 5u])
            pv_gen_fit(pb_gen.ch, pb_gen.n, BARS[pb_gen.bars % 5u]);
        if (!step || !bn || bn != pb_gen.n || memcmp(before, pb_gen.ch, pb_gen.n * sizeof(pv_chord)))
            break;
    }
    pb_gen_layout();
}
static void pb_gen_fit(void)                 /* el largo (K3): las duraciones del estilo, estiradas a 2–8 compases */
{
    static const uint8_t BARS[5] = {0, 2, 4, 6, 8};
    uint32_t i;
    for (i = 0; i < pb_gen.n; i++)
        pb_gen.ch[i].mul = pb_gen.nat[i].mul;
    if (BARS[pb_gen.bars % 5u])
        pv_gen_fit(pb_gen.ch, pb_gen.n, BARS[pb_gen.bars % 5u]);
    pb_gen_layout();
}
static void pb_gen_block(uint32_t n)
{
    uint32_t s16 = beat_samples() / 4u;
    if (!pb_gen.on)
        return;
    if (pb.playing) {                        /* la canción manda */
        pb_gen_stop();
        return;
    }
    pb_gen.acc += n;
    while (pb_gen.on && pb_gen.acc >= s16) {
        uint32_t v, L = pb_gen.st[pb_gen.n];
        pb_gen.acc -= s16;
        for (v = 0; v < PV_NDV; v++)
            if (pb.dr[v]) {
                trk_note_off(&trk[PB_DRUM_TRK], PB_GM[v]);
                pb.dr[v] = 0;
            }
        if (pb_gen.pos >= pb_gen.st[pb_gen.i + 1u] - pb_gen.st[pb_gen.i]) {
            pb_gen.pos = 0;
            pb_gen.i = (uint8_t)((pb_gen.i + 1u) % pb_gen.n);
        }
        if (pb_gen.pos == 0u) {              /* acorde nuevo: suelta el anterior, toca el nuevo */
            pv_key K = pb.song.part[pb.part].key;
            for (v = 0; v < pb_gen.nup; v++)
                pb_off(PB_CHORD_TRK, pb_gen.up[v]);
            pb_gen.nup = (uint8_t)pv_voice(K, &pb_gen.ch[pb_gen.i], &pb_gen.vs, pb_gen.up);
            for (v = 0; v < pb_gen.nup; v++)
                pb_on(PB_CHORD_TRK, pb_gen.up[v], PB_VEL_PLAY);
            pb.chords++;
        }
        if (pb_gen.drums && L) {
            uint8_t vel[PV_NDV];
            uint32_t lp = pb_gen.dpos % L, ds = pb_gen_ds();
            int m = pv_drum_hits_m((int)ds, pb_gen.seed % 4u, 0, pb.song.meter, (int)lp, (int)L, 0, lp == 0u, vel);
            for (v = 0; v < PV_NDV; v++)
                if (m & (1 << v)) {
                    trk_note_on(&trk[PB_DRUM_TRK], PB_GM[v], vel[v]);
                    pb.dr[v] = 1;
                    pb.hits++;
                }
        }
        pb_gen.pos++;
        pb_gen.dpos++;
    }
}

/* pánico (SEL + PLAY): todo en silencio, la canción, el generador, la audición y el teclado */
static void pb_panic(void)
{
    uint32_t t, n;
    pb_stop_now();
    pb_gen_stop();
    pb_aud.on = 0;
    pb_keys_off();
    pb.pedal = pb.ped_tonic = 0;
    for (t = 0; t < 4u; t++) {
        trk[t].nheld = trk[t].arp_phys = 0;      /* (el ARP: nada mantenido, su nota se apaga abajo) */
        for (n = 0; n < 128u; n++)
            trk_note_off(&trk[t], n);
    }
}

static void pibot_block(uint32_t n)
{
    pb_transport(n);
    pb_aud_block(n);
    pb_gen_block(n);
    pb_keys();
}

/* al encender, después de la sesión guardada de Skiff: la canción de fábrica 0 (como el prototipo), EP en la pista 1,
 * batería en la 4, el tempo de la canción */
static void pibot_boot(void)
{
    uint32_t i, k;
    memset(&pb, 0, sizeof pb);
    for (k = 0; k < 27u; k++) {
        pb.kind[k] = pb.idx[k] = -1;
        pb.held[k].rec = -1;
    }
    for (i = 0; i < 16u; i++) {
        pb.kind[PB_WHITE_NOTE[i]] = 'w';
        pb.idx[PB_WHITE_NOTE[i]] = (int8_t)i;
    }
    for (i = 0; i < 11u; i++) {
        pb.kind[PB_BLACK_NOTE[i]] = 'b';
        pb.idx[PB_BLACK_NOTE[i]] = (int8_t)i;
    }
    pv_factory_load(0, &pb.song);
    host_tracks_init();                      /* pistas vacías: el secuenciador de Skiff no toca nada propio */
    host_preset(&trk[PB_CHORD_TRK], ENGI_FM6, 0);   /* FM6 TINE EP (docs/PLAN.md: EP) */
    trk[PB_CHORD_TRK].p[P_VOICE] = V_POLY;
    host_preset(&trk[PB_MEL_TRK], 0u, 8u);   /* ANALOG SYNTH PLUCK (eng_analog.c) */
    host_drums(&trk[PB_DRUM_TRK]);
    song.g[G_BPM] = pb.song.bpm;
    pb_gen.drums = 1;
}
