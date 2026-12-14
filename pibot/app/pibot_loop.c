/* πbot: LOOP (prototipo v4.59, index.src.html "LOOP (v4.59)"): una melodía grabada encima de la canción.
 * Se incluye después de pibot_app.c (web/emu/felucca_web.c). Es una capa aparte: sólo LEE el reloj del reproductor
 * (la parte, la vuelta, lpos y la sección que suenan) y programa sus notas en su propia pista; no toca pivot_core,
 * pivot_gen ni pivot_drum, ni el formato de la canción. Una canción sin loop suena exactamente igual que antes.
 *
 *   gajo   lo grabado en una sección: suena cada vez que esa sección suena, en cualquier parte y vuelta
 *   toma   lo grabado en una vuelta de una parte ("parte:vuelta"): suena sólo ahí y, donde existe, manda sobre el gajo
 *   nota   posición y duración en 1/24 de semicorchea (96 por negra), altura, fuerza; cada gajo o toma guarda además
 *          la tónica y el modo de la parte donde se grabó (una toma o un gajo se graban en una sola vuelta, así que
 *          todas sus notas comparten tonalidad)
 *   sigue el tono  (de fábrica) al sonar en otra tonalidad, la nota se mueve a la tónica más cercana y, si es de la
 *          escala, al mismo grado del modo nuevo (loopPitch)
 *   voces  como mucho 2 a la vez, en la pista 5 de Skiff (PB_LOOP_TRK, una de las livianas); una tercera corta a la más
 *          vieja. Nunca le quita una voz apretada a otra pista (pl_room)
 *
 * Memoria: PL_NMAX notas en total (PL_SMAX por gajo o toma) en un solo arreglo, cada gajo o toma un tramo seguido
 * (pl.off, en el orden de los lugares). Los lugares (PL_NSLOT) tienen su llave (gajo de la sección a, toma de la parte
 * a, vuelta b); al borrar una parte o una sección la llave queda libre pero las notas se quedan mientras el deshacer
 * pueda devolverlas (pb_undo_uses, pibot_ui.c), y se recogen cuando hace falta lugar (pl_gc). */
#define PL_LQ 24u                            /* pasos finos por semicorchea */
#define PL_NMAX 560u                         /* notas en total: cabe en un objeto del almacén (pl_pack) */
#define PL_SMAX 128u                         /* notas por gajo o toma */
#define PL_NSLOT 64u                         /* gajos y tomas (con los que el deshacer guarda) */
#define PL_NQ 64u                            /* notas programadas (encender y apagar) */
enum { PL_FREE, PL_GAJO, PL_TOMA };
/* (Port 41) la mezcla (EDIT P5): el volumen de cada pista respecto del de fábrica, en pasos de LEVEL de Skiff (0,5 dB);
 * debajo de PB_MX_MIN, apagada */
#define PB_MX_MIN (-48)                      /* −24 dB */
#define PB_MX_MAX 12                         /* +6 dB */
#define PB_MX_OFF (-128)
typedef struct { uint16_t t, d; uint8_t n, v; } pl_note;     /* t, d en 1/24 de semicorchea; n MIDI; v 1..127 */
typedef struct { uint8_t ty, a, b; } pl_key;                 /* gajo: a = sección · toma: a = parte, b = vuelta */
_Static_assert(sizeof(pl_note) == 6u, "una nota del loop: 6 bytes");

static struct {
    pl_key key[PL_NSLOT], kprev[PL_NSLOT];   /* las llaves; kprev: como estaban (el deshacer ve si cambiaron) */
    uint8_t km[PL_NSLOT], n[PL_NSLOT];       /* tónica | modo << 4 de cuando se grabó; cuántas notas */
    uint16_t off[PL_NSLOT], used;            /* dónde empieza cada uno en pool (en orden); cuántas hay en total */
    pl_note pool[PL_NMAX];
    uint8_t follow;                          /* sigue el tono */
    int8_t mx;                               /* (Port 41) su volumen en la mezcla (EDIT P5): pasos de 0,5 dB, PB_MX_* */
    uint8_t qs, qg;                          /* cuantizar: intensidad %, grilla */
    struct { uint8_t fam, var; } snd;        /* (Port 38: ya no se usa; el loop suena como la melodía) se guarda igual */
} pl PB_POOL;

