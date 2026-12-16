/* πbot dentro de Skiff (PIBOT=1): guardar la canción en la flash (hito 4, docs/PLAN.md).
 * Se incluye después de firmware/src/storage.c y project.c (web/emu/felucca_web.c): usa el almacén de Skiff
 * (st_save / st_load: copias A/B, CRC, la más nueva gana; un corte de luz deja la anterior).
 * Con PIBOT la interfaz de proyectos de Skiff no existe, así que sus cuatro espacios de proyecto son de πbot:
 *   OBJ_PROJECT0      la canción guardada (SAVE > canciones > guardar, SEL + SAVE)
 *   OBJ_PROJECT0 + 1  el autoguardado: lo último, para volver a encender donde se dejó
 *   OBJ_PROJECT0 + 2  (Port 30) el LOOP de la guardada (pibot_loop.c pl_pack: atado a la canción por su firma)
 *   OBJ_PROJECT0 + 3  (Port 30) el LOOP del autoguardado
 *   OBJ_PB_SLOT0..    (0.73) los lugares 2 a 8: la canción y su loop (storage.c: en USR2 y USR3); el 1 es OBJ_PROJECT0
 * El registro: "PIB1", la versión, el tamaño de pv_song, la canción, los sonidos y el teclado. */
#define PB_ST_MAGIC 0x31424950u                  /* "PIB1" */
#define PB_ST_VER 13u                            /* 2: con el ARP (la 1 se lee sin él); 3: con las LFO; 4: los tipos de FX;
                                                  * 5: el bajo; 6: el sonido del loop (Port 35); 7: el bajo en la mezcla
                                                  * (Port 41); 8: (0.49) la métrica y la manera de tocar de cada sección y
                                                  * acorde (pv_song más grande) y las 12 maneras del ARP con su ritmo;
                                                  * 9: (0.60) las líneas de bajo, al final (la 8 se lee sin ellas);
                                                  * 10: (0.63) la pista del bajo: su ENV y sus macros (la 9 se lee sin ella);
                                                  * 11: (0.66) igual; la manera es sólo de cada acorde (la 10 pasa la de
                                                  * su sección a sus acordes al leerse); 12: (0.70) igual; el destino
                                                  * de cada LFO es una máscara de canales (la 11 se pasa al leerse) */
#define PB_ST_NARP 12u                           /* (0.60) las maneras en el registro (se usan PV_NARP) */
_Static_assert(PV_NARP <= PB_ST_NARP, "las maneras caben en el registro");
#define PB_ST_SAVED (OBJ_PROJECT0)
#define PB_ST_AUTO (OBJ_PROJECT0 + 1u)
/* (Port 30) el bloque del loop de cada canción; (0.73) el de un lugar 2..8, el objeto que le sigue */
#define PB_ST_LOOP(obj) ((obj) < OBJ_COUNT ? (obj) + 2u : (obj) + 1u)
_Static_assert(ST_OBJ_END - OBJ_PB_SLOT0 == 2u * (PB_NSLOT - 1u), "(0.73) cada lugar 2..8, su canción y su loop");
static uint32_t pb_slot_obj(uint32_t i) { return i ? OBJ_PB_SLOT0 + 2u * (i - 1u) : PB_ST_SAVED; }
#define PB_AUTO_IDLE_MS 3000u                    /* el autoguardado espera 3 s sin cambios (y sin nada sonando) */

typedef struct { uint8_t len, st[8]; } pb_bfig8;   /* (0.60–0.71) una línea de bajo de un compás en corcheas */
/* (0.72) las líneas de bajo en semicorcheas, empaquetadas (registro 13): cada una, su largo y sus compases (1 byte), sus
 * 32 semicorcheas (1 byte cada una) y la fuerza de cada una en 4 bits. No caben en lo que quedaba libre del registro:
 * van donde estaban los parámetros de la pista del loop (tl: desde Port 38 el loop copia los de la melodía en cada
 * cuadro y al leer nadie los usaba), las líneas en corcheas (fig) y una cola (fig3) */
#define PB_FIGPK (PB_NFIG * (1u + PB_FIG_MAX + PB_FIG_MAX / 2u))
#define PB_FIGPK_TAIL (PB_FIGPK - 2u * (uint32_t)P_COUNT - PB_NFIG * 9u)
_Static_assert(PB_FIGPK > 2u * (uint32_t)P_COUNT + PB_NFIG * 9u, "las líneas empaquetadas llenan tl y fig, y algo más");
typedef struct {
    uint32_t magic;
    uint16_t ver, size;
    pv_song song;
    uint8_t snd[4];                              /* familia y variante de acordes y melodía */
    int8_t oct;
    uint8_t lock, kit, gl;                       /* kit: EDIT P3 (0 el del estilo); gl: metrónomo (bit 0), entrada (1, 2),
                                                  * (3, 4 sin uso: era el arte), (Port 31) idioma (5) */
    int16_t tp[3][P_COUNT];                      /* los parámetros de Skiff de acordes, melodía y batería (FX, ENV, LFO) */
    int16_t gp[11];                              /* los efectos globales de Skiff (PB_ST_G) */
    pb_arpset arp[PB_ST_NARP];                   /* (8) las maneras del ARP, A..L (2..7: una sola, sin ritmo); (0.60) se
                                                  * usan A..H, el lugar de las 12 queda (el registro 8 se lee igual) */
    pb_lfoset lfo[2];                            /* (3) las dos LFO */
    int16_t mst[4];                              /* (3) FX master: filtro, saturación, compresión, brillo */
    int16_t fxt[4];                              /* (4) los tipos de delay, reverb y modulación; el pre-delay */
    uint8_t bass[2];                             /* (5) el bajo: familia y variante (EDIT P4) */
    int16_t tl[P_COUNT];                         /* (6) los parámetros de Skiff de la pista del loop: macros, envío, ENV */
    int8_t mxb;                                  /* (7) el bajo en la mezcla (EDIT P5; los demás van en su P_LEVEL o en el
                                                  * bloque del loop) */
    pb_bfig8 fig[PB_NFIG];                       /* (9) las líneas de bajo, en corcheas; (13) ya no: en 0 */
    int16_t tb[P_COUNT];                         /* (10) los parámetros de Skiff de la pista del bajo: ENV, macros */
    uint8_t fig3[PB_FIGPK_TAIL];                 /* (13) la cola de las líneas en semicorcheas (pb_figpk_io) */
} pb_strec_t;
#define PB_ST8_SIZE PB_ST_RSZ(offsetof(pb_strec_t, fig))   /* (0.60) el registro de la 8 terminaba ahí */
#define PB_ST9_SIZE PB_ST_RSZ(offsetof(pb_strec_t, tb))    /* (0.63) el de la 9, ahí */
#define PB_ST12_SIZE PB_ST_RSZ(offsetof(pb_strec_t, fig3)) /* (0.72) el de la 10 a la 12, ahí */

