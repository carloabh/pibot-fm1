/* πbot: LOOP en la pantalla, HOME P4 "loop" (prototipo v4.59: loopFocus, loopKnob, loopEdit, loopOct, loopLegend,
 * drawLoop, drawLoopGajo). Se incluye después de pibot_ui.c (web/emu/felucca_web.c); los datos y el sonido están en
 * pibot_loop.c.
 *   rueda  un tercio del círculo de la canción, en grande (centro 120,176, radio 128): un arco por vuelta, del color de
 *          su sección, con compases, tiempos y el nombre de cada vuelta; la melodía en una franja junto al anillo (más
 *          afuera, más aguda): verde el gajo, naranja la toma, rojo lo que se graba. La marca queda fija arriba al
 *          centro y lo que gira es la circunferencia, con una animación corta. K1 gira (de a 1/16; rápido, de a un
 *          tiempo o un compás; con SEL, de a 1/64); la nota más cercana (hasta un tiempo) se destaca en blanco y suena
 *          al llegar; a una semicorchea o menos, el imán la deja justo bajo la marca. Con PLAY la rueda sigue a la
 *          canción. SELECT: vuelta · nota · más. OCT+ abre la vuelta como rollo de piano
 *   pizza  arriba a la izquierda: la canción entera, una tajada por parte, el tercio visible y la aguja
 *   rollo  la vuelta en grande (su toma o su gajo); K1 recorre las notas; SELECT: nota · más · cuantiza; OCT− vuelve
 * Los arcos: pl_arc, radios de 1 px por paso de ángulo (seno de Skiff, sine_i), sólo en la franja que se dibuja */
#define PL_LMAG (4u * PL_LQ)                 /* el imán: un tiempo (4 semicorcheas) */
#define PL_CX 120
#define PL_CY 176
#define PL_R 128
#define PL_RIN 72                            /* R · 0,56: la franja de la melodía, de aquí… */
#define PL_ROUT 116                          /* … a aquí (R · 0,91) */
#define PL_NW 6                              /* el grosor de una nota */
#define PL_Y0 21                             /* la rueda se ve entre estas filas */
#define PL_Y1 187
#define PL_RED PB_RGB(0xE2, 0x4B, 0x4A)
static const char *const PL_QG_NAME[4] = {"1/16", "1/8", "1/8T", "1/4"};
static const uint8_t PL_QG24[4] = {24, 48, 32, 96};   /* la grilla, en 1/24 de semicorchea */

static struct {
    uint8_t view;                            /* 0 la rueda, 1 la vuelta (rollo) */
    int32_t cur;                             /* el foco: un punto de la canción, en 1/24 de semicorchea */
    int32_t rot;                             /* lo que se dibuja bajo la marca (sigue al foco, animado) */
    pl_key tgt;                              /* la vuelta que se edita: su toma o su gajo (aunque esté vacío) */
    uint8_t note, kill;
    int8_t q;                                /* cuantizar la vuelta desde la rueda: -1 no, 0..3 la grilla */
    uint8_t prev_scr, was_playing;
    uint32_t acc_t;                          /* la aceleración de K1 (ACCEL del prototipo) */
    uint8_t acc_k, acc_n;
    uint32_t px;                             /* (medida) píxeles de arcos del último cuadro */
} lu;

/* ------------------------------------------------------------ las vueltas --- */
typedef struct { uint8_t part, loop, prog, ok; uint32_t x, len; } pl_pass;   /* x, len en semicorcheas */
static uint32_t pl_nloops(uint32_t i) { return pb.song.part[i].loops ? pb.song.part[i].loops : 1u; }
static uint32_t pl_plen(uint32_t prog)
{
    uint32_t n = pv_prog_steps(pb_pmeter(prog), &pb.song.prog[prog % PV_MAX_PROGS]);
    return n ? n : (uint32_t)pv_meter_bar(pb_pmeter(prog));
}
static void pl_pass_load(pl_pass *q)
{
    q->ok = q->part < pb.song.npart;
    if (!q->ok)
        return;
    q->prog = pb.song.part[q->part].prog;
    q->len = pl_plen(q->prog);
}
static void pl_pass_begin(pl_pass *q)
{
    memset(q, 0, sizeof *q);
    pl_pass_load(q);
}
static void pl_pass_step(pl_pass *q)
{
    q->x += q->len;
    if (++q->loop >= pl_nloops(q->part)) {
        q->loop = 0;
        q->part++;
    }
    pl_pass_load(q);
}
#define PL_FOR_PASS(q) for (pl_pass_begin(&q); q.ok; pl_pass_step(&q))
static uint32_t pl_tot(void)                 /* la canción entera, en semicorcheas */
{
    pl_pass q;
    uint32_t t = 0;
    PL_FOR_PASS(q)
        t = q.x + q.len;
    return t ? t : 1u;
}
static int pl_pass_of(uint32_t part, uint32_t loop, pl_pass *out)   /* la vuelta de esa parte (o su primera) */
{
    pl_pass q;
    int f = 0;
    PL_FOR_PASS(q)
        if (q.part == part && (q.loop == loop || !f)) {
            *out = q;
            f = 1;
            if (q.loop == loop)
                return 1;
        }
    return f;
}
static pl_key pl_tgt_of(const pl_pass *q)    /* loopTgtOf: su toma si tiene notas; si no, su gajo */
{
    pl_key k;
    int s = pl_find(PL_TOMA, q->part, q->loop);
    if (s >= 0 && pl.n[s]) {
        k.ty = PL_TOMA;
        k.a = q->part;
        k.b = q->loop;
    } else {
        k.ty = PL_GAJO;
        k.a = q->prog;
        k.b = 0;
    }
    return k;
}
static int pl_tgt_slot(void) { return lu.tgt.ty ? pl_find(lu.tgt.ty, lu.tgt.a, lu.tgt.b) : -1; }
static uint32_t pl_tgt_n(void)
{
    int s = pl_tgt_slot();
    return s >= 0 ? pl.n[s] : 0u;
}
/* de qué parte, sección y tonalidad es la vuelta que se edita (loopCtx) */
static void pl_ctx(uint32_t *part, uint32_t *prog, uint32_t *llen)
{
    uint32_t nt = pb.song.npart, p = pb.part, g, i;
    if (lu.tgt.ty == PL_TOMA) {
        p = lu.tgt.a < nt ? lu.tgt.a : nt - 1u;
        g = pb.song.part[p].prog;
    } else {
        g = lu.tgt.a;
        if (pb.song.part[p].prog != g)
            for (i = 0; i < nt; i++)
                if (pb.song.part[i].prog == g) {
                    p = i;
                    break;
                }
    }
    *part = p;
    *prog = g;
    *llen = pl_plen(g) * PL_LQ;
}

