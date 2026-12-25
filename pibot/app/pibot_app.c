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

/* (hito 5) la RAM del FM-1 no alcanza: lo grande y que parte en cero va al pool (app.ld .pool, NOLOAD,
 * main.c lo pone en cero al encender) */
#define PB_POOL __attribute__((section(".pool")))
#ifndef __wasm__                             /* (hito 5) en el aparato, lo que en el simulador hace tests/hostsim.c: */
static void host_tracks_init(void);          /* pibot_ui.c, después de ui.c */
static void host_drums(track_t *t);
#endif

#define PB_CHORD_TRK 0u
#define PB_MEL_TRK 1u
#define PB_DRUM_TRK 3u
#define PB_BASS_TRK 2u                       /* (Port 22) el bajo, en su pista (si EDIT P4 no lo deja con los acordes) */
#define PB_LOOP_TRK 4u                       /* (Port 30) el LOOP (pibot_loop.c), en la pista 5 (liviana) */
#define PB_VEL_MEL 100u                      /* prototipo: noteOn(n, 100) en la melodía */
#define PB_VEL_LIVE 85u                      /* prototipo: noteOn(x, 85) al tocar, 90 al reproducir */
#define PB_VEL_PLAY 90u
#define PB_GRACE (FS * 12u / 1000u)            /* (Port 21) 12 ms: la blanca espera a sus negras */
#define PB_RGRACE (FS * 50u / 1000u)           /* 50 ms: soltar una negra cambia el acorde */
#define PB_BGRACE (FS * 60u / 1000u)           /* (Port 22) 60 ms: al soltar la blanca, vuelve la que sigue apretada */
/* el volumen de cada pista (LEVEL de Skiff: 112 = 0 dB, pasos de 0,5 dB), medido en el simulador (Port 21): la melodía,
 * una nota, a la par del acorde que la acompaña; la batería un poco debajo */
#define PB_LV_CHORD 94
#define PB_LV_MEL 108
#define PB_LV_DRUM 96
#define PB_LV_BASS 98                       /* (Port 22) */

/* las 27 teclas del FM-1 (F3..G5) por semitono desde F3: las negras como BLACK_NOTE del prototipo; las blancas, el
 * resto, en orden (el WHITE_NOTE del prototipo es la escala de la melodía, no la posición de la tecla) */