/* (0.49) los registros de antes (versiones 1 a 7): la canción sin métrica ni manera por sección y acorde, un solo ARP
 * sin ritmo. Se leen a un búfer aparte y se pasan al registro de hoy (pb_store_old) */
typedef struct { uint8_t deg; int8_t alt; uint8_t qual, ext; int8_t inv; uint8_t mul; } pb_chord7;
typedef struct { char name[10]; uint8_t role, base, n; pb_chord7 ch[PV_MAX_CHORDS]; } pb_prog7;
typedef struct {
    char name[16];
    uint8_t bpm, end_stop, naming, nprog, npart;
    pb_prog7 prog[PV_MAX_PROGS];
    pv_part part[PV_MAX_PARTS];
    uint8_t meter;
} pb_song7;
typedef struct { uint8_t mode, rate, rep, range, gate, x[6][4]; } pb_arpset7;
typedef struct {
    uint32_t magic;
    uint16_t ver, size;
    pb_song7 song;
    uint8_t snd[4];
    int8_t oct;
    uint8_t lock, kit, gl;
    int16_t tp[3][P_COUNT];
    int16_t gp[11];
    pb_arpset7 arp;
    pb_lfoset lfo[2];
    int16_t mst[4];
    int16_t fxt[4];
    uint8_t bass[2];
    int16_t tl[P_COUNT];
    int8_t mxb;
} pb_strec7_t;
#define PB_ST_RSZ(x) (((x) + 3u) & ~(size_t)3u)  /* el registro viejo terminaba ahí, redondeado como el struct */
static const uint16_t PB_ST7_SIZE[8] = {0, PB_ST_RSZ(offsetof(pb_strec7_t, arp)), PB_ST_RSZ(offsetof(pb_strec7_t, lfo)),
                                        PB_ST_RSZ(offsetof(pb_strec7_t, fxt)), PB_ST_RSZ(offsetof(pb_strec7_t, bass)),
                                        PB_ST_RSZ(offsetof(pb_strec7_t, tl)), PB_ST_RSZ(offsetof(pb_strec7_t, mxb)),
                                        sizeof(pb_strec7_t)};
static const uint8_t PB_ST_TRK[3] = {PB_CHORD_TRK, PB_MEL_TRK, PB_DRUM_TRK};
static const uint8_t PB_ST_G[11] = {G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX, G_RSIZE, G_RDAMP, G_RTYPE, G_CMODE, G_CRATE,
                                    G_CDEPTH, G_CFDBK};
_Static_assert(sizeof(pb_strec_t) <= ST_PAYLOAD_MAX, "la canción de πbot cabe en un objeto del almacén");

static pb_strec_t pb_strec PB_POOL;
static uint8_t pb_figpk[PB_FIGPK] PB_POOL;
/* (0.72) las líneas, empaquetadas en pb_figpk, a su lugar en el registro (put) o de vuelta */
static void pb_figpk_io(int put)
{
    uint8_t *a = (uint8_t *)pb_strec.tl, *b = (uint8_t *)pb_strec.fig, *o = pb_figpk;
    uint32_t na = sizeof pb_strec.tl, nb = sizeof pb_strec.fig, i, k;
    if (put) {
        for (i = 0; i < PB_NFIG; i++) {
            const pb_bfig *F = &pb_figs[i];
            *o++ = (uint8_t)((F->len > PB_FIG_MAX ? 0u : F->len) | (F->bars == 2u ? 0x80u : 0u));
            memcpy(o, F->st, PB_FIG_MAX);
            o += PB_FIG_MAX;
            for (k = 0; k < PB_FIG_MAX; k += 2u)
                *o++ = (uint8_t)(pb_vel_q(F->vel[k]) | pb_vel_q(F->vel[k + 1u]) << 4);
        }
        memcpy(a, pb_figpk, na);
        memcpy(b, pb_figpk + na, nb);
        memcpy(pb_strec.fig3, pb_figpk + na + nb, sizeof pb_strec.fig3);
        return;
    }
    memcpy(pb_figpk, a, na);
    memcpy(pb_figpk + na, b, nb);
    memcpy(pb_figpk + na + nb, pb_strec.fig3, sizeof pb_strec.fig3);
}
static void pb_figpk_get(uint32_t i, pb_bfig *F)   /* la línea i de pb_figpk */
{
    const uint8_t *in = pb_figpk + i * (PB_FIGPK / PB_NFIG);
    uint32_t k;
    F->len = (uint8_t)(in[0] & 0x3Fu);
    F->bars = (uint8_t)(in[0] & 0x80u ? 2u : 1u);
    memcpy(F->st, in + 1, PB_FIG_MAX);
    for (k = 0; k < PB_FIG_MAX; k++)
        F->vel[k] = (uint8_t)(in[1u + PB_FIG_MAX + k / 2u] >> (k & 1u ? 4 : 0) & 15u ? pb_vel_of(in[1u + PB_FIG_MAX + k / 2u] >> (k & 1u ? 4 : 0) & 15u) : 0u);
}
static uint8_t pl_st_buf[PL_ST_MAX] __attribute__((aligned(4), section(".pool")));   /* (Port 30) */
_Static_assert(PL_ST_MAX <= ST_PAYLOAD_MAX, "el loop de una canción cabe en un objeto del almacén");
_Static_assert(sizeof(pb_strec7_t) <= PL_ST_MAX, "(0.49) un registro viejo cabe en el búfer del loop mientras se pasa");
static uint32_t pb_st_obj;                       /* el último leído (pb_store_get) */
static uint32_t pb_st_lh;                        /* (0.49) la firma con que se ata su loop (de un registro viejo: la de
                                                  * su canción como estaba guardada) */