/* -------------------------------------------------------------- el foco --- */
typedef struct {
    uint32_t c, tot;                         /* el foco y la canción, en 1/24 de semicorchea */
    pl_pass q;                               /* la vuelta bajo la marca */
    int hit, hs;                             /* hay nota cerca: su lugar (hs) y su índice (hn), su vuelta (hq) */
    uint32_t hn, dist;
    pl_pass hq;
    int play;                                /* con PLAY: dq, la vuelta que suena */
    pl_pass dq;
} pl_focus_t;
static void pl_focus(pl_focus_t *F)
{
    pl_pass q;
    uint64_t best = (uint64_t)(PL_LMAG + 1u) << 32;
    memset(F, 0, sizeof *F);
    F->tot = pl_tot() * PL_LQ;
    F->play = pb.playing && pb.pl.solo < 0 && pls.have && pl_pass_of(pls.part, pls.loop, &F->dq);
    if (F->play)
        lu.cur = (int32_t)((F->dq.x + (pls.lpos < F->dq.len ? pls.lpos : F->dq.len)) * PL_LQ);
    lu.cur = (int32_t)(((int64_t)lu.cur % (int64_t)F->tot + F->tot) % F->tot);
    F->c = (uint32_t)lu.cur;
    F->q.ok = 0;
    PL_FOR_PASS(q) {
        uint32_t x0 = q.x * PL_LQ, x1 = (q.x + q.len) * PL_LQ, i;
        int s;
        if (F->c >= x0 && F->c < x1)
            F->q = q;
        if (x0 > F->c + PL_LMAG || x1 + PL_LMAG < F->c)
            continue;
        s = pl_src(q.part, q.loop, q.prog);
        if (s < 0)
            continue;
        for (i = 0; i < pl.n[s]; i++) {
            const pl_note *N = &pl_notes((uint32_t)s)[i];
            uint32_t s0 = x0 + N->t, s1 = s0 + N->d, d = F->c < s0 ? s0 - F->c : F->c > s1 ? F->c - s1 : 0u;
            uint64_t k = (uint64_t)d << 32 | (F->c > s0 ? F->c - s0 : s0 - F->c);
            if (k < best) {
                best = k;
                F->hit = 1;
                F->hs = s;
                F->hn = i;
                F->hq = q;
                F->dist = d;
            }
        }
    }
    if (!F->q.ok)
        pl_pass_begin(&F->q);
}
/* el foco manda: la nota más cercana pasa a ser la que se edita, y la parte elegida es la de la vuelta */
static void pl_focus_apply(pl_focus_t *F)
{
    pl_focus(F);
    if (F->hit) {
        lu.tgt = pl.key[F->hs];
        lu.note = (uint8_t)F->hn;
    }
    if (F->q.ok && pb.part != F->q.part) {
        pb.part = F->q.part;
        pu.row = F->q.part;
    }
}

/* ------------------------------------------------------------- textos --- */
static void pl_note_name(uint32_t n, char *b)    /* C4 = 60 */
{
    int32_t o = (int32_t)n / 12 - 1;
    strcpy(b, PB_NOTE[n % 12u]);
    if (o < 0) {
        strcat(b, "-");
        o = -o;
    }
    pb_num((uint32_t)o, b + strlen(b));
}
static uint32_t pl_click(void) { return pb_meter() == PV_M68 ? 6u : 4u; }
static void pl_pos_txt(uint32_t t, char *b)      /* compás.tiempo.semicorchea */
{
    uint32_t q = (t + PL_LQ / 2u) / PL_LQ, bar = (uint32_t)pv_meter_bar(pb_meter()), c = q / bar, r = q - c * bar;
    pb_num(c + 1u, b);
    strcat(b, ".");
    pb_num(r / pl_click() + 1u, b + strlen(b));
    strcat(b, ".");
    pb_num(r % pl_click() + 1u, b + strlen(b));
}
static int32_t pl_ms(int32_t u)                  /* 1/24 de semicorchea → ms al tempo */
{
    return (int32_t)((int64_t)u * 15000 / ((int64_t)pb.song.bpm * PL_LQ));
}
static void pl_off_txt(uint32_t t, char *b)      /* cuánto se corre de la semicorchea */
{
    int32_t r = (int32_t)t - (int32_t)((t + PL_LQ / 2u) / PL_LQ * PL_LQ), ms = pl_ms(r);
    if (!ms) {
        strcpy(b, "justo");
        return;
    }
    strcpy(b, ms > 0 ? "+" : "\xE2\x88\x92");
    pb_num((uint32_t)(ms > 0 ? ms : -ms), b + strlen(b));
    strcat(b, "ms");
}
static void pl_dur_txt(uint32_t d, char *b)
{
    static const char *const K[17] = {0, "1/16", "1/8", "1/8.", "1/4", 0, "1/4.", 0, "1/2", 0, 0, 0, "1/2.", 0, 0, 0, "1"};
    if (d % PL_LQ == 0u && d / PL_LQ <= 16u && K[d / PL_LQ]) {
        strcpy(b, K[d / PL_LQ]);
        return;
    }
    {
        uint32_t ms = (uint32_t)pl_ms((int32_t)d);
        if (ms < 1000u) {
            pb_num(ms, b);
            strcat(b, "ms");
        } else {                                 /* (0.76) las notas largas (hasta dos vueltas): «2.4s», que cabe */
            pb_num((ms + 50u) / 1000u, b);
            strcat(b, ".");
            pb_num((ms + 50u) / 100u % 10u, b + strlen(b));
            strcat(b, "s");
        }
    }
}

/* ------------------------------------------------------------ el sonido --- */
/* (Port 38) el loop suena con el instrumento de la melodía: su pista es una copia de la de la melodía (el motor y todos
 * sus parámetros: preset, macros, ENV, filtro, envíos, la LFO de πbot). Cada cuadro (pibot_input) y al cambiar de
 * sonido; sólo escribe si algo cambió. (Port 41) Su volumen, el de la mezcla (pl.mx): el de fábrica de la melodía más el
 * suyo, aparte del de la melodía */
static void pl_snd_apply(void)
{
    static int16_t p[P_COUNT];
    const track_t *m = &trk[PB_MEL_TRK];
    track_t *t = &trk[PB_LOOP_TRK];
    if (t->eng_req != m->eng_req || t->preset != m->preset) {   /* el preset, con lo que carga fuera de p (FM6: su patch) */
        if (t->eng_req != m->eng_req)
            set_engine_of(t, m->eng_req % NENGINES);
        apply_preset_to(t, m->preset);
    }
    memcpy(p, m->p, sizeof p);
    p[P_AMODE] = 0;                              /* (el ARP es el de πbot, no el de la pista) */
    p[P_LEVEL] = pb_mx_lv(PB_MX_LOOP, pl.mx);
    if (memcmp(t->p, p, sizeof p))
        memcpy(t->p, p, sizeof p);
}
static void pl_hear_note(uint32_t note, uint32_t vel, uint32_t ms)   /* se escucha (fuera de la canción) */
{
    pls.id++;
    pl_q(0, note, vel ? vel : 1u, pls.id);
    pl_q((int32_t)(ms * FS / 1000u), 0, 0, pls.id);
}
static void pl_hear(int s, uint32_t i)       /* loopHear: la nota de la vuelta que se edita, como suena ahí */
{
    uint32_t part, prog, llen, d, v;
    const pl_note *N;
    if (s < 0 || i >= pl.n[s])
        return;
    N = &pl_notes((uint32_t)s)[i];
    pl_ctx(&part, &prog, &llen);
    d = (uint32_t)pl_ms(N->d);
    v = N->v;                                    /* (Port 41) el volumen va en la pista */
    pl_hear_note(pl_pitch(N->n, pl.km[s], pb.song.part[part].key), v < 19u ? 19u : v, d < 120u ? 120u : d > 600u ? 600u : d);
}
static void pl_snd_turn(uint32_t fam, int32_t d)   /* (Port 38) PRESETS y ALGORITHM en LOOP: el de la melodía, el mismo */
{
    char t[48] = "melodía y loop: ";
    pb_snd_step(1u, (int)fam, d);
    pl_snd_apply();
    strcat(t, PB_FAMS[pb_snd[1].fam].name);
    strcat(t, " · ");
    strncat(t, pb_snd_preset_name(1u), sizeof t - strlen(t) - 1u);
    pb_toast(t);
    pl_hear_note(72, 76, 350);
}