/* la reproducción y la grabación (el lado del audio) */
#define PL_HELD 2u
typedef struct {
    uint8_t on, touched, ended, ty, a, b, km, n;
    uint16_t pid, llen;                      /* la vuelta; su largo en semicorcheas */
    pl_note notes[PL_SMAX];
} pl_pend_t;
static struct {
    uint8_t have, part, loop, prog;          /* la vuelta que suena (la última semicorchea) */
    uint16_t pid, llen, lpos;
    struct { int32_t due; uint8_t note, vel; uint16_t id; } q[PL_NQ];   /* vel 0: apagar */
    uint32_t nq;
    struct { uint8_t note; uint16_t id; } v[2];   /* las que suenan, la más vieja primero */
    uint32_t nv;
    uint16_t id;
    uint8_t rec, gajo;                       /* REC en LOOP; por gajo (si no, toma de canción) */
    pl_pend_t pend[2];
    struct { uint8_t on, k, pi; uint8_t ni; } held[PL_HELD];   /* tecla, su grabación y su nota */
    uint32_t ons, drops, peak;               /* (pruebas) notas encendidas, perdidas por falta de voces, máximo a la vez */
    uint8_t last, lastv;                     /* la última que sonó (la pantalla: "loop C5") */
    uint8_t log[64];                         /* (pruebas) las últimas que sonaron */
    uint32_t logi;
    uint32_t last_on, last_off;              /* fm1_ms */
} pls PB_POOL;

/* ------------------------------------------------------------ las notas --- */
static int pb_undo_uses(uint32_t slot);      /* (pibot_ui.c) el deshacer guarda este lugar */
static uint32_t pl_total(void) { return pl.used; }
static pl_note *pl_notes(uint32_t s) { return &pl.pool[pl.off[s]]; }
static int pl_find(uint32_t ty, uint32_t a, uint32_t b)
{
    uint32_t s;
    for (s = 0; s < PL_NSLOT; s++)
        if (pl.key[s].ty == ty && pl.key[s].a == a && (ty == PL_GAJO || pl.key[s].b == b))
            return (int)s;
    return -1;
}
/* el lugar s pasa a tener n notas (las primeras se conservan); 0 si no cabe */
static int pl_resize(uint32_t s, uint32_t n)
{
    int32_t dl = (int32_t)n - pl.n[s];
    uint32_t end = pl.off[s] + pl.n[s], j;
    if (n > PL_SMAX || (int32_t)pl.used + dl > (int32_t)PL_NMAX)
        return 0;
    if (dl)
        memmove(&pl.pool[(int32_t)end + dl], &pl.pool[end], (pl.used - end) * sizeof(pl_note));
    for (j = s + 1u; j < PL_NSLOT; j++)
        pl.off[j] = (uint16_t)(pl.off[j] + dl);
    pl.used = (uint16_t)(pl.used + dl);
    pl.n[s] = (uint8_t)n;
    return 1;
}
/* lo que ninguna llave ni el deshacer usa, se recoge */
static void pl_gc(void)
{
    uint32_t s;
    for (s = 0; s < PL_NSLOT; s++)
        if (pl.key[s].ty == PL_FREE && pl.n[s] && !pb_undo_uses(s))
            pl_resize(s, 0);
}
static int pl_set(uint32_t s, const pl_note *src, uint32_t n)
{
    if (!pl_resize(s, n)) {
        pl_gc();
        if (!pl_resize(s, n))
            return 0;
    }
    memcpy(pl_notes(s), src, n * sizeof(pl_note));
    return 1;
}
/* el lugar de un gajo o una toma; si no hay, uno libre (-1: no queda) */
static int pl_slot(uint32_t ty, uint32_t a, uint32_t b, int make)
{
    int s = pl_find(ty, a, b), k;
    if (s >= 0 || !make)
        return s;
    for (k = 0; k < 2; k++, pl_gc()) {
        uint32_t i;
        for (i = 0; i < PL_NSLOT; i++)
            if (pl.key[i].ty == PL_FREE && !pb_undo_uses(i) && !pl.n[i]) {
                pl.key[i].ty = (uint8_t)ty;
                pl.key[i].a = (uint8_t)a;
                pl.key[i].b = (uint8_t)(ty == PL_TOMA ? b : 0u);
                pl.km[i] = 0;
                return (int)i;
            }
    }
    return -1;
}
static void pl_sort(pl_note *A, uint32_t n)  /* por posición (inserción: son pocas) */
{
    uint32_t i, j;
    for (i = 1; i < n; i++) {
        pl_note x = A[i];
        for (j = i; j > 0 && A[j - 1u].t > x.t; j--)
            A[j] = A[j - 1u];
        A[j] = x;
    }
}
/* lo que suena en esta vuelta: la toma si tiene notas; si no, el gajo de su sección. -1: nada */
static int pl_src(uint32_t part, uint32_t loop, uint32_t prog)
{
    int s = pl_find(PL_TOMA, part, loop);
    if (s >= 0 && pl.n[s])
        return s;
    s = pl_find(PL_GAJO, prog, 0);
    return s >= 0 && pl.n[s] ? s : -1;
}
/* la canción cambió de forma: las tomas siguen a su parte y los gajos a su sección (loopRemap). part: la nueva parte
 * de cada una (-1 se va), o 0 para no tocar las tomas; lo mismo prog con los gajos */
