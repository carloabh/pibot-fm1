/* πbot dentro de Skiff (PIBOT=1): guardar la canción en la flash (hito 4, docs/PLAN.md).
 * Se incluye después de firmware/src/storage.c y project.c (web/emu/felucca_web.c): usa el almacén de Skiff
 * (st_save / st_load: copias A/B, CRC, la más nueva gana; un corte de luz deja la anterior).
 * Con PIBOT la interfaz de proyectos de Skiff no existe, así que sus cuatro espacios de proyecto son de πbot:
 *   OBJ_PROJECT0      la canción guardada (SAVE > canciones > guardar, SEL + SAVE)
 *   OBJ_PROJECT0 + 1  el autoguardado: lo último, para volver a encender donde se dejó
 *   OBJ_PROJECT0 + 2  (Port 30) el LOOP de la guardada (pibot_loop.c pl_pack: atado a la canción por su firma)
 *   OBJ_PROJECT0 + 3  (Port 30) el LOOP del autoguardado
 * El registro: "PIB1", la versión, el tamaño de pv_song, la canción, los sonidos y el teclado. */
#define PB_ST_MAGIC 0x31424950u                  /* "PIB1" */
#define PB_ST_VER 7u                             /* 2: con el ARP (la 1 se lee sin él); 3: con las LFO; 4: los tipos de FX;
                                                  * 5: el bajo; 6: el sonido del loop (Port 35); 7: el bajo en la mezcla
                                                  * (Port 41) */
#define PB_ST_SAVED (OBJ_PROJECT0)
#define PB_ST_AUTO (OBJ_PROJECT0 + 1u)
#define PB_ST_LOOP(obj) ((obj) + 2u)            /* (Port 30) el bloque del loop de cada canción */
#define PB_AUTO_IDLE_MS 3000u                    /* el autoguardado espera 3 s sin cambios (y sin nada sonando) */

typedef struct {
    uint32_t magic;
    uint16_t ver, size;
    pv_song song;
    uint8_t snd[4];                              /* familia y variante de acordes y melodía */
    int8_t oct;
    uint8_t lock, kit, gl;                       /* kit: EDIT P3 (0 el del estilo); gl: metrónomo (bit 0), entrada (1, 2),
                                                  * arte (3, 4), (Port 31) idioma (5) */
    int16_t tp[3][P_COUNT];                      /* los parámetros de Skiff de acordes, melodía y batería (FX, ENV, LFO) */
    int16_t gp[11];                              /* los efectos globales de Skiff (PB_ST_G) */
    pb_arpset arp;                               /* (2) el ARP */
    pb_lfoset lfo[2];                            /* (3) las dos LFO */
    int16_t mst[4];                              /* (3) FX master: filtro, saturación, compresión, brillo */
    int16_t fxt[4];                              /* (4) los tipos de delay, reverb y modulación; el pre-delay */
    uint8_t bass[2];                             /* (5) el bajo: familia y variante (EDIT P4) */
    int16_t tl[P_COUNT];                         /* (6) los parámetros de Skiff de la pista del loop: macros, envío, ENV */
    int8_t mxb;                                  /* (7) el bajo en la mezcla (EDIT P5; los demás van en su P_LEVEL o en el
                                                  * bloque del loop) */
} pb_strec_t;
#define PB_ST_RSZ(x) (((x) + 3u) & ~(size_t)3u)  /* el registro viejo terminaba ahí, redondeado como el struct */
#define PB_ST_V1_SIZE PB_ST_RSZ(offsetof(pb_strec_t, arp))
#define PB_ST_V2_SIZE PB_ST_RSZ(offsetof(pb_strec_t, lfo))
#define PB_ST_V3_SIZE PB_ST_RSZ(offsetof(pb_strec_t, fxt))
#define PB_ST_V4_SIZE PB_ST_RSZ(offsetof(pb_strec_t, bass))
#define PB_ST_V5_SIZE PB_ST_RSZ(offsetof(pb_strec_t, tl))
#define PB_ST_V6_SIZE PB_ST_RSZ(offsetof(pb_strec_t, mxb))
static const uint8_t PB_ST_TRK[3] = {PB_CHORD_TRK, PB_MEL_TRK, PB_DRUM_TRK};
static const uint8_t PB_ST_G[11] = {G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX, G_RSIZE, G_RDAMP, G_RTYPE, G_CMODE, G_CRATE,
                                    G_CDEPTH, G_CFDBK};