/* ------------------------------------------------------------ perillas --- */
static void pl_auto_grp(int hit, int prev)   /* loopAutoGrp: al llegar a una nota, K2–K4 la editan */
{
    if (hit && !prev && pu.grps[PB_LOOP] == 0u)
        pu.grps[PB_LOOP] = 1;
    else if (!hit && prev && pu.grps[PB_LOOP] > 0u) {
        pu.grps[PB_LOOP] = 0;
        lu.kill = 0;
        lu.q = -1;
    }
}
static void pl_grp_reset(void)               /* SELECT cambió el grupo */
{
    lu.kill = 0;
    lu.q = -1;
}
static uint32_t pl_accel(uint32_t k, int32_t d)   /* girar rápido la misma perilla: de a más */
{
    uint32_t n = (uint32_t)(d < 0 ? -d : d);
    if (k == lu.acc_k && fm1_ms - lu.acc_t < 80u)
        lu.acc_n = (uint8_t)(lu.acc_n + n > 200u ? 200u : lu.acc_n + n);
    else
        lu.acc_n = (uint8_t)(n - 1u);
    lu.acc_k = (uint8_t)k;
    lu.acc_t = fm1_ms;
    return lu.acc_n > 8u ? 5u : lu.acc_n > 3u ? 2u : 1u;
}
static void pl_erase(uint32_t s)              /* el gajo o la toma, entero (con su paso de deshacer) */
{
    pb_undo_loop(s, (uint16_t)(0x4000u | s));
    pl_resize(s, 0);
    pl.key[s].ty = PL_FREE;
    pl_keys_sync();
}
static void pl_del_note(void)
{
    int s = pl_tgt_slot();
    if (s < 0 || lu.note >= pl.n[s])
        return;
    pb_undo_loop((uint32_t)s, (uint16_t)(0x4100u | (uint32_t)s));
    if (pl.n[s] == 1u) {                         /* la última: el gajo o la toma se va (el mismo paso de deshacer) */
        pl_resize((uint32_t)s, 0);
        pl.key[s].ty = PL_FREE;
        pl_keys_sync();
        lu.note = 0;
    } else {
        pl_note *A = pl_notes((uint32_t)s);
        memmove(&A[lu.note], &A[lu.note + 1u], (pl.n[s] - lu.note - 1u) * sizeof *A);
        pl_resize((uint32_t)s, pl.n[s] - 1u);
        if (lu.note >= pl.n[s])
            lu.note = (uint8_t)(pl.n[s] - 1u);
    }
    pb_toast("nota borrada");
}
static void pl_quant(uint32_t gi)            /* loopQuant: la vuelta entera, a la grilla, con su intensidad */
{
    int s = pl_tgt_slot();
    uint32_t part, prog, llen, i, gs = PL_QG24[gi % 4u];
    char t[40] = "cuantizado a ";
    pl_note *A;
    if (s < 0 || !pl.n[s])
        return;
    pl_ctx(&part, &prog, &llen);
    pb_undo_loop((uint32_t)s, (uint16_t)(0x4200u | (uint32_t)s));
    A = pl_notes((uint32_t)s);
    for (i = 0; i < pl.n[s]; i++) {
        int32_t q = (int32_t)((A[i].t + gs / 2u) / gs * gs), x = (int32_t)A[i].t + ((q - (int32_t)A[i].t) * pl.qs + (q > (int32_t)A[i].t ? 50 : -50)) / 100;
        A[i].t = (uint16_t)(x < 0 ? 0 : x > (int32_t)llen - 1 ? (int32_t)llen - 1 : x);
    }
    pl_sort(A, pl.n[s]);
    strcat(t, PL_QG_NAME[gi % 4u]);
    strcat(t, " al ");
    pb_num(pl.qs, t + strlen(t));
    strcat(t, "%");
    pb_toast(t);
}
/* (0.76) una nota del loop puede durar hasta el final de la vuelta siguiente (Carlo: «había un tope»): el apagado se
 * programa aparte (pl_tick) y nada lo corta al cambiar de vuelta. En 1/24 de semicorchea, dentro de uint16 */