static void pl_remap(int (*part)(int), int (*prog)(int))
{
    uint32_t s;
    for (s = 0; s < PL_NSLOT; s++) {
        pl_key *K = &pl.key[s];
        int (*f)(int) = K->ty == PL_TOMA ? part : K->ty == PL_GAJO ? prog : 0;
        int r;
        if (!f)
            continue;
        r = f(K->a);
        if (r < 0)
            K->ty = PL_FREE;                     /* (las notas quedan mientras el deshacer las pueda devolver) */
        else
            K->a = (uint8_t)r;
    }
}
static int pl_rm_i, pl_rm_j;
static int pl_f_gone(int p) { return p == pl_rm_i ? -1 : p > pl_rm_i ? p - 1 : p; }
static int pl_f_ins(int p) { return p >= pl_rm_i ? p + 1 : p; }
static int pl_f_swap(int p) { return p == pl_rm_i ? pl_rm_j : p == pl_rm_j ? pl_rm_i : p; }
static void pl_part_gone(uint32_t i) { pl_rm_i = (int)i; pl_remap(pl_f_gone, 0); }
static void pl_part_ins(uint32_t i) { pl_rm_i = (int)i; pl_remap(pl_f_ins, 0); }
static void pl_part_swap(uint32_t i, uint32_t j) { pl_rm_i = (int)i; pl_rm_j = (int)j; pl_remap(pl_f_swap, 0); }
static void pl_prog_gone(uint32_t i) { pl_rm_i = (int)i; pl_remap(0, pl_f_gone); }
/* otra canción (de fábrica, plantilla): el loop queda vacío. Las llaves se sueltan; las notas, si el deshacer no las
 * guarda, se recogen ya */
static void pl_clear(void)
{
    uint32_t s;
    for (s = 0; s < PL_NSLOT; s++)
        pl.key[s].ty = PL_FREE;
    pl_gc();
}
static void pl_keys_sync(void) { memcpy(pl.kprev, pl.key, sizeof pl.key); }
static int pl_keys_changed(void) { return memcmp(pl.kprev, pl.key, sizeof pl.key) != 0; }

/* ------------------------------------------------------- sigue el tono --- */
/* la altura que suena: la grabada, movida a la tonalidad de la parte; por grado si es de la escala (loopPitch) */
static uint32_t pl_pitch(uint32_t n, uint32_t km, pv_key K)
{
    int32_t k = (int32_t)(km & 15u), sh, rel, d, r;
    const uint8_t *S = pv_scale((uint8_t)((km >> 4) % PV_NMODES)), *S2 = pv_scale((uint8_t)(K.mode % PV_NMODES));
    if (!pl.follow)
        return n;
    sh = (((int32_t)K.tonic - k) % 12 + 12) % 12;
    if (sh > 6)
        sh -= 12;
    rel = (((int32_t)n - k) % 12 + 12) % 12;
    for (d = 0; d < 7 && S[d] != rel; d++)
        ;
    r = (int32_t)n - rel + sh + (d < 7 ? S2[d] : rel);
    return (uint32_t)(r < 0 ? 0 : r > 127 ? 127 : r);
}
/* un grado de la escala arriba o abajo (loopStep); una nota fuera de la escala va a la más cercana */
static uint32_t pl_step(uint32_t n, uint32_t km, int32_t d)
{
    const uint8_t *S = pv_scale((uint8_t)((km >> 4) % PV_NMODES));
    int32_t k = (int32_t)(km & 15u), rel = (((int32_t)n - k) % 12 + 12) % 12, base = (int32_t)n - rel, i, x, r;
    for (i = 0; i < 7 && S[i] != rel; i++)
        ;
    if (i == 7) {
        for (x = 1; x < 12; x++) {
            int32_t r2 = rel + d * x, m = (r2 % 12 + 12) % 12, j;
            for (j = 0; j < 7 && S[j] != m; j++)
                ;
            if (j < 7) {
                r = base + r2;
                return (uint32_t)(r < 24 ? 24 : r > 108 ? 108 : r);
            }
        }
        return n;
    }
    i += d;
    {
        int32_t oct = i >= 0 ? i / 7 : -((6 - i) / 7);
        i -= oct * 7;
        r = base + oct * 12 + S[i];
    }
    return (uint32_t)(r < 24 ? 24 : r > 108 ? 108 : r);
}