static struct {
    uint32_t sig, seen, since;                   /* lo guardado / lo visto / desde cuándo no cambia */
} pb_auto;

/* una canción leída de la flash: dentro de los rangos del núcleo, o no se usa (w_song_validate del prototipo) */
static int pb_song_ok(pv_song *s)
{
    int p, i;
    if (s->nprog < 1 || s->nprog > PV_MAX_PROGS || s->npart < 1 || s->npart > PV_MAX_PARTS || s->naming >= PV_NNAMING)
        return 0;
    for (p = 0; p < s->nprog; p++) {
        pv_prog *P = &s->prog[p];
        if (P->n > PV_MAX_CHORDS || P->role >= PV_NROLES || !P->base)
            return 0;
        for (i = 0; i < P->n; i++)
            if (pv_chord_deg(&P->ch[i]) > 6 || (P->ch[i].deg & ~(7 | PV_NC_BITS)) ||
                (P->ch[i].deg & PV_NC_BITS) >> PV_NC_SHIFT >= PV_NNC)
                return 0;                        /* (Port 40) el grado y su N.C. */
        P->name[9] = 0;
        if (P->meter >= PV_NMETER)               /* (0.49) la métrica y la manera de la sección; de cada acorde */
            P->meter = s->meter < PV_NMETER ? s->meter : PV_M44;
        /* (0.60) en el byte arp, la manera (A..H: las I..L de antes vuelven a A) y la línea de bajo */
        P->arp = (uint8_t)((PB_PW(P) < PV_NARP ? PB_PW(P) : 0u) | (PB_PL(P) <= PB_NFIG ? PB_PL(P) : 0u) << 4);
        P->flags &= PV_PG_MASK;                  /* (0.52) tiempos exactos (REC TIEMPO) */
        for (i = 0; i < P->n; i++) {
            pv_chord *C = &P->ch[i];
            C->arp = (uint8_t)((PB_CW(C) <= PV_NARP ? PB_CW(C) : 0u) | (PB_CL(C) <= PB_NFIG + 1u ? PB_CL(C) : 0u) << 4);
        }
    }
    for (i = 0; i < s->npart; i++) {
        pv_part *T = &s->part[i];
        if (T->prog >= s->nprog || T->key.tonic > 11 || T->key.mode >= PV_NMODES)
            return 0;
        T->flags &= PV_PF_MASK;
        if (((T->flags & PV_PF_PLACE) >> PV_PF_PLACE_SH) >= PV_NPL)
            T->flags &= (uint8_t)~PV_PF_PLACE;
        if (((T->flags & PV_PF_STYLE) >> PV_PF_STYLE_SH) >= PV_NMS)
            T->flags &= (uint8_t)~PV_PF_STYLE;
        if (T->trans >= PV_NTR)
            T->trans = PV_TR_PIVOT;
        T->drum &= PV_DRUM_STYLE | PV_DRUM_NOFILL | PV_DRUM_ENERGY;
        if ((T->drum & PV_DRUM_ENERGY) == PV_DRUM_ENERGY)
            T->drum &= (uint8_t)~PV_DRUM_ENERGY;
        if ((T->drum & PV_DRUM_STYLE) > pv_drum_count())
            T->drum &= (uint8_t)~PV_DRUM_STYLE;
        T->dseed &= PV_DRUM_NVAR - 1;
    }
    if (s->meter >= PV_NMETER)
        s->meter = PV_M44;
    s->name[15] = 0;
    return 1;
}

static uint32_t pb_song_sig(void)                /* FNV de la canción y de los sonidos: si cambió */
{
    const uint8_t *b = (const uint8_t *)&pb.song;
    uint32_t h = 2166136261u, i;
    for (i = 0; i < sizeof pb.song; i++)
        h = (h ^ b[i]) * 16777619u;
    h = (h ^ (pb_snd[0].fam | pb_snd[0].var << 4 | pb_snd[1].fam << 8 | pb_snd[1].var << 12 | (uint32_t)pb_bas.fam << 16 |
              (uint32_t)pb_bas.var << 20 | (uint32_t)(uint8_t)pb_mxb << 24)) * 16777619u;
    for (i = 0; i < sizeof pb_arps; i++)          /* (0.49) las 12 maneras */
        h = (h ^ ((const uint8_t *)pb_arps)[i]) * 16777619u;
    for (i = 0; i < sizeof pb_figs; i++)          /* (0.60) las líneas de bajo */
        h = (h ^ ((const uint8_t *)pb_figs)[i]) * 16777619u;
    for (i = 0; i < sizeof pb_lfo; i++)
        h = (h ^ ((const uint8_t *)pb_lfo)[i]) * 16777619u;
    for (i = 0; i < sizeof pb_mst; i++)
        h = (h ^ ((const uint8_t *)pb_mst)[i]) * 16777619u;
    for (i = 0; i < sizeof pb_fxs; i++)
        h = (h ^ ((const uint8_t *)pb_fxs)[i]) * 16777619u;
    for (i = 0; i < 5u; i++) {                    /* (Port 35) también la pista del loop; (0.63) y la del bajo */
        const uint8_t *q = (const uint8_t *)trk[i < 3u ? PB_ST_TRK[i] : i == 3u ? PB_LOOP_TRK : PB_BASS_TRK].p;
        uint32_t j;
        for (j = 0; j < sizeof trk[0].p; j++)
            h = (h ^ q[j]) * 16777619u;
    }
    for (i = 0; i < sizeof PB_ST_G; i++)
        h = (h ^ (uint16_t)song.g[PB_ST_G[i]]) * 16777619u;
    h = (h ^ pl_data_hash()) * 16777619u;        /* (Port 30) el loop */
    h = (h ^ pb_slot_cur) * 16777619u;           /* (0.73) */
    return (h ^ (uint32_t)(uint8_t)pb.oct ^ pb.lock << 8 ^ (uint32_t)pb_kit << 9 ^ (uint32_t)(pb.metro | pb.countin << 1 | pb_lang << 5) << 13) * 16777619u;
}