_Static_assert(sizeof(pb_strec_t) <= ST_PAYLOAD_MAX, "la canción de πbot cabe en un objeto del almacén");

static pb_strec_t pb_strec PB_POOL;
static uint8_t pl_st_buf[PL_ST_MAX] __attribute__((aligned(4), section(".pool")));   /* (Port 30) */
_Static_assert(PL_ST_MAX <= ST_PAYLOAD_MAX, "el loop de una canción cabe en un objeto del almacén");
static uint32_t pb_st_obj;                       /* el último leído (pb_store_get) */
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
    for (i = 0; i < sizeof pb_as; i++)
        h = (h ^ ((const uint8_t *)&pb_as)[i]) * 16777619u;
    for (i = 0; i < sizeof pb_lfo; i++)
        h = (h ^ ((const uint8_t *)pb_lfo)[i]) * 16777619u;
    for (i = 0; i < sizeof pb_mst; i++)
        h = (h ^ ((const uint8_t *)pb_mst)[i]) * 16777619u;
    for (i = 0; i < sizeof pb_fxs; i++)
        h = (h ^ ((const uint8_t *)pb_fxs)[i]) * 16777619u;
    for (i = 0; i < 4u; i++) {                    /* (Port 35) también la pista del loop */
        const uint8_t *q = (const uint8_t *)trk[i < 3u ? PB_ST_TRK[i] : PB_LOOP_TRK].p;
        uint32_t j;
        for (j = 0; j < sizeof trk[0].p; j++)
            h = (h ^ q[j]) * 16777619u;
    }
    for (i = 0; i < sizeof PB_ST_G; i++)
        h = (h ^ (uint16_t)song.g[PB_ST_G[i]]) * 16777619u;
    h = (h ^ pl_data_hash()) * 16777619u;        /* (Port 30) el loop */
    return (h ^ (uint32_t)(uint8_t)pb.oct ^ pb.lock << 8 ^ (uint32_t)pb_kit << 9 ^ (uint32_t)(pb.metro | pb.countin << 1 | pb.art << 3 | pb_lang << 5) << 13) * 16777619u;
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
    pb_strec.lock = pb.lock;
    pb_strec.kit = pb_kit;
    pb_strec.gl = (uint8_t)(pb.metro | pb.countin << 1 | (pb.art == 1u ? 0u : pb.art == 0u ? 1u : 2u) << 3 | (pb_lang & 1u) << 5);
    {
        uint32_t i;
        for (i = 0; i < 3u; i++)
            memcpy(pb_strec.tp[i], trk[PB_ST_TRK[i]].p, sizeof pb_strec.tp[i]);
        memcpy(pb_strec.tl, trk[PB_LOOP_TRK].p, sizeof pb_strec.tl);   /* (Port 35) */
        for (i = 0; i < sizeof PB_ST_G; i++)
            pb_strec.gp[i] = song.g[PB_ST_G[i]];
    }
    pb_strec.arp = pb_as;
    memcpy(pb_strec.lfo, pb_lfo, sizeof pb_lfo);
    memcpy(pb_strec.mst, pb_mst, sizeof pb_mst);
    memcpy(pb_strec.fxt, pb_fxs, sizeof pb_fxs);
    if (pb_frz.on) {                             /* congelada: se guarda como estaba */
        uint32_t i;
        for (i = 0; i < 3u; i++)
            pb_strec.tp[i][P_REV] = pb_frz.send[i];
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
/* leer: 1 si hay una canción válida (queda en pb_strec), 0 si no */
static int pb_store_get(uint32_t obj)
{
    int n;
    if (!flash_ok)
        return 0;
    pb_st_obj = obj;
    n = st_load(obj, &pb_strec, sizeof pb_strec);
    if (n == (int)PB_ST_V1_SIZE && pb_strec.ver == 1u) {   /* la versión 1: sin ARP, el de siempre */
        pb_strec.arp = PB_ARP0;
        memcpy(pb_strec.lfo, PB_LFO0, sizeof pb_strec.lfo);
        memset(pb_strec.mst, 0, sizeof pb_strec.mst);
    } else if (n == (int)PB_ST_V2_SIZE && pb_strec.ver == 2u) {   /* la 2: sin LFO, apagadas */
        memcpy(pb_strec.lfo, PB_LFO0, sizeof pb_strec.lfo);
        memset(pb_strec.mst, 0, sizeof pb_strec.mst);
    } else if (n == (int)PB_ST_V3_SIZE && pb_strec.ver == 3u) {
    } else if (n == (int)PB_ST_V4_SIZE && pb_strec.ver == 4u) {
    } else if (n == (int)PB_ST_V5_SIZE && pb_strec.ver == 5u) {
    } else if (n == (int)PB_ST_V6_SIZE && pb_strec.ver == 6u) {
    } else if (n != (int)sizeof pb_strec || pb_strec.ver != PB_ST_VER)
        return 0;
    if (pb_strec.magic != PB_ST_MAGIC || pb_strec.size != sizeof(pv_song))
        return 0;
    return pb_song_ok(&pb_strec.song);
}
static void pb_store_use(void)                   /* lo leído pasa a ser la canción, con sus sonidos */
{
    uint32_t d;
    pb.song = pb_strec.song;
    {                                            /* (Port 30) su loop; sin bloque (o de otra canción), vacío */
        int n = st_load(PB_ST_LOOP(pb_st_obj), pl_st_buf, sizeof pl_st_buf);
        pl_unpack(pl_st_buf, n > 0 ? (uint32_t)n : 0u, pl_song_hash(&pb.song));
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
    pb_kit = (uint8_t)(pb_strec.kit % (PV_NKIT + 1u));
    pb.metro = pb_strec.gl & 1u;
    pb.countin = (uint8_t)((pb_strec.gl >> 1) % 3u);
    {                                            /* el arte: 0 guardado = en vivo (lo de fábrica, y lo de antes) */
        uint32_t a = (pb_strec.gl >> 3) & 3u;
        pb.art = (uint8_t)(a == 0u ? 1u : a == 1u ? 0u : 2u);
    }
    if (pb_st_obj == PB_ST_AUTO)                 /* (Port 31) el idioma es del aparato: sólo del autoguardado */
        pb_lang = (pb_strec.gl >> 5) & 1u;
    pb_as = pb_strec.arp;
    pb_arp_fix(&pb_as);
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
            pb_lfo[i].tgt = (uint8_t)(pb_lfo[i].tgt % 5u == 4u ? 1u : pb_lfo[i].tgt % 5u);   /* (Port 38) el loop (4): la melodía */
            pb_lfo[i].sync %= 3u;
        }
    }
}