/* ----------------------------------------------------------- las voces --- */
/* lugar para una nota del loop sin quitarle una voz apretada a otra pista: con lugar en el presupuesto de Skiff, sí;
 * si no, el loop suelta una suya; si no tiene, sirve una voz que ya se está soltando (la cola de una nota). Si todas
 * están apretadas, la nota no suena (pls.drops) */
static int pl_room(void)
{
    track_t *t = &trk[PB_LOOP_TRK];
    uint32_t p, i;
    if (voices_busy() < VOICE_BUDGET)
        return 1;
    for (i = 0; i < NVOICE; i++)                 /* la más vieja del loop */
        if (t->v[i].active && t->v[i].stage != 4u) {
            uint32_t j, o = i;
            for (j = i + 1u; j < NVOICE; j++)
                if (t->v[j].active && t->v[j].stage != 4u && t->v[j].age < t->v[o].age)
                    o = j;
            voice_kill(&t->v[o]);
            return 1;
        }
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            if (trk[p].v[i].active && trk[p].v[i].stage != 4u && !trk[p].v[i].gate)
                return 1;
    return 0;
}
static void pl_voice_off(uint32_t k)
{
    trk_note_off(&trk[PB_LOOP_TRK], pls.v[k].note);
    memmove(&pls.v[k], &pls.v[k + 1u], (pls.nv - k - 1u) * sizeof pls.v[0]);
    pls.nv--;
}
static void pl_voice_on(uint32_t note, uint32_t vel, uint16_t id)
{
    uint32_t k;
    for (k = 0; k < pls.nv; k++)                 /* la misma altura: se vuelve a tocar en su voz */
        if (pls.v[k].note == note) {
            memmove(&pls.v[k], &pls.v[k + 1u], (pls.nv - k - 1u) * sizeof pls.v[0]);
            pls.nv--;
            break;
        }
    while (pls.nv >= 2u)                         /* dos a la vez, como mucho: la más vieja se corta */
        pl_voice_off(0);
    if (!pl_room()) {
        pls.drops++;
        return;
    }
    trk_note_on(&trk[PB_LOOP_TRK], note, vel);
    pls.v[pls.nv].note = (uint8_t)note;
    pls.v[pls.nv].id = id;
    pls.nv++;
    pls.ons++;
    if (pls.nv > pls.peak)
        pls.peak = pls.nv;
    pls.last = (uint8_t)note;
    pls.log[pls.logi++ & 63u] = (uint8_t)note;
    pls.lastv = (uint8_t)vel;
    pls.last_on = fm1_ms;
}
static void pl_q(int32_t due, uint32_t note, uint32_t vel, uint16_t id)
{
    if (pls.nq >= PL_NQ)
        return;
    pls.q[pls.nq].due = due;
    pls.q[pls.nq].note = (uint8_t)note;
    pls.q[pls.nq].vel = (uint8_t)vel;
    pls.q[pls.nq].id = id;
    pls.nq++;
}
/* cada bloque (pibot_block): lo programado que ya toca */
static void pl_block(uint32_t n)
{
    uint32_t i, k = 0;
    for (i = 0; i < pls.nq; i++) {
        if (pls.q[i].due < (int32_t)n) {
            if (pls.q[i].vel)
                pl_voice_on(pls.q[i].note, pls.q[i].vel, pls.q[i].id);
            else {
                uint32_t j;
                for (j = 0; j < pls.nv; j++)
                    if (pls.v[j].id == pls.q[i].id) {
                        pl_voice_off(j);
                        pls.last_off = fm1_ms;
                        break;
                    }
            }
            continue;
        }
        pls.q[k] = pls.q[i];
        pls.q[k].due -= (int32_t)n;
        k++;
    }
    pls.nq = k;
}