#define PL_DMAX(llen) ((uint32_t)(2u * (llen) < 65535u ? 2u * (llen) : 65535u))
/* loopEdit: K1 recorre (en el rollo) · nota: altura, posición, duración · más: fuerza, borrar · cuantiza (rollo) */
static void pl_edit(uint32_t k, int32_t d, uint32_t g, uint32_t acc)
{
    int s = pl_tgt_slot();
    uint32_t n = s >= 0 ? pl.n[s] : 0u, part, prog, llen, e, fine = (uint32_t)pb_sel_held(), stp;
    pl_note *A, *N;
    if (k == 1u) {
        if (n) {
            lu.note = (uint8_t)(((int32_t)lu.note + d) % (int32_t)n + (int32_t)n) % (uint8_t)n;
            pl_hear(s, lu.note);
        }
        lu.kill = 0;
        return;
    }
    if (lu.view && g == 2u) {
        if (k == 2u) {
            int32_t v = (int32_t)pl.qs + d * 10;
            pl.qs = (uint8_t)(v < 10 ? 10 : v > 100 ? 100 : v);
        }
        if (k == 3u)
            pl.qg = (uint8_t)((((int32_t)pl.qg + d) % 4 + 4) % 4);
        return;
    }
    if (s < 0 || lu.note >= n)
        return;
    A = pl_notes((uint32_t)s);
    N = &A[lu.note];
    e = lu.view ? g : g - 1u;                    /* 0: altura · posición · duración · 1: fuerza · borrar */
    pl_ctx(&part, &prog, &llen);
    stp = fine ? PL_LQ : acc >= 5u ? 12u : acc >= 2u ? 4u : 1u;
    if (e == 1u) {
        if (k == 2u) {
            int32_t v = (int32_t)N->v + d * (fine ? 1 : 8);
            pb_undo_loop((uint32_t)s, pu_u.ftag);
            N->v = (uint8_t)(v < 1 ? 1 : v > 127 ? 127 : v);
            pl_hear(s, lu.note);
        }
        if (k == 3u) {
            lu.kill = d > 0;
            lu.q = -1;
        }
        return;
    }
    pb_undo_loop((uint32_t)s, pu_u.ftag);
    if (k == 2u) {
        int32_t v = (int32_t)N->n + d;
        N->n = (uint8_t)(fine ? (uint32_t)(v < 24 ? 24 : v > 108 ? 108 : v) : pl_step(N->n, pl.km[s], d));
        pl_hear(s, lu.note);
    } else if (k == 3u) {
        pl_note x;
        int32_t t = (int32_t)N->t + d * (int32_t)stp;
        uint32_t i;
        N->t = (uint16_t)(t < 0 ? 0 : t > (int32_t)llen - 1 ? (int32_t)llen - 1 : t);
        if (N->t + N->d > PL_DMAX(llen))         /* (0.76) puede seguir sonando en la vuelta siguiente, no más */
            N->d = (uint16_t)(PL_DMAX(llen) - N->t);
        x = *N;
        pl_sort(A, n);
        for (i = 0; i < n; i++)
            if (!memcmp(&A[i], &x, sizeof x))
                lu.note = (uint8_t)i;
    } else if (k == 4u) {
        int32_t v = (int32_t)N->d + d * (int32_t)stp, mx = (int32_t)PL_DMAX(llen) - N->t;   /* (0.76) */
        N->d = (uint16_t)(v < 1 ? 1 : v > (mx > 1 ? mx : 1) ? (mx > 1 ? mx : 1) : v);
    }
}
static void pl_turn(uint32_t k, int32_t d, uint32_t g)   /* loopKnob */
{
    pl_focus_t F;
    uint32_t acc = pl_accel(k, d);
    if (!lu.view) {
        if (k == 1u) {
            int prev, ps = -1;
            uint32_t pn = 0, fine = (uint32_t)pb_sel_held();
            if (pb.playing)
                return;                          /* con PLAY manda la canción */
            pl_focus(&F);
            prev = F.hit;
            if (prev) {
                ps = F.hs;
                pn = F.hn;
            }
            lu.cur += d * (int32_t)(fine ? PL_LQ / 4u : acc >= 5u ? (uint32_t)pv_meter_bar(pb_meter()) * PL_LQ
                                                         : acc >= 2u ? pl_click() * PL_LQ : PL_LQ);
            lu.kill = 0;
            lu.q = -1;
            pl_focus_apply(&F);
            if (F.hit && (!prev || ps != F.hs || pn != F.hn))
                pl_hear(F.hs, F.hn);
            pl_auto_grp(F.hit, prev);
            return;
        }
        pl_focus_apply(&F);
        if (g == 0u) {
            if (k == 2u)
                pl.follow = d > 0;
            if (k == 3u) {                       /* (Port 41) el del loop en la mezcla (EDIT P5), el mismo */
                pb_mx_turn(PB_MX_LOOP, d);
                pl_snd_apply();
            }
            if (k == 4u)
                lu.kill = d > 0;
            return;
        }
        if (!F.hit)
            return;
        if (g == 2u && k == 4u) {
            int32_t v = lu.q + d;
            lu.q = (int8_t)(v < -1 ? -1 : v > 3 ? 3 : v);
            lu.kill = 0;
            return;
        }
        if (k == 3u && g == 1u) {                /* el foco sigue a la nota que mueves */
            pl_edit(k, d, g, acc);
            {
                int s = pl_tgt_slot();
                if (s >= 0 && lu.note < pl.n[s])
                    lu.cur = (int32_t)(F.hq.x * PL_LQ + pl_notes((uint32_t)s)[lu.note].t);
            }
            return;
        }
    }
    pl_edit(k, d, g, acc);
}
/* loopOct: OCT+ abre la vuelta (su toma o su gajo), borra o cuantiza · OCT− vuelve a la rueda */
static void pl_rec_toggle(void);
static void pl_oct(int d)
{
    uint32_t g = pb_grp();
    if (!lu.view) {
        pl_focus_t F;
        pl_pass q;
        pl_focus_apply(&F);
        q = g > 0u && F.hit ? F.hq : F.q;
        if (g == 2u && (lu.kill || lu.q >= 0)) {   /* borrar la nota o cuantizar su vuelta, sin salir de la rueda */
            if (d > 0 && lu.kill)
                pl_del_note();
            else if (d > 0 && lu.q >= 0)
                pl_quant((uint32_t)lu.q);
            lu.kill = 0;
            lu.q = -1;
            return;
        }
        if (lu.kill) {
            if (d > 0) {
                int st = pl_find(PL_TOMA, q.part, q.loop), sg = pl_find(PL_GAJO, q.prog, 0);
                char t[40];
                if (st >= 0 && pl.n[st]) {
                    pl_erase((uint32_t)st);
                    strcpy(t, "toma borrada: vuelta ");
                    pb_num(q.loop + 1u, t + strlen(t));
                    pb_toast(t);
                } else if (sg >= 0 && pl.n[sg]) {
                    pl_erase((uint32_t)sg);
                    strcpy(t, "gajo borrado: ");
                    strcat(t, pb.song.prog[q.prog].name);
                    pb_toast(t);
                } else
                    pb_toast("no hay nada que borrar");
            }
            lu.kill = 0;
            return;
        }
        if (d > 0) {
            lu.view = 1;
            if (!(F.hit && F.hq.part == q.part && F.hq.loop == q.loop)) {
                lu.tgt = pl_tgt_of(&q);
                lu.note = 0;
            }
            pu.grps[PB_LOOP] = (uint8_t)(g ? g - 1u : 0u);
            pu.flash_until = fm1_ms + 1400u;
        }
        return;
    }
    if (d < 0) {
        lu.view = 0;
        lu.kill = 0;
        pu.grps[PB_LOOP] = (uint8_t)(g == 2u ? 0u : g + 1u);
        if (pls.rec && pls.gajo)
            pl_rec_toggle();
        return;
    }
    if (g == 1u && lu.kill) {
        pl_del_note();
        lu.kill = 0;
        return;
    }
    if (g == 2u)
        pl_quant(pl.qg);
}
static void pl_rec_toggle(void)              /* REC en LOOP: el teclado pasa a melodía */
{
    if (pls.rec) {
        pl_rec_set(0, 0);
        pb_toast("REC del loop: apagado");
        return;
    }
    pl_rec_set(1, lu.view);
    if (pb.mel != PB_KB_MEL)                 /* (0.59) también desde el bajo */
        pb_set_mel(PB_KB_MEL);
    pb_toast(lu.view ? "REC: por gajo (se repite)" : "REC: toma de canción");   /* (Port 31, v4.60) cortos */
}
/* al entrar a la página: la rueda, en la parte elegida */
static void pl_enter(void)
{
    pl_pass q;
    pl_focus_t F;
    lu.view = 0;
    lu.kill = 0;
    lu.q = -1;
    lu.cur = pl_pass_of(pb.part, 0, &q) ? (int32_t)(q.x * PL_LQ) : 0;
    pl_focus_apply(&F);
    pu.grps[PB_LOOP] = F.hit ? 1u : 0u;
    lu.rot = lu.cur;
}
static void pl_rec_go(void)                  /* (0.64) REC mantenido › melodía: LOOP, grabando */
{
    if (pu.scr != PB_LOOP) {
        pu.scr = PB_LOOP;
        pl_enter();
        lu.prev_scr = PB_LOOP;
    }
    if (!pls.rec)
        pl_rec_toggle();
}
/* cada cuadro (pibot_input): las vueltas terminadas se guardan; el foco; al parar sobre una nota, K2–K4 la editan */
static void pl_frame(void)
{
    pl_commit();
    if (pl_full) {
        pl_full = 0;
        pb_toast("loop lleno: no se guardó la vuelta");
    }
    if (pls.rec && pu.scr != PB_LOOP)            /* REC de LOOP vive en su página */
        pl_rec_set(0, 0);
    if (pu.scr == PB_LOOP && lu.prev_scr != PB_LOOP)
        pl_enter();
    lu.prev_scr = pu.scr;
    if (pu.scr == PB_LOOP) {
        pl_focus_t F;
        if (lu.view && pls.rec && pls.gajo && pb.playing && pls.have &&   /* grabando por gajo, la vista sigue a la sección */
            (lu.tgt.ty != PL_GAJO || lu.tgt.a != pls.prog)) {
            lu.tgt.ty = PL_GAJO;
            lu.tgt.a = pls.prog;
            lu.tgt.b = 0;
            lu.note = 0;
        }
        if (!lu.view) {
            pl_focus_apply(&F);
            if (lu.was_playing && !pb.playing)
                pu.grps[PB_LOOP] = (uint8_t)(F.hit ? (pu.grps[PB_LOOP] ? pu.grps[PB_LOOP] : 1u) : 0u);
            {                                    /* la circunferencia gira hacia el foco (con el imán) */
                int32_t tot = (int32_t)F.tot, fo = (int32_t)F.c, dr;
                if (!F.play && F.hit && F.dist <= PL_LQ) {
                    const pl_note *N = &pl_notes((uint32_t)F.hs)[F.hn];
                    fo = (int32_t)(F.hq.x * PL_LQ + N->t + (N->d < 2u * PL_LQ ? N->d : 2u * PL_LQ) / 2u);
                }
                dr = fo - lu.rot;
                dr -= (int32_t)(((int64_t)dr * 2 + (dr >= 0 ? tot : -tot)) / (2 * tot)) * tot;
                if (dr > -2 && dr < 2)
                    lu.rot = fo;
                else
                    lu.rot += (dr * 28) / 100 ? (dr * 28) / 100 : (dr > 0 ? 1 : -1);
                lu.rot = (int32_t)(((int64_t)lu.rot % tot + tot) % tot);
            }
        }
    }
    lu.was_playing = pb.playing;
}