static int pb_store_put(uint32_t obj)
{
    if (!flash_ok)
        return -1;
    memset(&pb_strec, 0, sizeof pb_strec);
    pb_strec.magic = PB_ST_MAGIC;
    pb_strec.ver = PB_ST_VER;
    pb_strec.size = (uint16_t)sizeof(pv_song);
    pb_strec.song = pb.song;
    pb_strec.snd[0] = pb_snd[0].fam;
    pb_strec.snd[1] = pb_snd[0].var;
    pb_strec.snd[2] = pb_snd[1].fam;
    pb_strec.snd[3] = pb_snd[1].var;
    pb_strec.bass[0] = pb_bas.fam;
    pb_strec.bass[1] = pb_bas.var;
    pb_strec.mxb = pb_mxb;
    pb_strec.oct = pb.oct;
    pb_strec.lock = (uint8_t)(pb.lock | (pb_slot_cur < PB_NSLOT ? pb_slot_cur + 1u : 0u) << 4);   /* (0.73) de qué lugar */
    pb_strec.kit = pb_kit;
    pb_strec.gl = (uint8_t)(pb.metro | pb.countin << 1 | (pb_lang & 1u) << 5);
    {
        uint32_t i;
        for (i = 0; i < 3u; i++)
            memcpy(pb_strec.tp[i], trk[PB_ST_TRK[i]].p, sizeof pb_strec.tp[i]);
        /* (Port 35) tl eran los parámetros de la pista del loop; (0.72) ahí van las líneas de bajo (pb_figpk_io) */
        memcpy(pb_strec.tb, trk[PB_BASS_TRK].p, sizeof pb_strec.tb);   /* (0.63) */
        for (i = 0; i < sizeof PB_ST_G; i++)
            pb_strec.gp[i] = song.g[PB_ST_G[i]];
    }
    memcpy(pb_strec.arp, pb_arps, sizeof pb_arps);
    pb_figpk_io(1);                              /* (0.60; 0.72 en semicorcheas, empaquetadas) */
    memcpy(pb_strec.lfo, pb_lfo, sizeof pb_lfo);
    memcpy(pb_strec.mst, pb_mst, sizeof pb_mst);
    memcpy(pb_strec.fxt, pb_fxs, sizeof pb_fxs);
    if (pb_frz.on) {                             /* congelada: se guarda como estaba */
        uint32_t i;
        for (i = 0; i < 3u; i++)
            pb_strec.tp[i][P_REV] = pb_frz.send[i];
        pb_strec.tb[P_REV] = pb_frz.send[3];     /* (0.68) y el bajo */
        for (i = 0; i < sizeof PB_ST_G; i++)
            if (PB_ST_G[i] == G_RSIZE)
                pb_strec.gp[i] = pb_frz.size;
    }
    {
        int r = st_save(obj, &pb_strec, sizeof pb_strec);
        if (r)
            return r;
    }
    return st_save(PB_ST_LOOP(obj), pl_st_buf, pl_pack(pl_st_buf, pl_song_hash(&pb.song)));   /* (Port 30) */
}
/* (0.49) un registro de las versiones 1 a 7 (n bytes, en pb_strec) al de hoy: la canción con su métrica en cada sección
 * y todo en la manera A; el ARP guardado (la 1: el de siempre) en las 12 maneras, sin ritmo. Lo que esa versión no
 * tenía queda como lo deja pb_store_use según pb_strec.ver. Su loop se ata con la firma de la canción como estaba */