/* ---------------------------------------------------------- la grabación --- */
static pl_pend_t *pl_pend_of(uint32_t pid)
{
    uint32_t i;
    for (i = 0; i < 2u; i++)
        if (pls.pend[i].on && pls.pend[i].pid == pid)
            return &pls.pend[i];
    return 0;
}
/* dónde va la canción ahora, en 1/24 de semicorchea dentro de la vuelta: la semicorchea que suena más lo que pasó de
 * ella (pb.acc: las muestras desde la última). Es la hora de la tecla: el teclado se lee en este mismo bloque */
static uint32_t pl_pos_now(void)
{
    uint32_t s16 = beat_samples() / 4u, p = pls.lpos * PL_LQ + (s16 ? pb.acc * PL_LQ / s16 : 0u), mx = pls.llen * PL_LQ;
    return p >= mx ? mx - 1u : p;
}
static void pl_rec_on(uint32_t k, uint32_t note)
{
    pl_pend_t *P;
    uint32_t h;
    if (!pls.rec || !pb.playing || pb.pl.solo >= 0 || !pls.have)
        return;
    for (h = 0; h < PL_HELD && pls.held[h].on; h++)
        ;
    if (h == PL_HELD)                            /* dos a la vez, como mucho */
        return;
    P = pl_pend_of(pls.pid);
    if (!P) {
        uint32_t i = pls.pend[0].on ? 1u : 0u;
        if (pls.pend[i].on)
            return;                              /* (la anterior aún no se guarda: no pasa, se guarda en el cuadro) */
        P = &pls.pend[i];
        memset(P, 0, offsetof(pl_pend_t, notes));
        P->on = 1;
        P->pid = pls.pid;
        P->llen = pls.llen;
        P->ty = pls.gajo ? PL_GAJO : PL_TOMA;
        P->a = pls.gajo ? pls.prog : pls.part;
        P->b = pls.gajo ? 0u : pls.loop;
        P->km = (uint8_t)(pb.song.part[pls.part].key.tonic | pb.song.part[pls.part].key.mode << 4);
    }
    if (P->n >= PL_SMAX)
        return;
    P->touched = 1;
    P->notes[P->n].t = (uint16_t)pl_pos_now();
    P->notes[P->n].d = 1;
    P->notes[P->n].n = (uint8_t)note;
    P->notes[P->n].v = 100;
    pls.held[h].on = 1;
    pls.held[h].k = (uint8_t)k;
    pls.held[h].pi = (uint8_t)(P - pls.pend);
    pls.held[h].ni = P->n;
    P->n++;
}
static void pl_held_end(uint32_t h, int truncate)   /* la nota apretada termina: ahora, o al final de su vuelta */
{
    pl_pend_t *P = &pls.pend[pls.held[h].pi];
    pl_note *N = &P->notes[pls.held[h].ni];
    uint32_t mx = (uint32_t)P->llen * PL_LQ, e = truncate || P->pid != pls.pid ? mx : pl_pos_now();
    N->d = (uint16_t)(e > N->t ? e - N->t : 1u);
    if (N->t + N->d > mx)
        N->d = (uint16_t)(mx > N->t ? mx - N->t : 1u);
    if (!N->d)
        N->d = 1;
    pls.held[h].on = 0;
}
static void pl_rec_off(uint32_t k)
{
    uint32_t h;
    for (h = 0; h < PL_HELD; h++)
        if (pls.held[h].on && pls.held[h].k == k)
            pl_held_end(h, 0);
}

/* -------------------------------------------------------- la reproducción --- */
/* cada semicorchea de la canción (pb_tick, después del reproductor; no en la audición de una sección): anota la vuelta
 * y programa las notas que caen en ella (loopTick). Mientras se regraba, lo viejo calla desde la primera nota nueva */