/* ---------------------------------------------------------- la leyenda --- */
static void pl_legend(uint32_t g, pb_slot *L)    /* loopLegend */
{
    static char gv[24], v1[12], v2[16], v3[16];
    int s;
    const pl_note *N;
    if (!lu.view) {
        pl_focus_t F;
        int sq;
        pl_focus(&F);
        strcpy(gv, F.q.ok ? PB_RABBR[pb.song.prog[F.q.prog].role % PV_NROLES] : "\xE2\x80\x94");
        if (F.q.ok) {
            pb_num(F.q.loop + 1u, gv + strlen(gv));
            strcat(gv, pb_lang ? " b" : " c");   /* (Port 31, v4.61) compás: bar */
            pb_num((F.c - F.q.x * PL_LQ) / ((uint32_t)pv_meter_bar(pb_meter()) * PL_LQ) + 1u, gv + strlen(gv));
        }
        L[0] = (pb_slot){"Gira", gv, 0};
        N = F.hit ? &pl_notes((uint32_t)F.hs)[F.hn] : 0;
        if (g > 0u && !N)
            return;
        if (g == 2u) {
            pb_num(N->v, v1);
            L[1] = (pb_slot){"Fuerza", v1, 0};
            L[2] = (pb_slot){"Borrar", lu.kill ? "sí" : "no", 0};
            L[3] = (pb_slot){"Cuantiza", lu.q >= 0 ? PL_QG_NAME[lu.q] : "no", 0};
            return;
        }
        if (g == 1u) {
            pl_note_name(N->n, v1);
            pl_pos_txt(N->t, v2);
            pl_dur_txt(N->d, v3);
            L[1] = (pb_slot){"Altura", v1, 0};
            L[2] = (pb_slot){"Posic.", v2, 0};
            L[3] = (pb_slot){"Durac.", v3, 0};
            return;
        }
        pb_mx_text(pl.mx, v1);
        sq = F.q.ok ? pl_find(PL_TOMA, F.q.part, F.q.loop) : -1;
        L[1] = (pb_slot){"Sigue", pl.follow ? "tono" : "fijo", 0};
        L[2] = (pb_slot){"Volumen", v1, 0};
        L[3] = (pb_slot){"Borrar", lu.kill ? (sq >= 0 && pl.n[sq] ? "toma" : "gajo") : "no", 0};
        return;
    }
    s = pl_tgt_slot();
    N = s >= 0 && lu.note < pl.n[s] ? &pl_notes((uint32_t)s)[lu.note] : 0;
    if (s >= 0 && pl.n[s]) {
        pb_num(lu.note + 1u, gv);
        strcat(gv, "/");
        pb_num(pl.n[s], gv + strlen(gv));
    } else
        strcpy(gv, "\xE2\x80\x94");
    L[0] = (pb_slot){"Nota", gv, 0};
    if (g == 2u) {
        pb_num(pl.qs, v1);
        strcat(v1, "%");
        L[1] = (pb_slot){"Cuantiza", v1, 0};
        L[2] = (pb_slot){"Grilla", PL_QG_NAME[pl.qg % 4u], 0};
        return;
    }
    if (!N)
        return;
    if (g == 1u) {
        pb_num(N->v, v1);
        L[1] = (pb_slot){"Fuerza", v1, 0};
        L[2] = (pb_slot){"Borrar", lu.kill ? "sí" : "no", 0};
        return;
    }
    pl_note_name(N->n, v1);
    pl_pos_txt(N->t, v2);
    pl_dur_txt(N->d, v3);
    L[1] = (pb_slot){"Altura", v1, 0};
    L[2] = (pb_slot){"Posic.", v2, 0};
    L[3] = (pb_slot){"Durac.", v3, 0};
}

/* -------------------------------------------------------------- dibujo --- */
static uint16_t pl_mix(uint16_t a, uint16_t b, uint32_t p)   /* a sobre b, p de 256 (en RGB565) */
{
    uint32_t r = (((a >> 11) & 31u) * p + ((b >> 11) & 31u) * (256u - p)) >> 8;
    uint32_t g = (((a >> 5) & 63u) * p + ((b >> 5) & 63u) * (256u - p)) >> 8;
    uint32_t c = ((a & 31u) * p + (b & 31u) * (256u - p)) >> 8;
    return (uint16_t)(r << 11 | g << 5 | c);
}
static int32_t pl_y0 = PL_Y0, pl_y1 = PL_Y1;     /* el recorte en filas */
/* un arco de radio r (en px) y grosor th, entre las fases p0 y p1 (2^32 = una vuelta, 0 arriba, en el sentido del reloj):
 * a cada paso de ángulo (~0,8 px en el borde de afuera) un radio de th px; sólo lo que cae en la franja que se dibuja */