static int pb_store_old(int n)
{
    const pb_strec7_t *O = (const pb_strec7_t *)pl_st_buf;
    uint32_t v = pb_strec.ver, i, p, c;
    if (v < 1u || v > 7u || n != (int)PB_ST7_SIZE[v] || pb_strec.size != sizeof(pb_song7))
        return 0;
    memcpy(pl_st_buf, &pb_strec, (size_t)n);     /* (el búfer del loop está libre: pb_store_use lo lee después) */
    memset((uint8_t *)pl_st_buf + n, 0, sizeof(pb_strec7_t) - (size_t)n);
    {
        const uint8_t *b = (const uint8_t *)&O->song;
        uint32_t h = 2166136261u;
        for (i = 0; i < sizeof O->song; i++)     /* pl_song_hash sobre la canción vieja */
            h = (h ^ b[i]) * 16777619u;
        pb_st_lh = h;
    }
    memset(&pb_strec, 0, sizeof pb_strec);
    pb_strec.magic = O->magic;
    pb_strec.ver = (uint16_t)v;
    pb_strec.size = sizeof(pv_song);
    memcpy(pb_strec.song.name, O->song.name, sizeof O->song.name);
    pb_strec.song.bpm = O->song.bpm;
    pb_strec.song.end_stop = O->song.end_stop;
    pb_strec.song.naming = O->song.naming;
    pb_strec.song.nprog = O->song.nprog;
    pb_strec.song.npart = O->song.npart;
    pb_strec.song.meter = O->song.meter < PV_NMETER ? O->song.meter : PV_M44;
    for (p = 0; p < PV_MAX_PROGS; p++) {
        const pb_prog7 *A = &O->song.prog[p];
        pv_prog *B = &pb_strec.song.prog[p];
        memcpy(B->name, A->name, sizeof B->name);
        B->role = A->role;
        B->base = A->base;
        B->n = A->n;
        for (c = 0; c < PV_MAX_CHORDS; c++) {
            B->ch[c].deg = A->ch[c].deg;
            B->ch[c].alt = A->ch[c].alt;
            B->ch[c].qual = A->ch[c].qual;
            B->ch[c].ext = A->ch[c].ext;
            B->ch[c].inv = A->ch[c].inv;
            B->ch[c].mul = A->ch[c].mul;
        }
        B->meter = pb_strec.song.meter;
    }
    memcpy(pb_strec.song.part, O->song.part, sizeof O->song.part);
    memcpy(pb_strec.snd, O->snd, sizeof O->snd);
    pb_strec.oct = O->oct;
    pb_strec.lock = O->lock;
    pb_strec.kit = O->kit;
    pb_strec.gl = O->gl;
    memcpy(pb_strec.tp, O->tp, sizeof O->tp);
    memcpy(pb_strec.gp, O->gp, sizeof O->gp);
    for (i = 0; i < PV_NARP; i++) {
        pb_arpset *A = &pb_strec.arp[i];
        if (v == 1u)
            *A = PB_ARP0;
        else {
            A->mode = O->arp.mode;
            A->rate = O->arp.rate;
            A->rep = O->arp.rep;
            A->range = O->arp.range;
            A->gate = O->arp.gate;
            memcpy(A->x, O->arp.x, sizeof A->x);
            A->rhy = 0;
        }
    }
    if (v >= 3u) {
        memcpy(pb_strec.lfo, O->lfo, sizeof O->lfo);
        memcpy(pb_strec.mst, O->mst, sizeof O->mst);
    } else
        memcpy(pb_strec.lfo, PB_LFO0, sizeof pb_strec.lfo);   /* (la 1 y la 2: sin LFO, apagadas; master en 0) */
    if (v >= 4u)
        memcpy(pb_strec.fxt, O->fxt, sizeof O->fxt);
    if (v >= 5u)
        memcpy(pb_strec.bass, O->bass, sizeof O->bass);
    if (v >= 6u)
        memcpy(pb_strec.tl, O->tl, sizeof O->tl);
    if (v >= 7u)
        pb_strec.mxb = O->mxb;
    return 1;
}
/* leer: 1 si hay una canción válida (queda en pb_strec, en el formato de hoy), 0 si no */
static int pb_store_get(uint32_t obj)
{
    int n;
    if (!flash_ok)
        return 0;
    pb_st_obj = obj;
    n = st_load(obj, &pb_strec, sizeof pb_strec);
    if (n < 8 || pb_strec.magic != PB_ST_MAGIC)
        return 0;
    if (pb_strec.ver == 8u || pb_strec.ver == 9u) {   /* (0.60) la 8: igual, sin las figuras de bajo; (0.63) la 9, sin la
                                                      * pista del bajo */
        if (n != (int)(pb_strec.ver == 8u ? PB_ST8_SIZE : PB_ST9_SIZE) || pb_strec.size != sizeof(pv_song))
            return 0;
        if (pb_strec.ver == 8u)
            memset(pb_strec.fig, 0, sizeof pb_strec.fig);
        memset(pb_strec.tb, 0, sizeof pb_strec.tb);
        pb_st_lh = pl_song_hash(&pb_strec.song);
    } else if (pb_strec.ver < 10u) {               /* (0.66) la 10 es como la 11: abajo */
        if (!pb_store_old(n))
            return 0;
    } else if (pb_strec.size != sizeof(pv_song) ||
               (pb_strec.ver == PB_ST_VER ? n != (int)sizeof pb_strec : pb_strec.ver > 12u || n != (int)PB_ST12_SIZE))
        return 0;                                /* (0.72) de la 10 a la 12, sin las líneas en semicorcheas */
    else
        pb_st_lh = pl_song_hash(&pb_strec.song);
    if (pb_strec.ver < 9u) {                     /* (0.60) antes no había líneas de bajo: esos bits, en 0 (los acordes del
                                                  * generador podían traer basura en el byte de la manera) */
        uint32_t p, c;
        for (p = 0; p < PV_MAX_PROGS; p++) {
            pb_strec.song.prog[p].arp &= 0x0Fu;
            for (c = 0; c < PV_MAX_CHORDS; c++)
                pb_strec.song.prog[p].ch[c].arp &= 0x0Fu;
        }
    }
    return pb_song_ok(&pb_strec.song);
}
static void pb_store_use(void)                   /* lo leído pasa a ser la canción, con sus sonidos */
{
    uint32_t d;
    pb.song = pb_strec.song;
    {                                            /* (Port 30) su loop; sin bloque (o de otra canción), vacío */
        int n = st_load(PB_ST_LOOP(pb_st_obj), pl_st_buf, sizeof pl_st_buf);
        pl_unpack(pl_st_buf, n > 0 ? (uint32_t)n : 0u, pb_st_lh);   /* (0.49) la firma con que se guardó */
        pl_fit_song();
    }
    for (d = 0; d < 2u; d++) {
        uint32_t f = pb_strec.snd[2u * d] % PB_NFAM;
        pb_snd[d].fam = (uint8_t)f;
        pb_snd[d].var = (uint8_t)(pb_strec.snd[2u * d + 1u] % PB_FAMS[f].n);
    }
    if (pb_strec.ver >= 5u) {                    /* el bajo; las de antes: el de fábrica */
        pb_bas.fam = (uint8_t)(pb_strec.bass[0] % PB_NBFAM);
        pb_bas.var = (uint8_t)(pb_strec.bass[1] % PB_BFAMS[pb_bas.fam].n);
    } else {
        pb_bas.fam = 1;
        pb_bas.var = 0;
    }
    pb_mxb = (int8_t)(pb_strec.ver < 7u ? 0 : pb_strec.mxb == PB_MX_OFF ? PB_MX_OFF   /* (Port 41) las de antes: 0 dB */
                      : clamp(pb_strec.mxb, PB_MX_MIN, PB_MX_MAX));
    pb.oct = (int8_t)(pb_strec.oct < -2 ? -2 : pb_strec.oct > 2 ? 2 : pb_strec.oct);
    pb.lock = pb_strec.lock & 1u;
    if (pb_st_obj == PB_ST_AUTO)                 /* (0.73) de qué lugar venía (los bits 4..7: el lugar + 1; 0 ninguno) */
        pb_slot_cur = (uint8_t)((pb_strec.lock >> 4) - 1u < PB_NSLOT ? (pb_strec.lock >> 4) - 1u : PB_SLOT_NONE);
    pb_kit = (uint8_t)(pb_strec.kit % (PV_NKIT + 1u));
    pb.metro = pb_strec.gl & 1u;
    pb.countin = (uint8_t)((pb_strec.gl >> 1) % 3u);
    /* (hito 5) los bits 3 y 4 de gl eran el arte al tocar, ya no está: se guardan en 0 y se ignoran */
    if (pb_st_obj == PB_ST_AUTO)                 /* (Port 31) el idioma es del aparato: sólo del autoguardado */
        pb_lang = (pb_strec.gl >> 5) & 1u;
    {                                            /* (0.49) las 12 maneras */
        uint32_t i;
        memcpy(pb_arps, pb_strec.arp, sizeof pb_arps);
        for (i = 0; i < PV_NARP; i++)
            pb_arp_fix(&pb_arps[i]);
        pb_arps[PB_AW_DEF] = PB_ARP0;            /* (0.66) «—», la fija */
        pb_aw = PB_AW_DEF;
        for (i = 0; i < pb.song.nprog; i++) {    /* (0.66) la manera de la sección pasa a sus acordes que la seguían
                                                  * (salvo si es igual a la fija: entonces «—» suena igual) */
            pv_prog *P = &pb.song.prog[i];
            uint32_t w = PB_PW(P) % PV_NARP, c;
            if (pb_strec.ver < 11u && memcmp(&pb_arps[w], &PB_ARP0, sizeof PB_ARP0))
                for (c = 0; c < P->n; c++)
                    if (!PB_CW(&P->ch[c]))
                        P->ch[c].arp = (uint8_t)(P->ch[c].arp | (w + 1u));
            P->arp &= 0xF0u;
        }
        if (pb_strec.ver >= 13u)
            pb_figpk_io(0);
        for (i = 0; i < PB_NFIG; i++) {          /* (0.60) las líneas de bajo, dentro de los rangos */
            pb_bfig *F = &pb_figs[i];
            uint32_t k;
            if (pb_strec.ver < 13u) {            /* (0.72) las de antes, en corcheas: cada una, dos semicorcheas */
                const pb_bfig8 *O = &pb_strec.fig[i];
                uint32_t n8 = O->len > 8u ? 0u : O->len;
                memset(F, 0, sizeof *F);
                F->len = (uint8_t)(2u * n8);
                for (k = 0; k < n8; k++) {
                    uint32_t c = O->st[k] > 2u + 47u * 3u + 2u ? PB_BF_REST : O->st[k];
                    F->st[2u * k] = (uint8_t)c;
                    F->st[2u * k + 1u] = (uint8_t)(c == PB_BF_REST ? PB_BF_REST : PB_BF_HOLD);
                }
                memset(F->vel, PB_BF_VEL, sizeof F->vel);
                continue;
            }
            pb_figpk_get(i, F);
            F->len = (uint8_t)(F->len > PB_FIG_MAX ? 0u : F->len);
            for (k = 0; k < PB_FIG_MAX; k++)
                if (F->st[k] > 2u + 47u * 3u + 2u)
                    F->st[k] = PB_BF_REST;
        }
    }
    {
        uint32_t i;
        memcpy(pb_lfo, pb_strec.lfo, sizeof pb_lfo);
        for (i = 0; i < 4u; i++)                  /* el master (las de antes: sin él, 0) */
            pb_mst[i] = (int16_t)clamp(pb_strec.mst[i], i == 1u || i == 2u ? 0 : -50, i == 1u || i == 2u ? 100 : 50);
        pb_mst_apply();
        for (i = 0; i < 2u; i++) {                /* dentro de los rangos */
            pb_lfo[i].shape %= 5u;
            pb_lfo[i].rate %= PB_NLRATE;
            pb_lfo[i].depth = pb_lfo[i].depth > 100u ? 100u : pb_lfo[i].depth;
            pb_lfo[i].dest %= PB_NLD;
            if (pb_strec.ver >= 3u && pb_strec.ver < 12u) {   /* (0.70) 0 acordes, 1 melodía, 2 batería, 3 todos (sin el
                                                               * bajo, que entonces no tenía LFO); (Port 38) 4 el loop */
                static const uint8_t M[5] = {PB_LT_CHORD, PB_LT_MEL, PB_LT_DRUM, PB_LT_CHORD | PB_LT_MEL | PB_LT_DRUM, PB_LT_MEL};
                pb_lfo[i].tgt = M[pb_lfo[i].tgt % 5u];
            }
            pb_lfo[i].tgt &= PB_LT_ALL;
            pb_lfo[i].sync %= 3u;
        }
    }
}