static const uint8_t PB_WHITE_NOTE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t PB_BLACK_NOTE[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
/* negras: 7, 9, sus4, inv1, inv2, 6/9, #11, sus2, abierto, sostén, prestado */
static const uint16_t PB_BLACK_MOD[11] = {PV_MOD_SEV, PV_MOD_NINE, PV_MOD_SUS, 0, 0, PV_MOD_SIX, PV_MOD_ELEV,
                                          PV_MOD_SUS2, PV_MOD_OPEN, PV_MOD_PED, PV_MOD_PAR};
#define PB_OPEN_KEY 8
#define PB_PEDAL_KEY 9
/* (0.83) abierto y sostén, con un toque, quedan puestos (pb.lat); otro toque los quita. Un toque: soltada antes de
 * PB_TAP_MS y sin que ninguna blanca se apretara ni se soltara entre medio. Si no, como siempre: mientras se aprieta */
#define PB_LAT_OPEN 1u
#define PB_LAT_SUS 2u
#define PB_TAP_MS 330u
static const uint8_t PB_GM[PV_NDV] = {36, 38, 42, 46, 51, 39, 41, 45, 49};   /* bombo caja hh abierto ride aro tom tom platillo */

typedef struct {
    uint8_t on, white;                       /* la blanca que lo tocó */
    int8_t rec;                              /* REC: el acorde que escribió en la sección (pb.sprog), o -1 */
    uint8_t n, notes[PV_MAX_NOTES + 1];     /* notes[0]: el bajo */
    uint8_t btrk;                            /* (Port 22) la pista donde sonó el bajo */
    uint8_t arp;                             /* sus notas las toca el ARP (no suenan juntas) */
    uint32_t ord;                            /* cuándo se apretó: la última manda en el ARP */
} pb_held_t;

static struct {
    pv_song song;
    pv_player pl;
    pv_voice_state vs;                       /* conducción de voces de lo que se toca (w_preview del prototipo) */
    uint8_t part;                            /* la parte elegida: su tonalidad, de ahí arranca PLAY */
    int8_t kind[27], idx[27];                /* por tecla: 'w' o 'b' y su índice */
    uint32_t prev;                           /* las teclas del bloque anterior */
    uint16_t mods;
    int8_t inv;                              /* de las negras 4 y 5 apretadas: 1, 2, las dos 3 (pb_recalc_mods) */
    uint8_t pedal;
    uint8_t lat, lat_used, lat_toast, lat_play;   /* (0.83) puestos (PB_LAT_*); los que se usaron con una blanca desde que
                                              * se apretaron; el aviso (PB_LAT_* | 4 si se puso); si sonaba la canción */
    uint32_t lat_t[2];                       /* desde cuándo se aprieta cada una (fm1_ms) */
    /* (Port 21) el teclado en la práctica: la blanca suena PB_GRACE después (las negras que llegan en ese rato entran
     * en el acorde); una negra soltada cambia el acorde PB_RGRACE después (si la blanca se suelta antes, el acorde
     * termina como estaba, sin notas fantasma) */
    uint8_t gpend, gk;                       /* una blanca esperando su gracia, cuál */
    uint32_t grace, rgrace, bgrace;          /* muestras que faltan (bgrace: la vuelta a la blanca anterior) */
    pb_held_t held[27];                      /* por tecla blanca apretada (o sostenida) */
    uint8_t sus[27];                         /* teclas blancas soltadas con el sostén apretado: siguen sonando */
    uint8_t playing;
    uint32_t acc;                            /* muestras desde la última semicorchea */
    uint8_t up[PV_MAX_NOTES + 1], nup;       /* el acorde que suena de la canción */
    uint8_t dr[PV_NDV];
    /* SEQ (pibot_ui.c): la sección abierta; ahí PLAY la toca sola y, con REC, la blanca escribe */
    uint8_t nostart;                         /* πbot paró: no arrancar hasta que Skiff pare (pb_stop_now) */
    /* el teclado: acordes o melodía (SEL); SEL mantenido (shift) lo pone pibot_ui.c */
    uint8_t mel, lock, shift, shift_used, ped_tonic, ped_toast;   /* mel: el teclado (0.59): 0 acordes, 1 melodía, 2 bajo */
    int8_t oct;                              /* octava de la melodía, -2..+2 */
    int8_t boct;                             /* (0.59) octava del bajo, -1..+1 (no se guarda) */
    uint8_t melnote[27];                     /* la nota que suena por tecla (0: ninguna) */
    uint8_t meltrk[27];                      /* (0.80) y su pista: se apaga donde sonó (el bajo cambia de pista con
                                              * «With chords»; antes se apagaba en la nueva y quedaba pegada) */
    uint8_t seq, seqnew, sprog, rec, full;   /* full: REC no pudo agregar (máximo 16 acordes); rec: 0, 1 REC, 2 FIJO, 3 TIEMPO */
    uint8_t recm;                            /* (0.55) el último modo de REC (0 = REC), el que vuelve con su toque */
    uint8_t rhold, rpick;                    /* (0.64) REC mantenido (lo pone pibot_ui.c): las blancas eligen qué grabar;
                                              * rpick: la elegida, 1..5 (0: ninguna) */
    uint32_t rmask;                          /* (0.64) las teclas apretadas con REC mantenido: no suenan hasta soltarlas */
    int8_t csel;                             /* -1 la sección, 0..n-1 un acorde, n "+" */
    uint32_t ord;                            /* las blancas apretadas, en orden */
    /* el metrónomo y la cuenta de entrada (GLO): los hace πbot con el clic de Skiff (click.c click_req), con los tiempos
     * de la métrica (en 6/8, los dos pulsos) */
    uint8_t metro, countin;                  /* countin: 0, 1 o 2 compases */
    uint8_t mix;                             /* SEL + SEQ: 0 todo, 1 sin acordes, 2 sin batería (de vivo: no se guarda) */
    uint8_t cin_run, cin_left, cin_i, cin_toast;
    uint32_t cin_acc, tickn;
    /* para las pruebas (pibot/tests/emu_test.mjs, web_pb_* en felucca_web.c) */
    uint8_t last[1 + PV_MAX_NOTES + 1];      /* el último acorde tocado o cambiado: [n, notas...] */
    uint32_t ons, chords, hits;              /* notas encendidas en la pista 1, acordes de la canción, golpes */
} pb PB_POOL;

/* (0.49) la métrica es de cada sección (pv_prog.meter). pb_meter: la de lo que suena (la sección de la parte que toca,
 * o la que se escucha sola en SEQ); sin sonar, la de la sección abierta en SEQ, o la de la parte elegida */
static int pb_pmeter(uint32_t prog) { return pv_pmeter(&pb.song.prog[prog % PV_MAX_PROGS]); }
static int pb_meter(void)
{
    if (pb.playing)
        return pb_pmeter(pb.pl.solo >= 0 ? (uint32_t)pb.pl.solo : pb.song.part[pb.pl.part % PV_MAX_PARTS].prog);
    if (pb.seq)
        return pb_pmeter(pb.sprog);
    return pb_pmeter(pb.song.part[pb.part % PV_MAX_PARTS].prog);
}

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

/* (Port 21) el acorde de la blanca con los modificadores de ahora; las dos inversiones en una tríada: la segunda */
static void pb_chord(uint8_t white, pv_chord *c)
{
    int nt;
    pv_palette_chord(white, pb.mods, pb.inv, pb_key().mode, c);   /* (0.74) en menor, iv y bVI dan IV y V7 */
    nt = pv_chord_ntones(c);
    if (c->inv >= nt)
        c->inv = (int8_t)(nt - 1);
}

#define PB_REC_FIX 2u                        /* (Port 45) pb.rec: REC FIJO, reemplaza sin avanzar */
#define PB_REC_TIME 3u                       /* (0.52) pb.rec: REC TIEMPO, graba cuándo se toca cada acorde */
static uint32_t pb_rec_mode(void) { return pb.recm >= 1u && pb.recm <= PB_REC_TIME ? pb.recm : 1u; }   /* (0.55) */
/* (0.52) la toma de REC TIEMPO: con PLAY cuenta (al menos un compás) y graba, con el metrónomo, cuándo empieza cada
 * acorde, ajustado a la corchea. Cada uno dura hasta el siguiente; el último, hasta el final del compás en que se paró.
 * La sección queda con tiempos exactos (PV_PG_EXACT): la métrica no los mueve. REC, STOP o el acorde 17 terminan; si no
 * se tocó nada, la sección vuelve a como estaba. Toda la toma es un paso del deshacer (undo) */
static struct {
    uint8_t on;                              /* 0 no, 1 la cuenta, 2 grabando */
    uint8_t prog, ustep;                     /* la sección; el deshacer: 1 por guardar el paso, 2 ya guardado */
    int32_t t16;                             /* la próxima semicorchea (desde el comienzo; negativas: la cuenta) */
    uint32_t acc, s16;                       /* muestras desde la última semicorchea; las de una */
    uint16_t on8;                            /* dónde empezó el último acorde, en corcheas */
    uint16_t clk;                            /* los clics del metrónomo (para las pruebas) */
    pv_prog keep;                            /* la sección como estaba */
} pb_tk PB_POOL;
/* ahora, en corcheas desde el comienzo (redondeado: lo tocado un poco antes de la corchea es de ella); -1 en la cuenta */
static int32_t pb_tk_now8(void)
{
    int32_t ps = (pb_tk.t16 - 1) * (int32_t)pb_tk.s16 + (int32_t)pb_tk.acc;
    return ps < -(int32_t)pb_tk.s16 ? -1 : (ps + (int32_t)pb_tk.s16) / (int32_t)(2u * pb_tk.s16);
}
static void pb_tk_end(void)
{
    pv_prog *P = &pb.song.prog[pb_tk.prog];
    if (!pb_tk.on)
        return;
    pb_tk.on = 0;
    if (!P->n) {
        *P = pb_tk.keep;
        return;
    }
    {   /* el último, hasta el final del compás; luego la base más grande (hasta 16, un compás de 4/4) que los mide */
        int32_t bar8 = pv_meter_bar(pv_pmeter(P)) / 2, e = pb_tk_now8(), i, ok = 1;
        if (e < (int32_t)pb_tk.on8 + 1)
            e = (int32_t)pb_tk.on8 + 1;
        e = (e + bar8 - 1) / bar8 * bar8 - (int32_t)pb_tk.on8;
        P->ch[P->n - 1].mul = (uint8_t)(e > 255 ? 255 : e);
        while (ok && P->base < 16u) {
            for (i = 0; i < P->n; i++)
                ok = ok && !(P->ch[i].mul & 1u);
            if (ok) {
                for (i = 0; i < P->n; i++)
                    P->ch[i].mul >>= 1;
                P->base = (uint8_t)(P->base * 2u);
            }
        }
        pb.csel = 0;
    }
}
/* PLAY en SEQ con REC TIEMPO: la sección se vacía y empieza la cuenta */
static void pb_tk_start(uint32_t s16)
{
    pv_prog *P = &pb.song.prog[pb.sprog];
    pb_tk.prog = pb.sprog;
    pb_tk.keep = *P;
    P->n = 0;
    P->base = 8;                             /* mul: corcheas (base 8 × mul / 4 = 2 × mul semicorcheas) */
    P->flags |= PV_PG_EXACT;
    pb.csel = 0;
    pb_tk.s16 = s16;
    pb_tk.t16 = -(int32_t)((pb.countin ? pb.countin : 1u) * (uint32_t)pv_meter_bar(pv_pmeter(P)));
    pb_tk.acc = s16;                         /* la primera semicorchea (el primer clic), ya */
    pb_tk.on = 1;
    pb_tk.ustep = 1;
    pb.cin_toast = 1;
}
/* una blanca durante la toma: un acorde nuevo en su corchea (en la misma corchea, reemplaza al último) */
static void pb_tk_press(pb_held_t *h)
{
    pv_prog *P = &pb.song.prog[pb_tk.prog];
    int32_t q, i;
    if (!pb_tk.on || pb.sprog != pb_tk.prog)
        return;
    q = pb_tk_now8();
    if (q < 0)
        return;
    if (P->n && q <= (int32_t)pb_tk.on8)
        i = P->n - 1;
    else {
        if (P->n >= PV_MAX_CHORDS) {         /* el 17: termina la toma */
            pb.full = 1;
            pb_tk_end();
            if (song.playing)
                transport_req = 2;
            pb.nostart = 1;
            return;
        }
        if (!P->n && q > 0) {                /* antes del primero, silencio */
            pb_chord(h->white, &P->ch[0]);
            pv_chord_set_nc(&P->ch[0], PV_NC_SIL);
            P->ch[0].arp = 0;
            P->ch[0].mul = (uint8_t)(q > 255 ? 255 : q);
            P->n = 1;
        } else if (P->n)
            P->ch[P->n - 1].mul = (uint8_t)(q - (int32_t)pb_tk.on8 > 255 ? 255 : q - (int32_t)pb_tk.on8);
        i = P->n++;
        P->ch[i].mul = 1;
        pb_tk.on8 = (uint16_t)q;
    }
    {
        uint8_t mul = P->ch[i].mul;
        pb_chord(h->white, &P->ch[i]);
        P->ch[i].mul = mul;
        P->ch[i].arp = (uint8_t)(i ? P->ch[i - 1u].arp & 0x0Fu : 0u);   /* (0.66) la manera del anterior */
    }
    h->rec = (int8_t)i;
    pb.csel = (int8_t)i;
}
/* REC en SEQ (w_rec_append / w_rec_replace del prototipo): sobre un acorde lo reemplaza conservando su duración y pasa
 * al siguiente; sobre "+" agrega al final. (Port 45) REC FIJO (pb.rec 2): no avanza; queda elegido el acorde escrito
 * (sobre "+", el que agregó), para probar otros en el mismo lugar */
static void pb_rec_write(pb_held_t *h)
{
    pv_prog *P = &pb.song.prog[pb.sprog];
    h->rec = -1;
    if (!pb.rec || !pb.seq || pb.seqnew)
        return;
    if (pb.rec == PB_REC_TIME) {             /* (0.52) sólo durante la toma */
        pb_tk_press(h);
        return;
    }
    if (pb.csel < 0)
        pb.csel = 0;
    if (pb.csel >= P->n) {
        if (P->n >= PV_MAX_CHORDS) {
            pb.full = 1;
            return;
        }
        pb_chord(h->white, &P->ch[P->n]);
        P->ch[P->n].arp = (uint8_t)(P->n ? P->ch[P->n - 1u].arp & 0x0Fu : 0u);   /* (0.66) la manera del anterior */
        h->rec = (int8_t)P->n++;
        pb.csel = (int8_t)(pb.rec == PB_REC_FIX ? h->rec : P->n);
    } else {
        uint8_t mul = P->ch[pb.csel].mul;
        pb_chord(h->white, &P->ch[pb.csel]);
        P->ch[pb.csel].mul = mul;
        h->rec = pb.csel;
        if (pb.rec != PB_REC_FIX)
            pb.csel++;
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
    pb_chord(h->white, &P->ch[h->rec]);
    P->ch[h->rec].mul = mul;
}

/* ------------------------------------------------------------------ ARP --- */
/* el arpegiador del prototipo (arpRun, hit, strum, arpNote): cómo suena el acorde, de la canción y, con
 * la canción detenida y un modo que pulsa, de la blanca que mantienes. Modos: 0 bloque, 1 rasgueo, 2 arriba, 3 abajo,
 * 4 arriba-abajo, 5 azar. Bloque y rasgueo tocan el acorde una vez y lo sostienen, o lo repiten (rep: cada cuánto);
 * los demás pulsan al paso (rate). Detalle por modo (x[modo][0..3]): acento o velocidad del rasgueo o densidad, bajo o
 * dirección, swing, humano. El grupo de arriba (pool) son las notas del acorde menos el bajo, en rango octavas; el bajo
 * suena aparte, sostenido. (0.65) El x[modo][1] de los modos que no son rasgueo era el bajo (no, sí, −8va): ya no se
 * usa (el bajo es la línea de bajo, «nota» por defecto) y queda en 0 */
typedef struct { uint8_t mode, rate, rep, range, gate, x[6][4], rhy; } pb_arpset;   /* (0.49) rhy: el ritmo de Repite */
static const pb_arpset PB_ARP0 = {0, 3, 0, 1, 60, {{0, 0, 0, 0}, {35, 0, 0, 10}, {1, 0, 0, 0}, {1, 0, 0, 0}, {1, 0, 0, 0},
                                                   {70, 0, 0, 15}}, 0};
/* (0.49) las maneras de tocar de la canción (0.60: A..H): cada sección elige una y cada acorde la sigue o elige otra. pb_aw
 * es la que suena (la del último acorde que tocó el ARP); pb_as, esa */
/* (0.66) y una más, la PB_AW_DEF: la de fábrica fija («—», bloque una vez), la de cada acorde que no elige A..H. No se
 * edita (ARP recorre A..H) y se repone al leer una canción */
#define PB_AW_DEF PV_NARP
static pb_arpset pb_arps[PV_NARP + 1];
static uint8_t pb_aw;
#define pb_as (pb_arps[pb_aw])
/* (0.60) las líneas de bajo de la canción (1..8): un compás en corcheas, grabado una vez (REC con el teclado en bajo,
 * en la línea elegida en ARP P3) y tocado en cada acorde que la elige, como las maneras: la sección elige una (o
 * ninguna) y cada acorde la sigue o elige otra. Va en el byte arp de la sección y del acorde, al lado de la manera
 * (pivot_core.h). Cada corchea: nada, sigue la anterior, o una nota por grado de la escala desde la fundamental del
 * acorde (−24..+23) con su alteración (−1, 0, +1): en Am, una línea do-mi-sol grabada sobre C toca la-do-mi. len 0:
 * vacía. Con línea, el bajo sostenido de la manera no suena */
/* (0.72) En semicorcheas (antes corcheas), de 1 o 2 compases (bars), con la fuerza de cada nota (vel, en el paso donde
 * empieza; 0: la de siempre). Se edita como el rollo de la melodía (ARP P4). Monofónica: una nota corta a la anterior */
#define PB_NFIG 8u
#define PB_BF_REST 0u
#define PB_BF_HOLD 1u
#define PB_FIG_MAX 32u                           /* dos compases de 4/4 */
#define PB_BF_VEL 102u                           /* la de siempre: el nivel 12 de 15 (pb_vel_of) */
typedef struct pb_bfig_s { uint8_t len, bars, st[PB_FIG_MAX], vel[PB_FIG_MAX]; } pb_bfig;
/* (0.72) la fuerza va en 15 niveles (se guarda en 4 bits): 1 → 8 … 15 → 127; 0, la de siempre */
static uint32_t pb_vel_q(uint32_t v) { return v ? (v > 127u ? 127u : v) * 15u / 127u + ((v > 127u ? 127u : v) * 15u % 127u >= 64u) : 0u; }
static uint32_t pb_vel_of(uint32_t q) { return q ? (127u * (q > 15u ? 15u : q) + 7u) / 15u : PB_BF_VEL; }
static pb_bfig pb_figs[PB_NFIG];
#define PB_CW(c) ((uint32_t)(c)->arp & 15u)   /* el acorde: 1..8 su manera A..H; 0 «—» (0.66; era la de su sección) */
#define PB_CL(c) ((uint32_t)(c)->arp >> 4)    /* el acorde: 0 la línea de su sección, 1 ninguna, 2..9 la 1..8 */
#define PB_PW(P) ((uint32_t)(P)->arp & 15u)   /* la sección: la manera, 0..7. (0.66) Ya no se usa: queda en 0; las
                                               * canciones de antes la pasan a sus acordes al leerse */
#define PB_PL(P) ((uint32_t)(P)->arp >> 4)    /* la sección: la línea, 0 ninguna, 1..8 */
static uint8_t pb_al;                        /* la línea que suena (la del último acorde que tocó el ARP): 0 ninguna */
static uint32_t pb_bf_code(int32_t d, int32_t a)
{
    d = d < -24 ? -24 : d > 23 ? 23 : d;
    return 2u + (uint32_t)(d + 24) * 3u + (uint32_t)(a + 1);
}
/* la escala desde la fundamental del acorde que suena: su clase de altura y los 7 grados en semitonos */
typedef struct { uint8_t pc, iv[7]; } pb_fkey;
static pb_fkey pa_fk = {0, {0, 2, 4, 5, 7, 9, 11}};
static void pb_fk_of(pv_key K, uint32_t deg, uint32_t root_pc, pb_fkey *f)
{
    const uint8_t *sc = pv_scale(K.mode);
    uint32_t i, d = deg % 7u;
    f->pc = (uint8_t)(root_pc % 12u);
    for (i = 0; i < 7u; i++)
        f->iv[i] = (uint8_t)(sc[(d + i) % 7u] + (d + i >= 7u ? 12u : 0u) - sc[d]);
}
static void pa_fk_set(pv_key K, const pv_chord *c)
{
    pv_resolved r;
    pv_resolve(K, c, &r);
    pb_fk_of(K, pv_chord_deg(c), r.root_pc, &pa_fk);
}
/* la fundamental donde la pone el bajo de siempre (pv_voice: A1..G#2) */
static int32_t pb_bf_root(const pb_fkey *f) { return 36 + f->pc > 44 ? 24 + f->pc : 36 + f->pc; }
/* la nota de una corchea de la línea sobre esa escala */
static uint32_t pb_bf_note(const pb_fkey *f, uint32_t c)
{
    int32_t d = (int32_t)((c - 2u) / 3u) - 24, a = (int32_t)((c - 2u) % 3u) - 1, o = (d + 70) / 7 - 10,
            n = pb_bf_root(f) + 12 * o + f->iv[(d + 70) % 7] + a;
    return (uint32_t)(n < 0 ? 0 : n > 127 ? 127 : n);
}
/* al revés, al grabar: la nota tocada como grado (y alteración) desde la fundamental */
static uint32_t pb_bf_of(const pb_fkey *f, int32_t n)
{
    int32_t s = n - pb_bf_root(f), o = (s + 120) / 12 - 10, r = s - 12 * o, i;
    for (i = 0; i < 7; i++)
        if (f->iv[i] == r)
            return pb_bf_code(7 * o + i, 0);
    for (i = 6; i >= 0; i--)
        if (f->iv[i] == r - 1)
            return pb_bf_code(7 * o + i, 1);
    for (i = 0; i < 7; i++)
        if (f->iv[i] == r + 1)
            return pb_bf_code(7 * o + i, -1);
    return pb_bf_code(7 * o, 0);
}
static const uint8_t PB_ARP_DIV[6] = {1, 2, 3, 4, 6, 8};   /* 1/4 1/8 1/8T 1/16 1/16T 1/32: la negra en tantos */
#define PB_AQ 64u
#define PB_AQ_HOLD 1u                        /* sostenida hasta el próximo acorde */
#define PB_AQ_KEY 2u                         /* de una tecla (rasgueo al tocar): la apaga la tecla */
#define PB_AQ_BASS 4u                        /* (Port 22) el bajo: a su pista */
/* (Port 22) el bajo va a su pista (pibot_ui.c pb_bass_apply lo decide); cada nota de bajo recuerda a cuál fue, para
 * apagarla ahí aunque eso cambie mientras suena */
static uint8_t pb_bsep = 1;
static uint8_t pb_bsend_own;                 /* (0.68) los envíos del bajo son suyos (FX P6 o la canción): cambiar
                                              * de sonido los conserva */
static uint32_t pb_btrk(void) { return pb_bsep ? PB_BASS_TRK : PB_CHORD_TRK; }
/* (Port 22) la fuerza al reproducir, en %: la energía de la parte (suave, media, fuerte) y el primer tiempo del compás */
static uint32_t pb_dyn = 100u;
static struct {
    uint8_t cur[PV_MAX_NOTES + 1], n;        /* el acorde que se arpegia: cur[0] el bajo */
    uint8_t live;                            /* lo puso el teclado (no la canción) */
    uint8_t bass;                            /* el bajo sostenido que suena (0: ninguno) */
    uint8_t hold[32], nhold;                 /* lo sostenido hasta el próximo acorde */
    uint16_t holdid[32];
    uint8_t holdt[32], btrk;                 /* (Port 22) la pista de cada una; la del bajo sostenido */
    uint8_t lastnote;                        /* (pruebas) la última nota que encendió */
    uint16_t id, own[2][128];                /* cada encendido, su número; la nota es del último que la encendió.
                                              * (0.80) Una tabla por pista (acordes; bajo aparte): un sol del bajo
                                              * ya no le quita el suyo a un sol de los acordes (quedaba pegado) */
    uint32_t i, rnd;
    uint32_t rhits;                          /* (0.51) golpes del ritmo (el rasgueo alterna con ellos) */
    uint32_t fi;                             /* (0.60) la línea de bajo: la próxima semicorchea (0.72; eran corcheas) */
    int32_t funtil;                          /* muestras hasta ella */
    uint8_t ffirst, fnote, ftrk;             /* la primera del acorde; la nota que suena y su pista */
    uint16_t fid;
    int32_t until;                           /* muestras hasta el próximo paso, desde el comienzo del bloque */
    struct { uint8_t note, vel, fl; uint16_t id; int32_t due; } q[PB_AQ];   /* vel 0: apagar */
    uint32_t nq;
} pa PB_POOL;
#define PA_OWN(t, n) pa.own[(t) != PB_CHORD_TRK][(n) & 127u]   /* (0.80) la tabla de la pista t */
static uint16_t pa_nid(void)                 /* (0.80) el número de un encendido: al dar la vuelta salta el 0 (de nadie)
                                              * y 0xFFFF (el bajo sostenido) */
{
    if (++pa.id >= 0xFFFFu)
        pa.id = 1;
    return pa.id;
}

/* (0.51) los ritmos de Repite (bloque y rasgueo): una lista fija, la misma en las tres métricas, cada uno escrito para
 * su compás en semicorcheas (X fuerte, x normal, . nada; 4/4 16 o 32, 3/4 y 6/8 12 o 24). Cada golpe dura hasta el
 * siguiente, por el largo. Se alinean al compás de la sección: con la canción, desde el comienzo de su vuelta */
#define PB_NRHY 8u
static const char *const PB_RHY[PB_NRHY][PV_NMETER] = {
    {"X.....x.........", "X.....x.....", "X.......x..."},                            /* charleston */
    {"X.....x.....x...", "X.....x...x.", "X...x...x..."},                            /* tresillo (6/8: hemiola) */
    {"..x...x...x...x.", "..x...x...x.", "..x.x...x.x."},                            /* contratiempo */
    {"....X.......X...", "....x...x...", "......X....."},                            /* 2 y 4 (3/4: 2 y 3; 6/8: 2º pulso) */
    {"X..x..x...x..x..", "X..x..x..x..", "X..x..x..x.."},                            /* bossa */
    {"X.....x.....x.......x...x.......", "X...x...x.x...x...x...x.", "X...x...x.x...x...x...x."},   /* clave 3-2 (3/4 y
                                                                                     * 6/8: la campana de 12/8) */
    {"X.xxX.xxX.xxX.xx", "X.xxX.xxX.xx", "X.xxx.X.xxx."},                            /* galope */
    {"X.....x...x.x...", "X.....x.x...", "X...x.x...x."},                            /* sincopado */
};
static const char *const PB_RHY_NAME[PB_NRHY][PV_NMETER] = {
    {"charleston", "charleston", "charleston"}, {"tresillo", "tresillo", "hemiola"},
    {"offbeat", "offbeat", "offbeat"}, {"2 and 4", "2 and 3", "2nd pulse"}, {"bossa", "bossa", "bossa"},
    {"clave", "clave", "bell"}, {"gallop", "gallop", "gallop"}, {"syncopated", "syncopated", "syncopated"},
};
static const char *pb_rhy_pat(const pb_arpset *A) { return PB_RHY[(A->rhy - 1u) % PB_NRHY][pb_meter() % PV_NMETER]; }
static int pb_arp_rhy(const pb_arpset *A) { return A->mode < 2u && A->rhy; }   /* repite con un ritmo */
static int pb_arp_pulsed(void) { return pb_as.mode >= 2u || pb_as.rep > 0u || pb_arp_rhy(&pb_as); }
static uint32_t pb_arp_step(void)
{
    uint32_t r = pb_as.mode >= 2u ? pb_as.rate : pb_as.rep ? pb_as.rep - 1u : 0u;
    if (pb_arp_rhy(&pb_as))                  /* (0.51) el ritmo va por semicorcheas */
        return beat_samples() / 4u;
    return beat_samples() / PB_ARP_DIV[r % 6u];
}
static uint32_t pa_rand(void) { return ((pa.rnd = pa.rnd * 1103515245u + 12345u) >> 8) & 0xFFFFu; }
static int32_t pa_acc_of(const pb_arpset *A, uint32_t i)   /* accVel: la fuerza del paso i, en % */
{
    uint32_t a = A->x[A->mode % 6u][0];
    if (A->mode == 1u || A->mode == 5u || !a)
        return 85;
    return (a == 1u ? i == 0u : i % a == 0u) ? 100 : 68;
}
static int32_t pa_acc(uint32_t i) { return pa_acc_of(&pb_as, i); }
/* (0.50) la manera de un acorde: la suya (1..8 = A..H) o, en 0, (0.66) la fija «—» (PB_AW_DEF). Antes, en 0, la de su
 * sección (prog queda por eso) */
static uint32_t pb_way_of(uint32_t prog, const pv_chord *c)
{
    (void)prog;
    return c && PB_CW(c) ? (PB_CW(c) - 1u) % PV_NARP : PB_AW_DEF;
}
/* (0.66) la manera más usada por los acordes de la sección (0 «—», 1..8 A..H; empate: la primera); *all: todos usan esa */
static uint32_t pb_sec_way(uint32_t prog, uint32_t *all)
{
    const pv_prog *P = &pb.song.prog[prog % PV_MAX_PROGS];
    uint32_t cnt[PV_NARP + 1u], i, best = 0;
    for (i = 0; i <= PV_NARP; i++)
        cnt[i] = 0;
    for (i = 0; i < P->n; i++)
        cnt[PB_CW(&P->ch[i]) % (PV_NARP + 1u)]++;
    for (i = 1; i <= PV_NARP; i++)
        if (cnt[i] > cnt[best])
            best = i;
    if (all)
        *all = cnt[best] == P->n;
    return best;
}
/* (0.60) la línea de bajo de ese acorde: la suya o, en 0, la de su sección. 0 «nota» (la grave sostenida, 0.65), 1..8 */
static uint32_t pb_line_of(uint32_t prog, const pv_chord *c)
{
    uint32_t l = c && PB_CL(c) ? PB_CL(c) - 1u : PB_PL(&pb.song.prog[prog % PV_MAX_PROGS]);
    return l > PB_NFIG ? 0u : l;
}
static uint32_t pb_live_line(void);          /* (pibot_ui.c) la de lo que se toca con la canción detenida */
static uint32_t pb_live_way(void);           /* (pibot_ui.c) la de lo que se toca con la canción detenida */
static void pb_aw_live(void);
static void pa_human(int32_t *dt, int32_t *dv)   /* humano: ±15 ms y ±25 % de fuerza, por cuánto */
{
    int32_t h = pb_as.x[pb_as.mode][3];
    *dt = ((int32_t)pa_rand() - 32768) * h / 100 * (int32_t)(FS * 15u / 1000u) / 32768;
    *dv = ((int32_t)pa_rand() - 32768) * h / 100 * 25 / 32768;
}
static void pa_q(uint32_t note, uint32_t vel, uint32_t fl, uint16_t id, int32_t due)
{
    if (pa.nq >= PB_AQ || note > 127u)
        return;
    pa.q[pa.nq].note = (uint8_t)note;
    pa.q[pa.nq].vel = (uint8_t)vel;
    pa.q[pa.nq].fl = (uint8_t)fl;
    pa.q[pa.nq].id = id;
    pa.q[pa.nq++].due = due < 0 ? 0 : due;
}
/* una nota del ARP a t muestras, vel en %, dur muestras (0: sostenida, fl) */
static void pa_hit(uint32_t note, int32_t t, uint32_t dur, int32_t vel, uint32_t fl)
{
    uint16_t id = pa_nid();
    uint32_t v = (uint32_t)(vel < 25 ? 25 : vel > 100 ? 100 : vel) * 110u / 100u * pb_dyn / 100u;
    if (pa.nq + (dur ? 2u : 1u) > PB_AQ || note > 127u)
        return;
    pa_q(note, v > 127u ? 127u : v, fl, id, t);
    if (dur)
        pa_q(note, 0, fl & PB_AQ_BASS, id, t + (int32_t)dur);
}
static uint32_t pa_pool(uint8_t *p)          /* las de arriba, en rango octavas */
{
    uint32_t o, j, n = 0;
    for (o = 0; o < pb_as.range; o++)
        for (j = 1; j < pa.n; j++)
            if (pa.cur[j] + 12u * o < 128u)
                p[n++] = (uint8_t)(pa.cur[j] + 12u * o);
    return n;
}
static const struct pb_bfig_s *pa_fig(void);
static void pa_strum(int32_t t, uint32_t i, uint32_t dur, int32_t vel, uint32_t fl)
{
    uint8_t ns[4 * PV_MAX_NOTES + 2];
    uint32_t L, k, j, d = pb_as.x[1][1], down = d == 0u || (d == 2u && i % 2u == 0u);
    int32_t gap = (int32_t)(pb_as.x[1][0] * (FS / 1000u));
    if (!pa.n)
        return;
    ns[0] = pa.cur[0];
    L = pa_fig() ? pa_pool(ns) : 1u + pa_pool(ns + 1);   /* (0.60) con línea de bajo, el rasgueo sin su bajo */
    for (k = 1; k < L; k++)                  /* de grave a agudo */
        for (j = k; j > 0u && ns[j - 1u] > ns[j]; j--) {
            uint8_t x = ns[j];
            ns[j] = ns[j - 1u];
            ns[j - 1u] = x;
        }
    for (k = 0; k < L; k++) {
        uint32_t x = down ? ns[k] : ns[L - 1u - k];
        pa_hit(x, t + (int32_t)k * gap, dur, vel * (100 - 3 * (int32_t)k) / 100, fl | (x == pa.cur[0] ? PB_AQ_BASS : 0u));
    }
}
static void pa_rhy_step(int32_t t0)          /* (0.51) una semicorchea del ritmo: golpe o nada */
{
    uint8_t p[4 * PV_MAX_NOTES];
    const char *R = pb_rhy_pat(&pb_as);
    uint32_t len = (uint32_t)strlen(R), i = pa.i++, k = i % len, d = 1, L, j, s16 = beat_samples() / 4u, dur;
    int32_t dt, dv, t, vel;
    if (R[k] == '.')
        return;
    while (d < len && R[(k + d) % len] == '.')   /* dura hasta el próximo golpe */
        d++;
    dur = d * s16 * pb_as.gate / 100u;
    if (dur < FS / 50u)
        dur = FS / 50u;
    pa_human(&dt, &dv);
    t = t0 + (i % 4u == 2u ? (int32_t)(pb_as.x[pb_as.mode][2] * s16 * 2u / 300u) : 0) + dt;   /* swing: la corchea de atrás */
    vel = (R[k] == 'X' ? 100 : 78) + dv;
    if (pb_as.mode == 0u) {
        L = pa_pool(p);
        for (j = 0; j < L; j++)
            pa_hit(p[j], t, dur, vel, 0);
    } else
        pa_strum(t, pa.rhits++, dur, vel, 0);
}
static void pa_step(int32_t t0)              /* un paso del arpegio (arpRun) a t0 muestras del bloque */
{
    if (pb_arp_rhy(&pb_as)) {
        pa_rhy_step(t0);
        return;
    }
    uint8_t p[4 * PV_MAX_NOTES];
    uint32_t m = pb_as.mode, i = pa.i++, step = pb_arp_step(), L = pa_pool(p), k, n;
    uint32_t dur = step * pb_as.gate / 100u;
    int32_t dt, dv, t, vel;
    if (dur < FS / 50u)
        dur = FS / 50u;
    pa_human(&dt, &dv);
    t = t0 + (i % 2u ? (int32_t)(pb_as.x[m][2] * step / 300u) : 0) + dt;   /* swing 100 %: de tresillo */
    vel = pa_acc(i) + dv;
    if (m == 0u)
        for (k = 0; k < L; k++)
            pa_hit(p[k], t, dur, vel, 0);
    else if (m == 1u)
        pa_strum(t, i, dur, vel, 0);
    else if (L && (m != 5u || pa_rand() % 100u < pb_as.x[5][0])) {
        if (m == 2u)
            n = p[i % L];
        else if (m == 3u)
            n = p[L - 1u - i % L];
        else if (m == 4u) {
            uint32_t per = L > 1u ? 2u * L - 2u : 1u, q = i % per;
            n = p[q < L ? q : per - q];
        } else
            n = p[pa_rand() % L];
        pa_hit(n, t, dur, vel, 0);
    }
}
/* (0.60) la toma de una línea de bajo (REC con el teclado en bajo): sobre lo que suena, cuenta (o espera el compás) y graba un
 * compás, cada nota en su corchea. Mientras, el ARP no toca el bajo */
static struct {
    uint8_t on;                              /* 0 no, 1 la cuenta o esperando el compás, 2 grabando */
    uint8_t fig, len, own;                   /* la línea (0..7), sus semicorcheas (0.72); own: con su reloj (la canción detenida) */
    uint8_t hk, any;                         /* la tecla que sostiene la última nota (27: ninguna); se tocó algo */
    int8_t he;                               /* la corchea de esa nota */
    int32_t t16;                             /* la semicorchea de ahora, desde el comienzo (negativas: la cuenta) */
    uint32_t acc, s16;                       /* muestras desde ella; las de una */
    uint8_t st[PB_FIG_MAX];
    uint8_t res;                             /* para el aviso (pibot_ui.c): 1 grabada, 2 nada */
    pb_bfig keep;                            /* (0.61) la línea como estaba: un paso del deshacer si se grabó */
    uint16_t clk;                            /* los clics (pruebas) */
} pb_bt;
static const pb_bfig *pa_fig(void)           /* la línea de bajo que suena (grabada), o ninguna; en la toma, ninguna */
{
    if (!pb_al || pb_bt.on || !pb_figs[(pb_al - 1u) % PB_NFIG].len)
        return 0;
    return &pb_figs[(pb_al - 1u) % PB_NFIG];
}
static void pa_fnote_off(void)
{
    if (pa.fnote && PA_OWN(pa.ftrk, pa.fnote) == pa.fid) {
        trk_note_off(&trk[pa.ftrk], pa.fnote);
        PA_OWN(pa.ftrk, pa.fnote) = 0;
    }
    pa.fnote = 0;
}
static void pa_fplay(uint32_t c, uint32_t vel)
{
    uint32_t n = pb_bf_note(&pa_fk, c), v = vel * pb_dyn / 100u;   /* (0.72) la fuerza de la nota */
    pa_fnote_off();
    pa.fid = pa_nid();
    pa.ftrk = (uint8_t)pb_btrk();
    PA_OWN(pa.ftrk, n) = pa.fid;
    trk_note_on(&trk[pa.ftrk], n, v > 127u ? 127u : v);
    pa.fnote = (uint8_t)n;
    pa.lastnote = (uint8_t)n;
    pb.ons++;
}
/* (0.72) cuántas semicorcheas da la vuelta de la línea en el compás de ahora: sus compases (1 o 2), hasta 32 */
static uint32_t pb_fig_per(const pb_bfig *F)
{
    uint32_t b = (uint32_t)pv_meter_bar(pb_meter()), n = (F && F->bars == 2u ? 2u : 1u) * (b ? b : 16u);
    return n > PB_FIG_MAX ? PB_FIG_MAX : n;
}
/* la semicorchea k de la línea; la que vale en ella (la nota que sigue sonando: la última que empezó antes), o nada; en
 * *v, su fuerza */
static uint32_t pa_fcode(const pb_bfig *F, uint32_t k, uint32_t back, uint32_t *v)
{
    uint32_t L = pb_fig_per(F), i = k % L, c = i < F->len ? F->st[i] : PB_BF_REST, j;
    for (j = 1; back && c == PB_BF_HOLD && j < L; j++) {
        i = (k % L + L - j) % L;
        c = i < F->len ? F->st[i] : PB_BF_REST;
    }
    if (v)
        *v = F->vel[i] ? F->vel[i] : PB_BF_VEL;
    return back && c == PB_BF_HOLD ? PB_BF_REST : c;
}
static void pa_fstep(const pb_bfig *F)       /* una semicorchea: la nota nueva corta la anterior; nada, la apaga */
{
    uint32_t v, c = pa_fcode(F, pa.fi, pa.ffirst, &v);
    pa.fi = (pa.fi + 1u) % pb_fig_per(F);
    pa.ffirst = 0;
    if (c == PB_BF_HOLD)
        return;
    if (c == PB_BF_REST)
        pa_fnote_off();
    else
        pa_fplay(c, v);
}
/* el comienzo de un acorde a pos semicorcheas del comienzo de la sección (o del acorde, 0): la línea sigue desde ahí
 * (0.72: una de dos compases sigue entera a lo largo de la sección) */
static void pa_fig_sync(uint32_t pos)
{
    const pb_bfig *F = pa_fig();
    pa.fi = pos % pb_fig_per(F);
    pa.ffirst = 1;
    pa.funtil = 0;
}
/* el bajo sostenido (no en rasgueo, que lo toca en su barrida). (0.65) Es la línea de bajo por defecto, «nota»: la
 * nota grave del acorde (con inversión, la de la inversión) en cada acorde sin línea. Ya no depende de la manera (su
 * ajuste «Bajo»: no, sí, −8va, se quitó). (0.60) Con línea de bajo (la toca pa_block) o en la toma: no */
static void pa_bass(void)
{
    uint32_t b = 0;
    if (pb_as.mode != 1u && pa.n && !pb_bt.on && !pa_fig())
        b = pa.cur[0];
    if (b == pa.bass)
        return;
    if (pa.bass && PA_OWN(pa.btrk, pa.bass) == 0xFFFFu)
        trk_note_off(&trk[pa.btrk], pa.bass);
    pa.bass = (uint8_t)b;
    if (b) {
        uint32_t v = 99u * pb_dyn / 100u;
        pa.btrk = (uint8_t)pb_btrk();
        PA_OWN(pa.btrk, b) = 0xFFFFu;        /* (el bajo: ningún apagado programado lo corta) */
        trk_note_on(&trk[pa.btrk], b, v > 127u ? 127u : v);
    }
}
/* suelta lo que el ARP sostiene y lo que iba a encender (lo ya encendido con su largo termina solo) */
static void pa_release(void)
{
    uint32_t i, k = 0;
    for (i = 0; i < pa.nq; i++)
        if (!pa.q[i].vel || (pa.q[i].fl & PB_AQ_KEY))
            pa.q[k++] = pa.q[i];
    pa.nq = k;
    for (i = 0; i < pa.nhold; i++)
        if (PA_OWN(pa.holdt[i], pa.hold[i]) == pa.holdid[i])
            trk_note_off(&trk[pa.holdt[i]], pa.hold[i]);
    pa.nhold = 0;
    if (pa.bass && PA_OWN(pa.btrk, pa.bass) == 0xFFFFu) {
        trk_note_off(&trk[pa.btrk], pa.bass);
        PA_OWN(pa.btrk, pa.bass) = 0;
    }
    pa.bass = 0;
    pa_fnote_off();                          /* (0.60) la nota de la línea de bajo */
}
static void pa_stop(void)
{
    pa_release();
    pa.n = pa.live = 0;
}
/* un acorde nuevo (la canción, la tecla): suelta el anterior y lo toca como pide el modo */
static void pb_lfo_retrig(uint32_t mel);
static void pb_lfo_play(void);
static void pa_chord(const uint8_t *ns, uint32_t n, uint32_t live)
{
    int32_t dt, dv;
    uint8_t p[4 * PV_MAX_NOTES];
    uint32_t L, k;
    pa_release();
    pb_lfo_retrig(0);                            /* (la LFO en fase "acorde") */
    if (n > PV_MAX_NOTES + 1u)
        n = PV_MAX_NOTES + 1u;
    memcpy(pa.cur, ns, n);
    pa.n = (uint8_t)n;
    pa.live = (uint8_t)live;
    pa.i = pa.rhits = 0;
    pa.until = 0;
    pa_fig_sync(0);                          /* (0.60) la línea de bajo: desde su primera corchea (la canción la alinea al compás) */
    pa_bass();
    if (pb_arp_pulsed() || !n)
        return;
    pa_human(&dt, &dv);                      /* bloque o rasgueo sin repetir: una vez, sostenido */
    dt = dt < 0 ? 0 : dt;
    if (pb_as.mode == 0u) {
        L = pa_pool(p);
        for (k = 0; k < L; k++)
            pa_hit(p[k], dt, 0, pa_acc(0) + dv < 30 ? 30 : pa_acc(0) + dv, PB_AQ_HOLD);
    } else
        pa_strum(dt, 0, 0, pa_acc(0) + dv < 30 ? 30 : pa_acc(0) + dv, PB_AQ_HOLD);
}
/* la tecla cambió el acorde mientras arpegia: las notas nuevas, el paso sigue; el bajo, si cambió */
static void pa_live_set(const uint8_t *ns, uint32_t n)
{
    if (!pa.live || !pa.n || !pb_arp_pulsed()) {   /* (0.60) sin pulso (sólo la línea de bajo): el acorde, otra vez */
        pa_chord(ns, n, 1);
        return;
    }
    memcpy(pa.cur, ns, n);
    pa.n = (uint8_t)n;
    pa_bass();
    if (pa.fnote) {                          /* (0.60) la nota de la línea que sigue, en el acorde nuevo */
        const pb_bfig *F = pa_fig();
        uint32_t v = PB_BF_VEL, c = F ? pa_fcode(F, pa.fi + pb_fig_per(F) - 1u, 1, &v) : PB_BF_REST;
        if (c >= 2u)
            pa_fplay(c, v);
    }
}
/* rasgueo sin repetir, al tocar: las notas de la tecla, de grave a aguda cada 35 ms (las apaga la tecla) */
static void pa_key_strum(const uint8_t *ns, uint32_t n)
{
    uint32_t j;
    for (j = 0; j < n; j++) {
        uint16_t id = pa_nid();
        pa_q(ns[j], PB_VEL_LIVE, PB_AQ_KEY | (j ? 0u : PB_AQ_BASS), id, (int32_t)(j * (FS * 35u / 1000u)));
    }
}
static void pa_cancel(uint32_t note)         /* una tecla soltó su nota: lo que de ella faltaba encender, no */
{
    uint32_t i, k = 0;
    for (i = 0; i < pa.nq; i++)
        if (!((pa.q[i].fl & PB_AQ_KEY) && pa.q[i].note == note))
            pa.q[k++] = pa.q[i];
    pa.nq = k;
}
static void pa_block(uint32_t n)
{
    uint32_t i, k = 0;
    if (pa.n && pb_arp_pulsed()) {
        uint32_t st = pb_arp_step();
        while (pa.until < (int32_t)n) {
            pa_step(pa.until < 0 ? 0 : pa.until);
            pa.until += (int32_t)st;
        }
        pa.until -= (int32_t)n;
    } else
        pa.until = 0;
    {                                        /* (0.60) la línea de bajo, (0.72) por semicorcheas */
        const pb_bfig *F = pa.n ? pa_fig() : 0;
        if (F) {
            uint32_t st = beat_samples() / 4u;
            while (pa.funtil < (int32_t)n) {
                pa_fstep(F);
                pa.funtil += (int32_t)st;
            }
            pa.funtil -= (int32_t)n;
        } else if (pa.fnote)
            pa_fnote_off();
    }
    for (i = 0; i < pa.nq; i++) {
        if (pa.q[i].due >= (int32_t)n) {
            pa.q[i].due -= (int32_t)n;
            pa.q[k++] = pa.q[i];
            continue;
        }
        if (pa.q[i].vel) {
            uint32_t x = pa.q[i].note, ti = (pa.q[i].fl & PB_AQ_BASS) ? pb_btrk() : PB_CHORD_TRK;
            PA_OWN(ti, x) = pa.q[i].id;
            trk_note_on(&trk[ti], x, pa.q[i].vel);
            pa.lastnote = (uint8_t)x;
            pb.ons++;
            if ((pa.q[i].fl & PB_AQ_HOLD) && pa.nhold < sizeof pa.hold) {
                pa.holdid[pa.nhold] = pa.q[i].id;
                pa.holdt[pa.nhold] = (uint8_t)ti;
                pa.hold[pa.nhold++] = (uint8_t)x;
            }
        } else {
            uint32_t ti = (pa.q[i].fl & PB_AQ_BASS) ? pb_btrk() : PB_CHORD_TRK;
            if (PA_OWN(ti, pa.q[i].note) == pa.q[i].id)
                trk_note_off(&trk[ti], pa.q[i].note);
        }
    }
    pa.nq = k;
}

/* una nota de los acordes o de la melodía que enciende la tecla: suya hasta que la suelte */
static void pb_on(uint32_t ti, uint32_t n, uint32_t vel)
{
    if (ti != PB_MEL_TRK && n < 128u)
        PA_OWN(ti, n) = pa_nid();
    trk_note_on(&trk[ti], n, vel);
}
static void pb_off(uint32_t ti, uint32_t n)
{
    if (ti != PB_MEL_TRK)
        pa_cancel(n);
    trk_note_off(&trk[ti], n);
}
static int pb_live_arp_ok(void);
/* (0.72) «Oír» (ARP P3, K3): la línea elegida suena sola, en loop, sobre el acorde de la última blanca (el I al empezar),
 * sin PLAY. La interfaz pide (pb_hear_want: la línea 1..8, 0 no); aquí, en el audio, se empieza y se termina */
static uint8_t pb_hear_want, pb_hearing, pb_hwhite;
static void pa_hear_keep(void)               /* las blancas se soltaron: el acorde calla, la línea sigue */
{
    uint32_t i, k = 0;
    for (i = 0; i < pa.nq; i++)
        if (!pa.q[i].vel || (pa.q[i].fl & PB_AQ_KEY))
            pa.q[k++] = pa.q[i];
    pa.nq = k;
    for (i = 0; i < pa.nhold; i++)
        if (PA_OWN(pa.holdt[i], pa.hold[i]) == pa.holdid[i])
            trk_note_off(&trk[pa.holdt[i]], pa.hold[i]);
    pa.nhold = 0;
    pb_aw = PB_AW_DEF;                        /* (sin pulso: sólo la línea) */
}
/* la tecla blanca que arpegia: la última apretada de las que siguen (liveArpSet); ninguna, calla */
static void pa_live_refresh(void)
{
    uint32_t k, best = 27u;
    for (k = 0; k < 27u; k++)
        if (pb.held[k].on && pb.held[k].arp && (best == 27u || pb.held[k].ord > pb.held[best].ord))
            best = k;
    if (best < 27u) {
        if (pa.live || !pa.n)
            pa_live_set(pb.held[best].notes, pb.held[best].n);
    } else if (pa.live && pb_hearing)        /* (0.72) oyendo: la línea sigue sobre el último acorde */
        pa_hear_keep();
    else if (pa.live)
        pa_stop();
}

static void pb_notes_off(pb_held_t *h)
{
    uint32_t i;
    if (h->arp) {
        h->n = h->on = h->arp = 0;
        pa_live_refresh();
        return;
    }
    for (i = 0; i < h->n; i++)
        pb_off(i ? PB_CHORD_TRK : h->btrk, h->notes[i]);
    h->n = 0;
    h->on = 0;
}

/* (Port 21) las voces: Skiff suena 16 a la vez con dos núcleos (8 con uno, el navegador), y cada motor tiene su tope
 * (FM6 6, VOICE 4, PHYS y GRAIN 3). Un acorde de πbot llega a 8 notas (bajo + 7). Si no caben, Skiff le quita una al
 * azar (la más vieja); aquí se eligen antes: los acordes dejan lugar a la melodía y la batería (3 voces) */
static uint32_t pb_vcap(void)
{
    uint32_t c = trk_nvoice(&trk[PB_CHORD_TRK]) + pb_bsep, b = VOICE_BUDGET - 3u;   /* (Port 22) + el bajo aparte */
    return c < b ? c : b;
}
/* deja el acorde en cap notas, quitando lo que menos se oye que falta: primero la nota que dobla al bajo, después la
 * quinta justa, la fundamental arriba; si aún sobra, las más agudas que no sean colores pedidos. (0.74) Los colores
 * pedidos (9, 6, 11/#11: keep, un bit por intervalo) nunca se quitan; antes la novena se iba después de la fundamental.
 * Sólo si no queda otra, las de arriba. root: la fundamental (0..11) */
static uint32_t pb_fit(uint8_t *ns, uint32_t n, uint32_t root, uint32_t keep, uint32_t cap)
{
    static const int8_t DROP[3] = {-1, 7, 0};
    uint32_t pass, i, j;
    for (pass = 0; n > cap && pass < 4u; pass++)
        for (i = n; i-- > 1u && n > cap;) {
            uint32_t iv = (ns[i] + 12u - root % 12u) % 12u;
            if (pass == 2u && ns[0] % 12u != root % 12u)
                break;                       /* (Port 22) en una inversión la fundamental de arriba se queda */
            if (pass == 3u ? !((keep >> iv) & 1u) : pass ? iv == (uint32_t)DROP[pass] : ns[i] % 12u == ns[0] % 12u) {
                for (j = i; j + 1u < n; j++)
                    ns[j] = ns[j + 1u];
                n--;
            }
        }
    return n > cap ? cap : n;
}
static uint32_t pb_fit_chord(pv_key key, const pv_chord *c, uint8_t *ns, uint32_t n)
{
    pv_resolved r;
    uint32_t k, keep = 0;
    pv_resolve(key, c, &r);
    pb_fk_of(key, pv_chord_deg(c), r.root_pc, &pa_fk);   /* (0.60) la escala de la línea de bajo: la del último acorde */
    for (k = r.sev ? 4u : 3u; k < r.n; k++)       /* (0.74) los colores pedidos: lo que va después de la tríada y la 7ª */
        keep |= 1u << (r.iv[k] % 12u);
    return pb_fit(ns, n, r.root_pc, keep, pb_vcap());
}

/* el acorde de la blanca con los modificadores de ahora; sólo entran y salen las notas que cambian */
static void pb_voice(pb_held_t *h, int fresh)
{
    pv_chord c;
    uint8_t ns[PV_MAX_NOTES + 1];
    uint32_t n, i, j;
    pb_chord(h->white, &c);
    n = (uint32_t)pv_voice(pb_key(), &c, &pb.vs, ns);
    n = pb_fit_chord(pb_key(), &c, ns, n);
    if (fresh) {
        pb_hwhite = h->white;                /* (0.72) el acorde que «Oír» sigue */
        pb_aw_live();                        /* (0.50) la manera de lo que se toca: la del contexto (pb_live_way) */
        h->arp = (uint8_t)pb_live_arp_ok();
        h->ord = ++pb.ord;
    }
    if (h->arp) {                            /* el ARP pulsa con la canción detenida: él toca la blanca */
        memcpy(h->notes, ns, n);
        h->n = (uint8_t)n;
        h->on = 1;
        pb.last[0] = (uint8_t)n;
        memcpy(pb.last + 1, ns, n);
        pa_live_refresh();
        return;
    }
    if (fresh && pb_as.mode == 1u) {         /* rasgueo: una cuerda tras otra */
        h->btrk = (uint8_t)pb_btrk();
        for (j = 0; j < n; j++)
            pb_off(j ? PB_CHORD_TRK : h->btrk, ns[j]);
        pa_key_strum(ns, n);
        memcpy(h->notes, ns, n);
        h->n = (uint8_t)n;
        h->on = 1;
        pb.last[0] = (uint8_t)n;
        memcpy(pb.last + 1, ns, n);
        return;
    }
    /* (Port 22) el bajo (notes[0]) en su pista: cambia sólo si cambió; arriba, sólo las notas que cambian */
    if (fresh || !h->n || h->notes[0] != ns[0]) {
        if (!fresh && h->n)
            pb_off(h->btrk, h->notes[0]);
        h->btrk = (uint8_t)pb_btrk();
        pb_on(h->btrk, ns[0], PB_VEL_LIVE);
        pb.ons++;
    }
    for (i = 1; !fresh && i < h->n; i++) {
        for (j = 1; j < n && ns[j] != h->notes[i]; j++)
            ;
        if (j == n)
            pb_off(PB_CHORD_TRK, h->notes[i]);
    }
    for (j = 1; j < n; j++) {
        for (i = 1; !fresh && i < h->n && h->notes[i] != ns[j]; i++)
            ;
        if (fresh || i >= h->n) {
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
    uint32_t k, inv = 0;
    pb.mods = pb.lat & PB_LAT_OPEN ? PV_MOD_OPEN : 0;   /* (0.83) */
    for (k = 0; k < 27u; k++)
        if (((cur >> k) & 1u) && pb.kind[k] == 'b') {
            uint32_t i = (uint32_t)pb.idx[k];
            if (i == 3u || i == 4u)              /* (Port 21) inv1, inv2; las dos: la tercera (con séptima) */
                inv |= i - 2u;
            else if (i != PB_PEDAL_KEY || pb.ped_tonic)
                pb.mods |= PB_BLACK_MOD[i];
        }
    pb.inv = (int8_t)inv;
}

/* (Port 21) un acorde a la vez, como en un teclado de acordes: suena la última blanca apretada; al soltarla vuelve la
 * que sigue apretada (la más reciente). Con el FM-1 (matriz con diodos, sin fantasmas) dos blancas juntas son dos
 * teclas de verdad: el legato de una a otra cambia el acorde sin hueco y sin dos acordes encimados */
static void pb_fire(void)                    /* la blanca que esperaba su gracia suena */
{
    uint32_t j, k = pb.gk;
    if (!pb.gpend)
        return;
    pb.gpend = 0;
    pb.rgrace = pb.bgrace = 0;
    pb_release_sustained();                  /* una blanca nueva reemplaza lo sostenido */
    for (j = 0; j < 27u; j++)                /* y al acorde que sonaba: sigue apretada, callada */
        if (pb.held[j].on)
            pb_notes_off(&pb.held[j]);
    pb_voice(&pb.held[k], 1);
    pb_rec_write(&pb.held[k]);
}

static void pb_lat_down(uint32_t i)          /* (0.83) la negra i (abierto o sostén) se aprieta */
{
    uint32_t q = i == PB_PEDAL_KEY;
    pb.lat_t[q] = fm1_ms;
    pb.lat_used &= (uint8_t)~(1u << q);
}
static void pb_lat_up(uint32_t i)            /* ... se suelta: si fue un toque, se pone o se quita */
{
    uint32_t q = i == PB_PEDAL_KEY, m = 1u << q;
    if ((pb.lat_used & m) || fm1_ms - pb.lat_t[q] >= PB_TAP_MS)
        return;
    pb.lat ^= (uint8_t)m;
    pb.lat_toast = (uint8_t)(m | (pb.lat & m ? 4u : 0u));
}
static void pb_key_down(uint32_t k, uint32_t cur)
{
    uint32_t i = (uint32_t)pb.idx[k], j;
    if (pb.kind[k] == 'b' && (i == PB_OPEN_KEY || i == PB_PEDAL_KEY))
        pb_lat_down(i);
    if (pb.kind[k] == 'b') {
        pb.rgrace = 0;                       /* lo que esperaba al soltar otra negra entra ahora, con ésta */
        if (i == PB_PEDAL_KEY) {             /* el sostén sostiene; con SEL, además deja el bajo en la tónica */
            pb.pedal = 1;
            if (pb.shift) {
                pb.shift_used = 1;
                pb.ped_tonic = 1;
                pb.lat_used |= PB_LAT_SUS;   /* (0.83) SEL + sostén no es un toque */
                pb.ped_toast = 1;
                pb_recalc_mods(cur);
                pb_revoice(0);
            }
            return;
        }
        pb_recalc_mods(cur);
        pb_revoice(0);                       /* con una blanca sonando, el modificador la cambia en el acto */
        return;
    }
    pb.lat_used = PB_LAT_OPEN | PB_LAT_SUS;
    if (pb.gpend && pb.gk != k)              /* dos blancas en la misma gracia: suena la primera y la reemplaza ésta */
        pb_fire();
    if (pb.held[k].on)
        pb_notes_off(&pb.held[k]);
    pb.held[k].white = (uint8_t)i;
    pb.gk = (uint8_t)k;
    pb.gpend = 1;
    pb.grace = PB_GRACE;
    for (j = 0; j < 27u; j++)                /* (Port 22) con una negra ya apretada no hay que esperar */
        if (((cur >> j) & 1u) && pb.kind[j] == 'b' && (uint32_t)pb.idx[j] != PB_PEDAL_KEY) {
            pb_fire();
            break;
        }
}

static void pb_key_up(uint32_t k, uint32_t cur)
{
    uint32_t i = (uint32_t)pb.idx[k];
    if (pb.kind[k] == 'b') {
        if (i == PB_OPEN_KEY || i == PB_PEDAL_KEY)
            pb_lat_up(i);
        if (i == PB_PEDAL_KEY) {
            pb.pedal = (pb.lat & PB_LAT_SUS) != 0u;
            if (pb.ped_tonic) {
                pb.ped_tonic = 0;
                pb_recalc_mods(cur);
            }
            pb_revoice(1);
            if (pb.pedal)                    /* (0.83) puesto: lo sostenido sigue */
                return;
            pb_release_sustained();
            return;
        }
        pb_recalc_mods(cur);
        pb.rgrace = PB_RGRACE;               /* el cambio, en un momento: si la blanca se suelta antes, no hay cambio */
        return;
    }
    pb.lat_used = PB_LAT_OPEN | PB_LAT_SUS;
    if (pb.gpend && pb.gk == k)              /* un toque más corto que la gracia: suena igual */
        pb_fire();
    pb.held[k].rec = -1;
    if (!pb.held[k].on)                      /* una blanca callada (otra más nueva manda): nada que soltar */
        return;
    if (pb.pedal) {                          /* sostén apretado: sigue sonando */
        pb.sus[k] = 1;
        return;
    }
    pb_notes_off(&pb.held[k]);
    pb.rgrace = 0;
    pb.bgrace = PB_BGRACE;                   /* (Port 22) vuelve la que sigue apretada, si sigue en 60 ms (al soltar
                                              * dos casi juntas, la otra no alcanza a sonar) */
}
/* la blanca más reciente de las que siguen apretadas, callada, vuelve a sonar */
static void pb_key_back(void)
{
    uint32_t j, best = 27u, cur = pb.prev;
    for (j = 0; j < 27u; j++)
        if (((cur >> j) & 1u) && pb.kind[j] == 'w' && !pb.held[j].on && !pb.sus[j] &&
            (best == 27u || pb.held[j].ord > pb.held[best].ord))
            best = j;
    if (best < 27u)
        pb_voice(&pb.held[best], 1);
}

/* (Port 21) los tiempos de gracia, por bloque de audio */
static void pb_keys_time(uint32_t n)
{
    if (pb.lat_play != pb.playing) {         /* (0.83) con el sostén puesto, PLAY y STOP cortan el acorde que quedó */
        pb.lat_play = pb.playing;
        if (pb.lat & PB_LAT_SUS)
            pb_release_sustained();
    }
    if (pb.gpend) {
        if (pb.grace > n)
            pb.grace -= n;
        else
            pb_fire();
    }
    if (pb.rgrace) {
        if (pb.rgrace > n)
            pb.rgrace -= n;
        else {
            pb.rgrace = 0;
            pb_revoice(1);
        }
    }
    if (pb.bgrace) {
        if (pb.bgrace > n)
            pb.bgrace -= n;
        else {
            pb.bgrace = 0;
            pb_key_back();
        }
    }
}

/* melodía: cada tecla, su nota (F3 + semitonos, por la octava); con la escala fija, a la escala de la tonalidad.
 * (Port 30) Con REC en LOOP, además se graba (pibot_loop.c) */
static void pl_rec_on(uint32_t k, uint32_t note);
static void pl_rec_off(uint32_t k);
/* (Port 38) el teclado en melodía toca siempre por la pista de la melodía; el loop suena con el mismo instrumento
 * (pl_snd_apply copia la pista) */
/* (0.59) el teclado en bajo: una nota a la vez, F1 + semitonos (el rango del bajo de los acordes, C2..B2, queda en el
 * medio), por la pista del bajo; la escala fija vale igual. El loop no lo graba */
#define PB_KB_MEL 1u
#define PB_KB_BASS 2u
/* (0.60) la toma de la línea de bajo (pb_bt, arriba). Ahora en semicorcheas (0.72; eran corcheas) desde su comienzo, a
 * la más cercana; -1 en la cuenta. Con la canción, t16 es su semicorchea y pb.acc lo que pasó desde ella */
static int32_t pb_bt_now16(void)
{
    int32_t s = (int32_t)pb_bt.s16, ps = pb_bt.t16 * s + (int32_t)(pb_bt.own ? pb_bt.acc : pb.acc);
    return ps < -s ? -1 : (ps + s / 2) / s;
}
static void pb_bt_fill(int32_t to)           /* la nota sostenida sigue hasta la corchea to */
{
    int32_t j;
    for (j = pb_bt.he + 1; j < to && j < (int32_t)pb_bt.len; j++)
        if (pb_bt.st[j] == PB_BF_REST)
            pb_bt.st[j] = PB_BF_HOLD;
}
static void pb_bt_end(void)                  /* termina: si se tocó algo, queda en su línea */
{
    if (!pb_bt.on)
        return;
    pb_bt.on = 0;
    if (pb_bt.hk < 27u)
        pb_bt_fill((int32_t)pb_bt.len);
    pb_bt.hk = 27;
    pb_bt.res = 2;
    if (pb_bt.any) {
        pb_figs[pb_bt.fig].len = pb_bt.len;
        memcpy(pb_figs[pb_bt.fig].st, pb_bt.st, sizeof pb_bt.st);
        memset(pb_figs[pb_bt.fig].vel, PB_BF_VEL, sizeof pb_figs[0].vel);   /* (0.72) la fuerza, después en el rollo */
        pb_bt.res = 1;
    }
    pa_bass();                               /* el bajo del ARP vuelve (la línea, desde su próxima corchea) */
}
/* (0.61) SEL + REC durante la toma: se cancela, la línea queda como estaba */
static void pb_bt_cancel(void)
{
    if (!pb_bt.on)
        return;
    pb_bt.on = 0;
    pb_bt.hk = 27;
    pb_bt.res = 0;
    pa_bass();
}
/* REC con el teclado en bajo (o en ARP P3): graba la línea f (0..7), sobre lo que suena */
static void pb_bt_arm(uint32_t f)
{
    uint32_t bar = (uint32_t)pv_meter_bar(pb_meter());
    memset(&pb_bt, 0, sizeof pb_bt);
    pb_bt.fig = (uint8_t)(f % PB_NFIG);
    pb_bt.keep = pb_figs[pb_bt.fig];
    pb_bt.len = (uint8_t)pb_fig_per(&pb_figs[pb_bt.fig]);   /* (0.72) sus compases (ARP P3, K4) */
    pb_bt.hk = 27;
    pb_bt.own = (uint8_t)!pb.playing;
    pb_bt.s16 = beat_samples() / 4u;
    if (pb_bt.own) {                         /* la cuenta, con su reloj: el primer clic ya */
        pb_bt.t16 = -(int32_t)((pb.countin ? pb.countin : 1u) * bar) - 1;
        pb_bt.acc = pb_bt.s16;
    } else                                   /* con la canción: espera el próximo compás */
        pb_bt.t16 = (int32_t)(pb.pl.lpos % bar) - (int32_t)bar;
    pb_bt.on = 1;
    pa_bass();                               /* el bajo del ARP calla durante la toma */
}
/* una semicorchea de la toma con la canción (pb_tick) */
static void pb_bt_songtick(void)
{
    uint32_t bar = pb_bt.len, pos = pb.pl.lpos % (uint32_t)pv_meter_bar(pb_meter());
    if (pb_bt.on == 1u) {
        pb_bt.t16 = (int32_t)pos - (int32_t)pv_meter_bar(pb_meter());
        if (pos == 0u) {
            pb_bt.t16 = 0;
            pb_bt.on = 2;
        }
    } else if (++pb_bt.t16 >= (int32_t)bar)
        pb_bt_end();
}
/* cada bloque: con la canción detenida, su reloj y su metrónomo; la canción arrancó o paró: termina */
static void pb_bt_block(uint32_t n, uint32_t s16)
{
    int32_t bar = (int32_t)pb_bt.len, cl = pb_meter() == PV_M68 ? 6 : 4, b16 = pv_meter_bar(pb_meter());
    if (!pb_bt.on)
        return;
    if (pb_bt.own ? song.playing : !pb.playing) {
        pb_bt_end();
        return;
    }
    if (!pb_bt.own)
        return;
    pb_bt.s16 = s16;
    pb_bt.acc += n;
    while (pb_bt.on && pb_bt.acc >= s16) {
        int32_t t = ++pb_bt.t16, m = (t % bar + bar) % bar;
        pb_bt.acc -= s16;
        if (t >= bar) {
            pb_bt_end();
            break;
        }
        if (m % cl == 0) {
            click_req = m % (b16 ? b16 : 16) == 0 ? 2u : 1u;   /* (0.72) cada compás, acentuado */
            pb_bt.clk++;
        }
        if (t >= 0)
            pb_bt.on = 2;
    }
}
/* una tecla del bajo durante la toma: su nota en su corchea, como grado desde el acorde que suena (sin acorde: desde la
 * tónica); la nota sigue hasta que se suelta o empieza otra */
static void pb_bt_key(uint32_t k, int32_t n, int down)
{
    int32_t e;
    if (!pb_bt.on)
        return;
    e = pb_bt_now16();
    if (!down) {
        if (k == pb_bt.hk) {
            pb_bt_fill(e);
            pb_bt.hk = 27;
        }
        return;
    }
    if (e < 0 || e >= (int32_t)pb_bt.len)
        return;
    if (pb_bt.hk < 27u)
        pb_bt_fill(e);
    {
        pb_fkey f = pa_fk;
        if (!pa.n) {
            pv_key K = pb_key();
            pb_fk_of(K, 0, K.tonic, &f);
        }
        pb_bt.st[e] = (uint8_t)pb_bf_of(&f, n);
    }
    pb_bt.he = (int8_t)e;
    pb_bt.hk = (uint8_t)k;
    pb_bt.any = 1;
}
static uint32_t pb_mel_trk(void) { return pb.mel == PB_KB_BASS ? pb_btrk() : PB_MEL_TRK; }
/* (0.79) la nota de la tecla k (0..26) en melodía o en bajo. «piano» (pb.lock 0): como un teclado, fa a sol. «scale»
 * (pb.lock 1; antes de la 0.79 corría cada nota a la escala): las blancas, la escala de lo que suena (pb_key: sonando,
 * la sección que suena; en SEQ, la de la sección), desde su tónica (la primera en o sobre el fa de abajo); las negras,
 * de a cinco por octava, las cinco notas que quedan fuera, en orden. Así cualquier blanca va con la progresión */
static int32_t pb_kb_note(uint32_t k)
{
    int32_t lo = pb.mel == PB_KB_BASS ? 29 + 12 * pb.boct : 53 + 12 * pb.oct, t0, i;
    pv_key K;
    const uint8_t *sc;
    if (!pb.lock)
        return lo + (int32_t)k;
    K = pb_key();
    sc = pv_scale(K.mode);
    t0 = lo + ((int32_t)(K.tonic % 12u) - lo % 12 + 24) % 12;
    i = pb.idx[k];
    if (pb.kind[k] == 'w')
        return t0 + 12 * (i / 7) + sc[i % 7];
    {
        int32_t r = i % 5, s, j, n = 0;
        for (s = 1; s < 12; s++) {                /* la r-ésima nota fuera de la escala */
            for (j = 0; j < 7 && sc[j] != s; j++)
                ;
            if (j == 7 && n++ == r)
                break;
        }
        return t0 + 12 * (i / 5) + s;
    }
}
static void pb_mel_off(uint32_t k) { pb_off(pb.meltrk[k], pb.melnote[k]); }
static void pb_mel_keys(uint32_t cur, uint32_t ch)
{
    uint32_t k, j, bass = pb.mel == PB_KB_BASS;
    for (k = 0; k < 27u; k++) {
        if (!((ch >> k) & 1u))
            continue;
        if ((cur >> k) & 1u) {
            int32_t n = pb_kb_note(k);
            n = n < 0 ? 0 : n > 127 ? 127 : n;
            for (j = 0; j < 27u; j++)                /* (0.59) el bajo, de a una: la nueva corta a la anterior */
                if (pb.melnote[j] && (j == k || bass)) {
                    pb_mel_off(j);
                    pb.melnote[j] = 0;
                }
            pb.melnote[k] = (uint8_t)n;
            pb.meltrk[k] = (uint8_t)pb_mel_trk();
            pb_on(pb.meltrk[k], (uint32_t)n, PB_VEL_MEL);
            if (!bass) {
                pl_rec_on(k, (uint32_t)n);
                pb_lfo_retrig(1);
            } else
                pb_bt_key(k, n, 1);          /* (0.60) */
            pb.ons++;
            pb.last[0] = 1;
            pb.last[1] = (uint8_t)n;
        } else if (pb.melnote[k]) {
            pb_mel_off(k);
            pb.melnote[k] = 0;
            if (!bass)
                pl_rec_off(k);
            else
                pb_bt_key(k, 0, 0);
        }
    }
}
/* soltar todo lo que suena desde el teclado (al cambiar de modo, pánico) */
static void pb_keys_off(void)
{
    uint32_t k;
    pb.gpend = 0;
    pb.rgrace = pb.bgrace = 0;
    for (k = 0; k < 27u; k++) {
        pb.sus[k] = 0;
        if (pb.held[k].on)
            pb_notes_off(&pb.held[k]);
        pb.held[k].rec = -1;
        if (pb.melnote[k]) {
            pb_mel_off(k);
            pb.melnote[k] = 0;
            pl_rec_off(k);
        }
    }
    /* (0.80) y lo que dejan las negras: una negra que se suelta en otro modo no le llega a los acordes; el sostén se
     * quedaba prendido (lo que se soltaba sonaba hasta el acorde siguiente) y un color (7, sus4…) seguía en todos */
    pb.pedal = pb.ped_tonic = 0;
    pb.lat &= (uint8_t)~PB_LAT_SUS;          /* (0.83) el sostén puesto se quita; abierto queda (no suena solo) */
    pb.lat_used = PB_LAT_OPEN | PB_LAT_SUS;  /* (una negra que siga apretada ya no es un toque) */
    pb.mods = pb.lat & PB_LAT_OPEN ? PV_MOD_OPEN : 0;
    pb.inv = 0;
}
static void pb_set_mel(uint32_t on)
{
    if (on != PB_KB_BASS)
        pb_bt_end();                         /* (0.60) la toma del bajo termina con el modo */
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
    if (pb.rhold || pb.rmask) {              /* (0.64) con REC mantenido, las teclas eligen y no suenan (tampoco al soltarlas) */
        uint32_t on = ch & cur, sw;
        if (pb.rhold) {
            for (k = 0; k < 27u && !pb.rpick; k++)
                if (((on >> k) & 1u) && pb.kind[k] == 'w' && pb.idx[k] < 5)
                    pb.rpick = (uint8_t)(pb.idx[k] + 1);
            pb.rmask |= on;
        }
        sw = pb.rmask;
        pb.rmask &= cur;
        pb.prev = cur;
        ch &= ~sw;
        cur &= ~sw;
        if (!ch)
            return;
    }
    if (pb.mel) {
        pb_mel_keys(cur, ch);
        pb.prev = fm1_in.notes & ((1u << 27) - 1u);
        return;
    }
    for (k = 0; k < 27u; k++)                /* primero las negras: el modificador vale para la blanca del mismo bloque */
        if (((ch >> k) & 1u) && pb.kind[k] == 'b')
            ((cur >> k) & 1u) ? pb_key_down(k, cur) : pb_key_up(k, cur);
    for (k = 0; k < 27u; k++)
        if (((ch >> k) & 1u) && pb.kind[k] == 'w')
            ((cur >> k) & 1u) ? pb_key_down(k, cur) : pb_key_up(k, cur);
    pb.prev = fm1_in.notes & ((1u << 27) - 1u);
}

/* ------------------------------------------------------- el kit (EDIT P3) --- */
/* el kit de la batería: 0 el que sugiere el estilo de la parte (pv_drum_kit), 1..PV_NKIT uno para todas. Los kits de
 * πbot como KIT del motor DRUM de Skiff (eng_drum.c): acústica STD, 808 80, lo-fi 77, cuarto DEEP, escobillas TIGHT,
 * electro 10, tambores PERC */
static const uint8_t PB_KIT_DK[PV_NKIT] = {DK_STD, DK_80, DK_77, DK_DEEP, DK_TIGHT, DK_10, DK_PERC};
static uint8_t pb_kit;
static uint32_t pb_kit_now(uint32_t style)
{
    return pb_kit ? (pb_kit - 1u) % PV_NKIT : style ? (uint32_t)pv_drum_kit((int)style) % PV_NKIT : 0u;
}
static void pb_drum_kit(uint32_t style)      /* antes de tocar la batería de ese estilo */
{
    trk[PB_DRUM_TRK].p[P_E0] = PB_KIT_DK[pb_kit_now(style)];
}

/* ------------------------------------------------------------ la canción --- */
/* (Port 30) el LOOP: pibot_loop.c, incluido después */
static void pl_tick(void);
static void pl_stop(void);
static void pl_block(uint32_t n);
static void pl_boot(void);
static void pb_song_off(void)
{
    uint32_t i;
    pl_stop();
    pb_dyn = 100u;
    if (!pa.live)
        pa_stop();
    pb.nup = 0;
    for (i = 0; i < PV_NDV; i++)
        if (pb.dr[i]) {
            trk_note_off(&trk[PB_DRUM_TRK], PB_GM[i]);
            pb.dr[i] = 0;
        }
}

static uint32_t pb_click_len(void) { return pb_meter() == PV_M68 ? 6u : 4u; }   /* el tiempo, en semicorcheas */
static void pb_tick(void)
{
    uint8_t vel[PV_NDV];
    uint32_t i;
    int ev = pv_player_tick(&pb.pl), m;
    /* el metrónomo: el primero del compás, más agudo. (0.49) Cuenta desde el comienzo de la vuelta de la sección que
     * suena, con su métrica: al pasar a una sección de otra métrica, el compás vuelve a empezar */
    if ((pb.metro || pb_bt.on) && pb.pl.playing && pb.pl.lpos % pb_click_len() == 0u)   /* (0.60) y en la toma del bajo */
        click_req = pb.pl.lpos % (uint32_t)pv_meter_bar(pb_meter()) == 0u ? 2u : 1u;
    pb.tickn++;
    if (pb_bt.on && !pb_bt.own)              /* (0.60) la toma del bajo, con la canción */
        pb_bt_songtick();
    if (ev & PV_EV_STOP) {                   /* la canción terminó (FINAL: detiene): Skiff para también */
        pb_song_off();
        pb.playing = 0;
        transport_req = 2;
        return;
    }
    pl_tick();                               /* (Port 30) el LOOP: sus notas de esta semicorchea */
    if (ev & PV_EV_CHORD) {                  /* acorde nuevo: suelta el anterior, el ARP toca el nuevo */
        static const uint8_t EN[4] = {100, 84, 114, 100};   /* (Port 22) media, suave, fuerte */
        uint32_t e = (pb.song.part[pb.pl.part % PV_MAX_PARTS].drum & PV_DRUM_ENERGY) >> PV_DRUM_ESHIFT;
        pb_dyn = EN[e & 3u] + (pb.pl.lpos % (uint32_t)pv_meter_bar(pb_meter()) == 0u ? 6u : 0u);
        memcpy(pb.up, pb.pl.notes, pb.pl.nnotes);
        pb.nup = (uint8_t)pb_fit_chord(pb.pl.cur_key, &pb.pl.cur, pb.up, pb.pl.nnotes);   /* (Port 21) */
        {
            uint32_t pg = pb.pl.solo >= 0 ? (uint32_t)pb.pl.solo : pb.song.part[pb.pl.part % PV_MAX_PARTS].prog;
            pb_aw = (uint8_t)pb_way_of(pg, &pb.pl.cur);   /* (0.50) cómo se toca: el del acorde o el de su sección */
            pb_al = (uint8_t)pb_line_of(pg, &pb.pl.cur);  /* (0.60) y su línea de bajo */
        }
        pa_chord(pb.up, pb.nup, 0);
        if (pb_arp_rhy(&pb_as))              /* (0.51) el ritmo sigue el compás de la sección, no el comienzo del acorde */
            pa.i = pb.pl.lpos;
        pa_fig_sync(pb.pl.lpos);             /* (0.60) la línea de bajo también; (0.72) desde la sección (dos compases) */
        pb.last[0] = pb.nup;
        memcpy(pb.last + 1, pb.up, pb.nup);
        pb.chords++;
    }
    for (i = 0; i < PV_NDV; i++)
        if (pb.dr[i]) {
            trk_note_off(&trk[PB_DRUM_TRK], PB_GM[i]);
            pb.dr[i] = 0;
        }
    pb_drum_kit(pb.song.part[pb.pl.part].drum & PV_DRUM_STYLE);
    m = pv_player_drum(&pb.pl, vel);
    for (i = 0; i < PV_NDV; i++)
        if (m & (1 << i)) {
            trk_note_on(&trk[PB_DRUM_TRK], PB_GM[i], vel[i]);
            pb.dr[i] = 1;
            pb.hits++;
        }
}

/* (0.52) REC TIEMPO: la toma lleva su reloj, con el metrónomo siempre (también si está apagado en GLO); la sección no
 * suena, sólo lo que se toca. Devuelve 1 si la toma está corriendo */
static void pb_tk_stop(void)
{
    pb_tk_end();
    if (song.playing)
        transport_req = 2;
    pb.nostart = 1;
}
static int pb_tk_block(uint32_t n, uint32_t s16)
{
    int want = song.playing && pb.rec == PB_REC_TIME && pb.seq && !pb.seqnew && !pb.nostart;
    if (!pb_tk.on) {
        if (!want || pb.playing)
            return 0;
        pb_tk_start(s16);
    } else if (!want || pb.sprog != pb_tk.prog) {
        pb_tk_stop();
        return 1;
    }
    pb_tk.s16 = s16;
    pb_tk.acc += n;
    while (pb_tk.on && pb_tk.acc >= s16) {
        pv_prog *P = &pb.song.prog[pb_tk.prog];
        int32_t t = pb_tk.t16++, bar = pv_meter_bar(pv_pmeter(P)), m = (t % bar + bar) % bar;
        pb_tk.acc -= s16;
        if (m % (int32_t)pb_click_len() == 0) {
            click_req = m == 0 ? 2u : 1u;
            pb_tk.clk++;
        }
        if (t < 0)
            continue;
        pb_tk.on = 2;
        if (P->n && !(t & 1)) {              /* el último acorde crece mientras suena */
            int32_t e = t / 2 - (int32_t)pb_tk.on8 + 1;
            if (e > 255)
                pb_tk_stop();
            else if (e > (int32_t)P->ch[P->n - 1].mul)
                P->ch[P->n - 1].mul = (uint8_t)e;
        }
    }
    return 1;
}

/* PLAY y STOP son los de Skiff (song.playing): πbot sigue su transporte */
static void pb_transport(uint32_t n)
{
    uint32_t s16 = beat_samples() / 4u;      /* muestras por semicorchea (la negra de Skiff: múltiplo de 24) */
    uint32_t beat = s16 * pb_click_len(), per = (uint32_t)pv_meter_bar(pb_meter()) / pb_click_len();
    if (!song.playing)
        pb.nostart = pb.cin_run = 0;
    pb_bt_block(n, s16);                     /* (0.60) */
    if (pb_tk_block(n, s16))
        return;
    if (song.playing && !pb.playing && !pb.nostart && pb.countin) {   /* la cuenta de entrada: 1 o 2 compases */
        if (!pb.cin_run) {
            pb.cin_run = 1;
            pb.cin_left = (uint8_t)(pb.countin * per);
            pb.cin_i = 0;
            pb.cin_acc = beat;
            pb.cin_toast = 1;
        }
        if (pb.cin_left || pb.cin_acc < beat) {
            if (pb.cin_left && pb.cin_acc >= beat) {
                pb.cin_acc -= beat;
                click_req = pb.cin_i % per == 0u ? 2u : 1u;
                pb.cin_i++;
                pb.cin_left--;
            }
            pb.cin_acc += n;
            return;
        }
    }
    if (song.playing && !pb.playing && !pb.nostart) {
        pb.cin_run = 0;
        pb.tickn = 0;
        if (pb.seq && !pb.seqnew)            /* en SEQ, PLAY toca la sección sola, en loop (w_play_solo) */
            pv_player_start_solo(&pb.pl, &pb.song, pb.sprog, pb_seq_key());
        else
            pv_player_start(&pb.pl, &pb.song, pb.part);
        pb.playing = 1;
        pb_lfo_play();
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
    uint32_t s16 = beat_samples() / 4u, bar = (uint32_t)pv_meter_bar(pb_meter()), v;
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
        pb_drum_kit(pb_aud.style);
        m = pv_drum_hits_m(pb_aud.style, pb_aud.seed, pb_aud.en, pb_meter(), pb_aud.i, (int)(4u * bar), 0,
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

/* PLAY y STOP desde πbot (cargar una canción): para ya, y no vuelve a arrancar hasta que Skiff haya parado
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
    pb.cin_run = 0;
    pb_tk_end();                             /* (0.52) la toma de REC TIEMPO se cierra ya (antes de deshacer, cargar…) */
}

/* (0.60) también con una línea de bajo: el ARP toca la blanca para que la línea suene */
static int pb_live_arp_ok(void) { return (pb_arp_pulsed() || pa_fig()) && !pb.playing; }
static void pb_aw_live(void)                 /* (0.50) con la canción detenida, la manera del contexto */
{
    if (!pb.playing) {
        pb_aw = (uint8_t)pb_live_way();
        pb_al = (uint8_t)pb_live_line();     /* (0.60) y su línea de bajo */
    }
}
/* pánico (SEL + PLAY): todo en silencio, la canción, la audición y el teclado */
static void pb_panic(void)
{
    uint32_t t, n;
    pb_stop_now();
    pb_aud.on = 0;
    pb_keys_off();
    pa.nq = pa.n = pa.live = pa.nhold = pa.bass = 0;   /* el ARP: nada pendiente */
    for (t = 0; t < 4u; t++)
        for (n = 0; n < 128u; n++)
            trk_note_off(&trk[t], n);
}

/* ---------------------------------------------------------- FX de πbot --- */
/* lo que el prototipo tiene y Skiff no (fx.c los llama desde fx_buses, en el audio):
 * - cinta: el delay MONO de Skiff (la misma línea, dly_buf, y su índice: pasar de uno a otro no deja basura) leído
 *   entre muestras con un vaivén de 0,55 Hz (±2,5 ms, el wow del prototipo), el tono más oscuro y una saturación suave
 *   dentro de la realimentación (ganancia 1 en señal chica: la vuelta no se dispara);
 * - pre-delay: una línea antes de la reverb, a media velocidad (como HALL: 4096 muestras de 22,05 kHz, 8 KB), hasta
 *   180 ms; siempre escribe (al encenderlo no sale sonido viejo);
 * - shimmer: HALL con su cola por un transpositor de octava (dos lecturas que se acortan a una muestra por muestra, en
 *   contrafase, con ventana triangular; 2048 muestras, 4 KB) que vuelve a entrar a la reverb a 0,28 con un techo, el
 *   bloque siguiente (como el prototipo: shIn → shFB → rPre);
 * - ensamble: tres voces de chorus sobre la línea del chorus de Skiff (cho_buf), a un tercio de ciclo una de otra, con
 *   un vibrato rápido encima; con el delay en estéreo o ping-pong, abiertas a los lados */
#define PB_PRE_LEN 4096u
#define PB_SH_LEN 2048u
static int16_t pb_pre_buf[PB_PRE_LEN] PB_POOL;
static int16_t pb_sh_buf[PB_SH_LEN] PB_POOL;
static int32_t pb_rin[CTL], pb_wet0[CTL], pb_sh_fb[CTL];
static struct { uint32_t w, odd, sh_w, sh_ph, ens_ph, tape_ph; int32_t acc; } pb_fxs_st;

static const int32_t *pb_rev_in(const int32_t *in, uint32_t n)
{
    uint32_t i, D = pb_fxx.pre, sh = pb_fxx.shim;
    for (i = 0; i < n; i++) {
        int32_t x = in[i], y = x;
        pb_fxs_st.acc += x;                      /* la línea: de a dos muestras, su promedio (a la mitad: margen) */
        if (pb_fxs_st.odd) {
            pb_pre_buf[pb_fxs_st.w & (PB_PRE_LEN - 1u)] = (int16_t)clamp(pb_fxs_st.acc >> 2, -32767, 32767);
            pb_fxs_st.w++;
            pb_fxs_st.acc = 0;
        }
        pb_fxs_st.odd ^= 1u;
        if (D) {
            uint32_t p = (pb_fxs_st.w << 1) + pb_fxs_st.odd - D - 2u, k = p >> 1;
            int32_t a = pb_pre_buf[k & (PB_PRE_LEN - 1u)], b = pb_pre_buf[(k + 1u) & (PB_PRE_LEN - 1u)];
            y = ((p & 1u) ? (a + b) >> 1 : a) * 2;
        }
        pb_rin[i] = y + (sh ? pb_sh_fb[i] : 0);
    }
    return D || sh ? pb_rin : in;
}
static void pb_rev_mark(const int32_t *wet, uint32_t n)
{
    uint32_t i;
    if (pb_fxx.shim)
        for (i = 0; i < n; i++)
            pb_wet0[i] = wet[i];
}
static void pb_rev_after(const int32_t *wet, uint32_t n)
{
    uint32_t i, L = PB_SH_LEN - 1u;
    if (!pb_fxx.shim) {
        for (i = 0; i < n; i++)
            pb_sh_fb[i] = 0;
        return;
    }
    for (i = 0; i < n; i++) {
        uint32_t d1, d2, w = pb_fxs_st.sh_w;
        int32_t w1, w2, y;
        pb_sh_buf[w & (PB_SH_LEN - 1u)] = (int16_t)clamp((wet[i] - pb_wet0[i]) >> 1, -32767, 32767);   /* la cola */
        pb_fxs_st.sh_ph = (pb_fxs_st.sh_ph + 1u) % L;
        d1 = L - pb_fxs_st.sh_ph;                /* 2047 .. 1: se acorta una muestra por muestra = una octava arriba */
        d2 = (d1 + L / 2u) % L + 1u;
        w1 = (int32_t)(d1 * 65534u / L) - 32767;  /* triangular: 0 en las puntas (el salto de la lectura) */
        w1 = 32767 - (w1 < 0 ? -w1 : w1);
        w2 = 32767 - w1;
        y = (pb_sh_buf[(w - d1) & (PB_SH_LEN - 1u)] * w1 + pb_sh_buf[(w - d2) & (PB_SH_LEN - 1u)] * w2) >> 15;
        pb_fxs_st.sh_w++;
        pb_sh_fb[i] = clamp((y * 2 * 9175) >> 15, -8000, 8000);   /* 0,28, con techo */
    }
}
static void pb_ens(const int32_t *cho_in, int32_t *wet, int32_t *sd, uint32_t n, uint32_t cinc)
{
    uint32_t i, k;
    int32_t fb = song.g[G_CFDBK] * 240, depth = song.g[G_CDEPTH];
    for (i = 0; i < n; i++) {
        int32_t y[3], m;
        cho_buf[fx.cho_w & (CHO_LEN - 1u)] = (int16_t)clamp((cho_in[i] >> 1) + mulq15(fx.cho_y, fb), -32768, 32767);
        fx.cho_ph += cinc;
        pb_fxs_st.ens_ph += 625000u;             /* ~6,4 Hz */
        for (k = 0; k < 3u; k++) {
            uint32_t o = k * 0x55555555u;
            int32_t r = (400 << 8) + ((osc_sine(fx.cho_ph + o) + 32768) * depth * 6 >> 8) +
                        ((osc_sine(pb_fxs_st.ens_ph + o) + 32768) * (depth + 8) >> 9);
            y[k] = cho_read(r);
        }
        m = ((y[0] + y[1] + y[2]) * 10923) >> 15;
        if (sd)
            sd[i] += (y[0] - y[2]) >> 1;
        fx.cho_y = m;
        fx.cho_w++;
        wet[i] = m << 1;
    }
}
static void pb_dly_tape(const int32_t *in, int32_t *wet, uint32_t n, int32_t fb, int32_t col, int32_t dmix)
{
    uint32_t i, dl = delay_samples();
    int32_t c2 = col * 9 / 16;                   /* más oscura */
    for (i = 0; i < n; i++) {
        int32_t r, f, x, c0, c1, s;
        uint32_t ri;
        pb_fxs_st.tape_ph += 53570u;             /* 0,55 Hz */
        r = clamp((int32_t)(dl << 8) + ((osc_sine(pb_fxs_st.tape_ph) * 110) >> 7), 256, (int32_t)((DLY_LEN - 2u) << 8));
        ri = (uint32_t)r >> 8;
        f = r & 255;
        c0 = dly_buf[(fx.dly_w - ri) & (DLY_LEN - 1u)];
        c1 = dly_buf[(fx.dly_w - ri - 1u) & (DLY_LEN - 1u)];
        x = c0 + (((c1 - c0) * f) >> 8);
        fx.dly_lp += mulq15(x - fx.dly_lp, c2);
        s = softclip22(fx.dly_lp * 128) >> 7;    /* la cinta se satura */
        dly_buf[fx.dly_w & (DLY_LEN - 1u)] = (int16_t)clamp((in[i] >> 1) + mulq15(s, fb), -32768, 32767);
        fx.dly_w++;
        wet[i] += mulq15(x << 1, dmix);
    }
}

/* los tipos de FX como los muestra πbot, cada uno con lo de Skiff que lo hace: delay mono, estéreo, ping-pong, cinta
 * (MONO + pb_dly_tape) · reverb sala, resorte, hall, shimmer (HALL + el transpositor) · modulación chorus, flanger,
 * phaser, ensamble (CHORUS + pb_ens) · pre-delay 0..100 (0..180 ms) */
static int16_t pb_fxs[4];
static void pb_fx_apply(void)                    /* (fuera del audio) */
{
    static const uint8_t DM[4] = {DM_MONO, DM_STEREO, DM_PING, DM_MONO}, RT[4] = {0, 1, 2, 2}, CM[4] = {0, 1, 2, 0};
    uint32_t i;
    for (i = 0; i < 3u; i++)
        pb_fxs[i] = (int16_t)(pb_fxs[i] & 3);
    pb_fxs[3] = (int16_t)clamp(pb_fxs[3], 0, 100);
    song.g[G_DMODE] = DM[pb_fxs[0]];
    song.g[G_RTYPE] = RT[pb_fxs[1]];
    song.g[G_CMODE] = CM[pb_fxs[2]];
    pb_fxx.tape = pb_fxs[0] == 3;
    pb_fxx.shim = pb_fxs[1] == 3;
    pb_fxx.ens = pb_fxs[2] == 3;
    pb_fxx.pre = (uint16_t)(pb_fxs[3] * 7938 / 100);
}
static void pb_fx_from_g(void)                   /* lo que Skiff tiene puesto, sin lo de πbot */
{
    pb_fxs[0] = (int16_t)(song.g[G_DMODE] <= DM_PING ? song.g[G_DMODE] : DM_MONO);
    pb_fxs[1] = (int16_t)(song.g[G_RTYPE] % 3);
    pb_fxs[2] = (int16_t)(song.g[G_CMODE] % 3);
    pb_fxs[3] = 0;
    pb_fx_apply();
}

/* ------------------------------------------------------------- MASTER --- */
/* FX P4 master, como el prototipo (MST): a toda la mezcla, al final. Filtro DJ: el de Skiff (perform.c, la perilla
 * FILTER de su capa FX: perf_k[0]); brillo, saturación y compresión no los tiene Skiff: van aquí, muestra por muestra,
 * en master_out (fx.c), antes de su limitador. Todo en 0: no se toca nada (el sonido de siempre, bit a bit).
 * pb_mst: filtro −50..50 (− pasa bajos, + pasa altos), saturación 0..100, compresión 0..100, brillo −50..50 */
static int16_t pb_mst[4];
static struct { int32_t lp[2], env; } pb_mx;
static void pb_mst_apply(void) { perf_k[0] = (int16_t)(pb_mst[0] * 2); }   /* (fuera del audio) */
static inline __attribute__((always_inline)) void pb_mst_px(int32_t *l, int32_t *r)   /* Q22, en master_out */
{
    int32_t x[2], c, sat = pb_mst[1], cmp = pb_mst[2], bri = pb_mst[3], a, k;
    if (!(sat | cmp | bri))
        return;
    x[0] = *l >> 7;                              /* a Q15 */
    x[1] = *r >> 7;
    for (c = 0; c < 2; c++) {
        if (bri) {                               /* brillo: lo de arriba de ~3 kHz, +6 dB a +50, −6 dB a −50 */
            pb_mx.lp[c] += ((x[c] - pb_mx.lp[c]) * 11469) >> 15;
            k = bri > 0 ? bri * 4096 / 50 : bri * 2048 / 50;
            x[c] += ((x[c] - pb_mx.lp[c]) * k) >> 12;
        }
        if (sat) {                               /* saturación: más entrada a la curva suave (hasta 4x), y de vuelta */
            int32_t g = 4096 + sat * 123, mk = 4096 * 100 / (100 + sat * 2);
            x[c] = ((softclip22(clamp(x[c], -65535, 65535) * g >> 5) >> 7) * mk) >> 12;
        }
    }
    if (cmp) {                                   /* compresión: 4:1 sobre un umbral que baja hasta −10 dB; recupera */
        int32_t T = 32767 - cmp * 229, g = 32767, mk = 4096 + cmp * 33;
        a = x[0] < 0 ? -x[0] : x[0];
        k = x[1] < 0 ? -x[1] : x[1];
        a = a > k ? a : k;
        if (a > pb_mx.env)
            pb_mx.env += (a - pb_mx.env) >> 6;   /* ~1.5 ms */
        else
            pb_mx.env -= pb_mx.env >> 13;        /* ~0.2 s */
        if (pb_mx.env > T)
            g = (int32_t)(((int64_t)(T + (pb_mx.env - T) / 4) << 15) / pb_mx.env);
        g = (g * mk) >> 12;
        x[0] = (int32_t)(((int64_t)x[0] * g) >> 15);
        x[1] = (int32_t)(((int64_t)x[1] * g) >> 15);
    }
    *l = x[0] * 128;
    *r = x[1] * 128;
}

/* ---------------------------------------------------------------- LFO --- */
/* dos LFO, como el prototipo (LFOS): forma, velocidad en compases o figuras, profundidad (0 = apagada), destino,
 * instrumento y fase. Skiff tiene una LFO por pista y ninguna sigue al compás de πbot ni vuelve a empezar con el
 * acorde, así que la señal se calcula aquí, una vez por bloque, y entra a cada pista por su matriz de modulación:
 * dos fuentes nuevas, PB1 y PB2 (mod.c, pb_msrc), en un lugar de la matriz que πbot pone y saca (pb_lfo_slots).
 * Corte, afinación y paneo suben y bajan; volumen, eco y espacio bajan desde el nivel puesto (el "uni" del prototipo) */
/* tgt: (0.70) a qué canales va, uno por bit (PB_LT_*); antes 0 acordes, 1 melodía, 2 batería, 3 todos */
typedef struct { uint8_t shape, rate, depth, dest, tgt, sync; } pb_lfoset;
#define PB_LT_CHORD 1u
#define PB_LT_MEL 2u                             /* (y el loop) */
#define PB_LT_DRUM 4u
#define PB_LT_BASS 8u
#define PB_LT_ALL 15u
enum { PB_LD_CUT, PB_LD_VOL, PB_LD_PIT, PB_LD_PAN, PB_LD_DLY, PB_LD_REV, PB_NLD };
#define PB_NLRATE 15u
static const pb_lfoset PB_LFO0[2] = {{0, 4, 0, 0, PB_LT_CHORD, 1}, {1, 8, 0, 1, PB_LT_MEL, 1}};
static pb_lfoset pb_lfo[2] = {{0, 4, 0, 0, PB_LT_CHORD, 1}, {1, 8, 0, 1, PB_LT_MEL, 1}};
/* el período en doceavos de negra; los de compases (0..4) por 16 semicorcheas: se escalan al compás de la métrica */
static const uint16_t PB_LFO_T12[PB_NLRATE] = {768, 384, 192, 96, 48, 36, 24, 18, 12, 9, 8, 6, 4, 3, 2};
/* por destino: el de la matriz y su AMT. Corte: AMT 36 = ±36 pasos de corte = ±3 octavas (CUTOFF_HZ, 12 por octava).
 * Afinación: AMT 3 a fondo = ±9/16 de semitono; la fuente va por 8/9: ±50 cents. Paneo: AMT 32 = todo el rango.
 * Volumen (AMP) y envíos con AMT −64: la fuente (0..1) baja desde el nivel puesto */
static const uint8_t PB_LFO_MD[PB_NLD] = {2 /* MD_CUT */, 4 /* MD_AMP */, 1 /* MD_PITCH */, 5 /* MD_PAN */,
                                          8 /* MD_DLY */, 9 /* MD_REV */};
static const int8_t PB_LFO_AMT[PB_NLD] = {36, -64, 3, 32, -64, -64};
static struct {
    uint32_t ph[2], cyc[2];                      /* la fase (2^32 = un ciclo) y cuántos ciclos van */
    int32_t v[2];                                /* el valor, Q15 bipolar */
} pb_lf;

static int pb_lfo_on(uint32_t i, uint32_t ti)    /* la LFO i mueve la pista ti */
{
    const pb_lfoset *L = &pb_lfo[i];
    uint32_t b = ti == PB_CHORD_TRK ? PB_LT_CHORD : ti == PB_MEL_TRK || ti == PB_LOOP_TRK ? PB_LT_MEL   /* (Port 38) el loop: la melodía */
                 : ti == PB_BASS_TRK ? PB_LT_BASS : PB_LT_DRUM;
    if (!L->depth || !(L->tgt & b) || (b == PB_LT_BASS && !pb_bsep))   /* (0.70) el bajo, si tiene su pista */
        return 0;
    return !(b == PB_LT_DRUM && L->dest == PB_LD_PIT);  /* la batería no tiene afinación */
}
static uint32_t pb_lfo_t12(const pb_lfoset *L)   /* el período, en doceavos de negra */
{
    uint32_t r = L->rate % PB_NLRATE;
    return r <= 4u ? PB_LFO_T12[r] * (uint32_t)pv_meter_bar(pb_meter()) / 16u : PB_LFO_T12[r];
}
static int32_t pb_lfo_val(uint32_t i, uint32_t ph, uint32_t cyc)   /* la forma, Q15 (lfoVal del prototipo) */
{
    uint32_t h;
    switch (pb_lfo[i].shape) {
    case 0: return sine_i(ph);
    case 1: {                                    /* triángulo: 0 sube a 1 en 1/4 */
        uint32_t q = ph + 0x40000000u;
        int32_t x = (int32_t)(q >> 16);          /* 0..65535 */
        return x < 32768 ? x * 2 - 32767 : (65535 - x) * 2 - 32767;
    }
    case 2: return (int32_t)(ph >> 16) - 32768;
    case 3: return ph < 0x80000000u ? 32767 : -32767;
    default:                                     /* aleatoria: un valor por ciclo */
        h = cyc * 2654435761u + i * 40503u + 7u;
        h ^= h >> 15;
        h *= 0x2c1b3c6du;
        h ^= h >> 12;
        return (int32_t)(h % 2001u) * 32767 / 1000 - 32767;
    }
}
static void pb_lfo_reset(uint32_t i) { pb_lf.ph[i] = pb_lf.cyc[i] = 0; }
static void pb_lfo_retrig(uint32_t mel)          /* fase "acorde": con cada acorde; la de la melodía sola, con cada nota */
{
    uint32_t i;
    for (i = 0; i < 2u; i++)
        if (pb_lfo[i].sync == 2u && pb_lfo[i].depth && (pb_lfo[i].tgt == PB_LT_MEL) == (mel != 0u))
            pb_lfo_reset(i);
}
static void pb_lfo_play(void)                    /* fase "compás": desde PLAY */
{
    uint32_t i;
    for (i = 0; i < 2u; i++)
        if (pb_lfo[i].sync == 1u)
            pb_lfo_reset(i);
}
static void pb_lfo_block(uint32_t n)
{
    static const uint8_t T[5] = {PB_CHORD_TRK, PB_MEL_TRK, PB_DRUM_TRK, PB_LOOP_TRK, PB_BASS_TRK};   /* (Port 38) y el loop; (0.70) y el bajo */
    uint32_t i, j;
    for (i = 0; i < 2u; i++) {
        uint64_t per = (uint64_t)pb_lfo_t12(&pb_lfo[i]) * beat_samples() / 12u;
        uint32_t inc = (uint32_t)(((uint64_t)n << 32) / (per ? per : 1u)), o = pb_lf.ph[i];
        pb_lf.ph[i] += inc;
        if (pb_lf.ph[i] < o)
            pb_lf.cyc[i]++;
        pb_lf.v[i] = pb_lfo_val(i, pb_lf.ph[i], pb_lf.cyc[i]);
        for (j = 0; j < 5u; j++) {
            const pb_lfoset *L = &pb_lfo[i];
            int32_t v = pb_lf.v[i], k = L->depth, x;
            if (!pb_lfo_on(i, T[j])) {
                pb_msrc[T[j]][i] = 0;
                continue;
            }
            switch (L->dest) {
            case PB_LD_VOL:                      /* AMP: la fuente bipolar se lee 0..1; abajo k·(1 − v)/2 */
                x = 2 * (k * (32767 - v) / 200) - 32768;
                break;
            case PB_LD_PIT:
                x = v * k / 100 * 8 / 9;
                break;
            case PB_LD_DLY:
            case PB_LD_REV:                      /* el envío baja como mucho hasta 0 */
                x = trk[T[j]].p[L->dest == PB_LD_DLY ? P_DLY : P_REV] * (k * (32767 - v) / 200) / 127;
                break;
            default:
                x = v * k / 100;
            }
            pb_msrc[T[j]][i] = (int16_t)clamp(x, -32768, 32767);
        }
    }
}
/* (fuera del audio) la matriz de cada pista: un lugar por LFO que la mueve, con su destino; si no la mueve, libre */
static void pb_lfo_slots(void)
{
    static const uint8_t T[5] = {PB_CHORD_TRK, PB_MEL_TRK, PB_DRUM_TRK, PB_LOOP_TRK, PB_BASS_TRK};
    uint32_t i, j, k;
    for (j = 0; j < 5u; j++) {
        int16_t *p = trk[T[j]].p;
        for (i = 0; i < 2u; i++) {
            int16_t src = (int16_t)(MS_PB1 + i);
            for (k = 0; k < 4u && p[P_M1SRC + 3u * k] != src; k++)
                ;
            if (!pb_lfo_on(i, T[j])) {
                if (k < 4u)
                    p[P_M1SRC + 3u * k] = p[P_M1DST + 3u * k] = p[P_M1AMT + 3u * k] = 0;
                continue;
            }
            if (k == 4u)
                for (k = 0; k < 4u && p[P_M1SRC + 3u * k]; k++)
                    ;
            if (k == 4u)
                continue;                        /* la matriz llena: no entra (no pasa con los sonidos de πbot) */
            p[P_M1SRC + 3u * k] = src;
            p[P_M1DST + 3u * k] = PB_LFO_MD[pb_lfo[i].dest % PB_NLD];
            p[P_M1AMT + 3u * k] = PB_LFO_AMT[pb_lfo[i].dest % PB_NLD];
        }
    }
}

/* (0.72) «Oír»: empieza (el acorde de la última blanca, sin sonar: sólo la línea) o termina */
static void pb_hear_block(void)
{
    uint32_t k, held = 0;
    if (pb_hear_want && !pb.playing && !pb_bt.on) {
        if (pb_al != pb_hear_want || !pb_hearing) {
            pb_al = pb_hear_want;
            pa_fig_sync(0);
        }
        if (!pa.n) {
            pv_chord c;
            uint8_t ns[PV_MAX_NOTES + 1];
            uint32_t n;
            pb_chord(pb_hwhite, &c);
            n = (uint32_t)pv_voice(pb_key(), &c, &pb.vs, ns);
            n = pb_fit_chord(pb_key(), &c, ns, n);   /* (y la escala de la línea: la de ese acorde) */
            memcpy(pa.cur, ns, n);
            pa.n = (uint8_t)n;
            pa.live = 1;
            pb_aw = PB_AW_DEF;
            pa_fig_sync(0);
        }
        pb_hearing = 1;
        return;
    }
    if (!pb_hearing)
        return;
    pb_hearing = 0;
    for (k = 0; k < 27u; k++)
        held |= pb.held[k].on && pb.held[k].arp;
    if (pa.live && !pb.playing && !held)
        pa_stop();
}
static void pibot_block(uint32_t n)
{
    pb_transport(n);
    pl_block(n);                             /* (Port 30) */
    pb_aud_block(n);
    pb_keys();
    pb_hear_block();
    pb_keys_time(n);
    pa_block(n);
    pb_lfo_block(n);
}

/* al encender, después de la sesión guardada de Skiff: la canción de fábrica 0 (como el prototipo), EP en la pista 1,
 * batería en la 4, el tempo de la canción */
static uint32_t pb_boot_t0;
static void pb_snd_apply(uint32_t dest);   /* (pibot_ui.c) */
static void pb_snd_sends(uint32_t dest);
static void pb_bass_apply(void);
static void pl_snd_apply(void);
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
    pv_song_clean(&pb.song);                 /* (Port 37) el comienzo limpio; las de fábrica, en SAVE */
    pl_boot();                               /* (Port 30) el LOOP, vacío */
    host_tracks_init();                      /* pistas vacías: el secuenciador de Skiff no toca nada propio */
    pb_snd_apply(0);                         /* (Port 21) los sonidos de fábrica (pibot_ui.c pb_snd: Piano y Viento), */
    pb_snd_apply(1);                         /* con su volumen */
    pb_snd_sends(0);
    pb_snd_sends(1);
    pb_bass_apply();                         /* (Port 22) el bajo en su pista */
    pl_snd_apply();                          /* (Port 30) el sonido del LOOP (pibot_loop_ui.c) */
    host_drums(&trk[PB_DRUM_TRK]);
    trk[PB_DRUM_TRK].p[P_LEVEL] = PB_LV_DRUM;
    song.g[G_BPM] = pb.song.bpm;
    {
        uint32_t i;
        for (i = 0; i <= PV_NARP; i++)
            pb_arps[i] = PB_ARP0;
        pb_aw = PB_AW_DEF;
        pb_al = 0;
    }
    pa.rnd = 0x1234567u;
    pb_fx_from_g();
    pb_boot_t0 = fm1_ms;                         /* la pantalla de arranque cuenta desde aquí (pibot_ui.c) */
}