static void pl_arc(int32_t cx, int32_t cy, int32_t r, int32_t th, uint32_t p0, int32_t span, uint16_t c)
{
    int32_t ro = r + th / 2, ri = ro - th + 1, n, i, bt = -cv_oy, bb = -cv_oy + (int32_t)cv_h;
    uint16_t sc = swap16(c);
    if (span <= 0 || th <= 0)
        return;
    if (bt < pl_y0)
        bt = pl_y0;
    if (bb > pl_y1)
        bb = pl_y1;
    if (bt >= bb)
        return;
    n = (int32_t)(((int64_t)span * 2 * 3217 * (ro > 0 ? ro : 1)) >> 42) + 1;   /* 2π·ro·span/2^32 / 0,8 */
    if (n > 1200)
        n = 1200;
    for (i = 0; i <= n; i++) {
        uint32_t ph = p0 + (uint32_t)((int64_t)span * i / n);
        int32_t s = sine_i(ph), co = sine_i(ph + 0x40000000u), rr, ya = cy - ((co * ro) >> 15), yb = cy - ((co * ri) >> 15);
        if ((ya < bt && yb < bt) || (ya >= bb && yb >= bb))
            continue;
        for (rr = ri; rr <= ro; rr++) {
            int32_t x = cx + ((s * rr + 16384) >> 15), y = cy - ((co * rr + 16384) >> 15);
            if (y >= bt && y < bb && (uint32_t)x < cv_w) {
                cv_px[(uint32_t)(y + cv_oy) * cv_w + (uint32_t)x] = sc;
                lu.px++;
            }
        }
    }
}
static void pl_ray(int32_t cx, int32_t cy, uint32_t ph, int32_t r0, int32_t r1, int32_t w, uint16_t c)   /* un radio */
{
    int32_t s = sine_i(ph), co = sine_i(ph + 0x40000000u), rr, k;
    for (rr = r0; rr <= r1; rr++)
        for (k = 0; k < w; k++) {
            int32_t x = cx + ((s * rr + 16384) >> 15) + (k ? ((co * k) >> 15) : 0), y = cy - ((co * rr + 16384) >> 15) + (k ? ((s * k) >> 15) : 0);
            if (y >= pl_y0 && y < pl_y1)
                cv_pset(x, y, c);
        }
}
static uint32_t pl_ph(int64_t x, uint32_t tot)   /* la fase de un punto de la canción (1/24), con la rueda girada */
{
    return (uint32_t)(((x - lu.rot) % (int64_t)tot) * 4294967296LL / (int64_t)tot);
}
static void pl_range(int *lo, int *hi)       /* las alturas de lo que hay (para la franja) */
{
    uint32_t s, i;
    *lo = 127;
    *hi = 0;
    for (s = 0; s < PL_NSLOT; s++)
        if (pl.key[s].ty)
            for (i = 0; i < pl.n[s]; i++) {
                int n = pl_notes(s)[i].n;
                *lo = n < *lo ? n : *lo;
                *hi = n > *hi ? n : *hi;
            }
    for (s = 0; s < 2u; s++)
        if (pls.pend[s].on && pls.pend[s].touched)
            for (i = 0; i < pls.pend[s].n; i++) {
                int n = pls.pend[s].notes[i].n;
                *lo = n < *lo ? n : *lo;
                *hi = n > *hi ? n : *hi;
            }
    if (*hi < *lo) {
        *lo = 60;
        *hi = 72;
    }
    if (*hi - *lo < 12) {
        int c = *hi + *lo;
        *lo = (c - 12) / 2;
        *hi = *lo + 12;
    }
}
static int32_t pl_pr(int n, int lo, int hi)  /* el radio de una altura */
{
    n = n < lo ? lo : n > hi ? hi : n;
    return PL_RIN + (n - lo) * (PL_ROUT - PL_RIN) / (hi - lo);
}
static void pl_arc_note(const pl_pass *q, const pl_note *N, uint32_t tot, int lo, int hi, int32_t th, uint16_t c)
{
    uint32_t x0 = q->x * PL_LQ + N->t, e = N->t + N->d < q->len * PL_LQ ? N->t + N->d : q->len * PL_LQ;
    int32_t span = (int32_t)((uint64_t)(q->x * PL_LQ + e - x0) * 4294967296ULL / tot), mn = 2734000;   /* 0,004 rad */
    span -= mn;                                   /* un respiro entre notas seguidas; como mínimo, un punto */
    if (span < mn / 2)
        span = mn / 2;
    pl_arc(PL_CX, PL_CY, pl_pr(N->n, lo, hi), th, pl_ph(x0, tot), span, c);
}
static int pl_visible(uint32_t x0, uint32_t x1, uint32_t tot)   /* el tramo cae en lo que se ve (±100°) */
{
    int64_t a = ((int64_t)x0 - lu.rot) % (int64_t)tot, b;
    if (a < 0)
        a += tot;
    if (a > (int64_t)tot / 2)
        a -= tot;
    b = a + (int64_t)(x1 - x0);
    return b > -(int64_t)tot * 100 / 360 && a < (int64_t)tot * 100 / 360;
}
static void pl_text_at(uint32_t ph, int32_t r, const char *s, uint16_t c)   /* texto centrado en un punto de la rueda */
{
    int32_t x = PL_CX + ((sine_i(ph) * r) >> 15), y = PL_CY - ((sine_i(ph + 0x40000000u) * r) >> 15);
    if (x > 10 && x < 230 && y > 26 && y < PL_Y1 && (x < 90 || x > 150))
        pb_text(x, y + 4, &AF_S, s, c, PB_BG, 'c');
}
static void pl_draw_wheel(void)
{
    pl_focus_t F;
    pl_pass q;
    uint32_t tot, i;
    int lo, hi;
    const uint16_t ring_g = PB_RGB(0x1f, 0x1f, 0x22);
    char b[40];
    pl_focus(&F);
    tot = F.tot;
    pl_range(&lo, &hi);
    pb_head("HOME", pls.rec ? "graba la toma" : pb.song.name, pl.follow ? 0 : "fijo", PB_GRAY);
    for (i = 1; i <= 3u; i++)                    /* la franja de la melodía: guías */
        pl_arc(PL_CX, PL_CY, PL_RIN + (int32_t)i * (PL_ROUT - PL_RIN) / 4, 1, 0xB8E38E39u /* −100° */, 0x8E38E38E, ring_g);
    PL_FOR_PASS(q) {
        uint32_t x0 = q.x * PL_LQ, x1 = (q.x + q.len) * PL_LQ, bar = (uint32_t)pv_meter_bar(pb_pmeter(q.prog)), tk = pb_pmeter(q.prog) == PV_M68 ? 6u : 4u, t;
        int s, sel = F.q.ok && q.part == F.q.part;
        uint16_t rc = PB_ROLEC[pb.song.prog[q.prog].role % PV_NROLES];
        int32_t gap = q.loop ? 3040000 : 11390000;    /* (0,008 y 0,03 rad, / 1,8) */
        if (!pl_visible(x0, x1, tot))
            continue;
        {
            int32_t span = (int32_t)((uint64_t)(x1 - x0) * 4294967296ULL / tot) - gap - 5470000;
            if (span < 6800000)
                span = 6800000;
            pl_arc(PL_CX, PL_CY, PL_R, 9, pl_ph(x0, tot) + (uint32_t)gap, span, sel ? rc : pl_mix(rc, PB_BG, 102));
        }
        for (t = tk; t < q.len; t += tk) {        /* los tiempos y los compases */
            int isb = t % bar == 0u;
            int32_t h = isb ? 6 : 3;
            pl_ray(PL_CX, PL_CY, pl_ph(x0 + t * PL_LQ, tot), PL_R - h, PL_R + h, 1, PB_DARK);
        }
        if (!(F.q.ok && q.part == F.q.part && q.loop == F.q.loop)) {   /* el nombre de la vuelta, afuera */
            strcpy(b, PB_RABBR[pb.song.prog[q.prog].role % PV_NROLES]);
            pb_num(q.loop + 1u, b + strlen(b));
            pl_y1 = 240;
            pl_text_at(pl_ph(x0 + (x1 - x0) / 2u, tot), PL_R + 16, b, sel ? PB_INK : PB_GRAY);
            pl_y1 = PL_Y1;
        }
        s = pl_src(q.part, q.loop, q.prog);
        if (s >= 0) {
            uint16_t nc = pl.key[s].ty == PL_TOMA ? PB_ORNG : PB_ACC;
            for (i = 0; i < pl.n[s]; i++)
                pl_arc_note(&q, &pl_notes((uint32_t)s)[i], tot, lo, hi, PL_NW, nc);
        }
        for (i = 0; i < 2u; i++) {               /* lo que se está grabando */
            const pl_pend_t *P = &pls.pend[i];
            uint32_t j;
            if (!P->on || !P->touched || (P->ty == PL_TOMA ? !(P->a == q.part && P->b == q.loop)
                                                            : !(pls.part == q.part && pls.loop == q.loop && P->pid == pls.pid)))
                continue;
            for (j = 0; j < P->n; j++)
                pl_arc_note(&q, &P->notes[j], tot, lo, hi, PL_NW, PL_RED);
        }
    }
    if (F.hit)                                   /* la más cercana, en blanco */
        pl_arc_note(&F.hq, &pl_notes((uint32_t)F.hs)[F.hn], tot, lo, hi, PL_NW + 2, PB_INK);
    if (!F.play)                                 /* el foco exacto */
        pl_ray(PL_CX, PL_CY, pl_ph(F.c, tot), PL_RIN - 4, PL_R - 5, 1, PB_RGB(0x5f, 0x5e, 0x5a));
    if (F.play) {                                /* la aguja: dónde va la canción */
        pl_ray(PL_CX, PL_CY, pl_ph((F.dq.x + (pls.lpos < F.dq.len ? pls.lpos : F.dq.len)) * PL_LQ, tot), PL_RIN - 6, PL_R + 5, 2,
               pls.rec ? PL_RED : PB_INK);
        {                                        /* en el centro, lo que está sonando */
            int32_t yc = PL_CY - PL_RIN + 26;
            const pv_player *P = &pb.pl;
            uint32_t lp = pb.song.part[F.dq.part].loops;
            pb_croman(P->cur_key, &P->cur, b);   /* (Port 40) N.C.: «N.C.»; abajo, el bajo que queda */
            if (pv_chord_nc(&P->cur) == PV_NC_ON)
                pv_chord_name(P->cur_key, &P->cur, b);
            pb_text(PL_CX, yc, &AF_M, b, pv_chord_nc(&P->cur) ? PB_GRAY : PB_INK, PB_BG, 'c');
            b[0] = 0;
            if (pv_chord_nc(&P->cur) == PV_NC_BASS) {
                strcpy(b, "bajo ");
                pb_nc_bass(P->cur_key, &P->cur, b + 5);
            } else if (pv_chord_nc(&P->cur) == PV_NC_ON)
                pv_roman(P->cur_key, &P->cur, b);
            strcat(b, b[0] ? "  en " : "en ");
            pv_key_name(P->cur_key, b + strlen(b));
            pb_text(PL_CX, yc + 15, &AF_S, b, P->in_mod ? PB_PINK : PB_GRAY, PB_BG, 'c');
            strcpy(b, pb.song.prog[F.dq.prog].name);
            strcat(b, " ");
            pb_num(F.dq.loop + 1u, b + strlen(b));
            strcat(b, "/");
            if (lp)
                pb_num(lp, b + strlen(b));
            else
                strcat(b, "\xE2\x88\x9E");
            strcat(b, " · c");
            pb_num(pls.lpos / (uint32_t)pv_meter_bar(pb_meter()) + 1u, b + strlen(b));
            pb_text(PL_CX, yc + 29, &AF_S, b, PB_GRAY, PB_BG, 'c');
            if (pls.nv) {
                strcpy(b, "loop ");
                pl_note_name(pls.last, b + strlen(b));
                pb_text(PL_CX, yc + 43, &AF_M, b, pls.rec ? PL_RED : PB_ACC, PB_BG, 'c');
            }
        }
    }
    if (F.q.ok) {                                /* la vuelta que está en el foco, junto a la marca */
        strcpy(b, PB_RABBR[pb.song.prog[F.q.prog].role % PV_NROLES]);
        pb_num(F.q.loop + 1u, b + strlen(b));
        pb_text(129, PL_CY - PL_R - 8 + 4, &AF_S, b, PB_INK, PB_BG, 'l');
    }
    for (i = 0; i < 7u; i++)                     /* la marca fija: aquí está el foco */
        cv_rect(115 + (int32_t)i * 5 / 7, PL_CY - PL_R - 14 + (int32_t)i, 11 - (int32_t)i * 10 / 7, 1, PB_INK);
}
/* la pizza: la canción entera, pequeña; cada tajada es una parte, del color de su sección. El contorno blanco es el
 * tercio que se ve en grande; la aguja, dónde va la canción */