static void pl_tick(void)
{
    const pv_player *P = &pb.pl;
    uint32_t s16 = beat_samples() / 4u, i, prog = pb.song.part[P->part].prog;
    int fresh = !pls.have || P->lpos == 0u || P->part != pls.part || P->loop != pls.loop, s;
    pl_pend_t *R;
    if (P->solo >= 0)
        return;
    if (fresh) {
        pl_pend_t *O = pl_pend_of(pls.pid);
        uint32_t h;
        if (O) {
            for (h = 0; h < PL_HELD; h++)        /* lo que sigue apretado termina con su vuelta */
                if (pls.held[h].on && &pls.pend[pls.held[h].pi] == O)
                    pl_held_end(h, 1);
            O->ended = 1;
        }
        pls.pid++;
        pls.have = 1;
    }
    pls.part = P->part;
    pls.loop = P->loop;
    pls.prog = (uint8_t)prog;
    pls.lpos = P->lpos;
    pls.llen = P->llen ? P->llen : (uint16_t)pv_meter_bar(pb_pmeter(prog));
    s = pl_src(P->part, P->loop, prog);
    R = pl_pend_of(pls.pid);
    if (R && R->touched && s >= 0 && (R->ty == PL_TOMA || (pl.key[s].ty == PL_GAJO && pl.key[s].a == R->a)))
        s = -1;                                  /* se está regrabando y ya tocaste: lo viejo calla */
    if (s < 0 || pl.mx == PB_MX_OFF)         /* (Port 41) apagado en la mezcla: ni se encola */
        return;
    {
        const pl_note *A = pl_notes((uint32_t)s);
        uint32_t lo = P->lpos * PL_LQ, hi = lo + PL_LQ;
        pv_key K = pb.song.part[P->part].key;
        for (i = 0; i < pl.n[s]; i++) {
            uint32_t vel;
            if (A[i].t < lo || A[i].t >= hi)
                continue;
            vel = A[i].v;                        /* (Port 41) el volumen va en la pista (la mezcla), no en la fuerza */
            pls.id++;
            pl_q((int32_t)((A[i].t - lo) * s16 / PL_LQ), pl_pitch(A[i].n, pl.km[s], K), vel, pls.id);
            pl_q((int32_t)((A[i].t - lo + A[i].d) * s16 / PL_LQ) - 1, 0, 0, pls.id);
        }
    }
}
/* la canción paró: lo que suena del loop se suelta; lo que se grababa termina (y se guarda en el próximo cuadro) */
static void pl_stop(void)
{
    uint32_t h, i;
    for (h = 0; h < PL_HELD; h++)
        if (pls.held[h].on)
            pl_held_end(h, 0);
    for (i = 0; i < 2u; i++)
        if (pls.pend[i].on)
            pls.pend[i].ended = 1;
    while (pls.nv)
        pl_voice_off(0);
    pls.nq = 0;
    pls.have = 0;
}
/* al terminar una vuelta en que tocaste, lo grabado reemplaza a lo anterior (loopCommit); si no tocaste, queda lo que
 * había. Fuera del audio (pibot_input): un paso de deshacer por vuelta (pb_undo_loop) */
static void pb_undo_loop(uint32_t slot, uint16_t tag);
static uint8_t pl_full;                      /* no cupo: el aviso */
static void pl_commit(void)
{
    uint32_t i;
    for (i = 0; i < 2u; i++) {
        pl_pend_t *P = &pls.pend[i];
        int s;
        if (!P->on || !P->ended)
            continue;
        P->on = 0;
        if (!P->touched || !P->n)
            continue;
        pl_sort(P->notes, P->n);
        s = pl_slot(P->ty, P->a, P->b, 1);
        if (s < 0) {
            pl_full = 1;
            continue;
        }
        pb_undo_loop((uint32_t)s, (uint16_t)(0x8000u | P->pid));
        if (!pl_set((uint32_t)s, P->notes, P->n)) {
            pl_full = 1;
            continue;
        }
        pl.km[s] = P->km;
        pl_keys_sync();
    }
}
static void pl_rec_set(uint32_t on, uint32_t gajo)
{
    uint32_t h;
    if (!on && pls.rec) {
        for (h = 0; h < PL_HELD; h++)
            if (pls.held[h].on)
                pl_held_end(h, 0);
        for (h = 0; h < 2u; h++)
            if (pls.pend[h].on)
                pls.pend[h].ended = 1;
    }
    pls.rec = (uint8_t)on;
    pls.gajo = (uint8_t)gajo;
}