static void pb_store_sounds(void);

/* (0.73) el nombre al azar de una canción guardada: siempre con su artículo. En español artículo, sustantivo y adjetivo
 * (que concuerdan); en inglés artículo, adjetivo y sustantivo. Las tres ruedas de la tragamonedas (pibot_ui.c) */
static const char *const PB_NM_FN[] = {"nube", "lluvia", "luna", "calle", "noche", "ola", "sombra", "playa", "tarde", "flor",
                                       "carta", "isla", "voz", "chispa", "siesta", "niebla", "brisa", "piedra", "pluma",
                                       "radio", "selva", "fiesta", "ciudad", "barca"};
static const char *const PB_NM_MN[] = {"tren", "faro", "gato", "mar", "viento", "puerto", "eco", "sol", "cielo", "bosque",
                                       "verano", "domingo", "barco", "humo", "globo", "rayo", "lobo", "camino", "espejo",
                                       "tigre", "invierno", "jazmín", "volcán", "pájaro"};
static const char *const PB_NM_ADJ[][2] = {{"lento", "lenta"}, {"azul", "azul"}, {"dorado", "dorada"}, {"tibio", "tibia"},
                                           {"nuevo", "nueva"}, {"raro", "rara"}, {"lejano", "lejana"}, {"quieto", "quieta"},
                                           {"salvaje", "salvaje"}, {"eterno", "eterna"}, {"breve", "breve"}, {"roto", "rota"},
                                           {"claro", "clara"}, {"oculto", "oculta"}, {"feliz", "feliz"}, {"gris", "gris"},
                                           {"suave", "suave"}, {"dormido", "dormida"}, {"perdido", "perdida"}, {"rojo", "roja"},
                                           {"verde", "verde"}, {"blanco", "blanca"}, {"libre", "libre"}, {"lunar", "lunar"}};
static const char *const PB_NM_EADJ[] = {"slow", "blue", "golden", "warm", "new", "strange", "distant", "quiet", "wild",
                                         "endless", "brief", "broken", "clear", "hidden", "happy", "grey", "soft", "sleepy",
                                         "lost", "red", "green", "white", "free", "lunar", "late", "silver"};
static const char *const PB_NM_EN[] = {"cloud", "rain", "moon", "street", "night", "wave", "shadow", "beach", "evening",
                                       "flower", "letter", "island", "voice", "spark", "fog", "breeze", "stone", "feather",
                                       "radio", "train", "cat", "sea", "wind", "harbor", "echo", "sun", "sky", "forest",
                                       "summer", "boat", "smoke", "balloon", "wolf", "road", "garden", "mirror", "tiger"};