static uint32_t pl_atan(int32_t x, int32_t y)    /* la fase (0 arriba, en el sentido del reloj) del punto (x, y) */
{
    float ax = (float)(x < 0 ? -x : x), ay = (float)(y < 0 ? -y : y), a, r;
    uint32_t ph;
    if (!x && !y)
        return 0;
    r = ax < ay ? ax / ay : ay / ax;             /* atan(r) en [0, π/4]: aproximación de 2º orden (~0,3°) */
    a = r * (0.7853982f + 0.273f * (1.0f - r));
    if (ax > ay)                                 /* desde el eje vertical */
        a = 1.5707963f - a;
    ph = (uint32_t)(a * 683565275.6f);           /* 2^32 / 2π */
    if (x >= 0 && y < 0)
        return ph;
    if (x >= 0)
        return 0x80000000u - ph;
    if (y >= 0)
        return 0x80000000u + ph;
    return 0u - ph;
}
static void pl_draw_pizza(void)
{
    pl_focus_t F;
    pl_pass q;
    const int32_t px = 19, py = 38, pr = 13;
    uint32_t tot, sx[PV_MAX_PARTS + 1], i, y, x;
    pl_focus(&F);
    tot = F.tot;
    pl_y0 = 0;
    pl_y1 = 240;
    for (i = 0; i <= PV_MAX_PARTS; i++)
        sx[i] = tot;
    PL_FOR_PASS(q)
        if (!q.loop)
            sx[q.part] = q.x * PL_LQ;
    for (y = 0; y < 33u; y++)
        for (x = 0; x < 33u; x++) {
            int32_t dx = (int32_t)x - 16, dy = (int32_t)y - 16, d2 = dx * dx + dy * dy;
            uint32_t ph, at, p;
            if (d2 > 16 * 16)
                continue;
            if (d2 > pr * pr) {
                cv_pset(px + dx, py + dy, PB_RGB(0x0b, 0x0b, 0x0c));
                continue;
            }
            ph = pl_atan(dx, dy);
            at = (uint32_t)((uint64_t)ph * tot >> 32);
            for (p = 0; p + 1u < pb.song.npart && sx[p + 1u] <= at; p++)
                ;
            {
                uint16_t c = PB_ROLEC[pb.song.prog[pb.song.part[p].prog].role % PV_NROLES];
                cv_pset(px + dx, py + dy, F.q.ok && F.q.part == p ? c : pl_mix(c, PB_RGB(0x0b, 0x0b, 0x0c), 115));
            }
        }
    for (i = 1; i < pb.song.npart; i++)          /* el borde de cada tajada */
        pl_ray(px, py, (uint32_t)((uint64_t)sx[i] * 4294967296ULL / tot), 0, pr, 1, PB_RGB(0x0b, 0x0b, 0x0c));
    {                                            /* el tercio que se ve: un contorno */
        uint32_t c = (uint32_t)((uint64_t)(uint32_t)lu.rot * 4294967296ULL / tot), w = 0x15555555u;   /* ±60° */
        pl_arc(px, py, pr + 2, 1, c - w, (int32_t)(2u * w), PB_INK);
        pl_ray(px, py, c - w, 0, pr + 2, 1, PB_INK);
        pl_ray(px, py, c + w, 0, pr + 2, 1, PB_INK);
        if (F.play)
            pl_ray(px, py, (uint32_t)((uint64_t)((F.dq.x + (pls.lpos < F.dq.len ? pls.lpos : F.dq.len)) * PL_LQ) * 4294967296ULL / tot),
                   0, pr + 2, 1, pls.rec ? PL_RED : PB_INK);
        pl_y0 = PL_Y0;
        pl_y1 = PL_Y1;
    }
}
static void pl_draw_info(void)
{
    pl_focus_t F;
    char b[64], t[16];
    uint16_t c = PB_GRAY;
    uint32_t g = pb_grp();
    const pl_note *N;
    pl_focus(&F);
    N = F.hit ? &pl_notes((uint32_t)F.hs)[F.hn] : 0;
    b[0] = 0;
    if (g > 0u && lu.kill && N) {
        strcpy(b, "¿borrar esta nota? OCT+");
        c = PB_PINK;
    } else if (g > 0u && lu.q >= 0) {
        if (F.hit && pl.n[F.hs]) {
            strcpy(b, "OCT+ cuantiza esta vuelta a ");
            strcat(b, PL_QG_NAME[lu.q]);
            strcat(b, " al ");
            pb_num(pl.qs, b + strlen(b));
            strcat(b, "%");
        } else
            strcpy(b, "nada que cuantizar");
    } else if (g > 0u) {
        if (N) {
            pl_note_name(N->n, b);
            strcat(b, " · ");
            pl_pos_txt(N->t, b + strlen(b));
            strcat(b, " ");
            pl_off_txt(N->t, b + strlen(b));
            strcat(b, " · ");
            pl_dur_txt(N->d, b + strlen(b));
            strcat(b, " · fuerza ");   /* (Port 31, v4.60) */
            pb_num(N->v, b + strlen(b));
        } else
            strcpy(b, "ninguna nota cerca · gira K1");
    } else if (lu.kill && F.q.ok) {
        int st = pl_find(PL_TOMA, F.q.part, F.q.loop);
        if (st >= 0 && pl.n[st])
            strcpy(b, "¿borrar la toma de esta vuelta? OCT+");
        else {
            strcpy(b, "¿borrar el gajo ");
            strcat(b, pb.song.prog[F.q.prog].name);
            strcat(b, "? OCT+");
        }
        c = PB_PINK;
    } else if (pls.rec && !pb.playing) {
        strcpy(b, "REC listo · PLAY y toca encima");
        c = PL_RED;
    } else if (F.q.ok) {
        int s = pl_src(F.q.part, F.q.loop, F.q.prog);
        uint32_t lp = pb.song.part[F.q.part].loops;
        strcpy(b, pb.song.prog[F.q.prog].name);
        strcat(b, " ");
        pb_num(F.q.loop + 1u, b + strlen(b));
        strcat(b, "/");
        if (lp)
            pb_num(lp, b + strlen(b));
        else
            strcat(b, "\xE2\x88\x9E");
        strcat(b, " · ");
        if (s >= 0) {
            strcat(b, pl.key[s].ty == PL_TOMA ? "toma " : "gajo ");
            pb_num(pl.n[s], t);
            strcat(b, t);
            strcat(b, " notas · OCT+ abre");
        } else
            strcat(b, "vacía · REC y PLAY graban");   /* (Port 31, v4.60) */
    }
    if (b[0])
        pb_clip(8, 196, &AF_S, b, c, PB_BG, 224);
}
/* la vuelta en grande, como rollo de piano, con la tónica marcada (drawLoopGajo) */
static void pl_draw_roll(void)
{
    int s = pl_tgt_slot();
    uint32_t part, prog, llen, n = s >= 0 ? pl.n[s] : 0u, i, len16;
    int song = lu.tgt.ty == PL_TOMA, lo = 127, hi = 0, nn;
    const int32_t x0 = 8, w = 224, y0 = 26, h = 146;
    char b[64], r[16];
    const pl_note *A = s >= 0 ? pl_notes((uint32_t)s) : 0, *N;
    uint16_t c = PB_GRAY;
    uint32_t g = pb_grp();
    pl_ctx(&part, &prog, &llen);
    len16 = llen / PL_LQ;
    if (lu.note >= n)
        lu.note = (uint8_t)(n ? n - 1u : 0u);
    strcpy(b, song ? "toma · " : "gajo · ");
    strcat(b, pb.song.prog[prog].name);
    if (song) {
        strcat(b, " ");
        pb_num(lu.tgt.b + 1u, b + strlen(b));
    }
    r[0] = 0;
    if (n) {
        pb_num(n, r);
        strcat(r, " notas");
    }
    pb_head("HOME", b, n ? r : 0, PB_GRAY);
    cv_rect(x0, y0, w, h, PB_RGB(0x15, 0x15, 0x17));
    for (i = 0; i <= len16; i += pl_click()) {
        int32_t x = x0 + (int32_t)(i * (uint32_t)w / len16);
        cv_rect(x > x0 + w - 1 ? x0 + w - 1 : x, y0, 1, h,
                i % (uint32_t)pv_meter_bar(pb_meter()) == 0u ? PB_RGB(0x3a, 0x3a, 0x37) : PB_RGB(0x23, 0x23, 0x26));
    }
    for (i = 0; i < n; i++) {
        lo = A[i].n < lo ? A[i].n : lo;
        hi = A[i].n > hi ? A[i].n : hi;
    }
    for (i = 0; i < 2u; i++)
        if (pls.pend[i].on && pls.pend[i].touched && pls.pend[i].ty == lu.tgt.ty && pls.pend[i].a == lu.tgt.a &&
            pls.pend[i].b == lu.tgt.b) {
            uint32_t j;
            for (j = 0; j < pls.pend[i].n; j++) {
                lo = pls.pend[i].notes[j].n < lo ? pls.pend[i].notes[j].n : lo;
                hi = pls.pend[i].notes[j].n > hi ? pls.pend[i].notes[j].n : hi;
            }
        }
    if (hi < lo) {
        lo = 60;
        hi = 72;
    }
    lo -= 2;
    hi += 2;
    if (hi - lo < 14) {
        int cc = (hi + lo + 1) / 2;
        lo = cc - 7;
        hi = cc + 7;
    }
    {
        int32_t rh = h / (hi - lo + 1);
        int32_t yb = y0 + (h - rh * (hi - lo + 1)) / 2;
#define PL_Y(nv) (yb + (hi - (nv)) * rh)
        for (nn = lo; nn <= hi; nn++)            /* la tónica, de guía */
            if ((nn - (int)pb.song.part[part].key.tonic) % 12 == 0)
                cv_rect(x0, PL_Y(nn), w, rh > 1 ? rh : 1, PB_RGB(0x1f, 0x2a, 0x26));
        for (i = 0; i < n; i++) {
            int32_t x = x0 + (int32_t)((uint64_t)A[i].t * (uint32_t)w / llen), ww = (int32_t)((uint64_t)A[i].d * (uint32_t)w / llen);
            uint16_t nc = song ? PB_ORNG : PB_ACC;
            ww = ww < 2 ? 2 : ww;
            if (x + ww > x0 + w) {               /* (0.76) sigue en la vuelta siguiente: hasta el borde, con una marca */
                ww = x0 + w - x;
                cv_rect(x0 + w - 2, PL_Y(A[i].n) - 2, 2, (rh - 1 > 2 ? rh - 1 : 2) + 4, PB_INK);
            }
            if (i == lu.note) {
                cv_frame(x - 1, PL_Y(A[i].n) - 1, ww + 2, (rh - 1 > 2 ? rh - 1 : 2) + 2, PB_INK);
                cv_rect(x, PL_Y(A[i].n), ww, rh - 1 > 2 ? rh - 1 : 2, nc);
            } else
                cv_rect(x, PL_Y(A[i].n), ww, rh - 1 > 2 ? rh - 1 : 2, pl_mix(nc, PB_RGB(0x15, 0x15, 0x17), 77u + A[i].v * 128u / 127u));
        }
        for (i = 0; i < 2u; i++) {               /* lo que se está grabando */
            const pl_pend_t *P = &pls.pend[i];
            uint32_t j;
            if (!P->on || !P->touched || P->ty != lu.tgt.ty || P->a != lu.tgt.a || P->b != lu.tgt.b)
                continue;
            for (j = 0; j < P->n; j++) {
                int32_t x = x0 + (int32_t)((uint64_t)P->notes[j].t * (uint32_t)w / llen), ww = (int32_t)((uint64_t)P->notes[j].d * (uint32_t)w / llen);
                cv_rect(x, PL_Y(P->notes[j].n), ww < 2 ? 2 : ww, rh - 1 > 2 ? rh - 1 : 2, PL_RED);
            }
        }
#undef PL_Y
    }
    if (pb.playing && pls.have && (song ? pls.part == lu.tgt.a && pls.loop == lu.tgt.b : pls.prog == lu.tgt.a))
        cv_rect(x0 + (int32_t)((pls.lpos < len16 ? pls.lpos : len16) * (uint32_t)w / len16), y0, 1, h, pls.rec ? PL_RED : PB_INK);
    N = lu.note < n ? &A[lu.note] : 0;
    b[0] = 0;
    if (lu.kill) {
        strcpy(b, "¿borrar esta nota? OCT+");
        c = PB_PINK;
    } else if (g == 2u) {
        if (n) {
            strcpy(b, "OCT+ cuantiza a ");
            strcat(b, PL_QG_NAME[pl.qg % 4u]);
            strcat(b, " al ");
            pb_num(pl.qs, b + strlen(b));
            strcat(b, "%");
        } else
            strcpy(b, "nada que cuantizar");
    } else if (!N) {
        strcpy(b, pls.rec ? "toca: queda grabado en esta sección" : "vacío · REC y PLAY para grabar");
        c = pls.rec ? PL_RED : PB_GRAY;
    } else {
        pl_note_name(N->n, b);
        strcat(b, " · ");
        pl_pos_txt(N->t, b + strlen(b));
        strcat(b, " ");
        pl_off_txt(N->t, b + strlen(b));
        strcat(b, " · ");
        pl_dur_txt(N->d, b + strlen(b));
        strcat(b, " · fuerza ");
        pb_num(N->v, b + strlen(b));
    }
    pb_clip(8, 188, &AF_S, b, c, PB_BG, 166);
    pb_text(232, 188, &AF_S, "OCT\xE2\x88\x92 rueda", PB_GRAY, PB_BG, 'r');
}
static void pb_draw_loop(void)
{
    if (cv_oy == 0)
        lu.px = 0;
    if (lu.view) {
        pl_draw_roll();
        return;
    }
    pl_draw_wheel();
    pl_draw_pizza();
    pl_draw_info();
}
/* lo que se ve del loop: si cambia, se dibuja otra vez (pb_signature) */
static uint32_t pl_sig(void)
{
    uint32_t h = 2166136261u, i;
    const uint8_t *b = (const uint8_t *)pl.pool;
#define PL_MIX(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
    PL_MIX(lu.view | lu.kill << 1 | (uint32_t)(uint8_t)lu.q << 2 | (uint32_t)lu.note << 10);
    PL_MIX(lu.cur);
    PL_MIX(lu.rot);
    PL_MIX(lu.tgt.ty | lu.tgt.a << 8 | lu.tgt.b << 16);
    PL_MIX(pl.used | pl.follow << 16 | (uint32_t)(uint8_t)pl.mx << 17);
    PL_MIX(pl.qs | pl.qg << 8 | pl.snd.fam << 12 | pl.snd.var << 18);
    for (i = 0; i < pl.used * sizeof(pl_note); i++)
        PL_MIX(b[i]);
    for (i = 0; i < PL_NSLOT; i++)
        PL_MIX(pl.key[i].ty | pl.key[i].a << 8 | pl.key[i].b << 16 | pl.n[i] << 24);
    PL_MIX(pls.rec | pls.gajo << 1 | pls.nv << 2 | pls.last << 4);
    PL_MIX(pls.pend[0].n | pls.pend[0].on << 8 | pls.pend[1].n << 9 | pls.pend[1].on << 17);
    if (pb.playing)
        PL_MIX(pls.lpos | pls.part << 16 | pls.loop << 24);
    for (i = 0; i < PL_HELD; i++)                /* la nota que se graba crece */
        if (pls.held[i].on)
            PL_MIX(pl_pos_now());
#undef PL_MIX
    return h;
}