/* ------------------------------------------------------------- guardar --- */
/* el bloque del loop en la flash (pibot_store.c lo guarda junto a la canción, en otro objeto del almacén). Se ata a
 * la canción por su firma: si no es la misma (o no hay bloque), el loop queda vacío.
 *   cabecera  "PIL1", la firma de la canción, versión, cuántos, sigue el tono, volumen, cuantizar, el sonido
 *   por gajo o toma  tipo, a, b, tónica | modo << 4, cuántas notas · y sus notas: t, d (16 bits), altura, fuerza */
#define PL_ST_MAGIC 0x314C4950u                  /* "PIL1" */
typedef struct { uint32_t magic, song; uint8_t ver, nslot, follow, vol, qs, qg, fam, var; } pl_sthdr;   /* vol: (versión 2,
                                              * Port 41) la mezcla del loop (int8); en la 1, la fuerza 0..100 */
#define PL_ST_MAX (sizeof(pl_sthdr) + PL_NSLOT * 5u + PL_NMAX * 6u)
static uint32_t pl_song_hash(const pv_song *s)
{
    const uint8_t *b = (const uint8_t *)s;
    uint32_t h = 2166136261u, i;
    for (i = 0; i < sizeof *s; i++)
        h = (h ^ b[i]) * 16777619u;
    return h;
}
static uint32_t pl_pack(uint8_t *o, uint32_t songh)
{
    pl_sthdr H;
    uint32_t s, i, k = sizeof H;
    memset(&H, 0, sizeof H);
    H.magic = PL_ST_MAGIC;
    H.song = songh;
    H.ver = 2;
    H.follow = pl.follow;
    H.vol = (uint8_t)pl.mx;
    H.qs = pl.qs;
    H.qg = pl.qg;
    H.fam = pl.snd.fam;
    H.var = pl.snd.var;
    for (s = 0; s < PL_NSLOT; s++) {
        const pl_note *A = pl_notes(s);
        if (pl.key[s].ty == PL_FREE || !pl.n[s])
            continue;
        o[k++] = pl.key[s].ty;
        o[k++] = pl.key[s].a;
        o[k++] = pl.key[s].b;
        o[k++] = pl.km[s];
        o[k++] = pl.n[s];
        for (i = 0; i < pl.n[s]; i++) {
            o[k++] = (uint8_t)A[i].t;
            o[k++] = (uint8_t)(A[i].t >> 8);
            o[k++] = (uint8_t)A[i].d;
            o[k++] = (uint8_t)(A[i].d >> 8);
            o[k++] = A[i].n;
            o[k++] = A[i].v;
        }
        H.nslot++;
    }
    memcpy(o, &H, sizeof H);
    return k;
}
/* (Port 41) el volumen viejo del loop (la fuerza de las notas, 0..100 %) en pasos de 0,5 dB: 40·log10(vol / 100), al más
 * cercano; 0 era callado */