static void pb_store_sounds(void);

/* las llamadas de pibot_ui.c */
static int pb_save_song(void)                    /* 0 guardada */
{
    int r = pb_store_put(PB_ST_SAVED);
    if (!r)
        pb_auto.sig = 0;                         /* y el autoguardado, al rato */
    return r;
}
static int pb_saved_name(char *b, uint32_t n)    /* 1 hay una guardada: su nombre en b */
{
    if (!pb_store_get(PB_ST_SAVED))
        return 0;
    strncpy(b, pb_strec.song.name, n - 1u);
    b[n - 1u] = 0;
    return 1;
}
static int pb_load_saved(void)                   /* 1 cargada, con sus sonidos */
{
    if (!pb_store_get(PB_ST_SAVED))
        return 0;
    pb_store_use();
    pb_store_sounds();
    return 1;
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
    if (s == pb_auto.sig || fm1_ms - pb_auto.since < PB_AUTO_IDLE_MS || pb.playing || pb_gen.on || pb_aud.on ||
        song.playing || fm1_in.notes)
        return;
    if (!pb_store_put(PB_ST_AUTO))
        pb_auto.sig = s;
    else
        pb_auto.since = fm1_ms;                  /* (no se pudo: lo intenta otra vez más tarde) */
}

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
    if (!pb_store_boot())
        return;
    pb_store_sounds();
    pb_auto.sig = pb_auto.seen = pb_song_sig();
}