#define PB_NN(a) ((uint32_t)(sizeof(a) / sizeof(a)[0]))
static uint32_t pb_rng = 0x2545F491u;
static uint32_t pb_rnd(uint32_t n)               /* 0..n−1 (xorshift, mezclado con el reloj) */
{
    uint32_t x = pb_rng ^ fm1_ms * 2654435761u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    pb_rng = x ? x : 0x2545F491u;
    return x % n;
}
/* la palabra k (cualquiera: da la vuelta) de la rueda r (0 el artículo), en el idioma de la pantalla: la que pasa
 * mientras gira */
static const char *pb_name_word(uint32_t r, uint32_t k)
{
    static const char *const AE[4] = {"El", "La", "Un", "Una"}, *const AN[2] = {"The", "A"};
    if (pb_lang)
        return r == 0u ? AN[k % 2u] : r == 1u ? PB_NM_EADJ[k % PB_NN(PB_NM_EADJ)] : PB_NM_EN[k % PB_NN(PB_NM_EN)];
    if (r == 0u)
        return AE[k % 4u];
    if (r == 1u)
        return k & 1u ? PB_NM_FN[(k >> 1) % PB_NN(PB_NM_FN)] : PB_NM_MN[(k >> 1) % PB_NN(PB_NM_MN)];
    return PB_NM_ADJ[(k >> 1) % PB_NN(PB_NM_ADJ)][k & 1u];
}
static void pb_name_one(char *o, uint32_t n)
{
    const char *w[3];
    if (pb_lang) {
        uint32_t a = pb_rnd(PB_NN(PB_NM_EADJ));
        char c0 = PB_NM_EADJ[a][0];
        int vow = c0 == 'a' || c0 == 'e' || c0 == 'i' || c0 == 'o' || c0 == 'u';   /* (sin strchr: pibot_libc.c) */
        w[0] = pb_rnd(3u) ? "The" : vow ? "An" : "A";
        w[1] = PB_NM_EADJ[a];
        w[2] = PB_NM_EN[pb_rnd(PB_NN(PB_NM_EN))];
    } else {
        uint32_t f = pb_rnd(2u);
        w[1] = f ? PB_NM_FN[pb_rnd(PB_NN(PB_NM_FN))] : PB_NM_MN[pb_rnd(PB_NN(PB_NM_MN))];
        w[0] = pb_rnd(4u) ? (f ? "La" : "El") : (f ? "Una" : "Un");
        w[2] = PB_NM_ADJ[pb_rnd(PB_NN(PB_NM_ADJ))][f];
    }
    o[0] = 0;
    if (strlen(w[0]) + strlen(w[1]) + strlen(w[2]) + 2u >= n)
        return;                                  /* no cabe: otra */
    strcat(o, w[0]);
    strcat(o, " ");
    strcat(o, w[1]);
    strcat(o, " ");
    strcat(o, w[2]);
}
static void pb_name_new(char *o, uint32_t n)     /* uno que quepa y que no tenga otro lugar */
{
    uint32_t t, i;
    for (t = 0; t < 40u; t++) {
        pb_name_one(o, n);
        if (!o[0])
            continue;
        for (i = 0; i < PB_NSLOT; i++)
            if (pb_slots[i].used && !strcmp(pb_slots[i].name, o))
                break;
        if (i == PB_NSLOT)
            return;
    }
    strcpy(o, pb_lang ? "The new song" : "La canción");   /* (no pasa: hay cientos) */
}

/* (0.73) lo que tiene la canción leída (en pb_strec) y su loop: para la grilla de SAVE */
static int pb_rec_line_has(uint32_t L)           /* la línea de bajo L (0..7) tiene alguna nota */
{
    uint32_t k, n;
    if (pb_strec.ver >= 13u) {
        pb_bfig F;
        pb_figpk_get(L, &F);
        n = F.len > PB_FIG_MAX ? 0u : F.len;
        for (k = 0; k < n; k++)
            if (F.st[k] > PB_BF_HOLD)
                return 1;
        return 0;
    }
    n = pb_strec.fig[L].len > 8u ? 0u : pb_strec.fig[L].len;
    for (k = 0; k < n; k++)
        if (pb_strec.fig[L].st[k] > PB_BF_HOLD)
            return 1;
    return 0;
}
static void pb_slot_scan(uint32_t i)
{
    pb_slotinfo *S = &pb_slots[i];
    const pv_song *g = &pb_strec.song;
    uint32_t p, c;
    memset(S, 0, sizeof *S);
    if (!pb_store_get(pb_slot_obj(i)))
        return;
    S->used = 1;
    S->npart = g->npart;
    S->bpm = g->bpm;
    strncpy(S->name, g->name, sizeof S->name - 1u);
    if (pb_strec.ver >= 13u)
        pb_figpk_io(0);
    for (p = 0; p < g->nprog; p++) {
        const pv_prog *P = &g->prog[p];
        if (P->n)
            S->has |= PB_SH_CHORD;
        for (c = 0; c < P->n; c++) {
            uint32_t l = PB_CL(&P->ch[c]), line = l == 0u ? PB_PL(P) : l == 1u ? 0u : l - 1u;
            if (line && line <= PB_NFIG && pb_rec_line_has(line - 1u))
                S->has |= PB_SH_BASS;
        }
    }
    for (p = 0; p < g->npart; p++)
        if (g->part[p].drum & PV_DRUM_STYLE)
            S->has |= PB_SH_DRUM;
    {                                            /* su loop: de esta canción y con algo */
        int n = st_load(PB_ST_LOOP(pb_slot_obj(i)), pl_st_buf, sizeof pl_st_buf);
        pl_sthdr H;
        if (n >= (int)sizeof H) {
            memcpy(&H, pl_st_buf, sizeof H);
            if (H.magic == PL_ST_MAGIC && H.song == pb_st_lh && H.nslot)
                S->has |= PB_SH_LOOP;
        }
    }
}
static void pb_slots_scan(void)
{
    uint32_t i;
    for (i = 0; i < PB_NSLOT; i++)
        pb_slot_scan(i);
}