static int8_t pl_vol_db(uint32_t vol)
{
    uint32_t x = 100u << 16;                     /* 100 · 10^(s / 40), en Q16 */
    int32_t s = 0;
    if (!vol)
        return PB_MX_OFF;
    while (s > PB_MX_MIN && (vol << 16) < (uint32_t)(((uint64_t)x * 63677u) >> 16)) {   /* medio paso: 10^(−1/80) */
        x = (uint32_t)(((uint64_t)x * 61870u) >> 16);                                     /* un paso: 10^(−1/40) */
        s--;
    }
    return (int8_t)s;
}
static void pl_defaults(void)
{
    pl.follow = 1;
    pl.mx = -4;                                  /* (Port 41) −2 dB: lo que sonaba con la fuerza al 80 % de antes */
    pl.qs = 100;
    pl.qg = 0;
    pl.snd.fam = 6;                              /* (Port 38: ya no se usa; el loop suena como la melodía) */
    pl.snd.var = 1;
}
/* leer: 1 si el bloque es de esta canción y está sano (si no, el loop queda vacío, con lo de fábrica) */
static int pl_unpack(const uint8_t *b, uint32_t len, uint32_t songh)
{
    pl_sthdr H;
    uint32_t s, k = sizeof H, i, ns = 0, nt = 0;
    memset(&pl, 0, sizeof pl);
    pl_defaults();
    if (len < sizeof H)
        return 0;
    memcpy(&H, b, sizeof H);
    if (H.magic != PL_ST_MAGIC || (H.ver != 1u && H.ver != 2u) || H.song != songh || H.nslot > PL_NSLOT)
        return 0;
    for (s = 0; s < H.nslot; s++) {              /* primero, que todo esté dentro de los límites */
        uint32_t n;
        if (k + 5u > len)
            return 0;
        n = b[k + 4u];
        if (b[k] != PL_GAJO && b[k] != PL_TOMA)
            return 0;
        if (!n || n > PL_SMAX || (nt += n) > PL_NMAX || k + 5u + n * 6u > len)
            return 0;
        k += 5u + n * 6u;
    }
    k = sizeof H;
    pl.follow = H.follow ? 1u : 0u;
    if (H.ver == 1u)                             /* (Port 41) la fuerza de antes, en dB */
        pl.mx = pl_vol_db(H.vol > 100u ? 100u : H.vol);
    else
        pl.mx = (int8_t)H.vol == PB_MX_OFF ? PB_MX_OFF : (int8_t)H.vol < PB_MX_MIN ? PB_MX_MIN
              : (int8_t)H.vol > PB_MX_MAX ? PB_MX_MAX : (int8_t)H.vol;
    pl.qs = H.qs < 10u || H.qs > 100u ? 100u : H.qs;
    pl.qg = H.qg % 4u;
    pl.snd.fam = H.fam;                          /* (pibot_ui.c los pone dentro de rango) */
    pl.snd.var = H.var;
    for (s = 0; s < H.nslot; s++, ns++) {
        uint32_t n = b[k + 4u];
        pl.key[ns].ty = b[k];
        pl.key[ns].a = b[k + 1u];
        pl.key[ns].b = b[k + 2u];
        pl.km[ns] = (uint8_t)((b[k + 3u] & 15u) % 12u | ((b[k + 3u] >> 4) % PV_NMODES) << 4);
        pl.off[ns] = pl.used;
        pl.n[ns] = (uint8_t)n;
        k += 5u;
        for (i = 0; i < n; i++, k += 6u) {
            pl_note *N = &pl.pool[pl.used++];
            N->t = (uint16_t)(b[k] | b[k + 1u] << 8);
            N->d = (uint16_t)(b[k + 2u] | b[k + 3u] << 8);
            N->n = b[k + 4u] > 127u ? 127u : b[k + 4u];
            N->v = b[k + 5u] < 1u ? 1u : b[k + 5u] > 127u ? 127u : b[k + 5u];
            if (!N->d)
                N->d = 1;
        }
        pl_sort(pl_notes(ns), n);
    }
    for (; ns < PL_NSLOT; ns++)
        pl.off[ns] = pl.used;
    pl_keys_sync();
    return 1;
}
/* las tomas y gajos que ya no tienen dónde sonar (una canción leída con partes o secciones de menos) se sueltan */
static void pl_fit_song(void)
{
    uint32_t s;
    for (s = 0; s < PL_NSLOT; s++)
        if ((pl.key[s].ty == PL_TOMA && pl.key[s].a >= pb.song.npart) ||
            (pl.key[s].ty == PL_GAJO && pl.key[s].a >= pb.song.nprog))
            pl.key[s].ty = PL_FREE;
    pl_gc();
    pl_keys_sync();
}
/* la firma de lo que hay (el autoguardado ve si cambió) */
static uint32_t pl_data_hash(void)
{
    const uint8_t *b = (const uint8_t *)pl.pool;
    uint32_t h = 2166136261u, i;
    for (i = 0; i < pl.used * sizeof(pl_note); i++)
        h = (h ^ b[i]) * 16777619u;
    for (i = 0; i < PL_NSLOT; i++)
        h = (h ^ (uint32_t)(pl.key[i].ty | pl.key[i].a << 8 | pl.key[i].b << 16) ^ (uint32_t)pl.n[i] << 24 ^ pl.km[i]) * 16777619u;
    return (h ^ (uint32_t)(pl.follow | (uint32_t)(uint8_t)pl.mx << 1 | pl.qs << 8 | pl.qg << 15 | pl.snd.fam << 17 | pl.snd.var << 22)) * 16777619u;
}
static void pl_boot(void)
{
    memset(&pl, 0, sizeof pl);
    memset(&pls, 0, sizeof pls);
    pl_defaults();
}