/* las llamadas de pibot_ui.c */
/* (0.73) guardar en el lugar i: si la canción no venía de ahí, con un nombre nuevo al azar (1 en *named). 0 guardada */
static int pb_slot_save(uint32_t i, int *named)
{
    int r;
    *named = i != pb_slot_cur;
    if (*named)
        pb_name_new(pb.song.name, sizeof pb.song.name);
    {
        uint8_t was = pb_slot_cur;
        pb_slot_cur = (uint8_t)i;
        r = pb_store_put(pb_slot_obj(i));
        if (r)
            pb_slot_cur = was;
    }
    if (!r)
        pb_auto.sig = 0;                         /* y el autoguardado, al rato */
    pb_slot_scan(i);
    return r;
}
static int pb_slot_load(uint32_t i)              /* 1 cargada, con sus sonidos */
{
    if (!pb_store_get(pb_slot_obj(i)))
        return 0;
    pb_store_use();
    pb_store_sounds();
    pb_slot_cur = (uint8_t)i;
    return 1;
}
static int pb_slot_del(uint32_t i)               /* 0 borrado: un registro vacío (sin "PIB1") */
{
    static const uint32_t Z = 0;
    int r = flash_ok ? st_save(pb_slot_obj(i), &Z, sizeof Z) : -1;
    if (!r && pb_slot_cur == i)
        pb_slot_cur = PB_SLOT_NONE;
    pb_slot_scan(i);
    return r;
}
/* SEL + SAVE: en su lugar; si no tiene, en el primero libre (con nombre). 0 guardada, -2 no hay lugar libre */
static int pb_save_song(int *slot, int *named)
{
    uint32_t i = pb_slot_cur;
    if (i >= PB_NSLOT) {
        pb_slots_scan();
        for (i = 0; i < PB_NSLOT && pb_slots[i].used; i++)
            ;
        if (i == PB_NSLOT)
            return -2;
    }
    *slot = (int)i;
    return pb_slot_save(i, named);
}
/* al encender: lo último (el autoguardado), si hay; si no, la de fábrica que pibot_boot ya cargó */
static int pb_store_boot(void)
{
    int ok = pb_store_get(PB_ST_AUTO);
    if (ok)
        pb_store_use();
    pb_auto.sig = pb_auto.seen = pb_song_sig();
    pb_auto.since = fm1_ms;
    return ok;
}
/* cada cuadro (pibot_input): la canción cambió y lleva PB_AUTO_IDLE_MS quieta, nada suena: se guarda. En el aparato,
 * borrar un sector de la flash detiene el audio un momento: por eso sólo con todo en silencio */
static void pb_autosave_tick(void)
{
    uint32_t s = pb_song_sig();
    if (s != pb_auto.seen) {
        pb_auto.seen = s;
        pb_auto.since = fm1_ms;
        return;
    }
    if (s == pb_auto.sig || fm1_ms - pb_auto.since < PB_AUTO_IDLE_MS || pb.playing || pb_aud.on ||
        song.playing || fm1_in.notes)
        return;
    if (!pb_store_put(PB_ST_AUTO))
        pb_auto.sig = s;
    else
        pb_auto.since = fm1_ms;                  /* (no se pudo: lo intenta otra vez más tarde) */
}

/* (0.54) hay cambios que el autoguardado todavía no guardó (el punto del encabezado) */
static int pb_unsaved(void) { return pb_auto.seen != pb_auto.sig; }

/* (Port 35) los parámetros guardados de una pista, dentro de sus rangos. Los del motor (P_E0..P_E7), los del INSERT
 * (P_IA..P_IC) y la ENV sincronizada tienen el rango que dicen el motor y el tipo (track_desc): en TP (params.c) las
 * macros no tienen rango (0..0), y acotarlas ahí las dejaba en 0 al encender. Primero los demás (el motor, el tipo de
 * INSERT y ENV SYNC ya puestos), después esos */
static int pb_st_special(uint32_t j)
{
    return (j >= P_E0 && j <= P_E7) || (j >= P_IA && j <= P_IC) || j == P_ATK || j == P_DEC || j == P_REL;
}
static void pb_st_tp_load(track_t *t, const int16_t *src)
{
    uint32_t j;
    for (j = 0; j < P_COUNT; j++)
        if (!pb_st_special(j))
            t->p[j] = (int16_t)clamp(src[j], TP[j].min, TP[j].max);
    for (j = 0; j < P_COUNT; j++)
        if (pb_st_special(j)) {
            const param_desc_t *d = track_desc(t, j);
            t->p[j] = (int16_t)clamp(src[j], d->min, d->max);
        }
    t->p[P_AMODE] = 0;                           /* (el ARP es el de πbot, no el de la pista) */
}

/* web_power_on / main.c: después de pibot_boot */
/* los sonidos de lo leído: el preset de cada uno y encima sus parámetros como quedaron (FX, ENV, LFO) */
static void pb_store_sounds(void)
{
    uint32_t i;
    pb_snd_apply(0);
    pb_snd_apply(1);
    pb_bass_apply();
    for (i = 0; i < 3u; i++)                     /* dentro de los rangos de Skiff */
        pb_st_tp_load(&trk[PB_ST_TRK[i]], pb_strec.tp[i]);
    if (pb_strec.ver >= 10u && pb_bas_pre()->eng != PB_BASS_CHORDS) {   /* (0.63) el bajo como quedó (las de antes: el de
                                                                         * fábrica de su familia) */
        pb_st_tp_load(&trk[PB_BASS_TRK], pb_strec.tb);
        pb_bsend_own = 1;                        /* (0.68) sus envíos, los guardados */
        trk[PB_BASS_TRK].p[P_VOICE] = V_MONO;
        trk[PB_BASS_TRK].p[P_LEVEL] = pb_mx_lv(PB_MX_BASS, pb_mxb);
    }
    pl_snd_apply();                              /* (Port 38) el loop: el de la melodía (lo guardado en tl no se lee) */
    for (i = 0; i < sizeof PB_ST_G; i++)
        song.g[PB_ST_G[i]] = (int16_t)clamp(pb_strec.gp[i], GP[PB_ST_G[i]].min, GP[PB_ST_G[i]].max);
    song.g[G_BPM] = pb.song.bpm;
    if (pb_strec.ver >= 4u) {                     /* los tipos de FX; las de antes: lo de Skiff que guardaron */
        memcpy(pb_fxs, pb_strec.fxt, sizeof pb_fxs);
        pb_fx_apply();
    } else
        pb_fx_from_g();
}
static void pibot_store_boot(void)
{
    pb_lang = 1;                                  /* (0.71) de fábrica, en inglés; lo guardado manda */
    if (!pb_store_boot())
        return;
    pb_store_sounds();
    pb_auto.sig = pb_auto.seen = pb_song_sig();
}
