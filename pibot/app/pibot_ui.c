/* πbot en la pantalla del FM-1 (PIBOT=1): HOME P1, la lista de partes, dibujada con el lienzo y las fuentes de Skiff
 * (gfx.c: cv_*, AF_S, AF_M) y los colores del prototipo. Referencia: prototype/index.src.html drawHome / drawList /
 * head / footer2, y su manejo de K1–K4 en HOME (grupo 1 de SELECT).
 * Se incluye después de la interfaz de Skiff (web/emu/felucca_web.c): pibot_input y pibot_draw reemplazan a ui_input y
 * ui_draw. PLAY toca la canción desde la parte elegida; K1 recorre las partes (sin fin); K2 sección, K3 tono, K4
 * vueltas (0 = ∞); una parte bloqueada no cambia (el candado parpadea).
 * El texto se escribe en UTF-8 y pb_txt lo pasa a los códigos de un byte de la fuente (pibot/tools/gen_font.py). */

#define PB_RGB(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))
/* los colores del prototipo */
#define PB_BG PB_RGB(0x10, 0x10, 0x12)
#define PB_BAR PB_RGB(0x1c, 0x1c, 0x1f)
#define PB_INK PB_RGB(0xe8, 0xe6, 0xdf)
#define PB_GRAY PB_RGB(0x88, 0x87, 0x80)
#define PB_LINE PB_RGB(0x2c, 0x2c, 0x2a)
#define PB_OFF PB_RGB(0x44, 0x44, 0x41)
#define PB_UNUSED PB_RGB(0x5f, 0x5e, 0x5a)                  /* (Port 31, v4.60) perilla sin uso: el gris tenue */
#define PB_SELBG PB_RGB(0x3C, 0x34, 0x89)
#define PB_ACC PB_RGB(0x5D, 0xCA, 0xA5)
#define PB_HOTC 0xFFFFu                             /* (Port 34, v4.65) lo que se mueve, sobre algo que ya es verde */
#define PB_PINK PB_RGB(0xED, 0x93, 0xB1)
#define PB_VIOL PB_RGB(0xAF, 0xA9, 0xEC)
#define PB_ORNG PB_RGB(0xEF, 0x9F, 0x27)
#define PB_DARK PB_BG
static const uint16_t PB_ROLEC[PV_NROLES] = {PB_RGB(0xB4, 0xB2, 0xA9), PB_RGB(0x85, 0xB7, 0xEB), PB_RGB(0x97, 0xC4, 0x59),
                                             PB_RGB(0xF0, 0x99, 0x7B), PB_RGB(0xED, 0x93, 0xB1), PB_RGB(0x5D, 0xCA, 0xA5),
                                             PB_RGB(0x88, 0x87, 0x80)};
static const char *const PB_NOTE[12] = {"C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};

#define PB_LROWS 6                           /* la lista: 6 filas de 26 px, la primera con su línea base en 42 */
#define PB_LRH 26
#define PB_LY0 42
#define PB_HOT_MS 1100u                      /* una perilla girada se ilumina este tiempo (hotK del prototipo) */
#define PB_TOAST_MS 1700u                    /* un aviso dura esto */
#define PB_BAND 120                          /* el lienzo de Skiff (CV_MAX) no cubre 240 x 240: dos franjas */
#define PB_HOT_SELECT 5u
static const char *const PB_MSHORT[PV_NMODES] = {"major", "minor", "dorian", "phrygian", "lydian", "mixol."};

/* las páginas de HOME (FAMILY.home del prototipo): canción, pivote, batería; HOME pasa a la siguiente, en loop */
enum { PB_HOME, PB_PIVOT, PB_DRUM, PB_LOOP, PB_NSCR, PB_SEQ = PB_NSCR, PB_GLO, PB_SAVE, PB_EDIT, PB_PAR, PB_ARP };   /* fuera del loop de HOME */
enum { PB_SONGS, PB_TPL, PB_NSAVE };                  /* las páginas de SAVE ((0.65) sin el generador) */
static const char *const PB_SAVE_NAME[PB_NSAVE] = {"songs", "templates"};
static const char *const PB_PAGE_NAME[PB_NSCR] = {"song", "pivot", "drums", "loop"};   /* (Port 30) P4 LOOP */
static const char *const PB_MOD_SHORT[PV_NTR] = {"direct", "pivot", "dom.", "ii–V", "pedal"};
static const char *const PB_PLACE_SHORT[PV_NPL] = {"before", "spread", "after"};
static const char *const PB_MSTYLE_SHORT[PV_NMS] = {"personal", "pop", "classic", "jazz", "dream", "shoegaze", "film"};
static const char *const PB_DRUM_SHORT[] = {"no", "pop", "rock", "altern.", "shoegaze", "dream", "ballad", "film", "jazz",
                                            "neo soul", "rap", "trap", "electro", "p.punk", "breaks"};   /* (0.74) breakbeat */
static const char *const PB_ENERGY_NAME[3] = {"medium", "soft", "strong"};
static const uint8_t PB_ENERGY_ORDER[3] = {1, 0, 2};      /* la perilla va suave → media → fuerte */
static const char *const PB_KITS[PV_NKIT] = {"Acoustic", "808", "Lo-fi", "Room", "Brushes", "Electro", "Toms"};   /* (v4.65) con mayúscula */

static struct {
    uint8_t scr;                             /* la página (PB_HOME..) */
    uint8_t row;                             /* la fila elegida: una parte, o npart = la fila "+" (sólo en HOME P1) */
    uint8_t grps[PB_ARP + 1];                /* el grupo de K2–K4 (SELECT) de cada página y pantalla */
    uint8_t pfam, ppage;                     /* FX · ENV · LFO (PB_PAR): cuál y su página */
    uint8_t pgrp[3][5];                      /* el grupo de SELECT de cada una de sus páginas ((0.62) FX: cinco) */
    uint8_t sendi;                           /* (Port 34) FX, envíos: 0 acordes, 1 melodía (y loop), 2 batería */
    uint8_t mxc, mxr;                        /* (0.68) FX P6, la matriz de envíos: la columna (efecto) y la fila (canal) */
    uint8_t lmxc;                            /* (0.70) LFO P3, la matriz: la LFO (columna); la fila es mxr */
    uint8_t filti;                           /* (0.62) FX P5, el filtro: 0 acordes, 1 melodía */
    uint8_t envi;                            /* (0.63) ENV: el instrumento, 0 acordes, 1 melodía, 2 bajo (SELECT 2, K2) */
    uint8_t ekb;                             /* (0.62) EDIT tomó prestado el teclado: el modo de antes + 1 (0: no) */
    uint8_t rdown, rdone;                    /* (0.64) REC apretado (desde rdown_t); rdone: ya eligió con una tecla */
    uint32_t rdown_t;
    uint8_t qdown, qdone;                    /* (0.75) SEQ apretado (desde qdown_t); qdone: ya abrió las teclas */
    uint32_t qdown_t;
    uint8_t gdown, gdone;                    /* (0.78) GLO apretado (desde gdown_t); gdone: ya abrió el mapa */
    uint32_t gdown_t;
    uint8_t map, mapc;                       /* (0.78) el mapa del FM-1 abierto; el control que explica (PB_MAP_*) */
    uint32_t mapn;                           /* (0.78) las teclas apretadas, para ver cuál se aprieta */
    uint8_t epage;                           /* EDIT (0.62): el canal del mezclador (PB_MX_*: acordes, bajo, batería, loop,
                                              * melodía; pb_ed) */
    int16_t pet_x0;                          /* (Port 24) desde dónde puede caminar la mascota (pb_head) */
    int16_t pet_hide[2][2];                  /* los textos del encabezado: la mascota pasa por detrás [x0, x1) */
    uint32_t pet_sig;
    uint8_t apage;                           /* ARP: 0 patrón, 1 detalle, 2 (0.60) líneas de bajo, 3 (0.67) la línea */
    uint8_t bstep;                           /* (0.67) ARP P4: (0.72) la nota elegida de la línea (era el paso) */
    uint8_t lhear, lnew;                     /* (0.72) ARP P3 K3 «Oír»; ARP P4 «¿nota nueva?» (OCT+ la agrega) */
    uint8_t brow;                            /* (0.60) ARP P3: la línea de bajo elegida (0..7), donde graba REC */
    uint8_t lkill;                           /* (0.61) ARP P3: "¿borrar la línea?" (OCT+ la borra) */
    uint8_t lcopy;                           /* (0.76) ARP P3, grupo 2: "¿copiar la línea?" (OCT+, a la primera libre) */
    uint8_t arow;                            /* (0.50) ARP: la manera que se edita (0..11 = A..L) */
    uint8_t spage, scur, tsel;               /* SAVE: la página, (0.73) el lugar y la plantilla elegidos */
    uint8_t sact, sarm;                      /* (0.73) SAVE: la acción (PB_SA_*); 1 si OCT+ ya pidió confirmar */
    uint8_t roll_i;                          /* (0.73) el lugar cuyo nombre gira (la tragamonedas) */
    uint32_t roll_t;                         /* desde cuándo (fm1_ms; 0 nunca) */
    uint8_t sel_down;                        /* SEL apretado: desde sel_t; al soltar sin usarlo, cambia el teclado */
    uint32_t sel_t;
    uint8_t gpage;                           /* GLO: (0.69) 0 ajustes (la lista; antes tempo y tono, e interpretación), 1 primeros
                                              * pasos (Port 37), 2 teclas (0.53), 3 acerca de */
    uint8_t grow;                            /* (0.69) GLO ajustes: la fila elegida */
    int8_t transp;                           /* GLO: cuánto se transpuso la canción (sólo para mostrarlo) */
    uint32_t flash_until;                    /* al cambiar de página, el encabezado muestra las páginas un momento */
    uint8_t kill;                            /* borrar: "sí" puesto, OCT+ confirma */
    uint8_t add;                             /* fila "+": qué agrega (las secciones que existen, luego "nueva: rol") */
    uint8_t hot;                             /* 1..4 K1–K4, 5 SELECT: lo que se giró hace poco */
    uint32_t hot_until, lock_until, toast_until;   /* fm1_ms */
    char toast[48];
    uint8_t ckill, bdup, bkill, addrole;     /* SEQ: "¿borrar el acorde?", "¿duplicar / borrar la sección?", el rol nuevo */
    uint32_t sig;                            /* lo dibujado: si no cambia, no se dibuja otra vez */
    uint8_t drawn;
} pu;
static uint32_t pb_ed(void);                 /* (Port 38) la página de EDIT, como destino */
/* (Port 30) el LOOP en HOME P4: pibot_loop_ui.c, incluido después */
typedef struct { const char *l, *v; uint8_t lock; } pb_slot;
static void pb_draw_loop(void);
static uint32_t pl_sig(void);
static void pl_legend(uint32_t g, pb_slot *L);
static void pl_turn(uint32_t k, int32_t d, uint32_t g);
static void pl_oct(int d);
static void pl_rec_toggle(void);
static void pl_rec_go(void);                    /* (0.64) a LOOP, grabando (pibot_loop_ui.c) */
static void pl_frame(void);
static void pl_snd_turn(uint32_t fam, int32_t d);
static void pl_grp_reset(void);

/* ------------------------------------------------------- FX · ENV · LFO --- */
/* los efectos, la envolvente y el LFO: parámetros de Skiff, con sus rangos y su forma de mostrarse (params.c TP / GP,
 * param_format, param_turn). Cada página: filas como GLO (la que está en las perillas de abajo dice su K), y en las
 * que son del sonido, el instrumento al que tocan (el activo: SEL cambia) */
enum { PB_W_G, PB_W_INS, PB_W_CH, PB_W_MEL, PB_W_DR, PB_W_GINV, PB_W_MST, PB_W_FXT, PB_W_SENDI, PB_W_SEND, PB_W_FILTI,
       PB_W_FILT };   /* (0.62) el filtro: de cuál instrumento; tipo, corte, resonancia, drive */   /* (Port 34) envíos: cuál instrumento, cuánto */   /* de quién: global, instrumento activo, acordes,
                                                    * melodía, batería; global al revés (Tono = −DAMP); el master de πbot; los
                                                    * tipos de FX de πbot y el pre-delay (pb_fxs) */
typedef struct { const char *l; uint8_t who, id; } pb_ps;     /* rótulo (≤ 8), de quién, el parámetro */
typedef struct { const char *name; uint8_t ng; pb_ps s[2][4]; } pb_ppage;
enum { PB_FX, PB_ENV, PB_LFO, PB_NPF };
static const char *const PB_PF_BTN[PB_NPF] = {"FX", "ENV", "LFO"};
#define PB_PS_NONE {"", 0, 0}
#define PB_PS_ROW {PB_PS_NONE, PB_PS_NONE, PB_PS_NONE, PB_PS_NONE}
static const pb_ppage PB_PP_FX[6] = {            /* (πbot) como el prototipo; se dibujan en pb_draw_fx */
    /* (0.68) los envíos (antes SELECT 2 de cada efecto: Instr., Envío) están en la matriz, P6 */
    {"delay", 1, {{{"Type", PB_W_FXT, 0}, {"Time", PB_W_G, G_DTIME}, {"Repeats", PB_W_G, G_DFDBK}, {"Tone", PB_W_G, G_DCOLOR}},
                  PB_PS_ROW}},
    {"reverb", 1, {{{"Type", PB_W_FXT, 1}, {"Size", PB_W_G, G_RSIZE}, {"Pre-dly", PB_W_FXT, 3}, {"Tone", PB_W_GINV, G_RDAMP}},
                   PB_PS_ROW}},
    {"modulation", 1, {{{"Type", PB_W_FXT, 2}, {"Rate", PB_W_G, G_CRATE}, {"Depth", PB_W_G, G_CDEPTH}, {"Feedbk.", PB_W_G, G_CFDBK}},
                       PB_PS_ROW}},
    {"master", 1, {{{"Filter", PB_W_MST, 0}, {"Satur.", PB_W_MST, 1}, {"Comp.", PB_W_MST, 2}, {"Bright", PB_W_MST, 3}}}},
    /* (0.62) el filtro y el drive de cada instrumento (antes en EDIT): el INSERT FILTR de Skiff, después del sonido */
    {"filter", 2, {{{"Instr.", PB_W_FILTI, 0}, {"Type", PB_W_FILT, 0}, {"Cutoff", PB_W_FILT, 1}, {"Reson.", PB_W_FILT, 2}},
                   {{"Instr.", PB_W_FILTI, 0}, {"Drive", PB_W_FILT, 3}, {"", 0, 0}, {"", 0, 0}}}},
    /* (0.68) la matriz: canales × efectos (pb_draw_sendmx); K1 el efecto, K2 el canal, K3 cuánto, OCT+ prende o apaga */
    {"sends", 1, {PB_PS_ROW, PB_PS_ROW}},
};
static const pb_ppage PB_PP_ENV[2] = {           /* (πbot) ENV se dibuja aparte: pb_draw_env */
    {"amplitude", 2, {{{"Attack", PB_W_INS, P_ATK}, {"Decay", PB_W_INS, P_DEC}, {"Sustain", PB_W_INS, P_SUS}, {"Release", PB_W_INS, P_REL}},
                     {{"", 0, 0}, {"", 0, 0}, {"", 0, 0}, {"", 0, 0}}}},   /* (0.63) SELECT 2: K2 el instrumento (pb_env_legend) */
    {"filter", 2, {{{"", 0, 0}, {"Attack", PB_W_INS, P_EG2_ATK}, {"Decay", PB_W_INS, P_EG2_DEC}, {"Sustain", PB_W_INS, P_EG2_SUS}},
                   {{"", 0, 0}, {"", 0, 0}, {"", 0, 0}, {"", 0, 0}}}},
};
/* (πbot) las LFO de πbot: se dibujan aparte (pb_draw_lfo). (Hito 5) Las ocho casillas con rótulo "": una sin
 * inicializar es un puntero nulo, y leer su rótulo (pb_signature) en el FM-1 es un error de bus (la pantalla roja) */
static const pb_ppage PB_PP_LFO[3] = {
    {"LFO 1", 2, {PB_PS_ROW, PB_PS_ROW}},
    {"LFO 2", 2, {PB_PS_ROW, PB_PS_ROW}},
    {"channels", 1, {PB_PS_ROW, PB_PS_ROW}},      /* (0.70) la matriz canales × LFO (pb_draw_lfomx) */
};
static const pb_ppage *const PB_PF[PB_NPF] = {PB_PP_FX, PB_PP_ENV, PB_PP_LFO};
static const uint8_t PB_PF_N[PB_NPF] = {6, 2, 3};
static const char *const PB_PF_HEAD[PB_NPF] = {"FX", "ENV", "LFO"};

static const pb_ppage *pb_pp(void) { return &PB_PF[pu.pfam][pu.ppage % PB_PF_N[pu.pfam]]; }
static int pb_ps_on(const pb_ps *P) { return P->l && P->l[0]; }   /* (hito 5) una casilla con rótulo (nunca lee un nulo) */

static void pb_toast(const char *s)
{
    size_t n = strlen(s);
    if (n >= sizeof pu.toast)
        n = sizeof pu.toast - 1u;
    memcpy(pu.toast, s, n);
    pu.toast[n] = 0;
    pu.toast_until = fm1_ms + PB_TOAST_MS;
}

/* (0.77) los textos están escritos en inglés: ya no hay traducción al dibujar (pibot_i18n.c se quitó) */
#define PB_TRN 96                                /* el texto más largo que se dibuja, con su 0 */
static uint8_t pb_noseen;                        /* (simulador) lo que se dibuja ahora no va a pb_seen: nombres, K1… */

/* UTF-8 a los códigos de la fuente: Latin-1 por su código; ∞ — – − … por los suyos (pibot/tools/gen_font.py); → y ⤵,
 * que la fuente no trae, como 0x88 y 0x89, que pb_text dibuja; el resto, '?' */
static const struct { uint8_t u[3]; char c; } PB_U3[] = {
    {{0xE2, 0x88, 0x9E}, '\x87'}, {{0xE2, 0x80, 0xA6}, '\x85'}, {{0xE2, 0x80, 0x94}, '\x97'}, {{0xE2, 0x80, 0x93}, '\x96'},
    {{0xE2, 0x88, 0x92}, '\x95'}, {{0xE2, 0x86, 0x92}, '\x88'}, {{0xE2, 0xA4, 0xB5}, '\x89'},
    {{0xE2, 0x80, 0xBA}, '\x9B'}, {{0xE2, 0x86, 0x90}, '\x8A'}};   /* (Port 31) › · (Port 34) ← */
static const char *pb_txt(const char *s)
{
    static char b[4][PB_TRN];
    static uint32_t k;
    char *o = b[k++ & 3u], *e = o + sizeof b[0] - 1;
    const uint8_t *p = (const uint8_t *)s;
    while (*p && o < e) {
        uint32_t i;
        if (*p < 0x80u) {
            *o++ = (char)*p++;
            continue;
        }
        if ((*p & 0xE0u) == 0xC0u && p[1]) {
            *o++ = (char)(((*p & 0x1Fu) << 6) | (p[1] & 0x3Fu));
            p += 2;
            continue;
        }
        for (i = 0; i < sizeof PB_U3 / sizeof PB_U3[0]; i++)
            if (p[0] == PB_U3[i].u[0] && p[1] == PB_U3[i].u[1] && p[2] == PB_U3[i].u[2])
                break;
        if (i < sizeof PB_U3 / sizeof PB_U3[0]) {
            *o++ = PB_U3[i].c;
            p += 3;
            continue;
        }
        *o++ = '?';
        while (*++p && (*p & 0xC0u) == 0x80u)
            ;
    }
    *o = 0;
    return b[(k - 1u) & 3u];
}

#define PB_ARROW_W 9                                      /* → y ⤵ dibujadas */
static int pb_is_arrow(char c) { return c == '\x88' || c == '\x89' || c == '\x8A'; }
/* ancho de un texto ya convertido, con las flechas dibujadas */
static int32_t pb_wc(const aafont_t *f, const char *t)
{
    char seg[PB_TRN];
    int32_t w = 0;
    uint32_t n = 0;
    for (;; t++) {
        if (!*t || pb_is_arrow(*t)) {
            seg[n] = 0;
            if (n)
                w += text_w(f, seg);
            n = 0;
            if (!*t)
                return w;
            w += PB_ARROW_W;
        } else if (n + 1u < sizeof seg)
            seg[n++] = *t;
    }
}
static void pb_arrow(int32_t x, int32_t y, char c, uint16_t fg)       /* y: línea base */
{
    if (c == '\x88') {                                   /* → */
        cv_rect(x + 1, y - 5, 6, 1, fg);
        cv_rect(x + 5, y - 7, 1, 5, fg);
        cv_rect(x + 6, y - 6, 1, 3, fg);
    } else if (c == '\x8A') {                            /* ← (Port 34) */
        cv_rect(x + 1, y - 5, 6, 1, fg);
        cv_rect(x + 2, y - 7, 1, 5, fg);
        cv_rect(x + 1, y - 6, 1, 3, fg);
    } else {                                              /* ⤵: baja a la derecha */
        cv_rect(x + 1, y - 9, 4, 1, fg);
        cv_rect(x + 5, y - 8, 1, 6, fg);
        cv_rect(x + 3, y - 4, 5, 1, fg);
        cv_rect(x + 4, y - 3, 3, 1, fg);
        cv_rect(x + 5, y - 2, 1, 1, fg);
    }
}
/* texto con la línea base en y (como el canvas del prototipo); al = 'l', 'r' o 'c'; devuelve el ancho */
#ifdef __wasm__                                     /* (Port 44, sólo el simulador) los textos dibujados, para las pruebas */
static char pb_seen[96][64];
static uint32_t pb_seen_n;
static void pb_seen_add(const char *s)
{
    if (pb_noseen || pb_seen_n >= 96u)
        return;
    strncpy(pb_seen[pb_seen_n], s, sizeof pb_seen[0] - 1u);
    pb_seen[pb_seen_n++][sizeof pb_seen[0] - 1u] = 0;
}
#else
#define pb_seen_add(s) ((void)0)
#endif
static int32_t pb_text(int32_t x, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg, char al)
{
    const char *t;
    pb_seen_add(s);
    t = pb_txt(s);
    int32_t w = pb_wc(f, t);
    char seg[PB_TRN];
    uint32_t n = 0;
    if (al == 'r')
        x -= w;
    else if (al == 'c')
        x -= w / 2;
    for (;; t++) {
        if (!*t || pb_is_arrow(*t)) {
            seg[n] = 0;
            if (n)
                x = cv_text_on(x, y - f->asc, f, seg, fg, bg);
            n = 0;
            if (!*t)
                break;
            pb_arrow(x, y, *t, fg);
            x += PB_ARROW_W;
        } else if (n + 1u < sizeof seg)
            seg[n++] = *t;
    }
    return w;
}
static int32_t pb_w(const aafont_t *f, const char *s) { return pb_wc(f, pb_txt(s)); }
/* recorta con … hasta que quepa en max */
#ifdef __wasm__
static char pb_cut[96][40];                              /* (0.54, sólo el simulador) web_pb_cut */
static uint32_t pb_cut_n;
static void pb_cut_add(const char *s, int big)
{
    uint32_t i;
    char t[40];
    t[0] = big ? 'M' : 'S';
    t[1] = ' ';
    strncpy(t + 2, s, sizeof t - 3u);
    t[sizeof t - 1u] = 0;
    for (i = 0; i < pb_cut_n; i++)
        if (!strcmp(pb_cut[i], t))
            return;
    if (pb_cut_n < 96u)
        strcpy(pb_cut[pb_cut_n++], t);
}
#endif
/* (0.54) las formas cortas: si un texto no cabe, primero sus palabras largas se abrevian (así sigue diciendo qué es);
 * sólo si aun así no cabe, se corta con «…» */
static const char *const PB_SHORT[][2] = {
    {"Section", "Sect."}, {"section", "sect."}, {"new:", "+"}, {"beats", "bts"}, {"beat", "bt"}, {"shoegaze", "shoeg."},
    {"ping-pong", "p-pong"}, {"ensemble", "ens."}, {"charleston", "charl."}, {"offbeat", "offb."}, {"syncopated", "sync."}};
static void pb_short(char *b, size_t cap)
{
    char o[PB_TRN];
    size_t i = 0, n = 0, k;
    o[0] = 0;
    while (b[i] && n + 1u < sizeof o) {
        size_t j = i;
        const char *w;
        while (b[j] && b[j] != ' ')
            j++;
        w = 0;
        for (k = 0; k < sizeof PB_SHORT / sizeof PB_SHORT[0]; k++)
            if (strlen(PB_SHORT[k][0]) == j - i && !strncmp(b + i, PB_SHORT[k][0], j - i))
                w = PB_SHORT[k][1];
        if (w) {
            size_t l = strlen(w);
            if (n + l + 1u >= sizeof o)
                break;
            memcpy(o + n, w, l);
            n += l;
        } else {
            if (n + (j - i) + 1u >= sizeof o)
                break;
            memcpy(o + n, b + i, j - i);
            n += j - i;
        }
        if (b[j] == ' ')
            o[n++] = ' ', j++;
        o[n] = 0;
        i = j;
    }
    if (n < cap) {
        memcpy(b, o, n);
        b[n] = 0;
    }
}
static void pb_clip(int32_t x, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg, int32_t max)
{
    char b[PB_TRN];
    size_t n;
    pb_seen_add(s);
    n = strlen(s);
    if (n >= sizeof b - 4u)
        n = sizeof b - 4u;
    memcpy(b, s, n);
    b[n] = 0;
    pb_noseen = 1;
    if (pb_w(f, b) > max) {                              /* (0.54) primero, las formas cortas */
        pb_short(b, sizeof b - 4u);
        n = strlen(b);
    }
    size_t fl = 1u;                                      /* (0.54) el primer carácter entero: no se corta a la mitad */
    while (fl < n && ((uint8_t)b[fl] & 0xC0u) == 0x80u)
        fl++;
#ifdef __wasm__
    if (n > 1u && pb_w(f, b) > max)                      /* (0.54, sólo el simulador) los textos que se cortan */
        pb_cut_add(b, f == &AF_M);
#endif
    while (n > fl && pb_w(f, b) > max) {
        do
            n--;
        while (n > fl && ((uint8_t)b[n] & 0xC0u) == 0x80u);
        memcpy(b + n, "\xE2\x80\xA6", 4);
    }
    pb_text(x, y, f, b, fg, bg, 'l');
    pb_noseen = 0;
}
/* (Port 33, v4.65) la línea de ayuda: siempre en el mismo lugar, gris, «BOTÓN acción · BOTÓN acción» (hint) */
static void pb_hint(const char *s, uint16_t c) { pb_clip(8, 200, &AF_S, s, c, PB_BG, 224); }
static void pb_tri(int32_t x, int32_t y, int32_t h, uint16_t c)     /* ▶ (la fuente no lo trae): alto h, punta a la derecha */
{
    int32_t i;
    for (i = 0; i < h; i++) {
        int32_t d = i < h / 2 ? i : h - 1 - i;
        cv_rect(x, y + i, d + 1, 1, c);
    }
}
static void pb_lock(int32_t x, int32_t y, uint16_t c)                /* candado: y es la línea base */
{
    cv_frame(x + 2, y - 10, 5, 5, c);
    cv_rect(x, y - 6, 9, 6, c);
}

/* ------------------------------------------------------------ MASCOTA --- */
/* (Port 24, 28, 32) la firma, una π que es una carita de robot, es la mascota: vive en la esquina de arriba a la
 * derecha del encabezado (PB_PET_HOME), sobre su línea, y no se mueve de ahí (Port 32; Carlo: siempre en la misma
 * esquina; antes caminaba y jugaba con una pelotita). Es de πbot, no de la pantalla: cambiar de pantalla no la toca.
 * Con el arte (las visuales) no se dibuja: el arte tiene toda la pantalla.
 *   salta con cada acorde o nota que se toca; sonando la canción, baila al compás;
 *   cada tanto, si nadie toca nada, se transforma en algo de π, una vez cada una:
 *     círculo: las patas se recogen, la barra baja al centro y un círculo se dibuja alrededor: la barra es su
 *              diámetro y gira dos vueltas; después mira y vuelve a ser π;
 *     3.14159…: la π se vuelve el número, que corre hacia la izquierda (sin tapar los textos del encabezado), y la π
 *              entra otra vez por el borde detrás del último dígito;
 *   sin tocar nada un rato (PB_PET_NAP), se duerme ("z z"); la primera tecla o perilla la despierta de un salto.
 * Una tecla, una perilla, un acorde o PLAY cortan la transformación. Sólo se redibuja la franja de arriba
 * (pibot_draw): moverse no cuesta una pantalla entera */
#define PB_PET_HOME 224
#define PB_PET_Y 5                                   /* la fila de arriba del dibujo (11 x 12) */
#define PB_PET_NAP 45000u                            /* ms sin tocar nada: se duerme */
#define PET_CIRC_MS 3400u                            /* el círculo: dibujarse 700, girar 1600, mirar 500, volver 600 */
#define PET_DIG_V 30u                                /* el número: px por segundo */
#define PET_QUIET 3000u                              /* ms sin tocar nada antes de transformarse */
enum { PET_HOME, PET_CIRC, PET_DIG, PET_SLEEP };
static const char PET_DIGITS[] = "3.14159265358979323846";
static struct {
    int16_t x;                                       /* (siempre PB_PET_HOME) */
    uint8_t mode, kind;                              /* kind: la próxima transformación (se turnan) */
    uint32_t t, f, poke, next, hop, ons, rnd;        /* f: pasos de 40 ms desde que empezó a transformarse; hop: cuándo saltó */
} pet = {PB_PET_HOME, PET_HOME, 0, 0, 0, 0, 6000u, 0, 0, 0x9e3779b9u};
/* cuánto lleva transformándose: avanza con los pasos (pb_pet_tick), no con el reloj, así lo dibujado depende sólo
 * del estado (redibujar sólo la franja da lo mismo que la pantalla entera) */
static uint32_t pet_e(void) { return pet.f * 40u; }
static uint32_t pet_rand(uint32_t n) { pet.rnd = pet.rnd * 1664525u + 1013904223u; return (pet.rnd >> 16) % n; }
static void pet_home(uint32_t now)                   /* vuelve a ser π, de un salto */
{
    if (pet.mode == PET_CIRC || pet.mode == PET_DIG)
        pet.hop = now;
    pet.mode = PET_HOME;
    pet.next = now + 6000u + pet_rand(8000u);
}
static void pb_pet_poke(void)                        /* una tecla, un botón, una perilla */
{
    if (pet.mode != PET_HOME) {
        pet_home(fm1_ms);
        pet.hop = fm1_ms;
    }
    pet.poke = fm1_ms;
}
static uint32_t pet_dig_w(void)                      /* el ancho del número: cada dígito 5 px, el punto 2 */
{
    const char *c;
    uint32_t w = 0;
    for (c = PET_DIGITS; *c; c++)
        w += *c == '.' ? 2u : 5u;
    return w;
}
static uint32_t pet_dig_s(void) { return pet_e() * PET_DIG_V / 1000u; }   /* cuánto corrió */
/* un paso de la mascota (cada cuadro de la interfaz, cada 40 ms) */
static void pb_pet_tick(void)
{
    uint32_t now = fm1_ms;
    if (pb.ons != pet.ons) {                         /* un acorde o una nota: salta */
        pet.ons = pb.ons;
        if (pet.mode != PET_SLEEP) {
            pet_home(now);
            pet.hop = now;
        }
    }
    if (now - pet.t < 40u)
        return;
    pet.t = now;
    if (pet.mode == PET_CIRC || pet.mode == PET_DIG)
        pet.f++;
    if (pb.playing) {                                /* PLAY: baila (pet_pos) */
        if (pet.mode != PET_HOME)
            pet_home(now);
        return;
    }
    if (pet.mode == PET_HOME && now - pet.poke > PB_PET_NAP) {   /* a dormir */
        pet.mode = PET_SLEEP;
        return;
    }
    if (pet.mode == PET_CIRC && pet_e() >= PET_CIRC_MS)
        pet_home(now);
    if (pet.mode == PET_DIG && pet_dig_s() >= pet_dig_w() + 4u)   /* la π llegó a casa detrás del número */
        pet_home(now);
    if (pet.mode == PET_HOME && (int32_t)(now - pet.next) >= 0 && now - pet.poke > PET_QUIET) {
        pet.mode = pet.kind ? PET_DIG : PET_CIRC;
        pet.kind ^= 1u;
        pet.f = 0;
    }
}
/* lo que se ve de la mascota en este momento (para saber si hay que redibujar la franja) */
static uint32_t pet_beat(void) { return pb.playing ? (uint32_t)(fm1_ms * pb.song.bpm / 60000u) : 0u; }
/* dónde se dibuja ahora: el salto (una parábola de 4 px) o, con PLAY, el baile (un saltito por tiempo, y se balancea) */
static void pet_pos(int32_t *x, int32_t *y)
{
    uint32_t now = fm1_ms;
    *x = pet.x;
    *y = PB_PET_Y;
    if (pet.mode == PET_CIRC || pet.mode == PET_DIG)
        return;
    if (pb.playing) {
        int32_t k = (int32_t)((now * pb.song.bpm / 60u) % 1000u * 8u / 1000u);   /* 0..7 a lo largo del tiempo */
        *y -= k * (8 - k) / 4;
        *x += (pet_beat() & 1u) ? 1 : -1;
    } else if (now - pet.hop < 360u) {
        int32_t k = (int32_t)(now - pet.hop) / 40;
        *y -= k * (8 - k) / 4;
    }
}
static uint32_t pb_pet_sig(void)
{
    uint32_t now = fm1_ms, h;
    int32_t x, y;
    pet_pos(&x, &y);
    h = (uint32_t)x | (uint32_t)y << 8 | (uint32_t)pet.mode << 14;
    if (pet.mode == PET_CIRC)
        h ^= pet.f << 16;
    else if (pet.mode == PET_DIG)
        h ^= pet_dig_s() << 16;
    else if (pet.mode == PET_SLEEP)
        h ^= now / 400u << 26;
    else
        h ^= (uint32_t)((now % 5300u) < 140u) << 30;
    h ^= (pet_beat() & 1u) << 31;
    return h;
}
/* un rectángulo de la mascota, salvo donde hay texto del encabezado: pasa por detrás */
static void pet_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    uint32_t i;
    for (i = 0; i < 2u && w > 0; i++) {
        int32_t a = pu.pet_hide[i][0], b = pu.pet_hide[i][1];
        if (b <= a || b <= x || a >= x + w)
            continue;
        if (a > x)                                       /* lo de la izquierda, aparte */
            pet_rect(x, y, a - x, h, c);
        w = x + w - b;
        x = b;
    }
    if (x + w > 240)
        w = 240 - x;
    if (w > 0)
        cv_rect(x, y, w, h, c);
}
/* el círculo de radio 5 (Bresenham), desde arriba en el sentido del reloj; y 8 direcciones de su diámetro */
static const int8_t PET_CIRCLE[28][2] = {{0, -5}, {1, -5}, {2, -5}, {3, -4}, {4, -3}, {5, -2}, {5, -1}, {5, 0},
    {5, 1}, {5, 2}, {4, 3}, {3, 4}, {2, 5}, {1, 5}, {0, 5}, {-1, 5}, {-2, 5}, {-3, 4}, {-4, 3}, {-5, 2}, {-5, 1},
    {-5, 0}, {-5, -1}, {-5, -2}, {-4, -3}, {-3, -4}, {-2, -5}, {-1, -5}};
static const int8_t PET_DIAM[8][2] = {{5, 0}, {5, 2}, {4, 4}, {2, 5}, {0, 5}, {-2, 5}, {-4, 4}, {-5, 2}};
/* los dígitos, 4 x 7 (una fila por byte, el bit 3 a la izquierda) */
static const uint8_t PET_FONT[10][7] = {
    {6, 9, 9, 9, 9, 9, 6}, {2, 6, 2, 2, 2, 2, 7}, {6, 9, 1, 2, 4, 8, 15}, {14, 1, 1, 6, 1, 1, 14},
    {9, 9, 9, 15, 1, 1, 1}, {15, 8, 14, 1, 1, 9, 6}, {6, 8, 8, 14, 9, 9, 6}, {15, 1, 2, 2, 4, 4, 4},
    {6, 9, 9, 6, 9, 9, 6}, {6, 9, 9, 7, 1, 1, 6}};
/* la π: el punto, la barra (la cara), las patas y los pies; morph 0..1000 la lleva hacia el círculo: la barra baja
 * al centro, las patas se recogen y el círculo se dibuja alrededor */
static void pet_pi(int32_t x, int32_t y, int32_t walk, int32_t look, int32_t eyes, int32_t morph)
{
    int32_t by = y + 2 + 3 * morph / 1000, leg = (y + 11 - (by + 3)) * (1000 - morph) / 1000, i, n = 28 * morph / 1000;
    if (!morph)
        pet_rect(x + 5, y, 1, 1, PB_ACC);
    pet_rect(x, by, 11, 3, PB_ACC);
    if (leg > 0) {
        pet_rect(x + 3, by + 3, 1, leg, PB_ACC);
        pet_rect(x + 7, by + 3, 1, leg, PB_ACC);
    }
    if (!morph) {
        pet_rect(x + 2 + walk, y + 11, 2, 1, PB_ACC);    /* los pies: bailando, se alternan */
        pet_rect(x + 7 + !walk, y + 11, 2, 1, PB_ACC);
    }
    for (i = 0; i < n; i++)
        pet_rect(x + 5 + PET_CIRCLE[i][0], y + 6 + PET_CIRCLE[i][1], 1, 1, PB_ACC);
    if (eyes == 1) {                                 /* abiertos, mirando a un lado */
        pet_rect(x + 2 + look, by + 1, 1, 1, PB_DARK);
        pet_rect(x + 7 + look, by + 1, 1, 1, PB_DARK);
    } else if (eyes == 0) {                          /* cerrados */
        pet_rect(x + 2, by + 1, 2, 1, PB_DARK);
        pet_rect(x + 7, by + 1, 2, 1, PB_DARK);
    }
}
static void pet_circ(int32_t x, int32_t y)
{
    uint32_t e = pet_e(), i;
    if (e < 700u) {                                  /* se dibuja */
        pet_pi(x, y, 0, 0, 1, (int32_t)(e * 1000u / 700u));
        return;
    }
    if (e >= 2800u) {                                /* vuelve a ser π */
        pet_pi(x, y, 0, 0, 1, (int32_t)((PET_CIRC_MS - (e < PET_CIRC_MS ? e : PET_CIRC_MS)) * 1000u / 600u));
        return;
    }
    if (e >= 2300u) {                                /* mira, con su diámetro de cara */
        pet_pi(x, y, 0, (int32_t)(e / 250u & 1u), 1, 1000);
        return;
    }
    for (i = 0; i < 28u; i++)                        /* gira: el diámetro da dos vueltas */
        pet_rect(x + 5 + PET_CIRCLE[i][0], y + 6 + PET_CIRCLE[i][1], 1, 1, PB_ACC);
    {
        uint32_t k = (e - 700u) / 50u % 8u;
        int32_t j, dx = PET_DIAM[k][0], dy = PET_DIAM[k][1];
        for (j = -5; j <= 5; j++) {
            int32_t px = dx * j * 2, py = dy * j * 2;
            px = (px + (px >= 0 ? 5 : -5)) / 10;
            py = (py + (py >= 0 ? 5 : -5)) / 10;
            pet_rect(x + 5 + px, y + 6 + py, 1, 1, PB_ACC);
        }
    }
}
static void pet_digits(int32_t y)
{
    int32_t X = PB_PET_HOME - (int32_t)pet_dig_s(), L = pu.pet_x0, yd = y + 3, r, b;
    const char *c;
    if (pu.pet_hide[0][1] > L)                       /* no pasa por los textos: corre a su derecha */
        L = pu.pet_hide[0][1];
    if (pu.pet_hide[1][1] > L)
        L = pu.pet_hide[1][1];
    if (L <= 0 || L > PB_PET_HOME)                   /* (0: el encabezado aún no se dibujó) */
        L = L <= 0 ? PB_PET_HOME - 60 : PB_PET_HOME;
    for (c = PET_DIGITS; *c; c++) {
        if (*c == '.') {
            if (X >= L && X < 240)
                pet_rect(X, yd + 6, 1, 1, PB_ACC);
            X += 2;
            continue;
        }
        for (r = 0; r < 7; r++)
            for (b = 0; b < 4; b++)
                if (PET_FONT[*c - '0'][r] >> (3 - b) & 1u && X + b >= L && X + b < 240)
                    pet_rect(X + b, yd + r, 1, 1, PB_ACC);
        X += 5;
    }
    if (X + 4 < 240)                                 /* la π, que vuelve detrás del número */
        pet_pi(X + 4, y, 0, 0, 1, 0);
}
static uint8_t pb_pet_off;                           /* (las pruebas: el encabezado sin la mascota) */
static void pb_pet_draw(void)
{
    uint32_t now = fm1_ms, blink = (now % 5300u) < 140u, beat = pet_beat() & 1u;
    int32_t x, y;
    if (pb_pet_off)
        return;
    pet_pos(&x, &y);
    if (pet.mode == PET_CIRC) {
        pet_circ(x, y);
        return;
    }
    if (pet.mode == PET_DIG) {
        pet_digits(y);
        return;
    }
    pet_pi(x, y, pb.playing ? (int32_t)beat : 0, (int32_t)beat, pet.mode == PET_SLEEP || blink ? 0 : 1, 0);
    if (pet.mode == PET_SLEEP) {                     /* dormida: las z suben */
        uint32_t i, ph = now / 400u;
        for (i = 0; i < 2u; i++) {
            int32_t zy = 8 - (int32_t)((ph + i * 3u) % 6u) * 2, zx = x - 7 - (int32_t)i * 7;
            if (zy < 0)
                continue;
            pet_rect(zx, zy, 5, 1, PB_GRAY);           /* una z de 5 x 5 */
            pet_rect(zx + 3, zy + 1, 1, 1, PB_GRAY);
            pet_rect(zx + 2, zy + 2, 1, 1, PB_GRAY);
            pet_rect(zx + 1, zy + 3, 1, 1, PB_GRAY);
            pet_rect(zx, zy + 4, 5, 1, PB_GRAY);
        }
    }
}

static int pb_hot(uint32_t k) { return pu.hot == k && (int32_t)(pu.hot_until - fm1_ms) > 0; }
static int pb_on_part(void) { return pu.row < pb.song.npart; }
static int pb_same_key_next(uint32_t i)
{
    uint32_t nt = pb.song.npart, nx = (i + 1u) % nt;
    return pb.song.part[nx].key.tonic == pb.song.part[i].key.tonic && pb.song.part[nx].key.mode == pb.song.part[i].key.mode;
}
static int pb_mod_active(uint32_t i)        /* hay modulación hacia la parte siguiente */
{
    return !pb_same_key_next(i) && !(pb.song.end_stop && i + 1u == pb.song.npart);
}
static uint32_t pb_grp_count(void)
{
    uint32_t sp = pb.part;
    if (pu.scr == PB_SAVE)
        return 1u;
    if (pu.scr == PB_ARP)                       /* (0.50) dos grupos: K1 es la manera; (0.60) líneas, uno */
        return 2u;                                /* (0.72) P4, como el rollo: nota · más; (0.76) P3: la línea · copiar */
    if (pu.scr == PB_EDIT)                      /* (0.62) uno: SELECT elige el canal */
        return 1u;
    if (pu.scr == PB_PAR)
        return pb_pp()->ng;
    if (pu.scr == PB_GLO)                       /* (0.69) un grupo: la lista es una (K1 la fila, K2 el valor) */
        return 1u;
    if (pu.scr == PB_SEQ)                       /* la sección y cada acorde: 3 grupos; "+" y la nueva, uno */
        return pb.seqnew ? 1u : pb.csel < (int)pb.song.prog[pb.sprog].n ? 3u : 1u;
    if (pu.scr == PB_PIVOT)
        return pb_mod_active(sp) && pv_mod_spec(&pb.song, (int)sp).trans == PV_TR_PIVOT ? 2u : 1u;
    if (pu.scr == PB_DRUM)
        return (pb.song.part[sp].drum & PV_DRUM_STYLE) ? 2u : 1u;
    if (pu.scr == PB_LOOP)                      /* (Port 30) vuelta · nota · más; en el rollo, nota · más · cuantiza */
        return 3u;
    return pb_on_part() ? 3u : 1u;
}
static uint32_t pb_grp(void) { return pu.grps[pu.scr] < pb_grp_count() ? pu.grps[pu.scr] : pb_grp_count() - 1u; }
static uint32_t pb_add_count(void) { return pb.song.nprog + PV_NROLES + 1u; }   /* (Port 40) y al final «nueva: N.C.» */
/* la fila "+": una sección que existe, o "nueva: rol" */
static void pb_add_label(char *b, uint32_t n)
{
    uint32_t i = pu.add % pb_add_count(), k = 0;
    const char *s;
    if (i < pb.song.nprog)
        s = pb.song.prog[i].name;
    else {
        strcpy(b, "new: ");
        k = 5;
        s = i - pb.song.nprog < PV_NROLES ? pv_role_label(pb.song.naming, (uint8_t)(i - pb.song.nprog)) : "N.C.";
    }
    while (*s && k + 1u < n)
        b[k++] = *s++;
    b[k] = 0;
}
static int pb_lockflash(void) { return (int32_t)(pu.lock_until - fm1_ms) > 0; }
static int pb_locked(uint32_t i) { return (pb.song.part[i].flags & PV_PF_LOCK) != 0; }

static void pb_part_key(uint32_t i, char *b) { pv_key_name(pb.song.part[i].key, b); }
static uint32_t pb_part_len(uint32_t i)       /* semicorcheas de la parte; 0 = infinita */
{
    const pv_part *p = &pb.song.part[i];
    if (!p->loops)
        return 0;
    return (uint32_t)pv_prog_steps(pb_pmeter(p->prog), &pb.song.prog[p->prog]) * p->loops;
}
static void pb_mmss(uint32_t s16, char *b)    /* duración en m:ss al tempo de la canción */
{
    uint32_t sec = (s16 * 15u + pb.song.bpm / 2u) / pb.song.bpm;
    b[0] = 0;
    {
        char t[12];
        uint32_t m = sec / 60u, s = sec % 60u, n = 0;
        if (m >= 10u)
            t[n++] = (char)('0' + m / 10u);
        t[n++] = (char)('0' + m % 10u);
        t[n++] = ':';
        t[n++] = (char)('0' + s / 10u);
        t[n++] = (char)('0' + s % 10u);
        t[n] = 0;
        memcpy(b, t, n + 1u);
    }
}
static void pb_num(uint32_t v, char *b)
{
    char t[12];
    uint32_t n = 0, i;
    do
        t[n++] = (char)('0' + v % 10u);
    while ((v /= 10u) && n < 10u);
    for (i = 0; i < n; i++)
        b[i] = t[n - 1u - i];
    b[n] = 0;
}

/* (Port 40) los nombres de un acorde que calla (N.C.): «N.C.», y si deja el bajo, cuál («N.C. · bajo G»). El grado
 * solo («V», para la celda de SEQ) y la función (la de otra: gris) */
static void pb_nc_bass(pv_key k, const pv_chord *c, char *b)
{
    pv_resolved r;
    pv_chord t = *c;
    pv_chord_set_nc(&t, PV_NC_ON);
    pv_resolve(k, &t, &r);
    pv_note_name(k, (uint8_t)((r.root_pc + (t.inv > 0 && t.inv < r.n ? r.iv[t.inv] : 0u)) % 12u), b);
}
static void pb_cname(pv_key k, const pv_chord *c, char *b)
{
    int nc = pv_chord_nc(c);
    if (nc == PV_NC_ON) {
        pv_chord_name(k, c, b);
        return;
    }
    strcpy(b, "N.C.");
    if (nc == PV_NC_BASS) {
        strcat(b, " · bass ");
        pb_nc_bass(k, c, b + strlen(b));
    }
}
static void pb_croman(pv_key k, const pv_chord *c, char *b)
{
    if (pv_chord_nc(c) == PV_NC_ON)
        pv_roman(k, c, b);
    else
        strcpy(b, "N.C.");
}
static void pb_cdeg(pv_key k, const pv_chord *c, char *b)
{
    pv_chord t = *c;
    t.qual = PV_Q_AUTO;
    t.ext &= PV_X_PAR;
    t.inv = 0;
    pv_chord_set_nc(&t, PV_NC_ON);
    pv_roman(k, &t, b);
}
static uint32_t pb_cfn(pv_key k, const pv_chord *c) { return pv_chord_nc(c) != PV_NC_ON ? 3u : pv_function(k, c) & 3u; }

/* --------------------------------------------------------------- dibujo --- */
/* el encabezado (head del prototipo): nombre, la página "P1/3", el contexto y a la derecha lo que pasa; al cambiar de
 * página, un momento la tira de las páginas del botón con la actual en blanco; la carita; la línea */
/* la etiqueta del encabezado: REC si graba; en la LFO, a qué se aplica (Port 29: antes, el teclado, que ahí no
 * importa: MELODÍA chocaba con "LFO 1 → acordes"); si no, MELODÍA cuando el teclado toca la melodía; 0 ninguna */
/* (Port 34, v4.65) el instrumento activo: el que editan EDIT, ENV y PRESETS/ALGORITHM. 0 acordes, 1 melodía (el
 * teclado). (Port 38) El loop suena con el de la melodía: el 2 (el loop) ya no es un instrumento aparte */
static uint32_t pb_ins(void) { return pb.mel == PB_KB_MEL ? 1u : 0u; }   /* (0.59) con el teclado en bajo: los acordes */
/* (0.62) EDIT es el mezclador: el canal elegido (acordes, bajo, batería, loop, melodía, el orden de PB_MX_*) en el código
 * de destino: 0 acordes, 1 melodía, 2 loop, 3 batería, 4 bajo */
#define PB_NEPAGE 5u
static uint32_t pb_ed(void) { static const uint8_t M[PB_NEPAGE] = {0, 4, 3, 2, 1}; return M[pu.epage % PB_NEPAGE]; }
static uint32_t pb_ins_trk(uint32_t d) { return d == 2u ? PB_LOOP_TRK : d ? PB_MEL_TRK : PB_CHORD_TRK; }
static uint32_t pb_ins_fam(uint32_t d);         /* su familia y su variante (después de pb_snd) */
static uint32_t pb_ins_var(uint32_t d);
/* el tag de instrumento: uno solo, con su color fijo (INSTR_COL del prototipo; el bajo, que el prototipo no tiene, el
 * suyo) */
enum { PB_I_CHORD, PB_I_MEL, PB_I_LOOP, PB_I_DRUM, PB_I_ALL, PB_I_BASS };
static const char *const PB_INAME[6] = {"CHORDS", "MELODY", "LOOP", "DRUMS", "ALL", "BASS"};
static const uint16_t PB_ICOL[6] = {PB_RGB(0x2F, 0x5F, 0x8A), PB_RGB(0x2E, 0x7D, 0x6B), PB_RGB(0x7E, 0x4A, 0x78),
                                    PB_RGB(0x8A, 0x64, 0x20), PB_RGB(0x55, 0x53, 0x4d), PB_RGB(0x4F, 0x6B, 0x2C)};
static const char *pb_itag(uint32_t i, uint16_t *c) { *c = PB_ICOL[i]; return PB_INAME[i]; }
/* (0.71) la etiqueta del teclado: qué suena al tocar (acordes, melodía, bajo), en todas las pantallas, como en HOME */
static const char *pb_kb_tag(uint16_t *c) { return pb_itag(pb.mel == PB_KB_BASS ? PB_I_BASS : pb.mel ? PB_I_MEL : PB_I_CHORD, c); }
/* (0.71) la segunda etiqueta, al lado: la toma (REC). Antes, en EDIT, ENV, LFO y ARP la etiqueta decía qué se editaba
 * y tapaba la del teclado; eso ya lo dicen la página y sus perillas */
static const char *pb_head_tag(uint16_t *c)
{
    *c = PB_RGB(0x2E, 0x7D, 0x6B);
    if (pb_bt.on) {                                    /* (0.60) la toma de la figura de bajo */
        *c = PB_RGB(0xE2, 0x4B, 0x4A);
        return "REC BASS";
    }
    if (pb.rec || (pls.rec && pu.scr == PB_LOOP)) {    /* (Port 30) también REC del loop */
        *c = PB_RGB(0xE2, 0x4B, 0x4A);
        return pu.scr != PB_SEQ ? "REC" : pb.rec == PB_REC_FIX ? "REC HOLD" : pb.rec == PB_REC_TIME ? "REC TIME" : "REC";
    }
    return 0;
}
/* (Port 34, v4.65) las páginas de cada botón, para mostrarlas al llegar (en todas las familias, en minúscula) */
static int pb_fam_pages(const char *const **nm, uint32_t *nn, uint32_t *cur)
{
    static const char *const EDIT[PB_NEPAGE] = {"chords", "bass", "drums", "loop", "melody"},   /* (0.62) los canales */
                             *const FX[6] = {"delay", "reverb", "mod.", "master", "filter", "sends"}, *const ENV[2] = {"amplitude", "filter"},
                             *const LFO[3] = {"LFO 1", "LFO 2", "channels"}, *const ARP[4] = {"pattern", "detail", "lines", "line"},
                             *const GLO[4] = {"settings", "steps", "keys", "about"};   /* (Port 37, 0.53) */
    if (pu.scr < PB_NSCR)
        *nm = PB_PAGE_NAME, *nn = PB_NSCR, *cur = pu.scr;
    else if (pu.scr == PB_SAVE)
        *nm = PB_SAVE_NAME, *nn = PB_NSAVE, *cur = pu.spage;
    else if (pu.scr == PB_EDIT)
        *nm = EDIT, *nn = PB_NEPAGE, *cur = pu.epage;
    else if (pu.scr == PB_PAR)
        *nm = pu.pfam == PB_FX ? FX : pu.pfam == PB_ENV ? ENV : LFO, *nn = PB_PF_N[pu.pfam], *cur = pu.ppage;
    else if (pu.scr == PB_ARP)
        *nm = ARP, *nn = 4u, *cur = pu.apage;
    else if (pu.scr == PB_GLO)
        *nm = GLO, *nn = 4u, *cur = pu.gpage;
    else
        return 0;
    *cur %= *nn;
    return 1;
}
/* (0.48) el acorde que suena, para el encabezado: el de la blanca apretada (la última), si no el de la canción ((0.65) ya no
 * hay generador). 0 si no suena ninguno. Las visuales lo mostraban; sin ellas (0.46) no se veía en ninguna parte */
static int pb_now_chord(char *b)
{
    uint32_t k, best = 27u;
    pv_chord c;
    if (!pb.mel)
        for (k = 0; k < 27u; k++)
            if (pb.held[k].on && (best == 27u || pb.held[k].ord > pb.held[best].ord))
                best = k;
    if (best < 27u) {
        pb_chord(pb.held[best].white, &c);
        pv_chord_name(pb_key(), &c, b);
        return 1;
    }
    if (pb.playing) {
        if (pv_chord_nc(&pb.pl.cur) != PV_NC_ON)
            strcpy(b, "N.C.");
        else
            pv_chord_name(pb.pl.cur_key, &pb.pl.cur, b);
        return 1;
    }
    return 0;
}

static int pb_unsaved(void);                             /* pibot_store.c */
/* (0.82) la batería, en el encabezado, sólo bajo 50 %. El FM-1 no la mide en porcentaje: hay un voltaje (ADC, 10 bits), y
 * los umbrales de fábrica de sus barritas (531 / 561 / 591). El porcentaje se estima de ahí (591 = 50 %), de a 5. Con el
 * USB de un computador no se muestra: el voltaje es el de la carga.
 * Filtro propio, en 1/256: el de Skiff (song.batt_raw) divide enteros y se queda hasta 31 puntos arriba al bajar */
static struct { int32_t acc; uint8_t pct, on; } pb_bat;   /* pct: lo que se muestra (0, 5 … 45), si on */
static int32_t pb_bat_pct(int32_t raw)
{
    static const int16_t R[7] = {515, 531, 546, 561, 576, 591, 640};
    static const uint8_t P[7] = {0, 5, 12, 22, 35, 50, 100};
    uint32_t i;
    if (raw <= R[0])
        return 0;
    for (i = 1; i < 7u; i++)
        if (raw < R[i])
            return P[i - 1u] + (raw - R[i - 1u]) * (P[i] - P[i - 1u]) / (R[i] - R[i - 1u]);
    return 100;
}
static void pb_bat_feed(int32_t b)                       /* cada pasada del bucle (main.c), con la lectura del ADC */
{
    int32_t p;
    if (b <= 0)
        return;
    pb_bat.acc = pb_bat.acc ? pb_bat.acc + (b * 256 - pb_bat.acc) / 256 : b * 256;
    if (usb.config && !usb.suspended) {
        pb_bat.on = 0;
        return;
    }
    p = pb_bat_pct(pb_bat.acc >> 8);
    if (p >= (pb_bat.on ? 55 : 50))                      /* (al subir, un margen: que no parpadee en el borde) */
        pb_bat.on = 0;
    else if (!pb_bat.on || p < pb_bat.pct || p >= pb_bat.pct + 8) {
        pb_bat.pct = (uint8_t)(p >= 50 ? 45 : p / 5 * 5);
        pb_bat.on = 1;
    }
}
static int32_t pb_bat_text(char *t)                      /* «45%» («<5%» al final) y su ancho con la pila; 0: no se muestra */
{
    if (!pb_bat.on)
        return 0;
    strcpy(t, "<5");
    if (pb_bat.pct)
        pb_num(pb_bat.pct, t);
    strcat(t, "%");
    return pb_w(&AF_S, t) + 9 + 8;                       /* la pila (6 px y 3 de aire) y el aire de la izquierda */
}
static uint16_t pb_bat_col(void) { return pb_bat.pct <= 10u ? PB_PINK : pb_bat.pct <= 20u ? PB_ORNG : PB_GRAY; }
static void pb_bat_draw(const char *t, int32_t w)        /* hasta x = 218: la pila de pie, llena según el nivel, y el número */
{
    uint16_t c = pb_bat_col();
    int32_t x = 218 - w + 8, h = (pb_bat.pct * 8 + 50) / 100;
    cv_rect(x + 2, 4, 2, 1, c);
    cv_rect(x, 5, 6, 10, c);
    cv_rect(x + 1, 6, 4, 8, PB_BG);
    if (h > 0)
        cv_rect(x + 1, 14 - h, 4, h, c);
    pb_text(218, 14, &AF_S, t, c, PB_BG, 'r');
}
static void pb_head(const char *name, const char *ctx, const char *right, uint16_t rc)
{
    int32_t x = 8 + pb_text(8, 14, &AF_M, name, PB_INK, PB_BG, 'l') + 6, rw = right ? pb_w(&AF_S, right) + 8 : 0;
    if (pb_unsaved())                                    /* (0.54) cambios que todavía no quedaron guardados: un punto en
                                                          * el margen, a la altura del nombre */
        cv_rect(3, 7, 4, 4, PB_ORNG);
    char chn[24];
    int32_t chw = pb_now_chord(chn) ? pb_w(&AF_M, chn) + 8 : 0;   /* (0.48) el acorde que suena, antes de lo de la derecha */
    char pg[8] = "P1/3";
    int32_t w;
    if (pu.scr != PB_SEQ && pu.scr != PB_EDIT && !pu.map) {   /* la página, sólo donde hay más de una ((0.62) EDIT: una;
                                                          * (0.78) el mapa: ninguna) */
        pg[1] = (char)('1' + (pu.scr == PB_GLO ? pu.gpage : pu.scr == PB_SAVE ? pu.spage : pu.scr == PB_EDIT ? pu.epage
                              : pu.scr == PB_PAR ? pu.ppage : pu.scr == PB_ARP ? pu.apage : pu.scr));
        {                                                /* (0.67) cuántas: las de la lista de cada botón
                                                          * (pb_fam_pages; antes, a mano, y SAVE decía 3 con 2) */
            const char *const *nm;
            uint32_t nn = 3u, cur;
            if (pb_fam_pages(&nm, &nn, &cur))
                pg[3] = (char)('0' + nn % 10u);
        }
        w = pb_w(&AF_S, pg) + 8;
        cv_rect(x - 2, 4, w, 13, PB_SELBG);
        pb_text(x - 2 + w / 2, 14, &AF_S, pg, PB_INK, PB_SELBG, 'c');
        x += w + 4;
    }
    {                                                    /* (0.71) la del teclado, siempre; y la de la toma */
        uint16_t tc;
        const char *tg = pb_kb_tag(&tc);
        uint32_t i;
        for (i = 0; i < 2u && tg; i++) {
            w = pb_w(&AF_S, tg) + 8;
            cv_rect(x - 2, 4, w, 13, tc);
            pb_text(x - 2 + w / 2, 14, &AF_S, tg, 0xFFFFu, tc, 'c');
            x += w + 4;
            tg = i ? 0 : pb_head_tag(&tc);
        }
        if (pb.lat && !pb.mel) {                         /* (0.83) abierto y sostén puestos; con otra etiqueta, la letra */
            uint32_t sh = pb.mix || pb_head_tag(&tc);
            static const char *const LT[2][3] = {{"OPEN", "SUST", "OPEN·SUST"}, {"O", "S", "O·S"}};
            tg = LT[sh][(pb.lat - 1u) % 3u];
            w = pb_w(&AF_S, tg) + 8;
            cv_rect(x - 2, 4, w, 13, PB_ACC);
            pb_text(x - 2 + w / 2, 14, &AF_S, tg, PB_DARK, PB_ACC, 'c');
            x += w + 4;
        }
    }
    pu.pet_hide[0][0] = pu.pet_hide[0][1] = pu.pet_hide[1][0] = pu.pet_hide[1][1] = 0;
    if (pb.mix) {                                        /* algo silenciado (SEL + SEQ): siempre a la vista */
        const char *tg = pb.mix == 1u ? "−CHORDS" : "−DRUMS";
        uint16_t tc = PB_RGB(0xB5, 0x56, 0x2E);
        w = pb_w(&AF_S, tg) + 8;
        cv_rect(x - 2, 4, w, 13, tc);
        pb_text(x - 2 + w / 2, 14, &AF_S, tg, 0xFFFFu, tc, 'c');
        x += w + 4;
    }
    /* (0.82) la batería va a la derecha de todo (E: hasta dónde llega lo demás). Si no cabe con el acorde o con lo de la
     * derecha, cede ella; en 10 % o menos, cede lo de la derecha */
    char bt[8];
    int32_t bw = pb_bat_text(bt), E;
    if (right && (218 - (rw - 8) - chw < x || (bw && chw && 218 - rw - chw < x)))   /* (lo de la derecha no cabe ni sin
                                                          * batería; o, con el acorde, cabe justo: antes la batería) */
        rw = 0, right = 0;
    if (bw && right && 218 - bw - rw - chw < x) {
        if (pb_bat.pct <= 10u)
            rw = 0, right = 0;
        else
            bw = 0;
    }
    if (bw && 218 - bw - chw < x)
        bw = 0;
    E = 218 - bw;
    if (bw)
        pb_bat_draw(bt, bw);
    pu.pet_x0 = (int16_t)(x + 2);                       /* (la mascota camina de aquí a la derecha) */
    const char *const *nm = 0;
    uint32_t nn = 0, cur = 0;
    if (!pu.map && (int32_t)(pu.flash_until - fm1_ms) > 0 && pb_fam_pages(&nm, &nn, &cur)) {   /* las páginas del botón */
        uint32_t i;
        int32_t tw = (int32_t)(nn - 1u) * pb_w(&AF_S, " · ");
        for (i = 0; i < nn; i++)
            tw += pb_w(i == cur ? &AF_M : &AF_S, nm[i]);
        if (x + tw > E) {                              /* no cabe (con REC o MELODÍA): sólo la actual; (0.59) si tampoco */
            int32_t cw = pb_w(&AF_M, nm[cur]);           /* cabe entera (la etiqueta del teclado y un silencio), nada: */
            if (cw <= E - x) {                         /* ya está «P1/4» */
                pb_text(x, 14, &AF_M, nm[cur], PB_INK, PB_BG, 'l');
                x += cw;                                 /* (Port 29: la mascota pasa por detrás de ella también) */
            }
        } else
        for (i = 0; i < nn; i++) {
            x += pb_text(x, 14, i == cur ? &AF_M : &AF_S, nm[i], i == cur ? PB_INK : PB_GRAY, PB_BG, 'l');   /* (Port 31, v4.60) gris legible */
            if (i + 1u < nn)
                x += pb_text(x, 14, &AF_S, " · ", PB_GRAY, PB_BG, 'l');
        }
        pu.pet_hide[0][0] = pu.pet_x0;
        pu.pet_hide[0][1] = (int16_t)(x + 1);
    } else {
        if (chw && E - rw - chw < x)            /* no cabe con lo de la derecha: el acorde manda */
            rw = 0, right = 0;
        if (ctx) {
            int32_t cw = pb_w(&AF_S, ctx), room = E - x - rw - chw;
            if (room > 0) {
                pb_clip(x, 14, &AF_S, ctx, PB_GRAY, PB_BG, room);
                pu.pet_hide[0][0] = (int16_t)(x - 1);
                pu.pet_hide[0][1] = (int16_t)(x + 1 + (cw < room ? cw : room));
            }
        }
        if (right) {
            pb_text(E, 14, &AF_S, right, rc, PB_BG, 'r');
            pu.pet_hide[1][0] = (int16_t)(E - rw + 7);
            pu.pet_hide[1][1] = 219;
        }
        if (chw) {
            int32_t cx = E - rw - chw + 8;
            pb_clip(cx, 14, &AF_M, chn, PB_ACC, PB_BG, E - rw - cx);
            pu.pet_hide[1][0] = (int16_t)(cx - 1);
            if (!right)
                pu.pet_hide[1][1] = 219;
        }
    }
    if (bw) {                                            /* (la mascota pasa por detrás de la batería también) */
        if (!pu.pet_hide[1][1])
            pu.pet_hide[1][0] = (int16_t)(E + 7);
        pu.pet_hide[1][1] = 219;
    }
    cv_rect(0, 19, 240, 1, PB_BAR);
}

/* HOME P1: a la derecha, el tempo; sonando, la vuelta, o "modula i/n" en rosa */
static void pb_head_home(void)
{
    const pv_player *P = &pb.pl;
    char r[24], a[8];
    uint16_t rc = PB_GRAY;
    if (pb.playing && P->in_mod) {
        strcpy(r, "mod ");
        pb_num((uint32_t)P->in_mod, a);
        strcat(r, a);
        strcat(r, "/");
        pb_num(P->mod_n, a);
        strcat(r, a);
        rc = PB_PINK;
    } else if (pb.playing) {
        uint32_t lp = pb.song.part[P->part].loops;
        strcpy(r, "pass ");
        pb_num((uint32_t)P->loop + 1u, a);
        strcat(r, a);
        strcat(r, "/");
        if (lp)
            pb_num(lp, a);
        else
            memcpy(a, "\xE2\x88\x9E", 4);
        strcat(r, a);
    } else {
        pb_num(pb.song.bpm, r);
        strcat(r, " BPM");
    }
    pb_head("HOME", pb.song.name, r, rc);
}

static void pb_list(void)
{
    const pv_player *P = &pb.pl;
    uint32_t nt = pb.song.npart, R = nt + 1u, r, top, tot = 0, inf = 0, i, g = pb_grp(), bars = 0;
    int32_t y = PB_LY0;
    char b[40];
    top = pu.row >= 2u ? pu.row - 2u : 0u;                /* las partes y la fila "+" */
    if (top + PB_LROWS > R)
        top = R > PB_LROWS ? R - PB_LROWS : 0u;
    for (i = 0; i < nt; i++) {
        uint32_t l = pb_part_len(i);
        if (l) {
            tot += l;
            bars += l / (uint32_t)pv_meter_bar(pb_pmeter(pb.song.part[i].prog));   /* (0.49) cada una en su compás */
        }
        else
            inf = 1;
    }
    for (r = top; r < R && r < top + PB_LROWS; r++, y += PB_LRH) {
        const pv_part *pt = &pb.song.part[r < nt ? r : 0u];
        const pv_prog *pg = &pb.song.prog[pt->prog];
        uint32_t on = r == pu.row, now = pb.playing && P->part == r, L = r < nt ? pb_part_len(r) : 0u, lk = r < nt ? pb_locked(r) : 0u;
        uint16_t bg = on ? PB_SELBG : PB_BG, key_c = on ? PB_INK : PB_GRAY;
        char kl[8], ky[12], tm[12];
        int32_t tw, lw, kw, xr;
        if (on)
            cv_rect(4, y - 16, 232, PB_LRH - 2, PB_SELBG);
        if (r == nt) {                                    /* "+": agrega una parte al final (OCT+) */
            const aafont_t *af = pu.add % pb_add_count() < pb.song.nprog ? &AF_M : &AF_S;
            int32_t mw = on ? 230 - 30 - 8 - pb_w(&AF_M, "OCT+ adds") : 200;   /* (Port 44) lo que hace OCT+, dicho */
            pb_add_label(b, sizeof b);
            pb_text(10, y, &AF_M, "+", PB_ACC, bg, 'l');
            if (on && pb_hot(2)) {
                int32_t nw = pb_w(af, b);
                cv_rect(27, y - 15, (nw < mw ? nw : mw) + 6, 18, PB_ACC);
                pb_clip(30, y, af, b, PB_DARK, PB_ACC, mw);
            } else
                pb_clip(30, y, af, b, on ? PB_INK : PB_GRAY, bg, mw);
            if (on)
                pb_text(230, y, &AF_M, "OCT+ adds", PB_ACC, bg, 'r');
            continue;
        }
        cv_rect(8, y - 10, 4, 11, PB_ROLEC[pg->role < PV_NROLES ? pg->role : 0]);
        if (now)
            pb_tri(16, y - 9, 9, PB_ACC);
        if (on && pu.kill) {
            pb_text(30, y, &AF_M, "delete this part?", PB_PINK, bg, 'l');
            pb_text(230, y, &AF_M, "OCT+", PB_PINK, bg, 'r');
            continue;
        }
        kl[0] = '\xC3';                                  /* × */
        kl[1] = '\x97';
        if (pt->loops)
            pb_num(pt->loops, kl + 2);
        else
            memcpy(kl + 2, "\xE2\x88\x9E", 4);
        pb_part_key(r, ky);
        if (!pg->n)
            strcpy(tm, "empty");
        else if (L)
            pb_mmss(L, tm);
        else
            memcpy(tm, "\xE2\x88\x9E", 4);
        tw = pb_w(&AF_S, tm);
        lw = pb_w(&AF_S, kl);
        kw = pb_w(&AF_S, ky);
        xr = 230 - tw - 10;                               /* borde derecho de tono y vueltas */
        if (on && pb_hot(2) && g == 0u && !lk) {
            int32_t nw = pb_w(&AF_M, pg->name);
            cv_rect(27, y - 15, nw + 6, 18, PB_ACC);
            pb_text(30, y, &AF_M, pg->name, PB_DARK, PB_ACC, 'l');
        } else
            pb_clip(30, y, &AF_M, pg->name, PB_INK, bg, xr - lw - kw - 14 - 30 - (lk ? 14 : 0));
        if (on && pb_hot(4) && g == 0u && !lk) {
            cv_rect(xr - lw - 3, y - 13, lw + 6, 16, PB_ACC);
            pb_text(xr, y, &AF_S, kl, PB_DARK, PB_ACC, 'r');
        } else
            pb_text(xr, y, &AF_S, kl, key_c, bg, 'r');
        if (on && ((pb_hot(3) && g == 0u) || (pb_hot(2) && g == 1u)) && !lk) {
            cv_rect(xr - lw - 6 - kw - 3, y - 13, kw + 6, 16, PB_ACC);
            pb_text(xr - lw - 6, y, &AF_S, ky, PB_DARK, PB_ACC, 'r');
        } else
            pb_text(xr - lw - 6, y, &AF_S, ky, key_c, bg, 'r');
        if (lk)
            pb_lock(xr - lw - kw - 20, y, on && pb_lockflash() ? PB_PINK : on ? PB_INK : PB_GRAY);
        pb_text(230, y, &AF_S, tm, !pg->n ? PB_ORNG : on ? PB_INK : PB_GRAY, bg, 'r');
        if (now && !P->in_mod) {                          /* progreso sólo en la parte que suena */
            uint32_t n = pg->n ? pg->n : 1u, lp = pt->loops ? pt->loops : 1u, len = P->len ? P->len : 1u;
            /* (vuelta + (acorde + (pos + 1) / largo) / acordes) / vueltas, en 1/200 */
            uint32_t f = (uint32_t)(((uint64_t)P->loop * n * len + (uint64_t)P->idx * len + P->pos + 1u) * 200u /
                                    ((uint64_t)lp * n * len));
            cv_rect(30, y + 5, 200, 2, PB_LINE);
            cv_rect(30, y + 5, f > 200u ? 200 : (int32_t)f, 2, PB_ACC);
        } else if (now)
            cv_rect(30, y + 5, 200, 2, PB_VIOL);
    }
    if (R > PB_LROWS) {                                   /* barra de desplazamiento */
        int32_t y0 = 24, h = PB_LY0 + PB_LROWS * PB_LRH - 18 - y0, th = h * PB_LROWS / (int32_t)R;
        int32_t ty = y0 + (h - (th < 10 ? 10 : th)) * (int32_t)top / (int32_t)(R - PB_LROWS);
        cv_rect(236, y0, 3, h, PB_LINE);
        cv_rect(236, ty, 3, th < 10 ? 10 : th, PB_GRAY);
    }
    cv_rect(8, 182, 224, 1, PB_LINE);
    if (pu.kill && pu.row < nt) {                         /* (Port 44) borrar: qué hace OCT+ y cómo arrepentirse */
        pb_clip(8, 197, &AF_S, "OCT+ deletes the part · OCT− no", PB_PINK, PB_BG, 224);
        return;
    }
    /* (0.75) con una parte elegida y la canción detenida, cómo se mueve (Carlo no sabía de SEL + K1) */
    pb_text(8, 197, &AF_S, pu.row < nt && !pb.playing ? "SEL + K1 moves it" : "total", PB_GRAY, PB_BG, 'l');
    if (inf)
        pb_text(230, 197, &AF_M, "\xE2\x88\x9E", PB_INK, PB_BG, 'r');
    else {
        int32_t w;
        pb_mmss(tot, b);
        w = pb_text(230, 197, &AF_M, b, PB_INK, PB_BG, 'r');
        pb_num(bars, b);
        strcat(b, " bars");
        pb_text(230 - w - 10, 197, &AF_S, b, PB_GRAY, PB_BG, 'r');
    }
}

/* ----------------------------------------------------------- P2 pivote --- */
static uint32_t pb_list_top(uint32_t sel, uint32_t rows)
{
    uint32_t top = sel >= 2u ? sel - 2u : 0u;
    if (top + PB_LROWS > rows)
        top = rows > PB_LROWS ? rows - PB_LROWS : 0u;
    return top;
}
static void pb_scroll(uint32_t top, uint32_t rows)
{
    if (rows > PB_LROWS) {
        int32_t y0 = 24, h = PB_LY0 + PB_LROWS * PB_LRH - 18 - y0, th = h * PB_LROWS / (int32_t)rows;
        int32_t ty;
        if (th < 10)
            th = 10;
        ty = y0 + (h - th) * (int32_t)top / (int32_t)(rows - PB_LROWS);
        cv_rect(236, y0, 3, h, PB_LINE);
        cv_rect(236, ty, 3, th, PB_GRAY);
    }
}
static void pb_row_head(uint32_t i, int32_t y, uint32_t on)   /* fondo elegido, color del rol, ▶ si suena */
{
    const pv_prog *pg = &pb.song.prog[pb.song.part[i].prog];
    if (on)
        cv_rect(4, y - 16, 232, PB_LRH - 2, PB_SELBG);
    cv_rect(8, y - 10, 4, 11, PB_ROLEC[pg->role < PV_NROLES ? pg->role : 0]);
    if (pb.playing && pb.pl.part == i)
        pb_tri(16, y - 9, 9, PB_ACC);
}
/* los pivotes entre la parte i y la siguiente (w_pivots del prototipo) */
static pv_pivot pb_pivs[49];
static pv_key pb_pa, pb_pb;
static int pb_pivots(uint32_t i)
{
    uint32_t nt = pb.song.npart, nx = i + 1u < nt ? i + 1u : 0u;
    pb_pa = pb.song.part[i].key;
    pb_pb = pb.song.part[nx].key;
    return pv_find_pivots(pb_pa, pb_pb, pb_pivs);
}
static uint32_t pb_mstyle(uint32_t i) { return (pb.song.part[i].flags & PV_PF_STYLE) >> PV_PF_STYLE_SH; }
/* lo que dice la modulación de la parte i en la perilla del pivote (modTxt) */
static void pb_mod_txt(uint32_t i, char *b)
{
    int tr = pv_mod_spec(&pb.song, (int)i).trans, n, k;
    if (tr != PV_TR_PIVOT) {
        strcpy(b, PB_MOD_SHORT[tr]);
        return;
    }
    n = pb_pivots(i);
    k = pb_mstyle(i) ? -1 : pb.song.part[i].pivot_pick;
    if (!n)
        strcpy(b, "no pivot");
    else if (k < 0)
        strcpy(b, "auto");
    else {
        pv_chord c = {pb_pivs[k].deg_a, 0, PV_Q_AUTO, 0, 0, 4};
        pv_chord_name(pb_pa, &c, b);
    }
}

typedef struct { char s[24]; uint16_t c; uint8_t box, under; } pb_el;
static void pb_draw_pivot(void)
{
    const pv_player *P = &pb.pl;
    uint32_t nt = pb.song.npart, sp = pb.part, top = pb_list_top(sp, nt), i;
    int32_t y = PB_LY0;
    char b[48];
    pb_head("HOME", pb.song.name, 0, PB_GRAY);
    for (i = top; i < nt && i < top + PB_LROWS; i++, y += PB_LRH) {
        static pb_el L[PV_MAX_CHORDS + 2];
        const pv_part *pt = &pb.song.part[i];
        const pv_prog *pg = &pb.song.prog[pt->prog];
        uint32_t on = i == sp, now = pb.playing && P->part == i, n = pg->n, ne = 0, c, q, start = 0;
        int act = pb_mod_active(i), tr = pv_mod_spec(&pb.song, (int)i).trans, nb = 0, npv = 0, kp, j, ped, bf, rep_from,
            pv = (int)((i + nt - 1u) % nt), pact, pnb = 0, inc = 0;
        pv_chord brc[3], pbrc[3];
        pv_key brk[3], pbrk[3];
        int32_t ws[PV_MAX_CHORDS + 2], tot = 0, x = 30;
        uint16_t bg = on ? PB_SELBG : PB_BG;
        pb_row_head(i, y, on);
        if (act)
            nb = pv_modulation(&pb.song, (int)i, brc, brk);
        if (tr == PV_TR_PIVOT)
            npv = pb_pivots(i);
        kp = pb_mstyle(i) ? -1 : pt->pivot_pick;
        j = kp < 0 ? 0 : kp;
        ped = act ? pv_mod_pedal(&pb.song, (int)i) : -1;
        bf = ped >= 0 ? ((int)n < 2 ? (int)n : 2) : nb ? pv_mod_before(&pb.song, (int)i, nb) : 0;
        if (bf > (int)n)
            bf = (int)n;
        rep_from = (int)n - bf;
        /* lo que deja la modulación de la parte anterior al comienzo de ésta */
        pact = (i > 0u || !pb.song.end_stop) && pb_mod_active((uint32_t)pv);
        if (pact)
            pnb = pv_modulation(&pb.song, pv, pbrc, pbrk);
        if (pact && pv_mod_pedal(&pb.song, pv) >= 0)
            inc = (int)n < 2 ? (int)n : 2;
        else if (pnb) {
            inc = pnb - pv_mod_before(&pb.song, pv, pnb);
            if (inc > (int)n)
                inc = (int)n;
        }
        for (c = 0; c < n; c++) {
            uint32_t pl = now && P->idx == c && !P->in_mod;
            pb_croman(pt->key, &pg->ch[c], L[ne].s);   /* (Port 40) N.C. */
            L[ne].c = pl ? PB_ACC : PB_INK;
            L[ne].box = 0;
            L[ne].under = (int)c >= rep_from || (int)c < inc;
            ne++;
        }
        if (!n) {
            strcpy(L[ne].s, "(empty)");
            L[ne].c = PB_GRAY;
            L[ne].box = L[ne].under = 0;
            ne++;
        }
        if (act) {
            uint32_t hot = on && (pb_hot(2) || pb_hot(3) || pb_hot(4));
            L[ne].under = 0;
            if (tr == PV_TR_DIRECT) {
                strcpy(L[ne].s, "\xE2\x86\x92");
                L[ne].c = hot ? PB_ACC : PB_ORNG;
                L[ne].box = 0;
            } else {
                const char *parts[3];
                char pvs[24], pds[16];
                uint32_t np2 = 0, cut, pl;
                if (tr == PV_TR_PIVOT && npv) {
                    pv_chord ca = {pb_pivs[j].deg_a, 0, PV_Q_AUTO, 0, 0, 4}, cb = {pb_pivs[j].deg_b, 0, PV_Q_AUTO, 0, 0, 4};
                    char ra[12], rb[12];
                    pv_roman(pb_pa, &ca, ra);
                    pv_roman(pb_pb, &cb, rb);
                    strcpy(pvs, ra);
                    strcat(pvs, "=");
                    strcat(pvs, rb);
                    parts[np2++] = pvs;
                }
                if (tr == PV_TR_PIVOT && nb > (npv ? 1 : 0))
                    parts[np2++] = "V7";
                if (tr == PV_TR_DOMINANT)
                    parts[np2++] = "V7";
                if (tr == PV_TR_IIV) {
                    parts[np2++] = "ii7";
                    parts[np2++] = "V7";
                }
                if (tr == PV_TR_PEDAL) {
                    strcpy(pds, "pedal ");
                    strcat(pds, ped >= 0 ? PB_NOTE[ped] : "—");
                    parts[np2++] = pds;
                }
                pl = tr == PV_TR_PEDAL ? 0u : pv_mod_spec(&pb.song, (int)i).place;
                cut = pl == PV_PL_BEFORE ? np2 : pl == PV_PL_AFTER ? 0u : (np2 > 1u ? np2 - 1u : 1u);
                if (cut > np2)
                    cut = np2;
                L[ne].s[0] = 0;
                for (q = 0; q < np2; q++) {
                    if (q)
                        strcat(L[ne].s, q == cut ? "|" : "·");
                    else if (cut == 0u)
                        strcat(L[ne].s, "|");
                    strcat(L[ne].s, parts[q]);
                }
                if (!L[ne].s[0])
                    strcpy(L[ne].s, "—");
                L[ne].c = hot || (now && P->in_mod) ? PB_ACC : PB_VIOL;
                L[ne].box = 1;
            }
            ne++;
        }
        for (q = 0; q < ne; q++) {
            ws[q] = pb_w(&AF_S, L[q].s) + (L[q].box ? 4 : 0);
            tot += ws[q] + 7;
        }
        while (start + 1u < ne && 30 + tot + (start ? 12 : 0) > 230) {
            tot -= ws[start] + 7;
            start++;
        }
        if (start) {
            pb_text(x, y, &AF_S, "…", PB_GRAY, bg, 'l');
            x += 12;
        }
        for (q = start; q < ne; q++) {
            if (L[q].box) {
                cv_rect(x - 2, y - 12, ws[q], 15, L[q].c);
                pb_text(x, y, &AF_S, L[q].s, PB_DARK, L[q].c, 'l');
            } else
                pb_text(x, y, &AF_S, L[q].s, L[q].c, bg, 'l');
            if (L[q].under)
                cv_rect(x, y + 3, ws[q], 2, PB_VIOL);
            x += ws[q] + 7;
        }
    }
    pb_scroll(top, nt);
    cv_rect(8, 182, 224, 1, PB_LINE);
    {   /* abajo: hacia dónde va la parte; si no hay nada que ajustar, por qué y dónde cambiarlo */
        uint32_t nx = (sp + 1u) % nt;
        char k1[12], k2[12];
        pv_key_name(pb.song.part[sp].key, k1);
        pv_key_name(pb.song.part[nx].key, k2);
        if (pb.song.end_stop && sp + 1u == nt) {
            strcpy(b, pb.song.prog[pb.song.part[sp].prog].name);
            strcat(b, " · last part");
            pb_text(8, 193, &AF_S, b, PB_INK, PB_BG, 'l');
            pb_text(8, 205, &AF_S, "song ends: no modulation · GLO P1 K3", PB_GRAY, PB_BG, 'l');
        } else if (pb_same_key_next(sp)) {
            char pn[4];
            strcpy(b, pb.song.prog[pb.song.part[sp].prog].name);
            strcat(b, " · ");
            strcat(b, k1);
            strcat(b, " → part ");
            pb_num(nx + 1u, pn);
            strcat(b, pn);
            strcat(b, " in ");
            strcat(b, k2);
            pb_clip(8, 193, &AF_S, b, PB_INK, PB_BG, 224);
            pb_text(8, 205, &AF_S, "same key: no modulation · key: P1 K3", PB_GRAY, PB_BG, 'l');
        } else {
            pv_chord brc[3];
            pv_key brk[3];
            int tr = pv_mod_spec(&pb.song, (int)sp).trans, nb = pv_modulation(&pb.song, (int)sp, brc, brk),
                pdx = pv_mod_pedal(&pb.song, (int)sp), bfx = pv_mod_before(&pb.song, (int)sp, nb), q;
            char mt[64], nm[12];
            int32_t w;
            char ex[64];
            strcpy(b, k1);
            strcat(b, "→");
            strcat(b, k2);
            w = pb_text(8, 192, &AF_S, b, PB_INK, PB_BG, 'l');   /* (0.54) en una línea; debajo, en palabras */
            ex[0] = 0;                            /* (0.54) qué hace el puente, en palabras */
            if (tr == PV_TR_DIRECT)
                strcpy(ex, "changes key with no bridge chord");
            else if (tr == PV_TR_PEDAL)
                strcpy(ex, "the common note carries the change");
            else if (tr == PV_TR_PIVOT && pb_pivots(sp)) {
                int kq = pb_mstyle(sp) ? -1 : pb.song.part[sp].pivot_pick;
                const pv_pivot *pq = &pb_pivs[kq < 0 ? 0 : kq];
                pv_chord ca = {pq->deg_a, 0, PV_Q_AUTO, 0, 0, 4}, cb = {pq->deg_b, 0, PV_Q_AUTO, 0, 0, 4};
                char r1[12], r2[12];
                pv_chord_name(pb_pa, &ca, nm);    /* «Am: vi en C y ii en G» */
                pv_roman(pb_pa, &ca, r1);
                pv_roman(pb_pb, &cb, r2);
                strcpy(ex, nm);
                strcat(ex, ": ");
                strcat(ex, r1);
                strcat(ex, " in ");
                strcat(ex, k1);
                strcat(ex, " and ");
                strcat(ex, r2);
                strcat(ex, " in ");
                strcat(ex, k2);
            } else if (tr == PV_TR_DOMINANT && nb) {
                pv_chord_name(brk[nb - 1], &brc[nb - 1], nm);   /* «D7: el V7 de G» */
                strcpy(ex, nm);
                strcat(ex, ": the V7 of ");
                strcat(ex, k2);
            } else if (tr == PV_TR_IIV && nb >= 2) {
                pv_chord_name(brk[0], &brc[0], nm);     /* «Am7 D7: el ii–V de G» */
                strcpy(ex, nm);
                strcat(ex, " ");
                pv_chord_name(brk[1], &brc[1], nm);
                strcat(ex, nm);
                strcat(ex, ": the ii-V of ");
                strcat(ex, k2);
            }
            if (ex[0])
                pb_clip(8, 202, &AF_S, ex, PB_GRAY, PB_BG, 224);   /* (sobre la barra de grupos, en 204) */
            mt[0] = 0;
            if (tr == PV_TR_DIRECT)
                strcpy(mt, "direct");
            else if (tr == PV_TR_PEDAL) {
                if (pdx >= 0) {
                    strcpy(mt, PB_NOTE[pdx]);
                    strcat(mt, " in the bass, both sides");
                } else
                    strcpy(mt, "no common note: direct");
            } else {
                for (q = 0; q < nb; q++) {
                    if (q)
                        strcat(mt, q == bfx ? " | " : " ");
                    pv_chord_name(brk[q], &brc[q], nm);
                    strcat(mt, nm);
                }
                if (bfx == nb || bfx == 0) {            /* (Port 31, v4.60) «pivote Am D7 · al final» */
                    memmove(mt + 6, mt, strlen(mt) + 1u);
                    memcpy(mt, "pivot ", 6);
                    strcat(mt, bfx == nb ? " · at the end" : " · at the start");
                }
            }
            pb_clip(230 - pb_w(&AF_S, mt) < 8 + w + 8 ? 8 + w + 8 : 230 - pb_w(&AF_S, mt), 192, &AF_S, mt,
                    tr ? PB_VIOL : PB_ORNG, PB_BG, 222 - w - 8);
        }
    }
}

/* ---------------------------------------------------------- P3 batería --- */
static uint32_t pb_dstyle(uint32_t i) { return pb.song.part[i].drum & PV_DRUM_STYLE; }
static uint32_t pb_denergy(uint32_t i) { return (pb.song.part[i].drum & PV_DRUM_ENERGY) >> PV_DRUM_ESHIFT; }
static uint32_t pb_dfill(uint32_t i) { return !(pb.song.part[i].drum & PV_DRUM_NOFILL); }
/* un compás: bombo · caja/aro · platos · toms; la semicorchea que suena, marcada (drumGrid) */
static void pb_drum_grid(uint32_t style, uint32_t seed, int32_t x0, int32_t y0, int32_t w, int32_t lh, int32_t cur,
                         uint32_t en, uint32_t which)
{
    static const uint8_t LANES[4][4] = {{PV_DV_KICK, 255, 255, 255}, {PV_DV_SNARE, PV_DV_CLAP, 255, 255},
                                        {PV_DV_HAT, PV_DV_OPEN, PV_DV_RIDE, PV_DV_CRASH}, {PV_DV_TOMLO, PV_DV_TOMHI, 255, 255}};
    static const uint16_t LC[4] = {PB_RGB(0xE8, 0xA3, 0x3D), PB_RGB(0xD9, 0x65, 0x8A), PB_RGB(0x9A, 0xA0, 0xA6),
                                   PB_RGB(0x8F, 0x7D, 0xE0)};
    int32_t me = pb_meter(), bar = pv_meter_bar(me), off = (int32_t)which * bar, cl = me == PV_M68 ? 6 : 4, i, l, q;
    uint8_t hits[16][PV_NDV];
    for (i = 0; i < bar && i < 16; i++) {
        pv_drum_hits_m((int)style, (int)seed, (int)en, me, off + i, 8 * bar, 0, off + i == 0, hits[i]);
        hits[i][PV_DV_CRASH] = 0;
    }
    for (l = 0; l < 4; l++) {
        int32_t y = y0 + l * (lh + 1);
        for (i = 0; i < bar && i < 16; i++) {
            int32_t x = x0 + i * w / bar, cw = x0 + (i + 1) * w / bar - x - 1;
            uint32_t v = 0;
            for (q = 0; q < 4; q++)
                if (LANES[l][q] != 255 && hits[i][LANES[l][q]] > v)
                    v = hits[i][LANES[l][q]];
            cv_rect(x, y, cw, lh, i % cl == 0 ? PB_RGB(0x2e, 0x2e, 0x2c) : PB_RGB(0x24, 0x24, 0x22));
            if (v)                                        /* la fuerza del golpe: más tenue cuanto más suave */
                cv_rect(x, y, cw, lh, ux_mix(PB_RGB(0x24, 0x24, 0x22), i == cur ? PB_ACC : LC[l], 35 + (int32_t)v * 65 / 127));
            else if (i == cur)
                cv_rect(x, y, cw, lh, PB_RGB(0x3d, 0x3d, 0x3a));
        }
    }
}
static void pb_draw_drum(void)
{
    uint32_t nt = pb.song.npart, sp = pb.part, top = pb_list_top(sp, nt), i, ds;
    int32_t y = PB_LY0;
    char b[48];
    /* (Port 44) con batería, abajo va su ritmo: lo que hace OCT+ se dice arriba (sin batería, en la línea de abajo) */
    pb_head("HOME", "drums", pb_dstyle(sp) ? "OCT+ copies to all" : 0, PB_GRAY);
    for (i = top; i < nt && i < top + PB_LROWS; i++, y += PB_LRH) {
        uint32_t on = i == sp, d2 = pb_dstyle(i), hot, ok;
        uint16_t bg = on ? PB_SELBG : PB_BG;
        pb_row_head(i, y, on);
        pb_text(30, y, on ? &AF_M : &AF_S, pb.song.prog[pb.song.part[i].prog].name, on ? PB_RGB(0xff, 0xff, 0xff) : PB_INK, bg,
                'l');
        if (!d2) {
            pb_text(226, y, &AF_S, "no drums", PB_GRAY, bg, 'r');
            continue;
        }
        hot = on && (pb_hot(2) || pb_hot(3) || pb_hot(4));
        ok = pv_drum_avail((int)d2, pb_pmeter(pb.song.part[i].prog));
        strcpy(b, pv_drum_name((int)d2));
        if (ok) {
            static const char *const E[3] = {"", "−", "+"};    /* − suave, + fuerte */
            char v[2] = {(char)('A' + pb.song.part[i].dseed % 4u), 0};
            strcat(b, " ");
            strcat(b, v);
            strcat(b, E[pb_denergy(i) % 3u]);
            if (pb_dfill(i) && pb.song.part[i].loops)
                strcat(b, " ⤵");
        } else
            strcat(b, " (silent)");
        pb_text(226, y, &AF_M, b, hot ? PB_ACC : ok ? PB_ORNG : PB_GRAY, bg, 'r');
    }
    pb_scroll(top, nt);
    cv_rect(8, 182, 224, 1, PB_LINE);
    ds = pb_dstyle(sp);
    if (!ds) {                                            /* (Port 31, v4.60) en dos líneas: cabe */
        pb_hint("K2 style · OCT+ copies to all", PB_GRAY);
    } else {
        uint32_t on2 = pb.playing && pb.pl.part == sp, sme = (uint32_t)pb_pmeter(pb.song.part[sp].prog),
                 bar = (uint32_t)pv_meter_bar((int)sme);
        int32_t cur = on2 ? (int32_t)(pb.pl.lpos % bar) : -1;
        uint32_t which = on2 ? (pb.pl.lpos / bar) & 1u : 0u;
        char v[24] = "A";
        v[0] = (char)('A' + pb.song.part[sp].dseed % 4u);
        if (sme) {
            strcat(v, " · ");
            strcat(v, pv_meter_name((int)sme));
        }
        pb_text(8, 194, &AF_S, PB_KITS[pv_drum_kit((int)ds) % PV_NKIT], PB_GRAY, PB_BG, 'l');
        pb_text(8, 205, &AF_S, v, PB_GRAY, PB_BG, 'l');
        if (pv_drum_avail((int)ds, (int)sme))
            pb_drum_grid(ds, pb.song.part[sp].dseed, 64, 184, 168, 5, cur, pb_denergy(sp), which);
        else {
            strcpy(b, pv_drum_name((int)ds));
            strcat(b, " doesn't exist in ");
            strcat(b, pv_meter_name((int)sme));
            strcat(b, ": silent · K2 another");
            pb_clip(64, 198, &AF_S, b, PB_ORNG, PB_BG, 168);
        }
    }
}

/* ------------------------------------------------------------------ SEQ --- */
/* una sección (drawTime del prototipo): la tira de secciones arriba, sus acordes en el tiempo y "+" al final; abajo lo
 * elegido (la sección, un acorde o "+") y la tonalidad y el largo */
static const uint16_t PB_FNC[4] = {PB_RGB(0x5D, 0xCA, 0xA5), PB_RGB(0xAF, 0xA9, 0xEC), PB_RGB(0xEF, 0x9F, 0x27),
                                   PB_RGB(0xB4, 0xB2, 0xA9)};   /* función: tónica, subdominante, dominante, otra */
#define PB_RED PB_RGB(0xE2, 0x4B, 0x4A)
static const char *const PB_INV_SHORT[4] = {"root", "1st", "2nd", "3rd"};

static uint32_t pb_uses(uint32_t p)
{
    uint32_t i, n = 0;
    for (i = 0; i < pb.song.npart; i++)
        n += pb.song.part[i].prog == p;
    return n;
}
/* ×mul/4 como lo escribe el prototipo: ×0.5, ×1, ×1.25 */
static void pb_mul(uint32_t mul, char *b)
{
    static const char *const F[4] = {"", ".25", ".5", ".75"};
    b[0] = '\xC3';                                        /* × en UTF-8 */
    b[1] = '\x97';
    pb_num(mul / 4u, b + 2);
    strcat(b, F[mul % 4u]);
}
/* duración legible (durTxt): compases; o tiempos (corcheas en 6/8) */
static void pb_dur(uint32_t s16, char *b)
{
    int me = pb_meter();                                  /* (0.49) la de la sección abierta o de la parte */
    uint32_t bar = (uint32_t)pv_meter_bar(me);
    char t[12];
    if (s16 % bar == 0u) {
        pb_num(s16 / bar, b);
        strcat(b, s16 == bar ? " bar" : " bars");
    } else if (me == 2) {
        pb_num(s16 / 2u, b);
        if (s16 % 2u)                                     /* (0.54) sin ",0" */
            strcat(b, ",5");
        strcat(b, s16 == 2u ? " eighth" : " eighths");
    } else {
        pb_num(s16 / 4u, b);
        if (s16 % 4u == 2u) {
            if (s16 < 4u)                                 /* (0.54) "½ tiempo", no "0½" */
                b[0] = 0;
            strcat(b, "\xC2\xBD");                        /* ½ */
        }
        else if (s16 % 4u) {                              /* x.25 y x.75: toFixed(1) del prototipo */
            b[0] = 0;
            pb_num((s16 * 10u + 2u) / 4u / 10u, b);
            strcat(b, ".");
            pb_num(((s16 * 10u + 2u) / 4u) % 10u, t);
            strcat(b, t);
        }
        strcat(b, s16 <= 4u ? " beat" : " beats");
    }
}
/* (0.54) lo que dura de verdad un acorde ×1 de la sección (la base): en 3/4 y 6/8 la base está escrita como en 4/4 */
static uint32_t pb_base_len(const pv_prog *P)
{
    pv_prog t = *P;
    t.n = 1;
    t.ch[0].mul = 4;
    return pv_prog_steps(pv_pmeter(&t), &t);
}

/* la tira de secciones: todas, la actual marcada (en blanco si está elegida la sección); al final "+" */
static void pb_seq_tabs(int32_t y)
{
    uint32_t np = pb.song.nprog, cur = pb.seqnew ? np : pb.sprog, i, start = 0, tot = 0, ws[PV_MAX_PROGS + 1];
    int32_t x = 6;
    uint32_t whole = pb.csel == -1 && !pb.seqnew;
    for (i = 0; i <= np; i++) {
        ws[i] = (uint32_t)pb_w(&AF_S, i < np ? pb.song.prog[i].name : "+") + 10u;
        tot += ws[i] + 3u;
    }
    while (tot > 228u && start < cur) {
        tot -= ws[start] + 3u;
        start++;
    }
    if (start) {
        pb_text(x, y + 12, &AF_S, "\xE2\x80\xA6", PB_GRAY, PB_BG, 'l');
        x += 10;
    }
    for (i = start; i <= np && x < 234; i++) {
        uint32_t on = i == cur;
        int32_t w = (int32_t)ws[i] < 234 - x ? (int32_t)ws[i] : 234 - x;
        uint16_t bg = on ? (whole ? PB_INK : PB_SELBG) : PB_BAR;
        cv_rect(x, y, w, 15, bg);
        cv_rect(x, y, 3, 15, i < np ? PB_ROLEC[pb.song.prog[i].role % PV_NROLES] : PB_GRAY);
        pb_clip(x + 6, y + 12, &AF_S, i < np ? pb.song.prog[i].name : "+", on ? (whole ? PB_DARK : PB_INK) : PB_GRAY, bg,
                w - 7);
        x += w + 3;
    }
}

static void pb_dashed(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t i;
    for (i = 0; i < w; i += 6) {
        cv_rect(x + i, y, i + 3 <= w ? 3 : w - i, 1, c);
        cv_rect(x + i, y + h - 1, i + 3 <= w ? 3 : w - i, 1, c);
    }
    for (i = 0; i < h; i += 6) {
        cv_rect(x, y + i, 1, i + 3 <= h ? 3 : h - i, c);
        cv_rect(x + w - 1, y + i, 1, i + 3 <= h ? 3 : h - i, c);
    }
}

static uint32_t pb_meter_mute(uint32_t prog, char *b, uint32_t full);
/* (0.52) REC TIEMPO en SEQ: lista para PLAY, contando o grabando (en qué compás) */
static void pb_seq_take(char *b, char *t)
{
    int32_t k = pb_tk.t16 - 1, bar = pv_meter_bar(pb_meter()), click = (int32_t)pb_click_len();
    if (pb_tk.on == 1u) {
        strcpy(b, "count-in: ");
        pb_num((uint32_t)((-k + click - 1) / click), b + strlen(b));
    } else if (pb_tk.on) {
        strcpy(b, "recording · bar ");
        pb_num((uint32_t)(k / bar + 1), b + strlen(b));
    } else
        strcpy(b, "REC TIME");
    pb_clip(8, 128, &AF_M, b, pb_tk.on ? PB_RED : PB_INK, PB_BG, 224);
    pb_text(8, 146, &AF_S, pb_tk.on ? "white key: new chord on its eighth" : "PLAY: clears the section, counts in, records", PB_RED, PB_BG,
            'l');
    strcpy(t, pb_tk.on ? "REC or PLAY: ends" : "each chord lasts until the next");
    pb_text(8, 162, &AF_S, t, PB_GRAY, PB_BG, 'l');
}
/* (0.71) cómo toca el acorde elegido, a la derecha bajo «acorde 1/4»: su manera (A..H o «—») y su línea de bajo (la
 * suya, «nota» o la de la sección), con los colores de ARP. Antes iban arriba en cada cuadro («3A») y tapaban el acorde */
static void pb_seq_line_name(const pv_prog *P, const pv_chord *c, char *b);
static void pb_seq_line_name(const pv_prog *P, const pv_chord *c, char *tl)
{
    uint32_t l = PB_CL(c);
    if (l == 1u)
        strcpy(tl, "note");                       /* (0.65) era «no» (sin línea): ya sonaba la nota sostenida */
    else if (l) {
        tl[0] = (char)('0' + l - 1u);
        tl[1] = 0;
    } else {
        strcpy(tl, PB_PL(P) ? "sect. " : "sect. n.");   /* (0.65) «nota», corto: «secc. nota» no cabe */
        if (PB_PL(P)) {
            tl[6] = (char)('0' + PB_PL(P));
            tl[7] = 0;
        }
    }
}
static void pb_seq_wl(const pv_prog *P, const pv_chord *c, int32_t y)
{
    char b[24], t[24];
    uint32_t a = PB_CW(c);
    int32_t x = 232;
    strcpy(b, "way ");
    if (a) {
        t[0] = (char)('A' + (a - 1u) % PV_NARP);
        t[1] = 0;
        strcat(b, t);
    } else
        strcat(b, "—");
    x -= pb_text(x, y, &AF_S, b, a ? PB_ACC : PB_GRAY, PB_BG, 'r');
    x -= pb_text(x, y, &AF_S, " · ", PB_GRAY, PB_BG, 'r');
    strcpy(b, "bass ");
    pb_seq_line_name(P, c, t);
    strcat(b, t);
    pb_text(x, y, &AF_S, b, PB_CL(c) >= 2u || (!PB_CL(c) && PB_PL(P)) ? PB_VIOL : PB_GRAY, PB_BG, 'r');
}
static void pb_draw_seq(void)
{
    const pv_prog *P;
    const pv_player *pl = &pb.pl;
    pv_key K;
    uint32_t n, i, tot, T, u, bar, click, start = 0;
    int32_t sel, x, y0 = 48, h = 46, avail = 224 - 22 - 4, ax;
    char b[48], t[24];
    if (pb.seqnew) {
        pb_head("SEQ", "new section", 0, PB_GRAY);
        pb_seq_tabs(24);
        b[0] = '+';
        b[1] = ' ';
        strcpy(b + 2, pv_role_label(pb.song.naming, pu.addrole));
        pb_text(120, 104, &AF_M, b, PB_INK, PB_BG, 'c');
        pb_text(120, 130, &AF_S, "K2 role · OCT+ creates it", PB_GRAY, PB_BG, 'c');
        return;
    }
    P = &pb.song.prog[pb.sprog];
    n = P->n;
    K = pb_seq_key();
    if (pb.csel > (int)n)
        pb.csel = (int8_t)n;
    sel = pb.csel;
    u = pb_uses(pb.sprog);
    if (u) {
        pb_num(u, t);
        strcat(t, "× in the song");
    }
    pb_head("SEQ", P->name, u ? t : "unused", u ? PB_GRAY : PB_ORNG);
    pb_seq_tabs(24);
    tot = pv_prog_steps(pv_pmeter(P), P);
    T = tot > 16u ? tot : 16u;
    bar = (uint32_t)pv_meter_bar(pv_pmeter(P));
    click = pv_pmeter(P) == 2 ? 6u : 4u;
    for (i = 0; i <= tot; i += click)                     /* los tiempos; el compás, más largo */
        cv_rect(8 + (int32_t)(i * (uint32_t)avail / T), y0 + h + 4, 1, i % bar ? 4 : 8, PB_LINE);
    for (i = 0; i < n; i++) {
        uint32_t l = pv_chord_steps(pv_pmeter(P), P, (int)i), fn = pb_cfn(K, &P->ch[i]), nc = (uint32_t)pv_chord_nc(&P->ch[i]);
        int32_t on = (int32_t)i == sel, kill = on && pu.ckill;
        int32_t w;
        uint16_t bg = kill ? PB_PINK : on ? PB_FNC[fn] : PB_LINE;
        x = 8 + (int32_t)(start * (uint32_t)avail / T);
        w = (int32_t)(l * (uint32_t)avail / T) - 2;
        w = w < 6 ? 6 : w;
        cv_rect(x, y0, w, h, bg);
        cv_rect(x, y0, w, 3, kill ? PB_PINK : PB_FNC[fn]);
        if (pb.playing && !pl->in_mod && pl->idx == i &&
            (pl->solo >= 0 ? (uint32_t)pl->solo == pb.sprog : pb.song.part[pl->part].prog == pb.sprog)) {
            uint32_t pw = pl->len ? (uint32_t)w * (pl->pos + 1u) / pl->len : (uint32_t)w;
            cv_frame(x + 1, y0 + 1, w - 2, h - 2, 0xFFFFu);
            cv_frame(x + 2, y0 + 2, w - 4, h - 4, 0xFFFFu);
            cv_rect(x, y0 + h + 1, (int32_t)(pw > (uint32_t)w ? (uint32_t)w : pw), 2, 0xFFFFu);
        }
        pb_croman(K, &P->ch[i], b);
        if (pb_w(&AF_M, b) <= w - 6)
            pb_text(x + 3, y0 + 22, &AF_M, b, on ? PB_DARK : nc ? PB_GRAY : PB_INK, bg, 'l');
        else
            pb_clip(x + 3, y0 + 22, &AF_S, b, on ? PB_DARK : nc ? PB_GRAY : PB_INK, bg, w - 4);
        b[0] = 0;
        if (nc == PV_NC_BASS) {                          /* (Port 40) sólo bajo: su grado, antes del largo */
            pb_cdeg(K, &P->ch[i], b);
            strcat(b, " ");
        }
        if (P->flags & PV_PG_EXACT)                      /* (0.54) tiempos exactos (REC TIEMPO): el largo real */
            pb_dur(l, b + strlen(b));
        else
            pb_mul(P->ch[i].mul, b + strlen(b));
        pb_clip(x + 3, y0 + 39, &AF_S, b, on ? PB_DARK : PB_GRAY, bg, w - 4);
        start += l;                                      /* (0.71) la manera y la línea: abajo, del elegido (pb_seq_wl) */
    }
    ax = 8 + (int32_t)(tot * (uint32_t)avail / T) + 2;
    pb_dashed(ax, y0, 22, h, sel >= (int32_t)n ? 0xFFFFu : PB_RGB(0x5f, 0x5e, 0x5a));
    pb_text(ax + 11, y0 + 29, &AF_M, "+", sel >= (int32_t)n ? 0xFFFFu : PB_RGB(0x5f, 0x5e, 0x5a), PB_BG, 'c');
    /* lo elegido */
    if (pb.rec == PB_REC_TIME)                            /* (0.52) REC TIEMPO: la toma */
        pb_seq_take(b, t);
    else if (sel == -1) {
        if (pu.bdup) {
            strcpy(b, "duplicate ");
            strcat(b, P->name);
            strcat(b, "?");
            pb_clip(8, 128, &AF_M, b, PB_ACC, PB_BG, 224);
            pb_text(8, 146, &AF_S, "OCT+ makes a variant to edit separately", PB_GRAY, PB_BG, 'l');
        } else if (pu.bkill) {
            strcpy(b, "delete ");
            strcat(b, P->name);
            strcat(b, "?");
            pb_clip(8, 128, &AF_M, b, PB_PINK, PB_BG, 224);
            pb_text(8, 146, &AF_S, "OCT+ deletes it", PB_GRAY, PB_BG, 'l');
        } else {
            const char *rl = pv_role_label(pb.song.naming, P->role);
            pb_clip(8, 128, &AF_M, P->name, PB_INK, PB_BG, 220 - pb_w(&AF_S, rl));
            pb_text(232, 128, &AF_S, rl, PB_ROLEC[P->role % PV_NROLES], PB_BG, 'r');
            strcpy(b, pv_meter_name(pv_pmeter(P)));       /* (0.49) su compás */
            strcat(b, " · base ");
            pb_dur(pb_base_len(P), b + strlen(b));
            strcat(b, " per chord");
            pb_text(8, 146, &AF_S, b, PB_GRAY, PB_BG, 'l');
            if (pb_meter_mute(pb.sprog, b, 0))           /* (0.49) baterías que no existen en su compás */
                pb_clip(8, 162, &AF_S, b, PB_ORNG, PB_BG, 224);
            else {
                if (u > 1u) {
                    pb_num(u, b);
                    strcat(b, " times in the song");
                } else if (u)
                    strcpy(b, "once in the song");
                else
                    strcpy(b, "not in the song");
                pb_text(8, 162, &AF_S, b, PB_GRAY, PB_BG, 'l');
            }
        }
    } else if (sel >= (int32_t)n) {
        pb_text(8, 128, &AF_M, n ? "add at the end" : "empty section", PB_INK, PB_BG, 'l');
        pb_text(8, 146, &AF_S, pb.rec ? "white key: adds" : "REC: write with the keyboard", pb.rec ? PB_RED : PB_GRAY,
                PB_BG, 'l');
        if (!pb.rec)                              /* (0.75) */
            pb_text(8, 162, &AF_S, "hold SEQ: the keys", PB_GRAY, PB_BG, 'l');
    } else if (pu.ckill) {
        strcpy(b, "delete ");
        pb_cname(K, &P->ch[sel], b + strlen(b));
        strcat(b, "?");
        pb_clip(8, 128, &AF_M, b, PB_PINK, PB_BG, 224);
        pb_text(8, 146, &AF_S, "OCT+ deletes it", PB_GRAY, PB_BG, 'l');
    } else {
        uint32_t fn = pb_cfn(K, &P->ch[sel]);
        strcpy(t, "chord ");
        pb_num((uint32_t)sel + 1u, t + strlen(t));    /* (0.81) «chord 2/4»: salía sin el número */
        strcat(t, "/");
        pb_num(n, b);
        strcat(t, b);
        pb_cname(K, &P->ch[sel], b);
        pb_clip(8, 128, &AF_M, b, PB_INK, PB_BG, 220 - pb_w(&AF_S, t));
        pb_text(232, 128, &AF_S, t, PB_GRAY, PB_BG, 'r');
        pb_dur(pv_chord_steps(pv_pmeter(P), P, sel), b);
        if (P->ch[sel].ext & PV_X_OPEN)          /* (0.75) el voicing abierto no está en el nombre: se dice aquí */
            strcat(b, " · open");
        pb_text(8, 146, &AF_S, b, PB_FNC[fn], PB_BG, 'l');
        pb_seq_wl(P, &P->ch[sel], 146);
        pb_text(8, 162, &AF_S, pb.rec == PB_REC_FIX ? "white key: replaces, stays" : pb.rec ? "white key: replaces, moves on"   /* (Port 45) */
                : "SEL + K1 moves it", pb.rec ? PB_RED : PB_GRAY, PB_BG, 'l');
    }
    cv_rect(8, 182, 224, 1, PB_LINE);
    pv_key_name(K, b);
    pb_text(8, 197, &AF_S, b, PB_GRAY, PB_BG, 'l');
    if (n) {
        pb_dur(tot, b);
        strcat(b, " · ");
        pb_num(n, t);
        strcat(b, t);
        strcat(b, n > 1u ? " chords" : " chord");
    } else
        strcpy(b, "empty");
    pb_text(230, 197, &AF_S, b, PB_INK, PB_BG, 'r');
}

static const uint8_t PB_BIG[4][7] = {           /* π b o t, 5 x 7 (bit 4 a la izquierda) */
    {0x00, 0x1F, 0x0A, 0x0A, 0x0A, 0x0A, 0x13},
    {0x10, 0x10, 0x1E, 0x11, 0x11, 0x11, 0x1E},
    {0x00, 0x00, 0x0E, 0x11, 0x11, 0x11, 0x0E},
    {0x08, 0x08, 0x1E, 0x08, 0x08, 0x09, 0x06}};
/* ------------------------------------------------------------------ GLO --- */
/* (Port 33, v4.64–v4.65) los ajustes de la canción, de la interpretación y "acerca de" (drawGlo del prototipo): tres
 * páginas; la página va en el encabezado, como en las demás. Las filas salen de pb_glo_rows (GLO_ROWS del prototipo), y
 * de ahí también el pie y la línea de ayuda, así los tres dicen lo mismo. K1 es fijo en la página: el tempo en P1, el
 * metrónomo en P2, en los dos grupos */
static const char *const PB_NAMINGS[2] = {"pop", "classic"};
#define PB_GBOTH 0xFFu                               /* la fila está en los dos grupos */
typedef struct {
    const char *l;                                   /* el rótulo de la lista */
    char v[28];                                      /* su valor */
    uint8_t k, g;                                    /* la perilla y el grupo (PB_GBOTH: los dos) */
    const char *fl;                                  /* el rótulo corto del pie */
    char fv[16];                                     /* el valor del pie */
    const char *h;                                   /* qué hace (la línea de ayuda, al girarla) */
} pb_grow;
static void pb_snum(int32_t v, char *b)            /* +3, -2, 0 */
{
    if (v > 0)
        *b++ = '+';
    else if (v < 0)
        *b++ = '-';
    pb_num((uint32_t)(v < 0 ? -v : v), b);
}
static const char *pb_semis(int32_t n, char *b)     /* "+1 semitono", "-2 semitonos" */
{
    int32_t a = n < 0 ? -n : n;
    b[0] = 0;
    if (n > 0)
        strcat(b, "+");
    else if (n < 0)
        strcat(b, "-");
    pb_num((uint32_t)a, b + strlen(b));
    strcat(b, a == 1 ? " semitone" : " semitones");
    return b;
}
#define PB_GLO_N 8u                                  /* (0.69) las filas de GLO ajustes */
static uint32_t pb_glo_rows(uint32_t page, pb_grow *R)
{
    (void)page;
    uint32_t n = 0;
#define PB_GROW(L, K, G, FL, H) (R[n] = (pb_grow){L, "", K, G, FL, "", H})
    if (page == 0u) {
        PB_GROW("Tempo", 1, PB_GBOTH, "Tempo", "beats per minute, whole song");
        pb_num(pb.song.bpm, R[n].fv);
        strcpy(R[n].v, R[n].fv);
        strcat(R[n++].v, " BPM");
        PB_GROW("Transpose", 2, 0, "Transp", "moves the whole song up or down");
        pb_semis(pu.transp, R[n].v);
        pb_snum(pu.transp, R[n++].fv);
        PB_GROW("At the end", 3, 0, "At end", "repeats: back to start · stops: ends");
        strcpy(R[n].v, pb.song.end_stop ? "stops" : "repeats");
        strcpy(R[n].fv, R[n].v);
        n++;
        PB_GROW("Count", 4, 0, "Count", "count-in bars before playing");
        strcpy(R[n].v, pb.countin == 2u ? "2 bars" : pb.countin ? "1 bar" : "no");
        strcpy(R[n++].fv, pb.countin == 2u ? "2 bar" : pb.countin ? "1 bar" : "no");
        PB_GROW("Names", 2, 1, "Names", "section names: Verse, or A, B");
        strcpy(R[n].v, PB_NAMINGS[pb.song.naming & 1u]);
        strcpy(R[n].fv, R[n].v);
        n++;
        /* (0.49) el compás ya no es de la canción: es de cada sección (SEQ, la sección, K4). (0.69) Sigue en la misma
         * lista lo que era la página «interpretación» */
        PB_GROW("Metronome", 1, PB_GBOTH, "Metro", "click on every beat");
        strcpy(R[n].v, pb.metro ? "yes" : "no");
        strcpy(R[n].fv, R[n].v);
        n++;
        PB_GROW("Melody keys", 2, 0, "Keys", "piano, or whites in the key's scale");   /* (0.79) */
        strcpy(R[n].v, pb.lock ? "scale" : "piano");
        strcpy(R[n].fv, R[n].v);
        n++;
        PB_GROW("Melody octave", 2, 1, "Octave", "shifts the melody keyboard");
        pb_snum(pb.oct, R[n].v);
        strcpy(R[n].fv, R[n].v);
        n++;
    }
#undef PB_GROW
    return n;
}
/* el pie de GLO: las filas del grupo g (y las de los dos) */
/* (0.69) K1 «Fila» elige; K2 lleva el nombre corto de la fila y su valor */
static void pb_glo_legend(uint32_t g, pb_slot *L)
{
    static pb_grow R[PB_GLO_N];
    uint32_t n = pb_glo_rows(0, R), r = pu.grow % n;
    (void)g;
    if (pu.gpage == 2u && pb.part < pb.song.npart) {   /* (0.75) teclas: el tono y el modo de la parte */
        const pv_part *pt = &pb.song.part[pb.part];
        uint8_t lk = (pt->flags & PV_PF_LOCK) != 0;
        L[1] = (pb_slot){"Key", PB_NOTE[pt->key.tonic % 12u], lk};
        L[2] = (pb_slot){"Mode", PB_MSHORT[pt->key.mode % PV_NMODES], lk};
    }
    if (pu.gpage == 2u)                           /* (0.79) las teclas de la melodía y el bajo: piano o la escala */
        L[3] = (pb_slot){"Keys", pb.lock ? "scale" : "piano", 0};
    if (pu.gpage)
        return;
    L[0] = (pb_slot){"Row", R[r].fl, 0};
    L[1] = (pb_slot){R[r].fl, R[r].fv, 0};
}

/* las baterías que no existen en la métrica: callan (meterSet del prototipo). b: "6/8: jazz, rock no existe · 2 partes callan".
 * (0.49) De las partes que usan la sección prog, en su métrica */
static uint32_t pb_meter_mute(uint32_t prog, char *b, uint32_t full)
{
    uint32_t i, j, mute = 0, nn = 0;
    uint8_t names[PV_MAX_PARTS];
    int me = pb_pmeter(prog);
    b[0] = 0;
    for (i = 0; i < pb.song.npart; i++) {
        uint32_t ds = pb.song.part[i].drum & PV_DRUM_STYLE;
        if (pb.song.part[i].prog != prog || !ds || pv_drum_avail((int)ds, me))
            continue;
        mute++;
        for (j = 0; j < nn && names[j] != ds; j++)
            ;
        if (j == nn)
            names[nn++] = (uint8_t)ds;
    }
    if (!mute)
        return 0;
    strcpy(b, full ? pv_meter_name(me) : "");
    strcat(b, full ? ": " : "no ");
    for (j = 0; j < nn && strlen(b) < 40u; j++) {
        if (j)
            strcat(b, ", ");
        strcat(b, pv_drum_name(names[j]));
    }
    strcat(b, full ? " doesn't exist · " : ": ");
    pb_num(mute, b + strlen(b));
    strcat(b, mute > 1u ? " parts are silent" : " part is silent");
    return mute;
}

/* (Port 33, v4.65) la línea de ayuda: siempre en el mismo lugar, gris, «BOTÓN acción · BOTÓN acción» (hint del
 * prototipo) */
#ifndef PIBOT_VERSION
#define PIBOT_VERSION "?"
#endif
/* (0.53) GLO teclas: la ayuda memoria del teclado de acordes. Las 27 teclas en dos filas (fa a fa, fa# a sol), como
 * están en el FM-1: en cada blanca su grado en la tonalidad de lo que tocas; sobre cada negra, lo que agrega. Lo que
 * mantienes apretado se ilumina */
/* (0.71) el nombre de la nota de la tecla k (0..26) en melodía o en bajo, como la toca pb_mel_keys: «F3», «G#1» */
static void pb_key_note(uint32_t k, char *b)
{
    int32_t n = pb_kb_note(k);                    /* (0.79) piano o la escala */
    n = n < 0 ? 0 : n > 127 ? 127 : n;
    pv_note_name(pb_key(), (uint8_t)(n % 12), b);
    pb_num((uint32_t)(n / 12 - 1), b + strlen(b));
}
static void pb_draw_keys_notes(void)
{
    uint32_t i, r;
    char b[16];
    for (r = 0; r < 2u; r++)                      /* las blancas */
        for (i = 0; i < 8u; i++) {
            uint32_t w = r * 8u + i, on = (pb.prev >> PB_WHITE_NOTE[w]) & 1u;
            int32_t x = 8 + (int32_t)i * 28, y = 52 + (int32_t)r * 80;
            cv_rect(x, y, 27, 48, on ? PB_ACC : PB_INK);
            pb_key_note(PB_WHITE_NOTE[w], b);
            pb_clip(x + 2, y + 43, &AF_S, b, PB_DARK, on ? PB_ACC : PB_INK, 24);
        }
    for (i = 0; i < 11u; i++) {                   /* las negras; arriba, su nota (alternadas en dos líneas) */
        uint32_t nt = PB_BLACK_NOTE[i], j = 0, on = (pb.prev >> nt) & 1u, up;
        int32_t x, y, l, w;
        while (j < 15u && PB_WHITE_NOTE[j] != nt + 1u)
            j++;
        x = 8 + (int32_t)(j % 8u) * 28;
        y = 52 + (int32_t)(j / 8u) * 80;
        l = x - 8 < 8 ? 8 : x - 8;
        cv_rect(l, y, x + 8 - l, 26, on ? PB_ACC : PB_LINE);
        up = (i < 5u ? i : i - 5u) % 2u == 0u;
        pb_key_note(nt, b);
        w = pb_w(&AF_S, b);
        x -= w / 2;
        x = x < 8 ? 8 : x + w > 232 ? 232 - w : x;
        pb_text(x, y - (up ? 15 : 4), &AF_S, b, on ? PB_ACC : PB_GRAY, PB_BG, 'l');
    }
    pb_hint(pb.lock ? "whites: the scale of the section" : "K4 Keys: scale \xC2\xB7 GLO again: next page", PB_GRAY);
}
static void pb_draw_keys(void)
{
    static const char *const BN[11] = {"7", "9", "sus4", "inv1", "inv2", "6/9", "11/#11", "sus2", "open", "sustain",
                                       "borrowed"};
    pv_key K = pb_key();
    uint32_t i, r;
    char b[16];
    if (pb.mel) {                                 /* (0.71) melodía o bajo: cada tecla, su nota */
        pb_draw_keys_notes();
        return;
    }
    for (r = 0; r < 2u; r++) {                    /* las blancas */
        int32_t y = 52 + (int32_t)r * 80;
        for (i = 0; i < 8u; i++) {
            uint32_t w = r * 8u + i, on = (pb.prev >> PB_WHITE_NOTE[w]) & 1u;
            int32_t x = 8 + (int32_t)i * 28;
            pv_chord c;
            cv_rect(x, y, 27, 48, on ? PB_ACC : PB_INK);
            pv_palette_chord((uint8_t)w, (uint16_t)pb.mods, 0, K.mode, &c);   /* (0.74) con las negras apretadas: lo que dan */
            pb_croman(K, &c, b);
            {   /* maj7 → M7, para que quepa en la tecla (sin strstr: el FM-1 no la tiene) */
                char *m;
                for (m = b; *m; m++)
                    if (!strncmp(m, "maj7", 4u)) {
                        memmove(m + 1, m + 3, strlen(m + 3) + 1u);
                        m[0] = 'M';
                        break;
                    }
            }
            pb_clip(x + 2, y + 43, &AF_S, b, PB_DARK, on ? PB_ACC : PB_INK, 24);
        }
    }
    for (i = 0; i < 11u; i++) {                   /* las negras, en el borde de la blanca que sigue; arriba, su nombre */
        uint32_t nt = PB_BLACK_NOTE[i], j = 0, on = (pb.prev >> nt) & 1u, up;
        int32_t x, y, l, w;
        if ((i == PB_OPEN_KEY && (pb.lat & PB_LAT_OPEN)) || (i == PB_PEDAL_KEY && (pb.lat & PB_LAT_SUS)))
            on = 1;                               /* (0.83) puesta con un toque */
        while (j < 15u && PB_WHITE_NOTE[j] != nt + 1u)
            j++;
        x = 8 + (int32_t)(j % 8u) * 28;
        y = 52 + (int32_t)(j / 8u) * 80;
        l = x - 8 < 8 ? 8 : x - 8;
        cv_rect(l, y, x + 8 - l, 26, on ? PB_ACC : PB_LINE);
        up = (i < 5u ? i : i - 5u) % 2u == 0u;    /* los nombres, alternados en dos líneas para que quepan */
        w = pb_w(&AF_S, BN[i]);
        x -= w / 2;
        x = x < 8 ? 8 : x + w > 232 ? 232 - w : x;
        pb_text(x, y - (up ? 15 : 4), &AF_S, BN[i], on ? PB_ACC : PB_GRAY, PB_BG, 'l');
    }
    /* (0.74) qué hace una negra se ve apretándola: las blancas dicen qué dan con ella. «prestado», además, lo dice */
    pb_hint(pb.mods & PV_MOD_PAR ? (pv_parallel_mode(K.mode) == PV_MINOR ? "borrowed: the degrees of the minor mode"
                                                                          : "borrowed: the degrees of the major mode")
            : pb.lat ? "open, sustain: tap again to turn off"
            : pb.mods ? "GLO again: next page" : "hold a black key: see what the whites play", PB_GRAY);
}
static void pb_draw_glo(void)
{
    static const char *const NAME[4] = {"settings", "first steps", "keys", "about"};
    pb_grow R[PB_GLO_N];
    uint32_t i, n;
    int32_t y = 40;
    char b[64];
    pb_head("GLO", NAME[pu.gpage % 4u], 0, PB_GRAY);
    if (pu.gpage == 1u) {                         /* (Port 37) primeros pasos: lo mínimo para empezar, en orden */
        static const char *const STEP[8] = {"White key: a chord of the key",
                                            "White + black key: 7, 9, sus4, inversion…",
                                            "SEQ, REC: write your chords",
                                            "PLAY: hear the song",
                                            "HOME, on +: OCT+ adds a section",
                                            "HOME K3: the section's key",
                                            "SAVE P2 structure templates",
                                            "EDIT the sound · FX the effects"};
        for (i = 0; i < 8u; i++) {
            b[0] = (char)('1' + i);
            b[1] = 0;
            pb_text(12, y, &AF_S, b, PB_ACC, PB_BG, 'l');
            pb_clip(26, y, &AF_S, STEP[i], PB_INK, PB_BG, 206);
            y += 19;
        }
        pb_hint("GLO again: next page", PB_GRAY);
        return;
    }
    if (pu.gpage == 2u) {                         /* (0.53) teclas */
        pb_draw_keys();
        return;
    }
    if (pu.gpage == 3u) {                         /* (v4.64) acerca de: la firma, la versión y los créditos */
        static const char *const ROW[5][2] = {{"Version", ""}, {"Based on", "Skiff (fork)"}, {"Author", "Carlo Alarcón"},
                                             {"Code", "carloabh/pibot-fm1"}, {"Thanks", "all the people, living and dead"}};
        uint32_t k, r, j;
        for (k = 0; k < 4u; k++)                  /* πbot: las letras de píxel del arranque, de 2 px */
            for (r = 0; r < 7u; r++)
                for (j = 0; j < 5u; j++)
                    if (PB_BIG[k][r] >> (4u - j) & 1u)
                        cv_rect(74 + (int32_t)(k * 24u + j * 4u), 34 + (int32_t)r * 3, 4, 3, PB_ACC);
        pb_text(120, 71, &AF_S, "Modular Formulaic Song Builder", PB_INK, PB_BG, 'c');
        pb_text(120, 84, &AF_S, "by CCMUTE", PB_GRAY, PB_BG, 'c');
        y = 104;
        for (i = 0; i < 5u; i++) {
            pb_text(16, y, &AF_S, ROW[i][0], PB_GRAY, PB_BG, 'l');
            if (i == 0u) {
                strcpy(b, "v" PIBOT_VERSION " · M-VAVE FM-1");
                pb_text(224, y, &AF_S, b, PB_INK, PB_BG, 'r');
            } else
                pb_text(224, y, &AF_S, ROW[i][1], PB_INK, PB_BG, 'r');
            y += 16;
        }
        return;
    }
    n = pb_glo_rows(0, R);                        /* (0.69) ajustes: una lista; la fila elegida, resaltada */
    y = 36;
    for (i = 0; i < n; i++) {
        uint32_t on = i == pu.grow % n, hot = on && pb_hot(2u);
        uint16_t bg = on ? PB_SELBG : PB_BG, c = hot ? PB_ACC : on ? 0xFFFFu : PB_INK;
        if (on)
            cv_rect(4, y - 12, 232, 16, bg);
        pb_text(12, y, &AF_S, R[i].l, c, bg, 'l');
        pb_text(228, y, &AF_S, R[i].v, c, bg, 'r');
        y += 16;
    }
    pb_clip(8, 184, &AF_S, R[pu.grow % n].h, PB_INK, PB_BG, 224);   /* qué hace la elegida */
    pb_hint("K1 the row · K2 the value · GLO: more", PB_GRAY);
}

/* ----------------------------------------------------------------- SAVE --- */
/* P1 canciones (las de fábrica; guardar llega con el hito 4), P2 plantillas de estructura ((0.65) el generador se quitó) */
static const char *const PB_RABBR[PV_NROLES] = {"In", "V", "Pr", "Ch", "Br", "S", "O"};   /* la abreviatura de cada sección */
/* pibot_store.c (incluido después de storage.c): guardar y leer la canción en la flash.
 * (0.73) Ocho lugares (antes, uno: la guardada, que es el lugar 1). Cada uno: su nombre al azar y lo que tiene */
#define PB_NSLOT 8u
#define PB_SLOT_NONE 0xFFu
enum { PB_SH_CHORD = 1, PB_SH_DRUM = 2, PB_SH_BASS = 4, PB_SH_LOOP = 8 };
typedef struct { uint8_t used, has, npart, bpm; char name[16]; } pb_slotinfo;
static pb_slotinfo pb_slots[PB_NSLOT];           /* lo que tiene cada lugar (se mira al entrar a SAVE y al guardar) */
static uint8_t pb_slot_cur = PB_SLOT_NONE;       /* de qué lugar viene la canción que suena (va en el autoguardado) */
static void pb_slots_scan(void);
static int pb_slot_save(uint32_t i, int *named);
static int pb_slot_load(uint32_t i);
static int pb_slot_del(uint32_t i);
static int pb_save_song(int *slot, int *named);
static const char *pb_name_word(uint32_t r, uint32_t k);
static void pb_autosave_tick(void);
/* (0.73) K2 en canciones: qué hace OCT+ en el lugar elegido */
enum { PB_SA_OPEN, PB_SA_SAVE, PB_SA_DEL, PB_SA_NEW, PB_NSA };
static const char *const PB_SA_NAME[PB_NSA] = {"Open", "Save", "Delete", "New"};
#define PB_ROLL_MS 1200u                          /* la tragamonedas: cada rueda se para un tercio después */
static int pb_rolling(void) { return pu.roll_t && fm1_ms - pu.roll_t < PB_ROLL_MS + 400u; }
/* lo que hará OCT+ (la línea de ayuda) */
static const char *pb_save_what(void)
{
    const pb_slotinfo *S = &pb_slots[pu.scur % PB_NSLOT];
    switch (pu.sact) {
    case PB_SA_OPEN:
        return S->used ? "OCT+ opens it · OCT− back" : "empty: nothing to open";
    case PB_SA_SAVE:
        return !S->used ? "OCT+ saves what plays here" : pu.scur == pb_slot_cur ? "OCT+ saves the changes"
               : pu.sarm ? "OCT+ again to replace it" : "OCT+ replaces it with what plays";
    case PB_SA_DEL:
        return !S->used ? "empty: nothing to delete" : pu.sarm ? "OCT+ again to delete it" : "OCT+ deletes it";
    default:
        return "OCT+ starts blank · OCT− back";
    }
}
static void pb_raw(int32_t x, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg, char al)
{
    pb_seen_add(s);                               /* (las pruebas lo ven) */
    pb_noseen = 1;
    pb_text(x, y, f, s, fg, bg, al);
    pb_noseen = 0;
}
/* (0.73) la grilla de los 8 lugares: el número, la que suena (▶) y lo que tiene (acordes, batería, bajo, loops: con su
 * color si lo tiene); abajo, el nombre en sus tres ruedas (al guardar giran y se paran una a una), sus datos y lo que
 * hace OCT+ */
static void pb_draw_songs(void)
{
    static const uint8_t HAS[4] = {PB_SH_CHORD, PB_SH_DRUM, PB_SH_BASS, PB_SH_LOOP}, ICO[4] = {PB_I_CHORD, PB_I_DRUM,
                                                                                               PB_I_BASS, PB_I_LOOP};
    static const char *const LET[4] = {"C", "D", "B", "L"};
    uint32_t i, j;
    char b[48];
    const pb_slotinfo *S = &pb_slots[pu.scur % PB_NSLOT];
    pb_head("SAVE", "songs", 0, PB_GRAY);
    for (i = 0; i < PB_NSLOT; i++) {
        const pb_slotinfo *T = &pb_slots[i];
        int32_t x = 6 + (int32_t)(i % 4u) * 58, y = 26 + (int32_t)(i / 4u) * 55;
        cv_rect(x, y, 54, 50, T->used ? PB_BAR : PB_BG);
        cv_frame(x, y, 54, 50, i == pu.scur ? PB_VIOL : PB_LINE);
        if (i == pu.scur)
            cv_frame(x + 1, y + 1, 52, 48, PB_VIOL);
        b[0] = 0;
        pb_num(i + 1u, b);
        pb_raw(x + 6, y + 17, &AF_M, b, T->used ? PB_INK : PB_OFF, T->used ? PB_BAR : PB_BG, 'l');
        if (i == pb_slot_cur) {                   /* ▶ la que suena */
            int32_t k;
            for (k = 0; k < 5; k++)
                cv_rect(x + 40 + k, y + 6 + k, 1, 11 - 2 * k, PB_ACC);
        }
        if (!T->used) {
            pb_text(x + 27, y + 38, &AF_S, "free", PB_OFF, PB_BG, 'c');
            continue;
        }
        for (j = 0; j < 4u; j++) {
            int32_t cx = x + 5 + (int32_t)j * 11;
            int on = (T->has & HAS[j]) != 0;
            cv_rect(cx, y + 28, 10, 15, on ? PB_ICOL[ICO[j]] : PB_LINE);
            pb_raw(cx + 5, y + 39, &AF_S, LET[j], on ? PB_INK : PB_OFF, on ? PB_ICOL[ICO[j]] : PB_LINE, 'c');
        }
    }
    /* el nombre: tres ruedas */
    cv_rect(6, 138, 228, 24, PB_BAR);
    if (S->used) {
        const char *w[3] = {0, 0, 0};
        char nm[16], *p = nm;
        uint32_t nw = 0, t = fm1_ms - pu.roll_t, roll = pu.roll_i == pu.scur && pb_rolling();
        strcpy(nm, S->name);
        while (nw < 3u && *p) {                   /* artículo, palabra, palabra (un nombre de antes: entero) */
            w[nw++] = p;
            while (*p && *p != ' ')
                p++;
            if (*p)
                *p++ = 0;
        }
        if (nw == 3u && !*p) {
            for (j = 0; j < 3u; j++) {
                uint32_t stop = roll && t < (j + 1u) * (PB_ROLL_MS / 3u);
                int32_t cx = 6 + 38 + (int32_t)j * 76;
                if (j)
                    cv_rect(6 + (int32_t)j * 76, 140, 1, 20, PB_LINE);
                pb_raw(cx, 155, &AF_M, stop ? pb_name_word(j, t / 60u + j * 7u) : w[j], stop ? PB_GRAY :
                       roll && t < PB_ROLL_MS + 400u ? PB_ACC : PB_INK, PB_BAR, 'c');
            }
        } else
            pb_raw(120, 155, &AF_M, S->name, PB_INK, PB_BAR, 'c');
        b[0] = 0;
        pb_num(S->npart, b);
        strcat(b, S->npart == 1u ? " part · " : " parts · ");
        pb_num(S->bpm, b + strlen(b));
        strcat(b, " BPM");
        pb_text(8, 180, &AF_S, b, PB_GRAY, PB_BG, 'l');
    } else
        pb_text(120, 155, &AF_M, "empty", PB_OFF, PB_BAR, 'c');
    pb_hint(pb_save_what(), pu.sarm ? PB_ORNG : PB_GRAY);
}

static void pb_draw_tpl(void)
{
    uint32_t n = (uint32_t)pv_template_count(), np = pb.song.nprog, top, i, j, k, tot = 0;
    const pv_tpl_item *it;
    int32_t y = 36, x = 8;
    char b[64], reuse[64], make[64];
    uint8_t seen[PV_NROLES] = {0};
    strcpy(b, "template ");
    pb_num(pu.tsel + 1u, b + strlen(b));
    strcat(b, "/");
    pb_num(n, b + strlen(b));
    pb_head("SAVE", b, 0, PB_GRAY);
    top = pu.tsel >= 2u ? pu.tsel - 2u : 0u;
    if (top + 5u > n)
        top = n > 5u ? n - 5u : 0u;
    for (i = top; i < n && i < top + 5u; i++) {
        uint32_t on = i == pu.tsel, c = (uint32_t)pv_template_items((int)i, &it);
        if (on)
            cv_rect(0, y - 13, 240, 17, PB_SELBG);
        pb_clip(12, y, on ? &AF_M : &AF_S, pv_template_name((int)i), on ? PB_INK : PB_GRAY, on ? PB_SELBG : PB_BG, 160);
        pb_num(c, b);
        strcat(b, c > 1u ? " parts" : " part");
        pb_text(228, y, &AF_S, b, PB_GRAY, on ? PB_SELBG : PB_BG, 'r');
        y += 18;
    }
    k = (uint32_t)pv_template_items((int)pu.tsel, &it);
    for (j = 0; j < k; j++)
        tot += it[j].loops ? it[j].loops : 2u;
    for (j = 0; j < k; j++) {                     /* la forma: un bloque por parte, ancho según vueltas */
        uint32_t r = it[j].role % PV_NROLES;
        int32_t w = (int32_t)((it[j].loops ? it[j].loops : 2u) * (uint32_t)(224 - 2 * ((int32_t)k - 1)) / tot);
        cv_rect(x, 132, w, 18, PB_ROLEC[r]);
        strcpy(b, PB_RABBR[r]);
        if (it[j].semis)
            strcat(b, "+");
        if (w > 8)
            pb_clip(x + 3, 146, &AF_S, b, PB_DARK, PB_ROLEC[r], w - 4);
        x += w + 2;
    }
    reuse[0] = make[0] = 0;
    for (j = 0; j < k; j++) {                     /* qué progresiones reusa (por rol) y cuáles crea vacías */
        uint32_t r = it[j].role % PV_NROLES, have = 0, p;
        char *L;
        if (seen[r])
            continue;
        seen[r] = 1;
        for (p = 0; p < np; p++)
            have |= pb.song.prog[p].role == r;
        L = have ? reuse : make;
        if (strlen(L) < 40u) {
            if (L[0])
                strcat(L, ", ");
            strcat(L, pv_role_label(pb.song.naming, (uint8_t)r));
        }
    }
    strcpy(b, reuse[0] ? "reuses: " : "reuses no progressions");
    strcat(b, reuse);
    pb_clip(8, 168, &AF_S, b, PB_ACC, PB_BG, 224);
    strcpy(b, make[0] ? "creates empty: " : "creates no progressions");
    strcat(b, make);
    pb_clip(8, 184, &AF_S, b, make[0] ? PB_ORNG : PB_GRAY, PB_BG, 224);
    pb_text(120, 200, &AF_S, "replaces the structure · OCT+ applies it", PB_GRAY, PB_BG, 'c');
}

/* el sonido (hito 3, docs/PLAN.md "Sonidos"): cada familia de πbot apunta a presets de Skiff (motor, preset); la
 * variante elige entre ellos. (Port 21) Para acordes, sólo motores sin tope corto de voces (SAMPLE, ANALOG, WHEEL,
 * PHASE; FM6 con su tope de 6, que pb_fit respeta); VOICE (4) sólo en Solista, que es para la melodía. lv: el volumen
 * de ese preset, en pasos de LEVEL (0,5 dB) sobre el de su pista, medido para que todos suenen parejo (PB_LV_*) */
#define PB_ANALOG 0u                         /* engines.c ENGINES[] */
#define PB_PHASE 2u
#define PB_LOFI 3u
#define PB_SAMPLE 4u
#define PB_VOX 5u
#define PB_WHEEL 7u
typedef struct { uint8_t eng, pre; int8_t lv; uint8_t x; } pb_pre;   /* x: (Port 26) un sonido propio de πbot sobre */
                                                                         /* ese preset (PB_X_*); 0 el preset tal cual */
#define PB_X_LEAD 1u                         /* GLIDE LEAD (pb_lead_set) */
#define PB_X_VPAD 2u                         /* VOX PAD (pb_vpad_set) */
#define PB_X_MET 3u                          /* (Port 36, v4.62) Metales: 3..6 sus variantes (pb_xsnd_set) */
#define PB_X_MFM 7u                          /* (Port 36, v4.63) Metal FM: 7..10 */
#define PB_X_IS_MET(x) ((x) >= PB_X_MET && (x) < PB_X_MET + 4u)
#define PB_X_IS_MFM(x) ((x) >= PB_X_MFM && (x) < PB_X_MFM + 4u)
typedef struct { const char *name; uint8_t n; pb_pre v[5]; } pb_fam;
#define LVMET0 4                             /* (Port 36) el volumen de cada variante nueva, medido */
#define LVMET1 -3
#define LVMET2 8
#define LVMET3 10
#define LVMFM0 5
#define LVMFM1 5
#define LVMFM2 6
#define LVMFM3 3
static const pb_fam PB_FAMS[] = {
    {"Piano", 4, {{PB_SAMPLE, 0, 0}, {PB_SAMPLE, 5, -3}, {ENGI_FM6, 9, 1}, {PB_PHASE, 8, 0}}},                  /* PIANO, LOFI PIANO, GLASS KEYS, SOFT KEYS */
    {"EP", 3, {{ENGI_FM6, 0, 0}, {PB_ANALOG, 5, 0}, {ENGI_FM6, 10, 10}}},                                   /* TINE EP, SINE KEY, ISOTOPE */
    {"Pad", 4, {{PB_ANALOG, 1, 1}, {PB_ANALOG, 17, -2}, {ENGI_FM6, 4, 9}, {PB_VOX, 0, -11, PB_X_VPAD}}},        /* SOFT PAD, SUNSET PAD, PAD, VOX PAD */
    {"Organ", 4, {{PB_WHEEL, 1, 5}, {PB_WHEEL, 2, 2}, {PB_WHEEL, 0, 2}, {ENGI_FM6, 6, 15}}},                /* JAZZ PERC, GOSPEL, FULL ORGAN, FM ORGAN */
    {"Strings", 4, {{PB_ANALOG, 11, -3}, {PB_ANALOG, 3, -2}, {PB_PHASE, 2, -5}, {PB_ANALOG, 14, 1}}},         /* STRINGS, PWM STR, PD STRINGS, DARK STRINGS */
    {"Pluck", 4, {{PB_ANALOG, 8, 7}, {ENGI_FM6, 7, 13}, {ENGI_FM6, 5, 11}, {PB_SAMPLE, 9, 2}}},              /* SYNTH PLUCK, NYLON PICK, FM MARIMBA, KOTO */
    {"Bell", 4, {{ENGI_FM6, 1, 10}, {PB_SAMPLE, 6, 2}, {PB_PHASE, 4, 8}, {ENGI_FM6, 8, 9}}},             /* GLASS BELL, MUSIC BOX, PD BELL, GRAVE BELL */
    {"Drone", 2, {{PB_ANALOG, 10, -2}, {ENGI_FM6, 11, 14}}},                                                 /* WIND SWEEP, DARK MATTER */
    {"Wind", 5, {{PB_SAMPLE, 2, 1}, {PB_SAMPLE, 3, 0}, {PB_WHEEL, 3, 8}, {PB_WHEEL, 7, 1}, {PB_ANALOG, 9, 2}}},   /* FLUTE, SAX, SOFT FLUTE, CLARINET, SYNTH BRASS */
    {"Lead", 5, {{PB_ANALOG, 16, -3}, {PB_ANALOG, 0, -1}, {PB_LOFI, 0, 1}, {PB_VOX, 1, -9}, {PB_ANALOG, 0, -4, PB_X_LEAD}}},   /* NEON LEAD, SAW LEAD, PULSE LD, VOX LEAD, GLIDE LEAD */
    /* (Port 36) al final, para que las canciones guardadas no cambien de sonido: sobre SYNTH BRASS (ANALOG 9) y FM BRASS
     * (FM6 3, el patch F4 «BRASS SECT» de Skiff), con lo de cada variante (pb_xsnd_set) */
    {"Brass", 4, {{PB_ANALOG, 9, LVMET0, PB_X_MET}, {PB_ANALOG, 9, LVMET1, PB_X_MET + 1u}, {PB_ANALOG, 9, LVMET2, PB_X_MET + 2u},
                    {PB_ANALOG, 9, LVMET3, PB_X_MET + 3u}}},                                       /* Fairlight, Sintética, Stab, Suave */
    {"FM Brass", 4, {{ENGI_FM6, 3, LVMFM0, PB_X_MFM}, {ENGI_FM6, 3, LVMFM1, PB_X_MFM + 1u}, {ENGI_FM6, 3, LVMFM2, PB_X_MFM + 2u},
                     {ENGI_FM6, 3, LVMFM3, PB_X_MFM + 3u}}},                                       /* Jazzy, Seca, Brillante, Corno */
};
#define PB_NFAM (sizeof PB_FAMS / sizeof PB_FAMS[0])
static struct { uint8_t fam, var; } pb_snd[2] = {{0, 0}, {8, 0}};   /* (Port 21) acordes: Piano; melodía: Viento */
static uint32_t pb_ins_fam(uint32_t d) { return pb_snd[d ? 1u : 0u].fam; }   /* (Port 38) el loop (2): el de la melodía */
static uint32_t pb_ins_var(uint32_t d) { return pb_snd[d ? 1u : 0u].var; }

static const pb_pre *pb_snd_pre(uint32_t dest) { return &PB_FAMS[pb_ins_fam(dest)].v[pb_ins_var(dest) % PB_FAMS[pb_ins_fam(dest)].n]; }
static const char *pb_snd_preset_name(uint32_t dest)
{
    const pb_pre *P = pb_snd_pre(dest);
    if (P->x == PB_X_LEAD)
        return "GLIDE LEAD";
    if (P->x == PB_X_VPAD)
        return "VOX PAD";
    if (PB_X_IS_MET(P->x) || PB_X_IS_MFM(P->x)) {   /* (Port 36) los nombres del prototipo */
        static const char *const N[8] = {"Fairlight", "Synth", "Stab", "Soft", "Jazzy", "Dry", "Bright", "Horn"};
        return N[P->x - PB_X_MET];
    }
    return ENGINES[P->eng]->presets[P->pre].name;
}
static int pb_is_lead(uint32_t ti) { return ti == PB_MEL_TRK && pb_snd_pre(1)->x == PB_X_LEAD; }
/* (Port 26) el lead con glide: ANALOG con los parámetros de Skiff, sin DSP nuevo.
 *   voz      LEG (legato): monofónico, prioridad a la última nota (PRIORITY LAST) y, al soltar, vuelve a la que sigue
 *            apretada; el glide sólo entre notas ligadas y sin redisparar la envolvente (voice.c mono_play). En
 *            "siempre" (MONO) desliza también entre notas sueltas y redispara
 *   glide    GL MODE TIME: el mismo tiempo para cualquier intervalo, en semitonos (1/16, logarítmico); GLIDE g dura
 *            (1 + g^2/8) bloques de 32 muestras (pb_glide_ms): 36 = 118 ms, 74 = 497 ms (el tope de πbot)
 *   sonido   WAVE SUB: una sierra y, una octava abajo, una cuadrada (MIX su nivel: un poco). Skiff no tiene sierra y
 *            cuadrada a la misma altura. Pasabajos con algo de resonancia; ENV 2 (la del filtro de πbot) corta
 *   LFO y envíos: los de la pista, como cualquier sonido */
#define PB_GLIDE_DEF 36
#define PB_GLIDE_MAX 74
static uint32_t pb_glide_ms(int32_t g) { return (uint32_t)(1 + g * g / 8) * 32000u / FS; }
static void pb_fenv_set(uint32_t ti, int32_t a);
/* (Port 27) el pad vocal: el motor VOICE de Skiff (eng_formant.c: fuente glotal, cuatro resonadores en cascada, A E I O
 * U con formantes de Hillenbrand et al.), sin DSP nuevo. Lo de cada pedido, con qué parámetro:
 *   aire      BREATH (ruido, más fuerte con la glotis abierta)
 *   vocal     VOWEL: pasa suave A→E→I→O→U (EDIT K2 "Vocal"); la LFO de πbot con destino corte la mueve (su
 *             destino se llama "vocal" cuando su instrumento es VOICE: m->cutoff corre la vocal en este motor)
 *   ataque    ATK 79 = 310 ms; release REL 105 = 2 s
 *   vibrato   la LFO de la pista: RATE 88 = 5,1 Hz, PITCH 6 = ±10,7 cents, FADE 90 = entra en ~680 ms
 *   coro      la matriz: RAND → PITCH, AMT 1 = un desafinado al azar por nota, hasta ±3/16 de semitono (19 cents, de a
 *             6): en POLY, Skiff no desafina voz por voz (DETUNE es del UNISON)
 *   voces     4 (el tope del motor, engine_t.poly): los acordes se ajustan a 4 notas (pb_fit) y el bajo va aparte;
 *             una cola larga se corta si el acorde siguiente necesita sus voces */
static void pb_vpad_set(track_t *t)
{
    static const uint8_t ID[] = {P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7, P_ATK, P_DEC, P_SUS, P_REL,
                                 P_LRATE, P_LFADE, P_LD_PIT};
    static const int16_t V[] = {0, 0, 0, 0, 40, 28, 64, 0, 79, 90, 118, 105,
                                88, 90, 6};
    uint32_t i, k;
    for (i = 0; i < sizeof ID; i++)
        t->p[ID[i]] = V[i];
    for (k = 0; k < 4u && t->p[P_M1SRC + 3u * k]; k++)   /* un lugar libre de la matriz: RAND → PITCH */
        ;
    if (k < 4u) {
        t->p[P_M1SRC + 3u * k] = MS_RAND;
        t->p[P_M1DST + 3u * k] = MD_PITCH;
        t->p[P_M1AMT + 3u * k] = 1;
    }
}
static void pb_lead_set(track_t *t)
{
    static const uint8_t ID[] = {P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7, P_ATK, P_DEC, P_SUS, P_REL,
                                 P_EG2_ATK, P_EG2_DEC, P_EG2_SUS, P_VOICE, P_PRIO, P_GLMODE, P_GLIDE};
    static const int16_t V[] = {6, 4, 30, 0, 60, 52, 8, 64, 10, 70, 115, 62,
                                0, 66, 24, V_LEGATO, 0, 1, PB_GLIDE_DEF};
    uint32_t i;
    for (i = 0; i < sizeof ID; i++)
        t->p[ID[i]] = V[i];
    t->p[P_ED_FLT] = 0;                          /* (el filtro lo abre ENV 2, no el ADSR) */
    pb_fenv_set((uint32_t)(t - trk), 30);
}
/* (Port 36) Metales (v4.62) y Metal FM (v4.63), con parámetros de Skiff, sin DSP nuevo:
 *   subida   la nota entra desde abajo: la matriz, ENV 2 → PITCH con cantidad negativa (mod.c: AMT x 3/16 de semitono;
 *            16 = 3 semitonos). ENV 2 sube de golpe (ATK 0) y baja a 0 (SUS 0) en su DEC: la altura vuelve a la
 *            nota en ese tiempo (TIME 10000^(v/127) ms: 52 = 45 ms). ENV 2 es también la del filtro de πbot (Golpe,
 *            ENV P2): las dos comparten sus tiempos
 *   Metales  ANALOG: Fairlight y Suave con WAVE SUB (una sierra y una cuadrada una octava abajo), Sintética y Stab con
 *            dos sierras desafinadas. Brillo = CUTOFF; Golpe = cuánto abre ENV 2 el filtro; Grano = DIST con su tipo
 *            CRUSH (fx.c dist_crush: baja la resolución, el sampler de 8 bits). No hay pasa altos de 110 Hz ni el
 *            formante de 750 Hz del prototipo: el INSERT de la pista es el filtro de EDIT
 *   Metal FM el patch F4 de Skiff tal cual (Brillo = MOD LVL, 0 = el patch) y la LFO de la pista, seno a 1,18 Hz (RATE
 *            60) que vuelve a su fase con cada frase (TRIG NOTE), FADE 32 = 10 ms: Vibrato = su PITCH (voice.c
 *            lfo_pitch: 8 = ±19 cents, 16 = ±76), Ondula = su CUTOFF (en FM6, el nivel de las moduladoras: 3 = ±3
 *            pasos, el FILTER +3 de JAZZY)
 * Los valores de fábrica son los del prototipo (sus macros 0..100) */
static void pb_scoop_put(uint32_t ti, int32_t v);
static void pb_xsnd_set(track_t *t, uint32_t x)
{
    uint32_t ti = (uint32_t)(t - trk);
    int16_t *p = t->p;
    p[P_EG2_ATK] = 0;
    p[P_EG2_SUS] = 0;
    if (PB_X_IS_MET(x)) {
        /* WAVE DETUNE MIX CUTOFF RES | ATK DEC SUS REL | ENV 2 DEC | subida golpe grano */
        static const uint8_t M[4][12] = {{6, 8, 70, 53, 25, 2, 60, 85, 62, 60, 9, 22},     /* Fairlight: corto, con grano */
                                         {0, 14, 64, 83, 15, 4, 70, 100, 66, 55, 1, 38},   /* Sintética: abierta */
                                         {0, 10, 64, 99, 20, 0, 70, 0, 55, 45, 0, 58},     /* Stab: golpe corto */
                                         {6, 6, 60, 30, 10, 30, 80, 105, 75, 70, 3, 11}};  /* Suave: cerrada, tipo corno */
        static const uint8_t G[4] = {79, 0, 0, 0};
        const uint8_t *m = M[x - PB_X_MET];
        p[P_E0] = m[0];
        p[P_E1] = m[1];
        p[P_E2] = m[2];
        p[P_E4] = m[3];
        p[P_E5] = m[4];
        p[P_ATK] = m[5];
        p[P_DEC] = m[6];
        p[P_SUS] = m[7];
        p[P_REL] = m[8];
        p[P_EG2_DEC] = m[9];
        p[P_ED_FLT] = 0;                         /* (el filtro lo abre ENV 2) */
        p[P_DTYPE] = DT_CRUSH;
        p[P_DIST] = G[x - PB_X_MET];
        pb_scoop_put(ti, m[10]);
        pb_fenv_set(ti, m[11]);
    } else if (PB_X_IS_MFM(x)) {
        /* MOD LVL | subida | vibrato ondula */
        static const int8_t F[4][4] = {{0, 8, 8, 3},       /* Jazzy: el BRASS de JAZZY */
                                       {0, 8, 0, 0},       /* Seca: sin LFO */
                                       {38, 5, 6, 1},      /* Brillante */
                                       {-32, 6, 7, 4}};    /* Corno */
        const int8_t *f = F[x - PB_X_MFM];
        p[P_E2] = f[0];
        p[P_EG2_DEC] = 52;
        p[P_LRATE] = 60;
        p[P_LWAVE] = 0;
        p[P_LTRIG] = 0;
        p[P_LPHASE] = 0;
        p[P_LFADE] = 32;
        p[P_LD_PIT] = f[2];
        p[P_LD_FLT] = f[3];
        pb_scoop_put(ti, f[1]);
    }
}
/* dest 0: acordes (pista 1, siempre polifónica), 1: melodía (pista 2, como el preset). Con las funciones de Skiff
 * (ui.c set_engine_of, apply_preset_to): el cambio de motor se funde (voice.c) y suelta lo que suena */
static void pb_env_load(uint32_t dest);
/* (Port 34, v4.65) las macros de fábrica de cada instrumento (acordes, melodía, loop): las del preset al elegirlo. Si
 * alguna cambió, la variante está editada ("*"), la barra lleva una marca gris donde estaba, y SEL + ALGORITHM la
 * devuelve (como F n / OWN de JAZZY) */
static int16_t pb_fac[3][4];
static int16_t pb_lvfac[3];                      /* (Port 41) el volumen de fábrica del último preset aplicado (0: ninguno) */
static void pb_fac_take(uint32_t d);
static void pb_fac_restore(uint32_t d);
static int pb_sel_held(void);
static void pb_snd_apply(uint32_t dest)
{
    static const uint8_t KP[8] = {P_DLY, P_REV, P_CHOR, P_ITYPE, P_IA, P_IB, P_IC, P_DIST};
    const pb_pre *P = pb_snd_pre(dest);
    track_t *t = &trk[dest ? PB_MEL_TRK : PB_CHORD_TRK];
    int16_t keep[8], lv0 = t->p[P_LEVEL];
    uint32_t i, filt = t->p[P_ITYPE] == IT_FILTER;
    for (i = 0; i < 8u; i++)
        keep[i] = t->p[KP[i]];
    if (t->eng_req % NENGINES != P->eng)
        set_engine_of(t, P->eng);
    apply_preset_to(t, P->pre);
    if (P->x == PB_X_LEAD)
        pb_lead_set(t);
    if (P->x == PB_X_VPAD)
        pb_vpad_set(t);
    if (P->eng == PB_VOX && !t->p[P_E2])         /* (Port 29) sin TALK, VOWL2 no suena: "Va hacia" muestra la misma */
        t->p[P_E1] = t->p[P_E0];
    if (!dest)
        t->p[P_VOICE] = V_POLY;
    for (i = 0; i < (filt ? 8u : 3u); i++)       /* los envíos siempre; el filtro y su drive, si estaba puesto */
        t->p[KP[i]] = keep[i];
    pb_xsnd_set(t, P->x);                        /* (Port 36) Metales, Metal FM (después: su grano es el DIST) */
    pb_env_load(dest);                           /* la envolvente que esta familia ya tenía */
    {                                            /* (Port 21) el volumen: el de la pista más el del preset; (Port 41) */
        int32_t fac = (dest ? PB_LV_MEL : PB_LV_CHORD) + P->lv;   /* más el de la mezcla, que se conserva */
        fac = fac < 1 ? 1 : fac > 127 ? 127 : fac;
        t->p[P_LEVEL] = (int16_t)(!pb_lvfac[dest] ? fac : !lv0 ? 0 : clamp(fac + lv0 - pb_lvfac[dest], 1, 127));
        pb_lvfac[dest] = (int16_t)fac;
    }
    pb_fac_take(dest);
}
/* (Port 21) al encender: los envíos (chorus, delay, reverb) que trae el preset; después, cambiar de sonido los conserva */
static void pb_snd_sends(uint32_t dest)
{
    static int16_t p[P_COUNT];
    const pb_pre *P = pb_snd_pre(dest);
    track_t *t = &trk[dest ? PB_MEL_TRK : PB_CHORD_TRK];
    preset_fill(p, ENGINES[P->eng], P->pre);
    t->p[P_CHOR] = p[P_CHOR];
    t->p[P_DLY] = p[P_DLY];
    t->p[P_REV] = p[P_REV];
}
/* (Port 22) el bajo (EDIT P4): en su pista (PB_BASS_TRK), monofónico, con su sonido; o con los acordes (como antes:
 * para piano solo, por ejemplo). lv como en PB_FAMS, medido en el simulador: el bajo 2 dB bajo los acordes */
#define PB_BASS_CHORDS 255u
static const pb_fam PB_BFAMS[] = {
    {"With chords", 1, {{PB_BASS_CHORDS, 0, 0}}},
    {"String", 2, {{ENGI_FM6, 12, 17}, {ENGI_PHYS, 10, 29}}},                                    /* PICK BASS, UPRIGHT (aun al máximo, */
                                                                                                    /* ~6 dB bajo los demás) */
    {"Synth", 4, {{PB_ANALOG, 7, -4}, {PB_ANALOG, 2, 13}, {PB_ANALOG, 15, 14}, {PB_LOFI, 6, 11}}},   /* SUB BASS, SQR BASS, NIGHT BASS, TRI BASS */
    {"FM", 3, {{ENGI_FM6, 2, 13}, {PB_PHASE, 7, 15}, {ENGI_FM6, 11, 19}}},                         /* FM BASS, PD BASS, DARK MATTER */
    {"Organ", 1, {{PB_WHEEL, 6, 3}}},                                                             /* PEDAL BASS */
};
#define PB_NBFAM (sizeof PB_BFAMS / sizeof PB_BFAMS[0])
static struct { uint8_t fam, var; } pb_bas = {1, 0};          /* de fábrica: PICK BASS (FM6) */
static const pb_pre *pb_bas_pre(void) { return &PB_BFAMS[pb_bas.fam % PB_NBFAM].v[pb_bas.var % PB_BFAMS[pb_bas.fam % PB_NBFAM].n]; }
/* (Port 41) EDIT P5, la mezcla: el volumen de cada pista respecto del de fábrica (el de su pista, PB_LV_*, más el del preset),
 * en pasos de LEVEL (0,5 dB; pibot_loop.c PB_MX_*). Acordes, melodía y batería: el valor es su P_LEVEL (lo guardan sus tp;
 * EDIT P3 Volumen y la macro Volumen de SAMPLE mueven el mismo); el bajo, pb_mxb; el loop, pl.mx (en su bloque; LOOP K3
 * mueve el mismo). Cambiar de sonido conserva la mezcla. En el orden de la pantalla: la base (K1–K4) y la melodía */
enum { PB_MX_CHORD, PB_MX_BASS, PB_MX_DRUM, PB_MX_LOOP, PB_MX_MEL, PB_NMX };
static const uint8_t PB_MX_TRK[PB_NMX] = {PB_CHORD_TRK, PB_BASS_TRK, PB_DRUM_TRK, PB_LOOP_TRK, PB_MEL_TRK};
static int8_t pb_mxb;
static int32_t pb_mx_fac(uint32_t c)
{
    int32_t lv = c == PB_MX_CHORD ? PB_LV_CHORD + pb_snd_pre(0)->lv
               : c == PB_MX_MEL || c == PB_MX_LOOP ? PB_LV_MEL + pb_snd_pre(1)->lv
               : c == PB_MX_BASS ? PB_LV_BASS + pb_bas_pre()->lv : PB_LV_DRUM;
    return lv < 1 ? 1 : lv > 127 ? 127 : lv;
}
static int16_t pb_mx_lv(uint32_t c, int32_t o) { return (int16_t)(o == PB_MX_OFF ? 0 : clamp(pb_mx_fac(c) + o, 1, 127)); }
static int pb_mx_lock(uint32_t c) { return c == PB_MX_BASS && pb_bas_pre()->eng == PB_BASS_CHORDS; }   /* suena con los acordes */
static int32_t pb_mx_get(uint32_t c)
{
    int32_t v;
    if (c == PB_MX_BASS)
        return pb_mxb;
    if (c == PB_MX_LOOP)
        return pl.mx;
    v = trk[PB_MX_TRK[c]].p[P_LEVEL];
    return v <= 0 ? PB_MX_OFF : v - pb_mx_fac(c);
}
static void pb_mx_put(uint32_t c, int32_t o)
{
    if (c == PB_MX_BASS)
        pb_mxb = (int8_t)o;
    else if (c == PB_MX_LOOP)
        pl.mx = (int8_t)o;                       /* (pl_snd_apply lo pone en su pista, cada cuadro) */
    if (c != PB_MX_LOOP && !pb_mx_lock(c))
        trk[PB_MX_TRK[c]].p[P_LEVEL] = pb_mx_lv(c, o);
}
static void pb_mx_turn(uint32_t c, int32_t d)    /* de a 1 dB; con SEL, de a 0,5. Debajo de −24 dB, apagada */
{
    int32_t o = pb_mx_get(c);
    if (pb_mx_lock(c)) {
        pu.lock_until = fm1_ms + 900u;
        return;
    }
    if (o == PB_MX_OFF)
        o = d > 0 ? PB_MX_MIN : PB_MX_OFF;
    else {
        o += d * (pb_sel_held() ? 1 : 2);
        o = o < PB_MX_MIN ? (d > 0 ? PB_MX_MIN : PB_MX_OFF) : o > PB_MX_MAX ? PB_MX_MAX : o;
        if (pb_mx_fac(c) + o > 127)              /* lo que LEVEL alcanza (+7,5 dB) */
            o = 127 - pb_mx_fac(c);
    }
    pb_mx_put(c, o);
}
static void pb_mx_text(int32_t o, char *b)       /* "0 dB", "−1.5 dB", "+2 dB", "apagado" */
{
    uint32_t a = (uint32_t)(o < 0 ? -o : o);
    char t[8];
    if (o == PB_MX_OFF) {
        strcpy(b, "off");
        return;
    }
    b[0] = 0;
    if (o)
        strcpy(b, o < 0 ? "−" : "+");
    pb_num(a / 2u, t);
    strcat(b, t);
    if (a & 1u)
        strcat(b, ".5");
    strcat(b, " dB");
}
static void pb_bass_apply(void)
{
    const pb_pre *P = pb_bas_pre();
    track_t *t = &trk[PB_BASS_TRK];
    int32_t lv;
    if (P->eng == PB_BASS_CHORDS) {
        pb_bsep = 0;
        panic_req |= (uint8_t)(1u << PB_BASS_TRK);   /* lo que sonaba en la pista del bajo, se suelta */
        return;
    }
    pb_bsep = 1;
    if (t->eng_req % NENGINES != P->eng)
        set_engine_of(t, P->eng);
    {                                            /* (0.68) con los envíos del preset, salvo que ya sean suyos (FX P6) */
        int16_t ch = t->p[P_CHOR], dl = t->p[P_DLY], rv = t->p[P_REV];
        apply_preset_to(t, P->pre);
        if (pb_bsend_own) {
            t->p[P_CHOR] = ch;
            t->p[P_DLY] = dl;
            t->p[P_REV] = rv;
        }
    }
    t->p[P_VOICE] = V_MONO;
    t->p[P_AMODE] = 0;
    lv = pb_mx_lv(PB_MX_BASS, pb_mxb);          /* (Port 41) el de fábrica más el de la mezcla */
    t->p[P_LEVEL] = (int16_t)lv;
}
static void pb_bass_step(int fam, int d)
{
    if (fam) {
        pb_bas.fam = (uint8_t)((((int)pb_bas.fam + d) % (int)PB_NBFAM + (int)PB_NBFAM) % (int)PB_NBFAM);
        pb_bas.var = 0;
    } else {
        int n = PB_BFAMS[pb_bas.fam % PB_NBFAM].n;
        pb_bas.var = (uint8_t)((((int)pb_bas.var + d) % n + n) % n);
    }
    pb_bass_apply();
    pb_env_load(2u);                             /* (0.63) la envolvente que esta familia ya tenía */
}
static const char *pb_bas_name(void)
{
    const pb_pre *P = pb_bas_pre();
    return P->eng == PB_BASS_CHORDS ? "same as chords" : ENGINES[P->eng]->presets[P->pre].name;
}
static void pb_snd_step(uint32_t dest, int fam, int d)
{
    if (fam) {
        pb_snd[dest].fam = (uint8_t)((((int)pb_snd[dest].fam + d) % (int)PB_NFAM + (int)PB_NFAM) % (int)PB_NFAM);
        pb_snd[dest].var = 0;
    } else {
        int n = PB_FAMS[pb_snd[dest].fam].n;
        pb_snd[dest].var = (uint8_t)((((int)pb_snd[dest].var + d) % n + n) % n);
    }
    pb_snd_apply(dest);
}

static void pb_kit_step(int32_t d);
static void pb_snd_turn(uint32_t fam, int32_t d)   /* PRESETS (fam) y ALGORITHM: el instrumento activo */
{
    uint32_t dest = pu.scr == PB_EDIT ? pb_ed() : pu.scr == PB_PAR && pu.pfam == PB_ENV ? (pu.envi == 2u ? 4u : pu.envi & 1u)
                  : pb_ins();                     /* (0.63) en ENV, el que se edita ahí */
    char t[48];
    if (!d)
        return;
    if (!fam && dest < 2u && pb_sel_held()) {    /* (Port 34, v4.65) SEL + ALGORITHM: las macros de fábrica */
        pb.shift_used = 1;
        pb_fac_restore(dest);
        strcpy(t, "factory: ");
        strcat(t, PB_FAMS[pb_ins_fam(dest)].name);
        strcat(t, " · ");
        strncat(t, pb_snd_preset_name(dest), sizeof t - strlen(t) - 1u);
        pb_toast(t);
        return;
    }
    if (pu.scr == PB_LOOP) {                     /* (Port 38) en LOOP: el de la melodía, que es el del loop */
        pl_snd_turn(fam, d > 0 ? 1 : -1);
        return;
    }
    if (dest == 2u)                              /* (0.62) el loop: suena con el de la melodía; aquí, sólo su volumen */
        return;
    if (dest == 3u) {                            /* EDIT P3 (Port 38): PRESETS cambia el kit; ALGORITHM, nada */
        if (fam)
            pb_kit_step(d > 0 ? 1 : -1);
        return;
    }
    if (dest == 4u) {                            /* (Port 22) EDIT P4 (Port 38): el bajo */
        pb_bass_step((int)fam, d > 0 ? 1 : -1);
        strcpy(t, "bass: ");
        strcat(t, PB_BFAMS[pb_bas.fam % PB_NBFAM].name);
        if (pb_bas_pre()->eng != PB_BASS_CHORDS) {
            strcat(t, " · ");
            strncat(t, pb_bas_name(), sizeof t - strlen(t) - 1u);
        }
        pb_toast(t);
        return;
    }
    pb_snd_step(dest, (int)fam, d > 0 ? 1 : -1);
    strcpy(t, dest ? "melody: " : "chords: ");
    strcat(t, PB_FAMS[pb_snd[dest].fam].name);
    strcat(t, " · ");
    strncat(t, pb_snd_preset_name(dest), sizeof t - strlen(t) - 1u);
    pb_toast(t);
}

/* el pie: lo que hace cada perilla (K1–K4) y su valor; la girada se ilumina, la bloqueada lleva candado (legendFor y
 * footer2 del prototipo). Encima, si hay grupos, una barra por grupo (SELECT) con el activo en verde (0.57: a todo el
 * ancho y sin nombres) */
static struct { uint8_t on; int16_t size, send[4]; } pb_frz;   /* send: acordes, melodía, batería, (0.68) bajo */
static const uint8_t PB_SEND_TRK[3] = {PB_CHORD_TRK, PB_MEL_TRK, PB_DRUM_TRK};   /* (Port 38) el loop: los de la melodía */
static const char *const PB_SEND_NAME[3] = {"chords", "melody", "drums"};
static uint32_t pb_env_trk(void);
static int16_t *pb_ps_ref(const pb_ps *P, const param_desc_t **d)
{
    uint32_t t;
    static const param_desc_t MST[4] = {PD("FILT", F_INT, -50, 50, 0), PD("SAT", F_INT, 0, 100, 0),
                                         PD("COMP", F_INT, 0, 100, 0), PD("BRI", F_INT, -50, 50, 0)};
    if (P->who == PB_W_G || P->who == PB_W_GINV) {
        *d = &GP[P->id];
        return &song.g[P->id];
    }
    static const param_desc_t FXT[4] = {PD("DT", F_INT, 0, 3, 1), PD("RT", F_INT, 0, 3, 0), PD("CT", F_INT, 0, 3, 0),
                                         PD("PRE", F_INT, 0, 100, 0)};
    if (P->who == PB_W_MST) {
        *d = &MST[P->id & 3u];
        return &pb_mst[P->id & 3u];
    }
    if (P->who == PB_W_FXT) {
        *d = &FXT[P->id & 3u];
        return &pb_fxs[P->id & 3u];
    }
    if (P->who == PB_W_FILTI) {                  /* (0.62) el instrumento del filtro */
        static int16_t fi;
        static const param_desc_t FI = PD("INS", F_INT, 0, 1, 0);
        *d = &FI;
        fi = (int16_t)(pu.filti & 1u);
        return &fi;
    }
    if (P->who == PB_W_FILT) {
        static const uint8_t FP[4] = {P_IC, P_IA, P_IB, P_DIST};
        *d = &TP[FP[P->id & 3u]];
        return &trk[pb_ins_trk(pu.filti & 1u)].p[FP[P->id & 3u]];
    }
    if (P->who == PB_W_SENDI) {                  /* (Port 34, v4.65) el instrumento de los envíos */
        static int16_t si;
        static const param_desc_t SI = PD("INS", F_INT, 0, 2, 0);
        *d = &SI;
        si = (int16_t)(pu.sendi % 3u);
        return &si;
    }
    t = P->who == PB_W_SEND ? PB_SEND_TRK[pu.sendi % 3u] : P->who == PB_W_INS ? pb_env_trk() : P->who == PB_W_CH ? PB_CHORD_TRK
        : P->who == PB_W_MEL ? PB_MEL_TRK : PB_DRUM_TRK;
    *d = &TP[P->id];
    return &trk[t].p[P->id];
}
static void pb_filt_text(uint32_t ti, uint32_t k, char *b);
static void pb_filt_turn(uint32_t ti, uint32_t k, int32_t d);
static void pb_ps_text(const pb_ps *P, char *b)       /* el valor como lo escribe Skiff: "35%", "1/8", "120ms" */
{
    const param_desc_t *d;
    const char *u;
    static const char *const DM[4] = {"mono", "stereo", "ping-pong", "tape"},
                             *const RT[4] = {"room", "spring", "hall", "shimmer"},
                             *const CM[4] = {"chorus", "flanger", "phaser", "ensemble"};
    int16_t *v = pb_ps_ref(P, &d);
    if (P->who == PB_W_SENDI || P->who == PB_W_FILTI) {
        strcpy(b, PB_SEND_NAME[*v % 3]);
        return;
    }
    if (P->who == PB_W_FILT) {                   /* (0.62) apagado: «abierto», «0%» */
        pb_filt_text(pb_ins_trk(pu.filti & 1u), P->id & 3u, b);
        return;
    }
    if (P->who == PB_W_SEND && P->id == P_REV && pb_frz.on) {   /* congelada: lo que mandaba */
        int16_t keep = *v;
        *v = (int16_t)pb_frz.send[pu.sendi % 3u];
        param_format(d, *v, b, &u);
        *v = keep;
        strcat(b, u);
        return;
    }
    if (P->who == PB_W_FXT) {
        if (P->id == 3u) {
            if (!*v)
                strcpy(b, "no");
            else {
                pb_num((uint32_t)(*v * 180 / 100), b);
                strcat(b, "ms");
            }
        } else
            strcpy(b, (P->id == 0u ? DM : P->id == 1u ? RT : CM)[*v & 3]);
        return;
    }
    if (P->who == PB_W_MST) {                    /* el master: como el prototipo */
        int32_t x = *v;
        if (P->id == 0u) {
            if (!x) {
                strcpy(b, "open");
                return;
            }
            strcpy(b, x < 0 ? "low " : "high ");
            pb_num((uint32_t)(x < 0 ? -x : x), b + strlen(b));
        } else if (P->id == 3u) {
            strcpy(b, x > 0 ? "+" : x < 0 ? "-" : "");
            pb_num((uint32_t)(x < 0 ? -x : x), b + strlen(b));
        } else if (!x)
            strcpy(b, "no");
        else
            pb_num((uint32_t)x, b);
        return;
    }
    param_format(d, P->who == PB_W_GINV ? (int16_t)(d->max + d->min - *v) : *v, b, &u);
    strcat(b, u);
}
static int pb_ps_ins(const pb_ppage *G)               /* la página toca el sonido del instrumento activo */
{
    return G->s[0][0].who == PB_W_INS;
}

/* SEL + FX: congela la reverb (el prototipo: deja de entrarle sonido y la cola se sostiene). Con lo de Skiff: los envíos a
 * la reverb a 0 y SIZE al máximo (HALL: ~9 s); al soltarla, todo vuelve a como estaba. No se guarda congelada */
static const uint8_t PB_FRZ_TRK[4] = {PB_CHORD_TRK, PB_MEL_TRK, PB_DRUM_TRK, PB_BASS_TRK};
static void pb_freeze(uint32_t on)
{
    uint32_t i;
    if (on == pb_frz.on)
        return;
    if (on) {
        pb_frz.size = song.g[G_RSIZE];
        for (i = 0; i < 4u; i++) {
            pb_frz.send[i] = trk[PB_FRZ_TRK[i]].p[P_REV];
            trk[PB_FRZ_TRK[i]].p[P_REV] = 0;
        }
        song.g[G_RSIZE] = GP[G_RSIZE].max;
    } else {
        song.g[G_RSIZE] = pb_frz.size;
        for (i = 0; i < 4u; i++)
            trk[PB_FRZ_TRK[i]].p[P_REV] = pb_frz.send[i];
    }
    pb_frz.on = (uint8_t)on;
}

static void pb_draw_env(void);
static void pb_draw_lfo(void);
static void pb_draw_fx(void);
static void pb_draw_par(void)
{
    const pb_ppage *G = pb_pp();
    if (pu.pfam == PB_ENV) {
        pb_draw_env();
        return;
    }
    if (pu.pfam == PB_LFO) {
        pb_draw_lfo();
        return;
    }
    if (pu.pfam == PB_FX) {
        pb_draw_fx();
        return;
    }
    uint32_t g, k, gi = pb_grp();
    int32_t y = 40;
    char b[24], ctx[40];
    strcpy(ctx, G->name);
    pb_head(PB_PF_HEAD[pu.pfam], ctx, 0, PB_GRAY);
    for (g = 0; g < G->ng; g++) {
        if (G->ng > 1u) {                                 /* el grupo: su nombre, el activo en verde */
            pb_text(8, y, &AF_S, g ? (pu.pfam == PB_FX ? "SENDS" : "MORE") : "SETTINGS", g == gi ? PB_ACC : PB_GRAY, PB_BG, 'l');
            y += 16;
        }
        for (k = 0; k < 4u; k++) {
            const pb_ps *P = &G->s[g][k];
            uint32_t inf = g == gi, hot = inf && pb_hot(k + 1u);
            uint16_t c = hot ? PB_ACC : inf ? PB_INK : PB_GRAY;
            char kk[4] = "K1";
            if (!pb_ps_on(P))
                continue;
            kk[1] = (char)('1' + k);
            pb_ps_text(P, b);
            pb_text(16, y, &AF_S, P->l, c, PB_BG, 'l');
            pb_text(212, y, &AF_S, b, c, PB_BG, 'r');
            pb_text(232, y, &AF_S, inf ? kk : "·", hot ? PB_ACC : PB_GRAY, PB_BG, 'r');
            y += 15;
        }
        y += 4;
    }
}
static void pb_env_legend(uint32_t g, pb_slot *L);
static void pb_lfo_legend(uint32_t g, pb_slot *L);
static void pb_par_legend(uint32_t g, pb_slot *L)
{
    static char v[4][16];
    const pb_ppage *G = pb_pp();
    uint32_t k;
    if (pu.pfam == PB_ENV) {
        pb_env_legend(g, L);
        return;
    }
    if (pu.pfam == PB_LFO) {
        pb_lfo_legend(g, L);
        return;
    }
    L[0].l = "";
    if (g >= G->ng)
        return;
    for (k = 0; k < 4u; k++) {
        const pb_ps *P = &G->s[g][k];
        if (!pb_ps_on(P))
            continue;
        pb_ps_text(P, v[k]);
        L[k] = (pb_slot){P->l, v[k], 0};
    }
}
static void pb_par_turn(uint32_t k, int32_t d, uint32_t g)
{
    const pb_ppage *G = pb_pp();
    const pb_ps *P;
    const param_desc_t *ds;
    int16_t *v;
    if (g >= G->ng || k < 1u || k > 4u)
        return;
    P = &G->s[g][k - 1u];
    if (!pb_ps_on(P))
        return;
    if (P->who == PB_W_SENDI) {                  /* (Port 34) K2 elige el instrumento, en loop */
        pu.sendi = (uint8_t)((pu.sendi + (d > 0 ? 1u : 2u)) % 3u);
        return;
    }
    if (P->who == PB_W_FILTI) {                  /* (0.62) acordes ↔ melodía */
        pu.filti ^= 1u;
        return;
    }
    if (P->who == PB_W_FILT) {
        pb_filt_turn(pb_ins_trk(pu.filti & 1u), P->id & 3u, d);
        return;
    }
    v = pb_ps_ref(P, &ds);
    *v = (int16_t)param_turn(ds, *v, P->who == PB_W_GINV ? -d : d);
    if (P->who == PB_W_MST)
        pb_mst_apply();
    if (P->who == PB_W_FXT)
        pb_fx_apply();
}

/* ------------------------------------------------------------------ ARP --- */
/* el ARP del prototipo (drawArp, drawArpX): P1 patrón (K1 modo, K2 rate o "repite" en bloque y rasgueo, K3 rango,
 * K4 gate), P2 detalle del modo (ARP_SPEC); arriba, un compás del patrón sobre el acorde que suena o una tríada */
static const char *const PB_ARP_MODES[6] = {"block", "strum", "up", "down", "up-dn", "random"};
static uint32_t pb_arow(void) { return pu.arow % PV_NARP; }
#define PB_AE (pb_arps[pb_arow()])                /* (0.50) la manera que se edita */
static const char *const PB_ARP_LONG[6] = {"block", "strum", "up", "down", "up-down", "random"};
static const char *const PB_ARP_RATES[6] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const char *const PB_ARP_DESC[6] = {"all together, as a block", "one string after another, like a guitar",
                                           "from bottom to top", "from top to bottom", "up and down",
                                           "random chord notes"};
typedef struct { const char *l; uint8_t min, max, step, fmt; } pb_ax;
enum { PB_AXF_PCT, PB_AXF_ACC, PB_AXF_NONE, PB_AXF_MS, PB_AXF_DIR, PB_AXF_HUM };
#define PB_AX_ACC {"Accent", 0, 4, 1, PB_AXF_ACC}
/* (0.65) aquí estaba «Bajo» (no, sí, −8va): el bajo es ahora la línea de bajo, «nota» por defecto; la perilla queda libre */
#define PB_AX_BASS {"", 0, 0, 0, PB_AXF_NONE}
#define PB_AX_SWG {"Swing", 0, 100, 10, PB_AXF_PCT}
#define PB_AX_HUM {"Human", 0, 100, 10, PB_AXF_HUM}
static const pb_ax PB_AX[6][4] = {
    {PB_AX_ACC, PB_AX_BASS, PB_AX_SWG, PB_AX_HUM},
    {{"Rate", 5, 150, 5, PB_AXF_MS}, {"Dir.", 0, 2, 1, PB_AXF_DIR}, PB_AX_SWG, PB_AX_HUM},
    {PB_AX_ACC, PB_AX_BASS, PB_AX_SWG, PB_AX_HUM},
    {PB_AX_ACC, PB_AX_BASS, PB_AX_SWG, PB_AX_HUM},
    {PB_AX_ACC, PB_AX_BASS, PB_AX_SWG, PB_AX_HUM},
    {{"Density", 10, 100, 10, PB_AXF_PCT}, PB_AX_BASS, PB_AX_SWG, PB_AX_HUM},
};
static const char *const PB_ARP_HELP[6][3] = {
    {"Accent: which hits are louder", "the bass follows its line (SEQ Bass, ARP P3)", "Swing: delays the even hits"},
    {"Rate: time between strings", "Direction: down, up or alternate", "Swing: delays the even hits"},
    {"Accent: which notes are louder", "the bass follows its line (SEQ Bass, ARP P3)", "Swing: delays the even notes"},
    {"Accent: which notes are louder", "the bass follows its line (SEQ Bass, ARP P3)", "Swing: delays the even notes"},
    {"Accent: which notes are louder", "the bass follows its line (SEQ Bass, ARP P3)", "Swing: delays the even notes"},
    {"Density: how many notes play", "the bass follows its line (SEQ Bass, ARP P3)", "Swing: delays the even notes"},
};
static void pb_ax_text(const pb_arpset *A, uint32_t m, uint32_t k, char *b)
{
    static const char *const PB_ACCN[5] = {"no", "1st", "every 2", "every 3", "every 4"};
    static const char *const PB_DIRN[3] = {"down", "up", "alternate"};
    uint32_t v = A->x[m][k], f = PB_AX[m][k].fmt;
    if (f == PB_AXF_ACC)
        strcpy(b, PB_ACCN[v % 5u]);
    else if (f == PB_AXF_NONE)
        b[0] = 0;
    else if (f == PB_AXF_DIR)
        strcpy(b, PB_DIRN[v % 3u]);
    else if (f == PB_AXF_HUM && !v)
        strcpy(b, "no");
    else {
        pb_num(v, b);
        strcat(b, f == PB_AXF_MS ? "ms" : "%");
    }
}
static void pb_arp_fix(pb_arpset *A)        /* dentro de los rangos (lo leído de la flash) */
{
    uint32_t m, k;
    A->mode = (uint8_t)(A->mode % 6u);
    A->rate = (uint8_t)(A->rate % 6u);
    A->rep = (uint8_t)(A->rep > 6u ? 0u : A->rep);
    A->rhy = (uint8_t)(A->rhy > PB_NRHY ? 0u : A->rhy);   /* (0.51) */
    if (A->rhy)
        A->rep = 0;
    A->range = (uint8_t)clamp(A->range, 1, 4);
    A->gate = (uint8_t)clamp(A->gate, 10, 100);
    for (m = 0; m < 6u; m++)
        for (k = 0; k < 4u; k++)
            A->x[m][k] = (uint8_t)clamp(A->x[m][k], PB_AX[m][k].min, PB_AX[m][k].max);
}

/* un compás del patrón (arpPreview): el acorde que suena, o una tríada; el bajo en violeta, la fuerza en el color */
static void pb_arp_bar(int32_t lo, int32_t span, int32_t y0, int32_t h, uint32_t n, int32_t x, int32_t wd, int32_t vel,
                       uint16_t c)
{
    int32_t y = y0 + h - 6 - ((int32_t)n - lo) * (h - 12) / span;
    cv_rect(x, y - 2, wd < 2 ? 2 : wd, 5, ux_mix(PB_RGB(0x18, 0x18, 0x1a), c, 35 + 65 * vel / 100));
}
static void pb_arp_preview(const pb_arpset *A, int32_t y0, int32_t h, uint32_t lab)
{
    static const uint8_t TRI[4] = {48, 60, 64, 67};
    uint32_t live = pb.playing && pa.n > 1u && pb_aw == pb_arow(), m = A->mode % 6u,
             pulsed = A->mode >= 2u || A->rep > 0u || pb_arp_rhy(A);   /* (0.50) la manera que se edita; suena: si es la que suena */
    const char *R = pb_arp_rhy(A) ? pb_rhy_pat(A) : 0;   /* (0.51) el ritmo: su largo entero (uno o dos compases) */
    const uint8_t *base = live ? pa.cur : TRI;
    uint32_t nb = live ? pa.n : 4u, L = 0, o, j, i, k, steps, div, seed = 7;
    uint8_t pool[4 * PV_MAX_NOTES], ns[4 * PV_MAX_NOTES + 1];
    int32_t bassN = -1, lo = 127, hi = 0, span, x0 = 8, w = 224, beats = pv_meter_bar(pb_meter()) / 4, sw256, gate;
    for (o = 0; o < A->range; o++)
        for (j = 1; j < nb; j++)
            if (base[j] + 12u * o < 128u)
                pool[L++] = (uint8_t)(base[j] + 12u * o);
    if (m != 1u && !(live && pb_al))                      /* (0.65) el bajo «nota»: siempre, salvo con una línea */
        bassN = (int32_t)base[0];
    for (i = 0; i < L; i++) {
        lo = pool[i] < lo ? pool[i] : lo;
        hi = pool[i] > hi ? pool[i] : hi;
    }
    if (bassN >= 0)
        lo = bassN < lo ? bassN : lo;
    if (m == 1u)
        lo = base[0] < lo ? base[0] : lo;
    span = hi - lo > 1 ? hi - lo : 1;
    if (R)
        beats = (int32_t)strlen(R) / 4;
    if (beats < 1)
        beats = 1;
    cv_rect(x0, y0, w, h, PB_RGB(0x18, 0x18, 0x1a));
    for (i = 0; i <= (uint32_t)beats * 4u; i++)
        cv_rect(x0 + (int32_t)i * w / (beats * 4) - (i == (uint32_t)beats * 4u), y0, 1, i % 4u ? 3 : h,
                PB_RGB(0x2c, 0x2c, 0x2a));
    if (bassN >= 0)
        pb_arp_bar(lo, span, y0, h, (uint32_t)bassN, x0 + 1, w - 2, 60, PB_VIOL);
    div = PB_ARP_DIV[(m >= 2u ? A->rate : A->rep ? A->rep - 1u : 0u) % 6u];
    if (R)
        div = 4u;
    steps = pulsed ? (uint32_t)beats * div : 1u;
    if (steps > 48u)
        steps = 48u;
    sw256 = pulsed ? w * 256 / (beats * (int32_t)div) : w * 256;
    gate = pulsed ? A->gate : 100;
    for (i = 0; i < steps; i++) {
        int32_t x = x0 + 1 + (int32_t)i * sw256 / 256 + (pulsed && i % 2u ? (int32_t)A->x[m][2] * sw256 / 76800 : 0);
        int32_t wd = sw256 * gate / 25600 - 2, vel = pa_acc_of(A, i);
        if (R) {                                          /* (0.51) un golpe del ritmo, hasta el siguiente */
            uint32_t dd = 1;
            if (R[i] == '.')
                continue;
            while (i + dd < steps && R[i + dd] == '.')
                dd++;
            x = x0 + 1 + (int32_t)i * sw256 / 256 + (i % 4u == 2u ? (int32_t)A->x[m][2] * sw256 / 38400 : 0);
            wd = (int32_t)dd * sw256 * gate / 25600 - 2;
            vel = R[i] == 'X' ? 100 : 78;
        }
        if (m == 0u)
            for (k = 0; k < L; k++)
                pb_arp_bar(lo, span, y0, h, pool[k], x, wd, vel, PB_ACC);
        else if (m == 1u) {
            uint32_t d = A->x[1][1], down = d == 0u || (d == 2u && i % 2u == 0u), n = L + 1u;
            int32_t gpx = (int32_t)A->x[1][0] * 90 * w / (60000 * beats);
            ns[0] = base[0];
            memcpy(ns + 1, pool, L);
            for (k = 1; k < n; k++)
                for (j = k; j > 0u && ns[j - 1u] > ns[j]; j--) {
                    uint8_t t = ns[j];
                    ns[j] = ns[j - 1u];
                    ns[j - 1u] = t;
                }
            for (k = 0; k < n; k++)
                pb_arp_bar(lo, span, y0, h, down ? ns[k] : ns[n - 1u - k], x + (int32_t)k * gpx, wd - (int32_t)k * gpx,
                           vel, PB_ACC);
        } else if (L) {
            uint32_t q;
            if (m == 2u)
                q = pool[i % L];
            else if (m == 3u)
                q = pool[L - 1u - i % L];
            else if (m == 4u) {
                uint32_t per = L > 1u ? 2u * L - 2u : 1u, r = i % per;
                q = pool[r < L ? r : per - r];
            } else {
                uint32_t keep, r;
                seed = (seed * 1103515245u + 12345u) & 0x7fffffffu;
                keep = (seed >> 15) * 100u < (uint32_t)A->x[5][0] * 65536u;
                seed = (seed * 1103515245u + 12345u) & 0x7fffffffu;
                r = (seed >> 15) * L >> 16;
                if (!keep)
                    continue;
                q = pool[r];
            }
            pb_arp_bar(lo, span, y0, h, q, x, wd, vel, PB_ACC);
        }
    }
    if (lab)
        pb_text(232, y0 + h + 12, &AF_S, live ? "chord playing" : "preview on a triad", PB_GRAY, PB_BG, 'r');
}
/* (0.50) la pantalla ARP es una grilla de las maneras de la canción (0.60: 8, A..H): K1 elige la fila (la manera que
 * se edita, y la que suena al tocar mientras se está aquí), K2..K4 y el grupo 2 la editan. P1 patrón: la grilla, el
 * compás de la manera elegida y quién la usa. P2 detalle: lo de su modo, sobre el compás grande. (0.60) P3 líneas: la
 * otra grilla, las 8 líneas de bajo */
/* la sección P usa la manera w (ln 0) o la línea de bajo ln (1..8); el acorde c, por su cuenta */
static int pb_p_uses(const pv_prog *P, uint32_t w, uint32_t ln) { (void)w; return ln && PB_PL(P) == ln; }   /* (0.66) las maneras: sólo los acordes */
static int pb_c_uses(const pv_chord *c, uint32_t w, uint32_t ln) { return ln ? PB_CL(c) == ln + 1u : PB_CW(c) == w + 1u; }
static void pb_way_uses(uint32_t w, uint32_t ln, char *b)   /* "Verso, Coro · 2 acordes", o "sin usar" */
{
    uint32_t p, c, ns = 0, nc = 0;
    b[0] = 0;
    for (p = 0; p < pb.song.nprog; p++) {
        const pv_prog *P = &pb.song.prog[p];
        if (pb_p_uses(P, w, ln)) {
            if (ns < 2u) {
                if (ns)
                    strcat(b, ", ");
                strcat(b, P->name);
            }
            ns++;
        }
        for (c = 0; c < P->n; c++)
            nc += (uint32_t)pb_c_uses(&P->ch[c], w, ln);
    }
    if (ns > 2u) {
        strcat(b, " +");
        pb_num(ns - 2u, b + strlen(b));
    }
    if (nc) {
        if (ns)
            strcat(b, " · ");
        pb_num(nc, b + strlen(b));
        strcat(b, nc > 1u ? " chords" : " chord");
    }
    if (!ns && !nc)
        strcpy(b, "unused");
}
/* (0.56) los tipos de sección (PB_ROLEC) que usan la manera w: la sección entera o alguno de sus acordes. 0: nadie */
static uint32_t pb_way_roles(uint32_t w, uint32_t ln)   /* (0.60) o la línea de bajo ln (1..8) */
{
    uint32_t p, c, m = 0;
    for (p = 0; p < pb.song.nprog; p++) {
        const pv_prog *P = &pb.song.prog[p];
        uint32_t u = (uint32_t)pb_p_uses(P, w, ln);
        for (c = 0; c < P->n && !u; c++)
            u = (uint32_t)pb_c_uses(&P->ch[c], w, ln);
        if (u)
            m |= 1u << (P->role % PV_NROLES);
    }
    return m;
}
/* (0.56) qué columnas de la fila cambiaron respecto de la de fábrica (PB_ARP0): 1 el modo (o su detalle), 2 Repite o
 * Paso, 4 el rango, 8 el largo. Lo de fábrica se ve en gris */
static uint32_t pb_way_diff(const pb_arpset *W)
{
    uint32_t m = W->mode % 6u;
    return (m != PB_ARP0.mode || memcmp(W->x[m], PB_ARP0.x[m], 4) ? 1u : 0u)
         | ((m >= 2u ? W->rate != PB_ARP0.rate : W->rep || W->rhy) ? 2u : 0u)
         | (W->range != PB_ARP0.range ? 4u : 0u) | (W->gate != PB_ARP0.gate ? 8u : 0u);
}
static void pb_way_step(const pb_arpset *A, char *b)   /* la columna Repite/Paso */
{
    if (pb_arp_rhy(A))                                /* (0.51) el ritmo, con su nombre en el compás de ahora */
        strcpy(b, PB_RHY_NAME[(A->rhy - 1u) % PB_NRHY][pb_meter() % PV_NMETER]);
    else if (A->mode >= 2u)
        strcpy(b, PB_ARP_RATES[A->rate % 6u]);
    else if (A->rep)
        strcpy(b, PB_ARP_RATES[(A->rep - 1u) % 6u]);
    else
        strcpy(b, "once");
}
/* (0.60) ARP P3 líneas: las 8 líneas de bajo, una por fila, con quién la usa (la franja, como las maneras) y su compás
 * dibujado (cada nota a su altura, sobre do mayor). K1 elige la línea; REC graba en ella, sobre lo que suena */
static void pb_line_cells(const uint8_t *st, uint32_t len, uint32_t n, int32_t x0, int32_t w, int32_t ytop, int32_t h,
                          uint16_t c)                 /* (0.72) n: las semicorcheas de la vuelta */
{
    static const pb_fkey CM = {0, {0, 2, 4, 5, 7, 9, 11}};
    uint32_t k, lo = 127, hi = 0, b16 = (uint32_t)pv_meter_bar(pb_meter()), cl = pb_meter() == PV_M68 ? 6u : 4u;
    for (k = 0; k < len; k++)
        if (st[k] >= 2u) {
            uint32_t v = pb_bf_note(&CM, st[k]);
            lo = v < lo ? v : lo;
            hi = v > hi ? v : hi;
        }
    for (k = cl; k < n; k += cl)                         /* los tiempos; el compás, más alto */
        cv_rect(x0 + (int32_t)k * w / (int32_t)n, ytop + h - (k % b16 ? 2 : 5), 1, k % b16 ? 1 : 4, PB_LINE);
    for (k = 0; k < len && k < n; k++) {
        uint32_t dd = 1;
        int32_t y;
        if (st[k] < 2u)
            continue;
        while (k + dd < len && k + dd < n && st[k + dd] == PB_BF_HOLD)
            dd++;
        y = ytop + h - 4 - (hi > lo ? (int32_t)(pb_bf_note(&CM, st[k]) - lo) * (h - 5) / (int32_t)(hi - lo) : (h - 5) / 2);
        cv_rect(x0 + (int32_t)k * w / (int32_t)n + 1, y, (int32_t)dd * w / (int32_t)n - 2, 3, c);
    }
}
static uint32_t pb_line_free(void)                /* (0.76) la primera línea de bajo vacía, o PB_NFIG */
{
    uint32_t j = 0;
    while (j < PB_NFIG && pb_figs[j].len)
        j++;
    return j;
}
static void pb_draw_lines(void)
{
    char b[48];
    uint32_t i, r = pu.brow % PB_NFIG;
    pb_head("ARP", "lines", pb_hearing ? "hearing" : 0, PB_ACC);
    for (i = 0; i < PB_NFIG; i++) {
        int32_t y = 38 + (int32_t)i * 16;
        uint32_t on = i == r, rec = pb_bt.on && pb_bt.fig == i, sn = (pb.playing || pa.n) && pb_al == i + 1u,
                 roles = pb_way_roles(0, i + 1u), nr = 0, q, k;
        uint16_t bg = on ? PB_SELBG : PB_BG, c = on ? PB_RGB(0xff, 0xff, 0xff) : PB_INK;
        if (on)
            cv_rect(4, y - 12, 230, 16, bg);
        for (q = roles; q; q &= q - 1u)
            nr++;
        for (q = 0, k = 0; q < PV_NROLES; q++)       /* quién la usa: una franja por tipo de sección, en su color */
            if (roles >> q & 1u) {
                int32_t y0 = y - 11 + (int32_t)(13u * k / nr), y1 = y - 11 + (int32_t)(13u * (k + 1u) / nr);
                cv_rect(4, y0, 4, y1 - y0 - (k + 1u < nr), PB_ROLEC[q]);
                k++;
            }
        b[0] = (char)('1' + i);
        b[1] = 0;
        pb_text(11, y, &AF_M, b, rec ? PB_RED : roles ? c : PB_GRAY, bg, 'l');
        if (sn)                                       /* la que suena */
            pb_tri(26, y - 9, 7, PB_ACC);
        if (rec)                                      /* la toma: lo que va quedando */
            pb_line_cells(pb_bt.st, pb_bt.len, pb_bt.len, 36, 192, y - 12, 15, PB_RED);
        else if (pb_figs[i].len)
            pb_line_cells(pb_figs[i].st, pb_figs[i].len, pb_fig_per(&pb_figs[i]), 36, 192, y - 12, 15, on ? 0xFFFFu : PB_VIOL);
        else
            pb_text(36, y, &AF_S, "empty", PB_GRAY, bg, 'l');
    }
    if (pu.lcopy) {                               /* (0.76) ¿copiarla?: adónde */
        uint32_t j = pb_line_free();
        if (j < PB_NFIG) {
            strcpy(b, "OCT+ copies it to line ");
            pb_num(j + 1u, b + strlen(b));
        } else
            strcpy(b, "no free line");
        pb_clip(8, 174, &AF_S, b, j < PB_NFIG ? PB_ACC : PB_ORNG, PB_BG, 224);
        pb_text(8, 192, &AF_S, "then edit it on P4", PB_GRAY, PB_BG, 'l');
        return;
    }
    if (pu.lkill) {                               /* (0.61) ¿borrarla?: quién la usa (seguirán con el bajo sostenido) */
        strcpy(b, "OCT+ deletes line ");
        pb_num(r + 1u, b + strlen(b));
        pb_clip(8, 174, &AF_S, b, PB_PINK, PB_BG, 224);
        strcpy(b, "used by: ");
        pb_way_uses(0, r + 1u, b + strlen(b));
        pb_clip(8, 192, &AF_S, pb_way_roles(0, r + 1u) ? b : "nobody uses it", PB_GRAY, PB_BG, 224);
        return;
    }
    pb_text(8, 174, &AF_S, pb_bt.on ? "REC: ends the take" : pu.lhear ? "loops · a white key changes the chord"
            : "REC: records here, over what plays", pb_bt.on ? PB_RED : pu.lhear ? PB_ACC : PB_GRAY, PB_BG, 'l');
    pb_way_uses(0, r + 1u, b);
    pb_clip(8, 192, &AF_S, b, PB_GRAY, PB_BG, 224);
}
/* (0.67) ARP P4: la línea elegida en P3. (0.72) Como el rollo de la melodía: cada nota una barra a su altura (por grado,
 * sobre C: la línea se toca desde la fundamental de cada acorde), en semicorcheas, 1 o 2 compases. K1 elige la nota; K2
 * su altura (con SEL, la alteración), K3 dónde empieza, K4 cuánto dura. SELECT: K2 la fuerza, K3 borrarla, K4 una nueva
 * (OCT+ hace lo que se eligió). La blanca la toca, como en P3 */
#define PB_LD_LO (-7)                             /* los grados que se editan: C1 .. D4 sobre C */
#define PB_LD_HI 14
static uint32_t pb_ld_len(const pb_bfig *F, uint32_t j)     /* cuántas semicorcheas dura la que empieza en j (0: silencio) */
{
    uint32_t L = 1;
    if (j >= F->len || F->st[j] < 2u)
        return 0;
    while (j + L < F->len && F->st[j + L] == PB_BF_HOLD)
        L++;
    return L;
}
static uint32_t pb_ld_count(const pb_bfig *F)    /* cuántas notas tiene */
{
    uint32_t k, n = 0;
    for (k = 0; k < F->len; k++)
        n += F->st[k] >= 2u;
    return n;
}
static uint32_t pb_ld_at(const pb_bfig *F, uint32_t i)   /* dónde empieza la nota i (len si no hay) */
{
    uint32_t k;
    for (k = 0; k < F->len; k++)
        if (F->st[k] >= 2u && !i--)
            return k;
    return F->len;
}
static uint32_t pb_ld_sel(const pb_bfig *F)      /* la nota elegida, dentro de las que hay */
{
    uint32_t n = pb_ld_count(F);
    return n && pu.bstep >= n ? n - 1u : pu.bstep;
}
static void pb_ld_fill(pb_bfig *F)                /* al editar: la línea llega a su vuelta, con silencios */
{
    uint32_t per = pb_fig_per(F), k;
    for (k = F->len; k < per; k++) {
        F->st[k] = PB_BF_REST;
        F->vel[k] = PB_BF_VEL;
    }
    if (F->len < per)
        F->len = (uint8_t)per;
}
static void pb_ld_put(pb_bfig *F, uint32_t j, uint32_t c, uint32_t v, uint32_t L)
{
    uint32_t k;
    for (k = 0; k < L && j + k < F->len; k++)
        F->st[j + k] = (uint8_t)(k ? PB_BF_HOLD : c);
    F->vel[j] = (uint8_t)v;
}
static void pb_ld_clear(pb_bfig *F, uint32_t j, uint32_t L)
{
    uint32_t k;
    for (k = 0; k < L && j + k < F->len; k++)
        F->st[j + k] = PB_BF_REST;
}
static void pb_ld_dec(uint32_t c, int32_t *d, int32_t *a)
{
    *d = (int32_t)((c - 2u) / 3u) - 24;
    *a = (int32_t)((c - 2u) % 3u) - 1;
}
static void pb_ld_name(uint32_t c, char *b)       /* el nombre sobre C: «E2», «Bb1» */
{
    int32_t d, a, o;
    pb_ld_dec(c, &d, &a);
    o = (d + 70) / 7 - 10;
    b[0] = "CDEFGAB"[(d + 70) % 7];
    b[1] = 0;
    if (a)
        strcat(b, a < 0 ? "b" : "#");
    pb_num((uint32_t)(2 + o), b + strlen(b));
}
static void pb_ld_frac(uint32_t L, char *b)       /* el largo en semicorcheas, como fracción de redonda: 1/16, 3/8, 1, 3/2 */
{
    uint32_t n = L, d = 16u;
    if (!L) {
        strcpy(b, "—");
        return;
    }
    while (!(n & 1u) && !(d & 1u) && d > 1u) {
        n >>= 1;
        d >>= 1;
    }
    pb_num(n, b);
    if (d > 1u) {
        strcat(b, "/");
        pb_num(d, b + strlen(b));
    }
}
static void pb_ld_pos(uint32_t j, char *b)        /* dónde: compás.tiempo.semicorchea, como el rollo («1.3.2») */
{
    uint32_t b16 = (uint32_t)pv_meter_bar(pb_meter()), cl = pb_meter() == PV_M68 ? 6u : 4u;
    b16 = b16 ? b16 : 16u;
    pb_num(j / b16 + 1u, b);
    strcat(b, ".");
    pb_num(j % b16 / cl + 1u, b + strlen(b));
    strcat(b, ".");
    pb_num(j % b16 % cl + 1u, b + strlen(b));
}
static void pb_draw_line_edit(void)
{
    static const pb_fkey CM = {0, {0, 2, 4, 5, 7, 9, 11}};
    const pb_bfig *F = &pb_figs[pu.brow % PB_NFIG];
    uint32_t per = pb_fig_per(F), nn = pb_ld_count(F), si = pb_ld_sel(F), sj = nn ? pb_ld_at(F, si) : 0u, k, r = pu.brow % PB_NFIG,
             b16 = (uint32_t)pv_meter_bar(pb_meter()), cl = pb_meter() == PV_M68 ? 6u : 4u, ni = 0;
    int32_t x0 = 8, w = 224, y0 = 36, h = 120, play = -1;
    char b[64], t[16];
    (void)CM;
#define PB_LX(k) (x0 + (int32_t)((k) * (uint32_t)w / per))
    strcpy(b, "line ");
    pb_num(r + 1u, b + strlen(b));
    pb_head("ARP", b, pb_hearing ? "hearing" : 0, PB_ACC);
    if (pb_al == r + 1u && pa.fnote && (pb.playing || pa.n))   /* la semicorchea que suena */
        play = (int32_t)((pa.fi + per - 1u) % per);
    cv_rect(x0, y0, w, h, PB_RGB(0x18, 0x18, 0x1a));
    for (k = 0; k <= 2u; k++) {                           /* C1, C2 (la fundamental), C3 */
        int32_t dd = (int32_t)k * 7 - 7, y = y0 + h - 6 - (dd - PB_LD_LO) * (h - 10) / (PB_LD_HI - PB_LD_LO);
        cv_rect(x0, y, w, 1, k == 1u ? PB_RGB(0x44, 0x44, 0x48) : PB_RGB(0x2c, 0x2c, 0x2a));
        t[0] = 'C';
        t[1] = (char)('1' + k);
        t[2] = 0;
        pb_text(x0 + w - 2, y - 2, &AF_S, t, PB_GRAY, PB_RGB(0x18, 0x18, 0x1a), 'r');
    }
    for (k = cl; k < per; k += cl)                        /* los tiempos; el compás, entero */
        cv_rect(PB_LX(k), y0, 1, k % (b16 ? b16 : 16u) ? 4 : h, PB_RGB(0x2c, 0x2c, 0x2a));
    for (k = 0; k < F->len && k < per; k++) {
        uint32_t c = F->st[k], dd = pb_ld_len(F, k), sel;
        int32_t d, a, y, x1;
        if (c < 2u)
            continue;
        sel = ni++ == si;
        pb_ld_dec(c, &d, &a);
        d = d < PB_LD_LO ? PB_LD_LO : d > PB_LD_HI ? PB_LD_HI : d;
        y = y0 + h - 6 - (d - PB_LD_LO) * (h - 10) / (PB_LD_HI - PB_LD_LO) + (a < 0 ? 2 : a > 0 ? -2 : 0);
        x1 = PB_LX(k + dd > per ? per : k + dd);
        cv_rect(PB_LX(k) + 1, y - 2, x1 - PB_LX(k) - 2 > 1 ? x1 - PB_LX(k) - 2 : 1, 5,
                sel ? (pu.lkill ? PB_PINK : 0xFFFFu) : PB_VIOL);
    }
    if (play >= 0)
        pb_tri(PB_LX((uint32_t)play), y0 + 2, 7, PB_ACC);
    for (k = 0; k < per; k += b16 ? b16 : 16u) {         /* los compases */
        pb_num(k / (b16 ? b16 : 16u) + 1u, t);
        pb_text(PB_LX(k) + 2, y0 + h + 12, &AF_S, t, PB_GRAY, PB_BG, 'l');
    }
    if (pu.lkill && nn) {
        strcpy(b, "OCT+ deletes note ");
        pb_num(si + 1u, b + strlen(b));
        pb_clip(8, 182, &AF_S, b, PB_PINK, PB_BG, 224);
    } else if (pu.lnew)
        pb_clip(8, 182, &AF_S, "OCT+ adds a note after the chosen one", PB_ACC, PB_BG, 224);
    else if (nn) {                                        /* «nota 2/5: Eb2 · 1.2.3 · 1/8 · fuerza 100» */
        strcpy(b, "note ");
        pb_num(si + 1u, b + strlen(b));
        strcat(b, "/");
        pb_num(nn, b + strlen(b));
        strcat(b, ": ");
        pb_ld_name(F->st[sj], t);
        strcat(b, t);
        strcat(b, " · ");
        pb_ld_pos(sj, t);
        strcat(b, t);
        strcat(b, " · ");
        pb_ld_frac(pb_ld_len(F, sj), t);
        strcat(b, t);
        strcat(b, " · velocity ");
        pb_num(F->vel[sj] ? F->vel[sj] : PB_BF_VEL, b + strlen(b));
        pb_clip(8, 182, &AF_S, b, PB_INK, PB_BG, 224);
    } else
        pb_clip(8, 182, &AF_S, "no notes · SELECT, K4 «New» and OCT+", PB_GRAY, PB_BG, 224);
    pb_hint(pb_grp() ? "K2 velocity · K3 delete · K4 new · OCT+ does it" : "SEL + K2: accidental · SELECT: more",
            PB_GRAY);
#undef PB_LX
}
#define PB_AROWS 7u                               /* filas a la vista */
static void pb_draw_arp(void)
{
    const pb_arpset *A = &PB_AE;
    char ctx[40], b[48];
    uint32_t m = A->mode % 6u, k, hk = 4u, r = pb_arow(), top, i;
    if (pu.apage == 2u) {
        pb_draw_lines();
        return;
    }
    if (pu.apage == 3u) {
        pb_draw_line_edit();
        return;
    }
    strcpy(ctx, pu.apage ? "detail" : "pattern");      /* (v4.65) la página, en minúscula; el modo está abajo */
    pb_head("ARP", ctx, 0, PB_GRAY);
    if (pu.apage) {
        b[0] = (char)('A' + r);                       /* la manera, grande, a la izquierda del compás */
        b[1] = 0;
        pb_text(8, 42, &AF_M, b, PB_ACC, PB_BG, 'l');
        pb_text(232, 42, &AF_S, PB_ARP_LONG[m], PB_GRAY, PB_BG, 'r');
        pb_arp_preview(A, 50, 104, 1u);
        for (k = 0; k < 4u && hk == 4u; k++)
            if (pb_hot(k + 1u))
                hk = k;
        pb_text(8, 182, &AF_S, hk == 4u ? "turn a knob to see what it does" : hk == 0u ? "K1: the way you edit"
                : PB_ARP_HELP[m][hk - 1u], hk == 4u ? PB_GRAY : PB_INK, PB_BG, 'l');
        return;
    }
    top = r >= 3u ? r - 3u : 0u;
    if (top + PB_AROWS > PV_NARP)
        top = PV_NARP - PB_AROWS;
    for (i = top; i < top + PB_AROWS; i++) {
        const pb_arpset *W = &pb_arps[i];
        int32_t y = 38 + (int32_t)(i - top) * 16;
        uint32_t on = i == r, sn = pb.playing && pa.n && pb_aw == i, roles = pb_way_roles(i, 0),
                 df = pb_way_diff(W), nr = 0, q, k;
        uint16_t bg = on ? PB_SELBG : PB_BG, c = on ? PB_RGB(0xff, 0xff, 0xff) : PB_INK;
#define PB_WC(bit) (df & (bit) ? c : PB_GRAY)    /* (0.56) lo cambiado en blanco, lo de fábrica en gris */
        if (on)
            cv_rect(4, y - 12, 230, 16, bg);
        for (q = roles; q; q &= q - 1u)
            nr++;
        for (q = 0, k = 0; q < PV_NROLES; q++)       /* (0.56) quién la usa: una franja por tipo de sección, en su color */
            if (roles >> q & 1u) {
                int32_t y0 = y - 11 + (int32_t)(13u * k / nr), y1 = y - 11 + (int32_t)(13u * (k + 1u) / nr);
                cv_rect(4, y0, 4, y1 - y0 - (k + 1u < nr), PB_ROLEC[q]);
                k++;
            }
        b[0] = (char)('A' + i);
        b[1] = 0;
        pb_text(11, y, &AF_M, b, roles ? c : PB_GRAY, bg, 'l');   /* (0.56) la que nadie usa, en gris */
        if (sn)                                       /* la que suena */
            pb_tri(26, y - 9, 7, PB_ACC);
        pb_text(36, y, &AF_S, PB_ARP_MODES[W->mode % 6u], PB_WC(1u), bg, 'l');
        pb_way_step(W, b);
        pb_text(100, y, &AF_S, b, PB_WC(2u), bg, 'l');
        pb_num(W->range, b);
        strcat(b, " oct");
        pb_text(176, y, &AF_S, b, PB_WC(4u), bg, 'r');
        if (W->mode >= 2u || W->rep || pb_arp_rhy(W)) {
            pb_num(W->gate, b);
            strcat(b, "%");
        } else
            strcpy(b, "—");
        pb_text(226, y, &AF_S, b, PB_WC(8u), bg, 'r');
#undef PB_WC
    }
    if (PV_NARP > PB_AROWS) {                         /* barra de desplazamiento */
        int32_t y0 = 26, h = (int32_t)PB_AROWS * 16, th = h * (int32_t)PB_AROWS / PV_NARP;
        cv_rect(236, y0, 3, h, PB_LINE);
        cv_rect(236, y0 + (h - th) * (int32_t)top / (int32_t)(PV_NARP - PB_AROWS), 3, th, PB_GRAY);
    }
    pb_arp_preview(A, 146, 30, 0u);
    pb_way_uses(r, 0, b);
    pb_clip(8, 192, &AF_S, b, PB_GRAY, PB_BG, 224);
}
static void pb_arp_legend(uint32_t g, pb_slot *L)
{
    static char v[4][16], lt[2];
    const pb_arpset *A = &PB_AE;
    uint32_t m = A->mode % 6u, k;
    lt[0] = (char)('A' + pb_arow());
    lt[1] = 0;
    if (pu.apage == 3u) {                         /* (0.67) la línea; (0.72) como el rollo: K1 nota, K2 altura, K3
                                                   * posición, K4 duración; SELECT: fuerza, borrar, nueva */
        const pb_bfig *F = &pb_figs[pu.brow % PB_NFIG];
        uint32_t nn = pb_ld_count(F), si = pb_ld_sel(F), sj = nn ? pb_ld_at(F, si) : 0u;
        if (nn) {
            pb_num(si + 1u, v[0]);
            strcat(v[0], "/");
            pb_num(nn, v[0] + strlen(v[0]));
        } else
            strcpy(v[0], "—");
        L[0] = (pb_slot){"Note", v[0], 0};
        if (g == 1u) {
            pb_num(nn ? (F->vel[sj] ? F->vel[sj] : PB_BF_VEL) : 0u, v[1]);
            L[1] = (pb_slot){"Velocity", nn ? v[1] : "—", (uint8_t)!nn};
            L[2] = (pb_slot){"Delete", pu.lkill ? "yes" : "no", (uint8_t)!nn};
            L[3] = (pb_slot){"New", pu.lnew ? "yes" : "no", 0};
            return;
        }
        if (nn) {
            pb_ld_name(F->st[sj], v[1]);
            pb_ld_pos(sj, v[2]);
            pb_ld_frac(pb_ld_len(F, sj), v[3]);
        } else
            strcpy(v[1], "—"), strcpy(v[2], "—"), strcpy(v[3], "—");
        L[1] = (pb_slot){"Pitch", v[1], (uint8_t)!nn};
        L[2] = (pb_slot){"Pos.", v[2], (uint8_t)!nn};
        L[3] = (pb_slot){"Dur.", v[3], (uint8_t)!nn};
        return;
    }
    if (pu.apage == 2u) {                         /* (0.60) líneas: K1 la línea; (0.61) K2 borrarla (OCT+) */
        lt[0] = (char)('1' + pu.brow % PB_NFIG);
        L[0] = (pb_slot){"Line", lt, 0};
        if (g == 1u) {                            /* (0.76) copiarla a la primera libre */
            L[1] = (pb_slot){"Copy", pu.lcopy ? "yes" : "no", (uint8_t)(pb_figs[pu.brow % PB_NFIG].len ? 0 : 1)};
            return;
        }
        L[1] = (pb_slot){"Delete", pu.lkill ? "yes" : "no", (uint8_t)(pb_figs[pu.brow % PB_NFIG].len ? 0 : 1)};
        L[2] = (pb_slot){"Hear", pu.lhear ? "yes" : "no", (uint8_t)(pb_figs[pu.brow % PB_NFIG].len ? 0 : 1)};   /* (0.72) */
        L[3] = (pb_slot){"Bars", pb_figs[pu.brow % PB_NFIG].bars == 2u ? "2" : "1", 0};
        return;
    }
    L[0] = (pb_slot){"Way", lt, 0};
    if (pu.apage) {                               /* detalle: grupo 1 las tres primeras, grupo 2 humano */
        if (g == 1u) {
            pb_ax_text(A, m, 3u, v[1]);
            L[1] = (pb_slot){PB_AX[m][3].l, v[1], 0};
            return;
        }
        for (k = 0; k < 3u; k++) {
            pb_ax_text(A, m, k, v[k + 1u]);
            L[k + 1u] = (pb_slot){PB_AX[m][k].l, v[k + 1u], 0};
        }
        return;
    }
    if (g == 1u) {                                /* patrón, grupo 2: el largo */
        if (A->mode >= 2u || A->rep || pb_arp_rhy(A)) {
            pb_num(A->gate, v[1]);
            strcat(v[1], "%");
        } else
            strcpy(v[1], "—");
        L[1] = (pb_slot){"Gate", v[1], 0};
        return;
    }
    L[1] = (pb_slot){"Mode", PB_ARP_MODES[m], 0};
    pb_way_step(A, v[2]);
    L[2] = (pb_slot){A->mode >= 2u ? "Rate" : "Repeat", v[2], 0};
    pb_num(A->range, v[3]);
    strcat(v[3], " oct");
    L[3] = (pb_slot){"Range", v[3], 0};
}
/* (0.67) ARP P4; (0.72) el rollo (pb_draw_line_edit). Cada cambio, un paso del deshacer (la misma perilla en la misma
 * nota, seguida: uno) */
static void pb_undo_line_k(uint32_t f, const pb_bfig *was, uint16_t tag);
static void pb_ld_turn(uint32_t k, int32_t d, uint32_t g)
{
    pb_bfig *F = &pb_figs[pu.brow % PB_NFIG];
    uint32_t per = pb_fig_per(F), nn = pb_ld_count(F), si = pb_ld_sel(F), j, L, nx, pv;
    int32_t dg = 0, a = 0;
    if (k == 1u) {
        pu.bstep = (uint8_t)(nn ? clamp((int32_t)si + d, 0, (int32_t)nn - 1) : 0);
        pu.lkill = pu.lnew = 0;
        return;
    }
    if (pb_bt.on || k > 4u)
        return;
    if (g == 1u && k >= 3u) {                     /* ¿borrar? ¿nueva?: OCT+ */
        pu.lkill = (uint8_t)(k == 3u && d > 0 && nn);
        pu.lnew = (uint8_t)(k == 4u && d > 0);
        return;
    }
    if (!nn)
        return;
    j = pb_ld_at(F, si);
    L = pb_ld_len(F, j);
    pb_undo_line_k(pu.brow % PB_NFIG, F, (uint16_t)(0x4300u | g << 7 | k << 4 | (si & 15u)));
    pb_ld_fill(F);
    if (g == 1u) {                                /* K2: la fuerza, de a un nivel (15: se guarda en 4 bits) */
        int32_t q = (int32_t)pb_vel_q(F->vel[j] ? F->vel[j] : PB_BF_VEL) + d;
        F->vel[j] = (uint8_t)pb_vel_of((uint32_t)clamp(q, 1, 15));
        return;
    }
    nx = si + 1u < nn ? pb_ld_at(F, si + 1u) : per;       /* hasta la nota que sigue (o el final) */
    pv = si ? pb_ld_at(F, si - 1u) : 0u;                  /* desde donde termina la anterior */
    pv = si ? pv + pb_ld_len(F, pv) : 0u;
    if (k == 2u) {                                /* la altura: un grado; con SEL, la alteración */
        pb_ld_dec(F->st[j], &dg, &a);
        if (pb_sel_held())
            a = clamp(a + d, -1, 1);
        else {
            dg = clamp(dg + d, PB_LD_LO, PB_LD_HI);
            a = 0;
        }
        F->st[j] = (uint8_t)pb_bf_code(dg, a);
    } else if (k == 3u) {                         /* dónde empieza: entre la anterior y la que sigue */
        int32_t nj = clamp((int32_t)j + d, (int32_t)pv, (int32_t)nx - (int32_t)L);
        uint32_t c = F->st[j], v = F->vel[j];
        if (nj < 0 || (uint32_t)nj == j)
            return;
        pb_ld_clear(F, j, L);
        pb_ld_put(F, (uint32_t)nj, c, v, L);
    } else {                                      /* cuánto dura: hasta la que sigue */
        uint32_t nl = (uint32_t)clamp((int32_t)L + d, 1, (int32_t)(nx - j));
        uint32_t c = F->st[j], v = F->vel[j];
        pb_ld_clear(F, j, L);
        pb_ld_put(F, j, c, v, nl);
    }
}
/* (0.72) OCT+ en ARP P4: borra la nota elegida, o agrega una después de ella (la misma altura, una corchea, en el primer
 * lugar libre) */
static void pb_undo_line(uint32_t f, const pb_bfig *was);
static void pb_ld_oct(void)
{
    pb_bfig *F = &pb_figs[pu.brow % PB_NFIG];
    uint32_t per = pb_fig_per(F), nn = pb_ld_count(F), si = pb_ld_sel(F), j = nn ? pb_ld_at(F, si) : 0u, s0, k, s, L, r;
    if (pb_bt.on)
        return;
    if (pu.lkill && nn) {
        pb_undo_line(pu.brow % PB_NFIG, F);
        pb_ld_clear(F, j, pb_ld_len(F, j));
        if (nn == 1u)
            F->len = 0;                           /* sin notas: vacía (suena el bajo de siempre) */
        pu.bstep = (uint8_t)(si ? si - 1u : 0u);
        pb_toast("note deleted");
    } else if (pu.lnew) {
        s0 = nn ? j + pb_ld_len(F, j) : 0u;
        for (k = 0, s = per; k < per && s == per; k++) {   /* el primer lugar libre desde ahí (da la vuelta) */
            uint32_t q = (s0 + k) % per;
            if (q >= F->len || F->st[q] == PB_BF_REST)
                s = q;
        }
        if (s == per) {
            pb_toast("no room: shorten a note");
            pu.lkill = pu.lnew = 0;
            return;
        }
        pb_undo_line(pu.brow % PB_NFIG, F);
        pb_ld_fill(F);
        for (L = 0; L < 2u && s + L < per && F->st[s + L] == PB_BF_REST; L++)
            ;
        pb_ld_put(F, s, nn ? F->st[j] : pb_bf_code(0, 0), nn && F->vel[j] ? F->vel[j] : PB_BF_VEL, L);
        for (k = 0, r = 0; k < s; k++)            /* queda elegida */
            r += F->st[k] >= 2u;
        pu.bstep = (uint8_t)r;
        pb_toast("new note");
    }
    pu.lkill = pu.lnew = 0;
}
/* (0.72) ARP P3 K4: 1 o 2 compases. Al pasar a 2, el segundo repite el primero (para variarlo en P4); al volver a 1, el
 * segundo se va (SEL + REC lo trae) */
static void pb_line_bars(int32_t d)
{
    pb_bfig *F = &pb_figs[pu.brow % PB_NFIG];
    uint32_t b = (uint32_t)clamp((F->bars == 2u ? 2 : 1) + d, 1, 2), per0 = pb_fig_per(F), k;
    if (pb_bt.on || b == (F->bars == 2u ? 2u : 1u))
        return;
    pb_undo_line(pu.brow % PB_NFIG, F);
    F->bars = (uint8_t)b;
    if (b == 2u && F->len == per0) {
        uint32_t per = pb_fig_per(F);
        for (k = per0; k < per; k++) {
            F->st[k] = F->st[k - per0];
            F->vel[k] = F->vel[k - per0];
        }
        F->len = (uint8_t)per;
    } else if (b == 1u && F->len > pb_fig_per(F))
        F->len = (uint8_t)pb_fig_per(F);
}
static void pb_arp_turn(uint32_t k, int32_t d, uint32_t g)
{
    pb_arpset *A = &PB_AE;
    uint32_t m = A->mode % 6u;
    if (pu.apage == 3u) {                         /* (0.67) la línea; (0.72) como el rollo */
        pb_ld_turn(k, d, g);
        return;
    }
    if (pu.apage == 2u && g == 1u && k != 1u) {   /* (0.76) grupo 2: K2 ¿copiarla? (una vacía, no; en la toma, no) */
        if (k == 2u)
            pu.lcopy = (uint8_t)(d > 0 && pb_figs[pu.brow % PB_NFIG].len && !pb_bt.on);
        return;
    }
    if (pu.apage == 2u && k == 3u) {              /* (0.72) «Oír»: la línea en loop (una vacía, no) */
        pu.lhear = (uint8_t)(d > 0 && pb_figs[pu.brow % PB_NFIG].len);
        return;
    }
    if (pu.apage == 2u && k == 4u) {              /* (0.72) sus compases */
        pb_line_bars(d);
        return;
    }
    if (k == 1u && pu.apage == 2u) {              /* (0.60) la línea de bajo elegida (no durante la toma) */
        if (!pb_bt.on)
            pu.brow = (uint8_t)clamp((int32_t)pu.brow + d, 0, PB_NFIG - 1);
        pu.lkill = pu.lcopy = 0;
        return;
    }
    if (k == 2u && pu.apage == 2u) {              /* (0.61) ¿borrarla? (una vacía, no; durante la toma, no) */
        pu.lkill = (uint8_t)(d > 0 && pb_figs[pu.brow % PB_NFIG].len && !pb_bt.on);
        return;
    }
    if (k == 1u) {                                /* la manera que se edita */
        pu.arow = (uint8_t)clamp((int32_t)pu.arow + d, 0, PV_NARP - 1);
        return;
    }
    if (pu.apage == 2u)
        return;
    if (k < 2u || k > 4u)
        return;
    if (pu.apage) {
        uint32_t x = g == 1u ? (k == 2u ? 3u : 4u) : k - 2u;
        const pb_ax *X;
        if (x > 3u)
            return;
        X = &PB_AX[m][x];
        A->x[m][x] = (uint8_t)clamp((int32_t)A->x[m][x] + d * X->step, X->min, X->max);
    } else if (g == 1u) {
        if (k == 2u)
            A->gate = (uint8_t)clamp((int32_t)A->gate + d * 10, 10, 100);
    } else if (k == 2u)
        A->mode = (uint8_t)clamp((int32_t)m + d, 0, 5);
    else if (k == 3u && m >= 2u)
        A->rate = (uint8_t)clamp((int32_t)A->rate + d, 0, 5);
    else if (k == 3u) {                           /* (0.51) una vez · 1/4 … 1/32 · los ritmos */
        int32_t v = clamp((A->rhy ? 6 + (int32_t)A->rhy : (int32_t)A->rep) + d, 0, 6 + (int32_t)PB_NRHY);
        A->rep = (uint8_t)(v <= 6 ? v : 0);
        A->rhy = (uint8_t)(v > 6 ? v - 6 : 0);
    }
    else if (k == 4u)
        A->range = (uint8_t)clamp((int32_t)A->range + d, 1, 4);
}
/* (0.50) la manera de lo que se toca con la canción detenida: en ARP, la que se edita; en SEQ, la del acorde elegido
 * (o la de la sección); si no, la de la sección de la parte elegida */
/* (0.60) la línea de bajo de lo que se toca con la canción detenida: en ARP P3, la elegida; en SEQ, la del acorde
 * elegido (o la de la sección); si no, la de la sección de la parte elegida */
static uint32_t pb_live_line(void)
{
    if (pu.scr == PB_ARP && pu.apage >= 2u)      /* (0.67) también en P4 */
        return pu.brow % PB_NFIG + 1u;
    if (pb.seq && !pb.seqnew) {
        const pv_prog *P = &pb.song.prog[pb.sprog];
        return pb_line_of(pb.sprog, pb.csel >= 0 && pb.csel < (int8_t)P->n ? &P->ch[pb.csel] : 0);
    }
    return pb_line_of(pb.song.part[pb.part].prog, 0);
}
static uint32_t pb_live_way(void)
{
    uint32_t w;
    if (pu.scr == PB_ARP)
        return pb_arow();
    if (pb.seq && !pb.seqnew) {
        const pv_prog *P = &pb.song.prog[pb.sprog];
        if (pb.csel >= 0 && pb.csel < (int8_t)P->n)
            return pb_way_of(pb.sprog, &P->ch[pb.csel]);
        w = pb_sec_way(pb.sprog, 0);
    } else
        w = pb_sec_way(pb.song.part[pb.part].prog, 0);   /* (0.66) sin acorde elegido: la más usada en la sección */
    return w ? w - 1u : PB_AW_DEF;
}

static int pb_sel_held(void);
/* ----------------------------------------------------------------- EDIT --- */
/* el sonido de los acordes (P1) o de la melodía (P2), como drawSnd del prototipo: la familia en grande, la variante (el
 * preset de Skiff); grupo 1: cuatro macros en barras (K1–K4), grupo 2 (SELECT): su filtro, con la curva. P3: la
 * batería (drawSndD): el kit, tono, caída y volumen. PRESETS cambia la familia (o el kit), ALGORITHM la variante.
 * Las macros son parámetros del motor de Skiff (los de su HOME, eng_*.c .knob), con nombre en castellano; el filtro, el
 * INSERT FILTR de Skiff (fx.c) y DIST; la batería, KIT PITCH DECAY del motor DRUM y LEVEL */
/* (Port 22) una fila por motor de las familias (antes sólo ANALOG y FM6: con el piano de muestras, "Grosor" movía su
 * afinación). Los nombres de Skiff de cada uno, en el comentario */
#define PB_NMAC 11u
/* (Port 36) macros que no son un parámetro de la pista tal cual (ids fuera de P_COUNT; pb_mac_get / pb_mac_put):
 * la subida (ENV 2 → PITCH, 0..16 = 0..3 semitonos), el golpe (ENV 2 → CUT, 0..63), el vibrato (la LFO a PITCH,
 * 0..16) y la ondulación (la LFO a CUTOFF, 0..11), con la barra en proporción a lo que se oye */
#define PB_PM_SCOOP 250u
#define PB_PM_FENV 251u
#define PB_PM_VIB 252u
#define PB_PM_OND 253u
_Static_assert(P_COUNT < PB_PM_SCOOP, "los ids de las macros propias quedan fuera de los parámetros");
static const uint8_t PB_MAC_ID[PB_NMAC][4] = {
    {P_E4, P_E5, P_E1, P_E3},                                    /* ANALOG: CUTOFF RES DETUNE NOISE */
    {P_E2, P_E4, P_E3, P_E6},                                    /* FM6: MOD LVL MOD ENV RATIO DETUNE */
    {P_E4, P_E2, P_E6, P_LEVEL},                                 /* SAMPLE: CUTOFF BITS DRIVE, LEVEL */
    {P_E3, P_E4, P_E1, P_E7},                                    /* WHEEL: TOP PERC SUB ROTOR */
    {P_E2, P_E3, P_E4, P_E6},                                    /* PHASE: DCW ENV DETUNE SUB */
    {P_E7, P_E3, P_E5, P_E4},                                    /* LOFI: TONE CRUSH VIBRATO SWEEP */
    {P_E4, P_E0, P_E5, P_E1},                                    /* VOICE: BUZZ VOWEL BREATH VOWEL2 */
    {P_E2, P_E3, P_E5, P_E4},                                    /* PHYS: BRIGHT DAMP ACCENT POS */
    {P_GLIDE, P_VOICE, P_E4, P_E5},                              /* (Port 26) GLIDE LEAD: GLIDE, VOICE, CUTOFF RES */
    {P_E4, PB_PM_SCOOP, P_DIST, PB_PM_FENV},                     /* (Port 36) Metales: CUTOFF, subida, DIST (CRUSH), golpe */
    {P_E2, PB_PM_SCOOP, PB_PM_VIB, PB_PM_OND}};                  /* (Port 36) Metal FM: MOD LVL, subida, vibrato, ondula */
static const char *const PB_MAC_L[PB_NMAC][4] = {
    {"Bright", "Peak", "Body", "Noise"}, {"Bright", "Attack", "Ratio", "Body"},
    {"Bright", "Lo-fi", "Saturat.", "Volume"}, {"Bright", "Attack", "Low", "Leslie"},
    {"Bright", "Attack", "Body", "Low"}, {"Bright", "Lo-fi", "Vibrato", "Sweep"},
    {"Bright", "Vowel", "Air", "Morph to"}, {"Bright", "Decay", "Attack", "Position"},
    {"Glide", "Mode", "Bright", "Peak"},                       /* (Port 29) el corte del motor: "Bright", como en todos */
    {"Bright", "Scoop", "Grain", "Attack"}, {"Bright", "Scoop", "Vibrato", "Wobble"}};
/* (Port 29) el filtro de la página de SELECT es otro (el INSERT FILTR de Skiff, después del sonido): sus rótulos lo
 * dicen, para no confundirlos con el corte y la resonancia del motor ("Bright", "Peak") */
static const char *const PB_FTYPE[3] = {"low", "band", "high"};
static const uint8_t PB_FSHAPE[3] = {0, 64, 127};               /* FILTR SHAPE: LP, BP, HP */
static const uint8_t PB_DRUM_ID[3] = {P_E1, P_E3, P_LEVEL};     /* tono, caída, volumen */
static const char *const PB_DRUM_L[3] = {"Tune", "Decay", "Volume"};

static uint32_t pb_ed_trk(void)
{
    return pb_ed() == 4u ? PB_BASS_TRK : pb_ed() == 3u ? PB_DRUM_TRK : pb_ins_trk(pb_ed());
}
static uint32_t pb_trk_x(uint32_t ti)            /* (Port 36) el sonido propio de πbot en la pista ti (PB_X_*), o 0 */
{
    return ti == PB_CHORD_TRK ? pb_snd_pre(0)->x : ti == PB_MEL_TRK ? pb_snd_pre(1)->x : ti == PB_LOOP_TRK ? pb_snd_pre(2)->x : 0u;
}
static uint32_t pb_mac_eng(uint32_t ti)
{
    uint32_t x = pb_trk_x(ti);
    if (pb_is_lead(ti))
        return 8u;
    if (PB_X_IS_MET(x) && trk[ti].eng_req % NENGINES == PB_ANALOG)
        return 9u;
    if (PB_X_IS_MFM(x) && trk[ti].eng_req % NENGINES == ENGI_FM6)
        return 10u;
    switch (trk[ti].eng_req % NENGINES) {
    case ENGI_FM6: return 1u;
    case PB_SAMPLE: return 2u;
    case PB_WHEEL: return 3u;
    case PB_PHASE: return 4u;
    case PB_LOFI: return 5u;
    case PB_VOX: return 6u;
    case ENGI_PHYS: return 7u;
    default: return 0u;
    }
}
static int pb_filt_on(uint32_t ti) { return trk[ti].p[P_ITYPE] == IT_FILTER; }
static uint32_t pb_ftype(uint32_t ti) { int32_t s = trk[ti].p[P_IC]; return s < 32 ? 0u : s < 96 ? 1u : 2u; }
/* (Port 29) VOICE: la vocal de VOWEL / VOWL2 (0..127 = A E I O U, como eng_formant.c vowel_at): la letra, o las dos
 * entre las que está ("A-E") */
static int pb_is_vowel(uint32_t ti, uint32_t id) { return pb_mac_eng(ti) == 6u && (id == P_E0 || id == P_E1); }
static void pb_vowel_text(int32_t v, char *b)
{
    static const char VW[5] = {'A', 'E', 'I', 'O', 'U'};
    int32_t x = v * 4 * 100 / 127, i = x / 100, fr = x % 100;   /* centésimas de vocal */
    if (i >= 4) {
        i = 4;
        fr = 0;
    }
    if (fr > 80) {
        i++;
        fr = 0;
    }
    b[0] = VW[i];
    b[1] = 0;
    if (fr >= 20) {
        b[1] = '-';
        b[2] = VW[i + 1];
        b[3] = 0;
    }
}
#define PB_TALK_DEF 85                           /* TALK de "Va hacia" al empezar a usarlo: ~0,5 s */
/* (Port 36) la subida: el lugar de la matriz con ENV 2 → PITCH (4: ninguno) */
static uint32_t pb_scoop_slot(uint32_t ti)
{
    const int16_t *p = trk[ti].p;
    uint32_t j;
    for (j = 0; j < 4u; j++)
        if (p[P_M1SRC + 3u * j] == MS_ENV2 && p[P_M1DST + 3u * j] == MD_PITCH)
            return j;
    return 4u;
}
static void pb_scoop_put(uint32_t ti, int32_t v)
{
    int16_t *p = trk[ti].p;
    uint32_t j = pb_scoop_slot(ti);
    v = v < 0 ? 0 : v > 16 ? 16 : v;
    if (j == 4u) {                               /* uno libre (sin subida no se ocupa) */
        if (!v)
            return;
        for (j = 0; j < 4u && p[P_M1SRC + 3u * j]; j++)
            ;
        if (j == 4u)
            return;
    }
    p[P_M1SRC + 3u * j] = (int16_t)(v ? MS_ENV2 : 0);
    p[P_M1DST + 3u * j] = (int16_t)(v ? MD_PITCH : 0);
    p[P_M1AMT + 3u * j] = (int16_t)-v;
}
static int32_t pb_fenv_amt(uint32_t ti);
static int32_t pb_mac_get(uint32_t ti, uint32_t id)
{
    const int16_t *p = trk[ti].p;
    uint32_t j;
    switch (id) {
    case PB_PM_SCOOP: j = pb_scoop_slot(ti); return j < 4u ? -p[P_M1AMT + 3u * j] : 0;
    case PB_PM_FENV: return pb_fenv_amt(ti);
    case PB_PM_VIB: return p[P_LD_PIT] > 0 ? p[P_LD_PIT] : 0;
    case PB_PM_OND: return p[P_LD_FLT] > 0 ? p[P_LD_FLT] : 0;
    default: return p[id];
    }
}
static void pb_mac_put(uint32_t ti, uint32_t id, int32_t v)
{
    switch (id) {
    case PB_PM_SCOOP: pb_scoop_put(ti, v); return;
    case PB_PM_FENV: pb_fenv_set(ti, v); return;
    case PB_PM_VIB: trk[ti].p[P_LD_PIT] = (int16_t)(v < 0 ? 0 : v > 16 ? 16 : v); return;
    case PB_PM_OND: trk[ti].p[P_LD_FLT] = (int16_t)(v < 0 ? 0 : v > 11 ? 11 : v); return;
    default: trk[ti].p[id] = (int16_t)v;
    }
}
static int32_t pb_mac_max(uint32_t id) { return id == PB_PM_FENV ? 63 : id == PB_PM_OND ? 11 : 16; }
static uint32_t pb_pm_pct(uint32_t id, int32_t v)   /* 0..100, en proporción a lo que se oye */
{
    if (id == PB_PM_VIB)                         /* los cents crecen con el cuadrado (voice.c lfo_pitch) */
        return (uint32_t)(v * v * 100 / 256);
    return (uint32_t)((v * 100 + pb_mac_max(id) / 2) / pb_mac_max(id));
}
static void pb_tp_text(uint32_t ti, uint32_t id, char *b)       /* como lo escribe Skiff */
{
    const char *u;
    if (id >= PB_PM_SCOOP) {                                   /* (Port 36) */
        int32_t v = pb_mac_get(ti, id);
        if (id == PB_PM_SCOOP) {                               /* en semitonos, con un decimal */
            int32_t t = (v * 30 + 8) / 16;
            if (!v) {
                strcpy(b, "no");
                return;
            }
            pb_num((uint32_t)(t / 10), b);
            strcat(b, ".");
            pb_num((uint32_t)(t % 10), b + strlen(b));
            strcat(b, "st");
        } else if (id == PB_PM_VIB) {                          /* en cents */
            if (!v) {
                strcpy(b, "no");
                return;
            }
            pb_num((uint32_t)(((v * v * 780) >> 6) * 100 / 4096), b);
            strcat(b, "ct");
        } else {
            pb_num(pb_pm_pct(id, v), b);
            strcat(b, "%");
        }
        return;
    }
    if (pb_is_vowel(ti, id)) {
        pb_vowel_text(trk[ti].p[id], b);
        return;
    }
    if (id == P_GLIDE && pb_is_lead(ti)) {                     /* (Port 26) en ms; 0: sin glide */
        if (!trk[ti].p[P_GLIDE]) {
            strcpy(b, "no");
            return;
        }
        pb_num(pb_glide_ms(trk[ti].p[P_GLIDE]), b);
        strcat(b, " ms");
        return;
    }
    if (id == P_VOICE && pb_is_lead(ti)) {
        strcpy(b, trk[ti].p[P_VOICE] == V_MONO ? "always" : "legato");
        return;
    }
    param_format(track_desc(&trk[ti], id), trk[ti].p[id], b, &u);
    strcat(b, u);
}
static uint32_t pb_tp_pct(uint32_t ti, uint32_t id)             /* para la barra: 0..100 en su rango */
{
    if (id >= PB_PM_SCOOP)
        return pb_pm_pct(id, pb_mac_get(ti, id));
    const param_desc_t *d = track_desc(&trk[ti], id);
    if (id == P_GLIDE && pb_is_lead(ti))
        return (uint32_t)(trk[ti].p[P_GLIDE] * 100 / PB_GLIDE_MAX);
    if (id == P_VOICE && pb_is_lead(ti))
        return trk[ti].p[P_VOICE] == V_MONO ? 100u : 0u;
    int32_t r = d->max - d->min;
    return r > 0 ? (uint32_t)((trk[ti].p[id] - d->min) * 100 / r) : 0u;
}
static void pb_tp_turn(uint32_t ti, uint32_t id, int32_t d)     /* los rangos largos de a 4; con SEL, de a 1 */
{
    if (id >= PB_PM_SCOOP) {                                   /* (Port 36) de a 1; el golpe de a 2 (con SEL, de a 1) */
        int32_t v = pb_mac_get(ti, id) + d * (id == PB_PM_FENV && !pb_sel_held() ? 2 : 1), mx = pb_mac_max(id);
        pb_mac_put(ti, id, v < 0 ? 0 : v > mx ? mx : v);
        return;
    }
    const param_desc_t *ds = track_desc(&trk[ti], id);
    if (id == P_GLIDE && pb_is_lead(ti)) {                     /* (Port 26) 0..500 ms; con SEL, fino */
        int32_t g = trk[ti].p[P_GLIDE] + d * (pb_sel_held() ? 1 : 2);
        trk[ti].p[P_GLIDE] = (int16_t)(g < 0 ? 0 : g > PB_GLIDE_MAX ? PB_GLIDE_MAX : g);
        return;
    }
    if (id == P_VOICE && pb_is_lead(ti)) {                     /* legato (izquierda) · siempre (derecha) */
        trk[ti].p[P_VOICE] = (int16_t)(d > 0 ? V_MONO : V_LEGATO);
        return;
    }
    if (pb_is_vowel(ti, id)) {                                 /* VOICE: de a 1/8 de vocal (de a 1 con SEL) */
        int16_t *p = trk[ti].p;
        int32_t v = p[id] + d * (pb_sel_held() ? 1 : 4);
        p[id] = (int16_t)(v < 0 ? 0 : v > 127 ? 127 : v);
        if (id == P_E1 && !p[P_E2])                            /* "Va hacia" se usa: la nota se desliza (TALK) */
            p[P_E2] = PB_TALK_DEF;
        if (id == P_E0 && !p[P_E2])                            /* sin TALK, "Va hacia" es la misma vocal */
            p[P_E1] = p[P_E0];
        return;
    }
    if (ds->fmt != F_ENUM && ds->max - ds->min >= 100 && !pb_sel_held())
        d *= 4;
    trk[ti].p[id] = (int16_t)param_turn(ds, trk[ti].p[id], d);
}

/* ------------------------------------------------------------------ ENV --- */
/* la envolvente del instrumento activo (drawEnv, drawFenv del prototipo). P1 amplitud: K1 ataque · K2 decay ·
 * K3 sustain · K4 release, con la curva (el tramo que se mueve se ilumina). P2 filtro, de cada nota: K1 cantidad
 * (0 = apagado) · K2 ataque · K3 decay · K4 sustain; el release es el de amplitud. Con lo de Skiff: el ADSR de la pista
 * (P_ATK..P_REL) y su ENV 2 (P_EG2_*) por la matriz de modulación hacia CUT (en ANALOG el corte de su filtro; en FM6 el
 * nivel de modulación, su brillo). Cada familia guarda la suya (pb_env_save / pb_env_load, en pb_snd_step) */
#define PB_MS_ENV2 9                             /* N_MSRC: ENV2 */
#define PB_MD_CUT 2                              /* N_MDST: CUT */
static const uint8_t PB_ENV_ID[2][4] = {{P_ATK, P_DEC, P_SUS, P_REL}, {0, P_EG2_ATK, P_EG2_DEC, P_EG2_SUS}};
static const char *const PB_ENV_L[2][4] = {{"Attack", "Decay", "Sustain", "Release"}, {"Amount", "Attack", "Decay", "Sustain"}};
static struct { uint8_t ok; int16_t v[9]; } pb_envmem[3][PB_NFAM] PB_POOL;   /* por instrumento (acordes, melodía; (0.63) el
                                                                              * 2: el bajo) y familia */
static const uint8_t PB_ENVMEM_ID[8] = {P_ATK, P_DEC, P_SUS, P_REL, P_EG2_ATK, P_EG2_DEC, P_EG2_SUS, P_EG2_REL};

/* (0.63) el instrumento de ENV: acordes, melodía (y el loop, que la copia) o bajo; el bajo que suena con los acordes no
 * tiene pista propia: con candado */
static uint32_t pb_env_trk(void) { return pu.envi == 2u ? PB_BASS_TRK : pb_ins_trk(pu.envi & 1u); }
static int pb_env_lock(void) { return pu.envi == 2u && pb_bas_pre()->eng == PB_BASS_CHORDS; }
static const char *const PB_ENVI_NAME[3] = {"chords", "melody", "bass"};
static uint32_t pb_fenv_slot(uint32_t ti)       /* el lugar de la matriz: el nuestro, o uno libre, o el 4 */
{
    const int16_t *p = trk[ti].p;
    uint32_t j;
    for (j = 0; j < 4u; j++)
        if (p[P_M1SRC + 3u * j] == PB_MS_ENV2 && p[P_M1DST + 3u * j] == PB_MD_CUT)
            return j;
    for (j = 0; j < 4u; j++)
        if (!p[P_M1SRC + 3u * j])
            return j;
    return 3u;
}
static int32_t pb_fenv_amt(uint32_t ti)         /* 0..63: cuánto abre el filtro; 0 apagado */
{
    const int16_t *p = trk[ti].p;
    uint32_t j = pb_fenv_slot(ti);
    if (p[P_M1SRC + 3u * j] != PB_MS_ENV2 || p[P_M1DST + 3u * j] != PB_MD_CUT)
        return 0;
    return p[P_M1AMT + 3u * j] > 0 ? p[P_M1AMT + 3u * j] : 0;
}
static void pb_fenv_set(uint32_t ti, int32_t a)
{
    int16_t *p = trk[ti].p;
    uint32_t j = pb_fenv_slot(ti);
    a = a < 0 ? 0 : a > 63 ? 63 : a;
    p[P_M1SRC + 3u * j] = (int16_t)(a ? PB_MS_ENV2 : 0);
    p[P_M1DST + 3u * j] = (int16_t)(a ? PB_MD_CUT : 0);
    p[P_M1AMT + 3u * j] = (int16_t)a;
    p[P_EG2_REL] = p[P_REL];                     /* el release del filtro es el de amplitud */
}
_Static_assert(PB_NBFAM <= PB_NFAM, "(0.63) las familias del bajo caben en pb_envmem");
static void pb_env_save(uint32_t dest)           /* al girar: la de esta familia ((0.63) dest 2: el bajo) */
{
    uint32_t ti = dest == 2u ? PB_BASS_TRK : pb_ins_trk(dest), f = (dest == 2u ? pb_bas.fam : pb_ins_fam(dest)) % PB_NFAM, i;
    for (i = 0; i < 8u; i++)
        pb_envmem[dest][f].v[i] = trk[ti].p[PB_ENVMEM_ID[i]];
    pb_envmem[dest][f].v[8] = (int16_t)pb_fenv_amt(ti);
    pb_envmem[dest][f].ok = 1;
}
static void pb_env_load(uint32_t dest)           /* al llegar a la familia: la suya, si ya la tenía */
{
    uint32_t ti = dest == 2u ? PB_BASS_TRK : pb_ins_trk(dest), f = (dest == 2u ? pb_bas.fam : pb_ins_fam(dest)) % PB_NFAM, i;
    if (!pb_envmem[dest][f].ok)
        return;
    for (i = 0; i < 8u; i++)
        trk[ti].p[PB_ENVMEM_ID[i]] = pb_envmem[dest][f].v[i];
    pb_fenv_set(ti, pb_envmem[dest][f].v[8]);
}

static float pb_env_sec(int32_t v) { return (float)TIME_MS_X10[v & 127] / 10000.0f; }
static void pb_line2(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)   /* una línea de 2 px */
{
    int32_t dx = x1 - x0, dy = y1 - y0, n = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy), k;
    if (!n)
        n = 1;
    for (k = 0; k <= n; k++)
        cv_rect(x0 + dx * k / n, y0 + dy * k / n, 2, 2, c);
}
static void pb_draw_env(void)
{
    uint32_t ti = pb_env_trk();
    const int16_t *p = trk[ti].p;
    int32_t x0 = 10, w = 220, y0 = 160, h = 104, i;
    char b[48];
    pb_head("ENV", pu.ppage ? "filter" : "amplitude", 0, PB_GRAY);   /* (v4.65) el instrumento va en el tag */
    if (pu.envi == 2u) {                         /* (0.63) el bajo */
        strcpy(b, PB_BFAMS[pb_bas.fam % PB_NBFAM].name);
        if (!pb_env_lock()) {
            strcat(b, " · ");
            strncat(b, pb_bas_name(), sizeof b - strlen(b) - 1u);
        }
    } else {
        strcpy(b, PB_FAMS[pb_ins_fam(pu.envi & 1u)].name);
        strcat(b, " · ");
        strncat(b, pb_snd_preset_name(pu.envi & 1u), sizeof b - strlen(b) - 1u);
    }
    pb_text(8, 38, &AF_S, b, PB_GRAY, PB_BG, 'l');
    cv_rect(x0, y0 - h, w, h, PB_RGB(0x18, 0x18, 0x1a));
    if (pb_env_lock()) {                         /* (0.63) sin pista propia: nada que editar */
        pb_text(120, y0 - h / 2, &AF_S, "the bass plays with the chords", PB_GRAY, PB_BG, 'c');
        pb_text(120, y0 - h / 2 + 16, &AF_S, "PRESETS a bass of its own", PB_GRAY, PB_BG, 'c');
        return;
    }
    if (!pu.ppage) {
        float A = pb_env_sec(p[P_ATK]) + 0.003f, D = pb_env_sec(p[P_DEC]) + 0.02f, S = (float)p[P_SUS] / 127.0f, R = pb_env_sec(p[P_REL]);
        float hold = (A + D) * 0.4f > 0.6f ? (A + D) * 0.4f : 0.6f, tot = A + D + hold + R;
        int32_t xa = x0 + (int32_t)(A / tot * w), xd = x0 + (int32_t)((A + D) / tot * w), xs = x0 + (int32_t)((A + D + hold) / tot * w);
        int32_t ys = y0 - (int32_t)(S * h);
        pb_line2(x0, y0 - 1, xa, y0 - h, pb_hot(1) ? PB_HOTC : PB_ACC);
        pb_line2(xa, y0 - h, xd, ys, pb_hot(2) ? PB_HOTC : PB_ACC);
        pb_line2(xd, ys, xs, ys, pb_hot(3) ? PB_HOTC : PB_ACC);
        pb_line2(xs, ys, x0 + w - 2, y0 - 1, pb_hot(4) ? PB_HOTC : PB_ACC);
        {                                        /* (Port 31, v4.60) si dos tramos quedan juntos, un rótulo: «A·D» */
            static const char *const LT[4] = {"A", "D", "S", "R"};
            int32_t px[4], lx[4], j, nl = 0;
            char ls[4][12];
            px[0] = (x0 + xa) / 2, px[1] = (xa + xd) / 2, px[2] = (xd + xs) / 2, px[3] = (xs + x0 + w) / 2;
            for (j = 0; j < 4; j++) {
                if (nl && px[j] - lx[nl - 1] < 12) {
                    strcat(ls[nl - 1], "·");
                    strcat(ls[nl - 1], LT[j]);
                    if (px[j] - 4 > lx[nl - 1])
                        lx[nl - 1] = px[j] - 4;
                } else {
                    strcpy(ls[nl], LT[j]);
                    lx[nl++] = px[j];
                }
            }
            for (j = 0; j < nl; j++)
                pb_text(lx[j] < x0 + 6 ? x0 + 6 : lx[j], y0 + 13, &AF_S, ls[j], PB_GRAY, PB_BG, 'c');
        }
        pb_text(8, 186, &AF_S, "held note: S segment", PB_GRAY, PB_BG, 'l');
        return;
    }
    for (i = 0; i < 3; i++)                      /* 100, 1k, 10k: el corte sube hacia arriba */
        cv_rect(x0, y0 - h * (i + 1) / 4, w, 1, PB_RGB(0x2c, 0x2c, 0x2a));
    if (!pb_fenv_amt(ti)) {
        cv_rect(x0, y0 - h + 2, w, 2, PB_RGB(0x5f, 0x5e, 0x5a));
        pb_text(120, y0 - h / 2, &AF_S, "off: the sound's own filter", PB_GRAY, PB_BG, 'c');
        pb_text(120, y0 - h / 2 + 16, &AF_S, "K1 Amount turns it on", PB_GRAY, PB_BG, 'c');
    } else {
        float A = pb_env_sec(p[P_EG2_ATK]) + 0.003f, D = pb_env_sec(p[P_EG2_DEC]) + 0.02f, S = (float)p[P_EG2_SUS] / 127.0f;
        float hold = (A + D) * 0.4f > 0.6f ? (A + D) * 0.4f : 0.6f, R = 0.4f, tot = A + D + hold + R;
        int32_t amt = pb_fenv_amt(ti), yc = y0 - 8 - (h - 16) * (63 - amt) / 63 / 2, yt = y0 - h + 4;   /* cerrado / abierto */
        int32_t xa = x0 + (int32_t)(A / tot * w), xd = x0 + (int32_t)((A + D) / tot * w), xs = x0 + (int32_t)((A + D + hold) / tot * w);
        int32_t ys = yc - (int32_t)(S * (float)(yc - yt));
        pb_line2(x0, yc, xa, yt, pb_hot(2) ? PB_HOTC : PB_ACC);
        pb_line2(xa, yt, xd, ys, pb_hot(3) ? PB_HOTC : PB_ACC);
        pb_line2(xd, ys, xs, ys, pb_hot(4) ? PB_HOTC : PB_ACC);
        pb_line2(xs, ys, x0 + w - 2, yc, PB_ACC);
        cv_rect(x0, yc, w, 1, pb_hot(1) ? PB_INK : PB_RGB(0x5f, 0x5e, 0x5a));
    }
    pb_text(8, 186, &AF_S, "per-note cutoff · release: from amplitude", PB_GRAY, PB_BG, 'l');
}
static void pb_env_legend(uint32_t g, pb_slot *L)
{
    static char v[4][16];
    uint32_t ti = pb_env_trk(), k, lk = (uint32_t)pb_env_lock();
    if (g) {                                     /* (0.63) SELECT 2: K2, el instrumento */
        L[0] = (pb_slot){"", "", 0};
        L[1] = (pb_slot){"Instr.", PB_ENVI_NAME[pu.envi % 3u], 0};
        return;
    }
    for (k = 0; k < 4u; k++) {
        if (lk) {
            L[k] = (pb_slot){PB_ENV_L[pu.ppage][k], "—", 1};
            continue;
        }
        if (pu.ppage && !k) {
            int32_t a = pb_fenv_amt(ti);
            if (a) {
                pb_num((uint32_t)(a * 100 / 63), v[0]);
                strcat(v[0], "%");
            } else
                strcpy(v[0], "no");
        } else
            pb_tp_text(ti, PB_ENV_ID[pu.ppage][k], v[k]);
        L[k] = (pb_slot){PB_ENV_L[pu.ppage][k], v[k], 0};
    }
}
static void pb_env_turn(uint32_t k, int32_t d, uint32_t g)
{
    uint32_t ti = pb_env_trk();
    if (k < 1u || k > 4u)
        return;
    if (g) {                                     /* (0.63) K2: acordes → melodía → bajo, en loop */
        if (k == 2u)
            pu.envi = (uint8_t)((pu.envi + (d > 0 ? 1u : 2u)) % 3u);
        return;
    }
    if (pb_env_lock()) {
        pu.lock_until = fm1_ms + 900u;
        return;
    }
    if (pu.ppage && k == 1u)
        pb_fenv_set(ti, pb_fenv_amt(ti) + d * (pb_sel_held() ? 1 : 3));
    else {
        pb_tp_turn(ti, PB_ENV_ID[pu.ppage][k - 1u], d);
        trk[ti].p[P_EG2_REL] = trk[ti].p[P_REL];
    }
    pb_env_save(pu.envi % 3u);
}

/* ------------------------------------------------------------------ LFO --- */
/* las dos LFO de πbot (drawLfo del prototipo): P1 LFO 1 · P2 LFO 2. K1 forma · K2 velocidad · K3 profundidad
 * (0 = apagada) · K4 destino; SELECT 2: K2 instrumento · K3 fase. Arriba, su forma en una ventana de compases y un
 * punto blanco donde va */
static const char *const PB_LSHAPE[5] = {"sine", "tri.", "saw", "square", "random"};
static const char *const PB_LRATE[PB_NLRATE] = {"16 bar", "8 bar", "4 bar", "2 bar", "1 bar", "1/2.", "1/2",
                                                "1/4.", "1/4", "1/8.", "1/4T", "1/8", "1/8T", "1/16", "1/16T"};
static const char *const PB_LDEST[PB_NLD] = {"cutoff", "volume", "pitch", "pan", "echo", "space"};
/* (Port 27) en el motor VOICE el corte mueve la vocal: así se llama ahí (si la LFO va a un instrumento con VOICE) */
static const char *pb_ldest_name(const pb_lfoset *L)
{
    if (L->dest == PB_LD_CUT && (((L->tgt & PB_LT_CHORD) && trk[PB_CHORD_TRK].eng_req % NENGINES == PB_VOX) ||
                                 ((L->tgt & PB_LT_MEL) && trk[PB_MEL_TRK].eng_req % NENGINES == PB_VOX)))
        return "vowel";
    return PB_LDEST[L->dest % PB_NLD];
}
/* (0.70) a qué canales va: uno por nombre, todos, ninguno o «3 canales». SELECT 2 K2 recorre los de uno y todos; la
 * matriz (LFO P3) arma cualquier combinación. (Port 38) La melodía mueve también el loop */
static const uint8_t PB_LTGT_M[5] = {PB_LT_CHORD, PB_LT_MEL, PB_LT_DRUM, PB_LT_BASS, PB_LT_ALL};
static const char *const PB_LTGT[5] = {"chords", "melody", "drums", "bass", "all"};
static const char *pb_ltgt_name(uint32_t m)
{
    static char b[16];
    uint32_t i, n = 0;
    m &= PB_LT_ALL;
    for (i = 0; i < 5u; i++)
        if (PB_LTGT_M[i] == m)
            return PB_LTGT[i];
    if (!m)
        return "none";
    for (i = 0; i < 4u; i++)
        n += m >> i & 1u;
    pb_num(n, b);
    strcat(b, " channels");
    return b;
}
static const char *const PB_LSYNC[3] = {"free", "bar", "chord"};
static const char *pb_lsync_name(const pb_lfoset *L) { return L->sync == 2u && L->tgt == PB_LT_MEL ? "note" : PB_LSYNC[L->sync % 3u]; }

/* (0.70) LFO P3, la matriz: filas los canales (acordes, bajo, batería, melodía), columnas las dos LFO. Marcada: esa LFO
 * mueve ese canal (con su destino, que se lee en la casilla). K1 la LFO, K2 el canal, OCT+ marca o quita; K3 la
 * profundidad y K4 el destino de la LFO elegida */
static const uint8_t PB_LMX_BIT[4] = {PB_LT_CHORD, PB_LT_BASS, PB_LT_DRUM, PB_LT_MEL};
static const char *const PB_LMX_RN[4] = {"chords", "bass", "drums", "melody"};
static int pb_lmx_lock(uint32_t r) { return r == 1u && !pb_bsep; }
static void pb_draw_lfomx(void)
{
    uint32_t r, c, sr = pu.mxr % 4u, sc = pu.lmxc & 1u;
    int32_t x0 = 84, cw = 74, y0 = 34, rh = 28;
    char b[48];
    pb_head("LFO", "channels", 0, PB_GRAY);
    for (c = 0; c < 2u; c++) {
        strcpy(b, c ? "LFO 2" : "LFO 1");
        if (!pb_lfo[c].depth)
            strcat(b, " (off)");
        pb_text(x0 + (int32_t)c * cw + cw / 2, y0 + 10, &AF_S, b, c == sc ? PB_INK : PB_GRAY, PB_BG, 'c');
    }
    for (r = 0; r < 4u; r++) {
        int32_t y = y0 + 16 + (int32_t)r * rh;
        uint32_t lk = (uint32_t)pb_lmx_lock(r);
        pb_text(8, y + 18, r == sr ? &AF_M : &AF_S, PB_LMX_RN[r], r == sr ? PB_INK : PB_GRAY, PB_BG, 'l');
        for (c = 0; c < 2u; c++) {
            const pb_lfoset *L = &pb_lfo[c];
            int32_t x = x0 + (int32_t)c * cw, on = r == sr && c == sc;
            uint32_t mk = (L->tgt & PB_LMX_BIT[r]) != 0u, bad = mk && PB_LMX_BIT[r] == PB_LT_DRUM && L->dest == PB_LD_PIT;
            uint16_t bg = on ? PB_SELBG : PB_RGB(0x18, 0x18, 0x1a);
            cv_rect(x + 2, y + 2, cw - 4, rh - 4, bg);
            if (lk)
                pb_text(x + cw / 2, y + 18, &AF_S, "—", PB_GRAY, bg, 'c');
            else if (mk)
                pb_text(x + cw / 2, y + 17, &AF_S, bad ? "no pitch" : pb_ldest_name(L),
                        bad ? PB_ORNG : !L->depth ? PB_GRAY : on ? 0xFFFFu : PB_ACC, bg, 'c');
            else
                pb_text(x + cw / 2, y + 17, &AF_S, "·", PB_GRAY, bg, 'c');
        }
    }
    if (pb_lfo[sc].depth) {                      /* lo que no está en la matriz ni en las perillas: forma y velocidad */
        strcpy(b, PB_LSHAPE[pb_lfo[sc].shape % 5u]);
        strcat(b, " at ");
        strcat(b, PB_LRATE[pb_lfo[sc].rate % PB_NLRATE]);
    } else
        strcpy(b, "apagada (sube K3 Prof.)");
    if (pb_lmx_lock(sr))
        pb_clip(8, 180, &AF_S, "the bass plays with the chords", PB_GRAY, PB_BG, 224);
    else if (PB_LMX_BIT[sr] == PB_LT_DRUM && pb_lfo[sc].dest == PB_LD_PIT)
        pb_clip(8, 180, &AF_S, "drums have no pitch", PB_ORNG, PB_BG, 224);
    else
        pb_clip(8, 180, &AF_S, b, PB_GRAY, PB_BG, 224);
    pb_hint("OCT+ marks or clears · K3 depth · K4 target", PB_GRAY);
}
static void pb_lmx_toggle(void)
{
    uint32_t r = pu.mxr % 4u;
    pb_lfoset *L = &pb_lfo[pu.lmxc & 1u];
    char t[48];
    if (pb_lmx_lock(r)) {
        pb_toast("the bass plays with the chords");
        return;
    }
    L->tgt ^= PB_LMX_BIT[r];
    strcpy(t, (pu.lmxc & 1u) ? "LFO 2 → " : "LFO 1 → ");
    strcat(t, PB_LMX_RN[r]);
    strcat(t, (L->tgt & PB_LMX_BIT[r]) ? ": yes" : ": no");
    pb_toast(t);
}
static void pb_draw_lfo(void)
{
    uint32_t i = pu.ppage & 1u, T = pb_lfo_t12(&pb_lfo[i]), bar = (uint32_t)pv_meter_bar(pb_meter()) * 3u, win, nb, b2;
    const pb_lfoset *L = &pb_lfo[i];
    int32_t x0 = 8, y0 = 28, w = 224, h = 100, k, uni = L->dest == PB_LD_VOL || L->dest == PB_LD_DLY || L->dest == PB_LD_REV;
    float cyc, base = 0.0f, amp, xnow = 0.0f;
    int32_t py = 0;
    char b[48];
    uint16_t c;
    strcpy(b, i ? "LFO 2" : "LFO 1");            /* (Port 29) a qué se aplica: la etiqueta del encabezado (pb_head) */
    if (pu.ppage == 2u) {
        pb_draw_lfomx();
        return;
    }
    pb_head("LFO", b, 0, PB_GRAY);
    win = T > 96u ? T : 96u;                     /* 2 negras… : 2 compases, o un ciclo entero si es más largo */
    if (win / T > 32u)
        win = 48u;
    cyc = (float)win / (float)T;
    nb = bar ? win / bar : 0u;
    cv_rect(x0, y0, w, h, PB_RGB(0x18, 0x18, 0x1a));
    if (nb && nb <= 16u)
        for (b2 = 0; b2 <= nb; b2++)
            cv_rect(x0 + (int32_t)(b2 * (uint32_t)(w - 1) / nb), y0, 1, h, PB_LINE);
    cv_rect(x0, y0 + h / 2, w, 1, PB_LINE);
    if (L->depth) {
        xnow = (float)pb_lf.cyc[i] + (float)pb_lf.ph[i] / 4294967296.0f;
        base = (float)(int32_t)(xnow / cyc) * cyc;
    }
    amp = (float)(h / 2 - 8) * (L->depth ? (float)L->depth / 100.0f : 0.15f);
    c = L->depth ? (pb_hot(1) || pb_hot(2) || pb_hot(3) ? PB_HOTC : PB_ACC) : PB_RGB(0x5f, 0x5e, 0x5a);
    for (k = 0; k <= w - 2; k++) {
        float x = base + (float)k / (float)w * cyc;
        uint32_t cc = (uint32_t)x, ph = (uint32_t)((x - (float)cc) * 4294967295.0f);
        int32_t y = y0 + h / 2 - (int32_t)((float)pb_lfo_val(i, ph, cc) / 32767.0f * amp);
        if (k)
            pb_line2(x0 + k - 1, py, x0 + k, y, c);
        py = y;
    }
    if (L->depth) {                              /* dónde va */
        int32_t px = x0 + (int32_t)((xnow - base) / cyc * (float)w), yy = y0 + h / 2 - (int32_t)((float)pb_lf.v[i] / 32767.0f * amp);
        cv_rect(px - 2, yy - 3, 5, 7, 0xFFFFu);
        cv_rect(px - 3, yy - 2, 7, 5, 0xFFFFu);
    }
    if (nb) {
        pb_num(nb, b);
        strcat(b, nb == 1u ? " bar" : " bars");
        pb_text(232, y0 + h + 11, &AF_S, b, PB_GRAY, PB_BG, 'r');
    }
    pb_text(8, y0 + h + 11, &AF_S, uni ? "dips from the set level" : "up and down", PB_GRAY, PB_BG, 'l');
    if (L->depth) {
        strcpy(b, PB_LSHAPE[L->shape % 5u]);
        strcat(b, " at ");
        strcat(b, PB_LRATE[L->rate % PB_NLRATE]);
        strcat(b, " → ");
        strcat(b, pb_ldest_name(L));
    } else
        strcpy(b, "apagada (sube K3 Prof.)");
    pb_text(8, 158, &AF_M, b, PB_INK, PB_BG, 'l');
    if (L->depth && L->tgt == PB_LT_DRUM && L->dest == PB_LD_PIT)
        pb_text(8, 176, &AF_S, "drums have no pitch", PB_ORNG, PB_BG, 'l');
    else {
        strcpy(b, "phase: ");
        strcat(b, pb_lsync_name(L));
        strcat(b, L->sync == 1u ? " (aligned to the song)" : L->sync == 2u ? (L->tgt == 1u ? " (with each note)" : " (with each chord)") : "");
        pb_text(8, 176, &AF_S, b, PB_GRAY, PB_BG, 'l');
    }
    pb_hint("SELECT channels and phase · LFO P3: the matrix", PB_GRAY);
}
static void pb_lfo_legend(uint32_t g, pb_slot *L)
{
    static char dp[8];
    const pb_lfoset *F = &pb_lfo[pu.ppage == 2u ? pu.lmxc & 1u : pu.ppage & 1u];
    if (pu.ppage == 2u) {                        /* (0.70) la matriz */
        if (F->depth)
            pb_num(F->depth, dp);
        else
            strcpy(dp, "no");
        L[0] = (pb_slot){"LFO", (pu.lmxc & 1u) ? "LFO 2" : "LFO 1", 0};
        L[1] = (pb_slot){"Channel", PB_LMX_RN[pu.mxr % 4u], 0};
        L[2] = (pb_slot){"Depth", dp, 0};
        L[3] = (pb_slot){"Dest.", pb_ldest_name(F), 0};
        return;
    }
    L[0] = (pb_slot){"Shape", PB_LSHAPE[F->shape % 5u], 0};   /* (Port 34, v4.65) K1 fijo: la forma en los dos grupos */
    if (g) {
        L[1] = (pb_slot){"Channels", pb_ltgt_name(F->tgt), 0};
        L[2] = (pb_slot){"Phase", pb_lsync_name(F), 0};
        L[3] = (pb_slot){"", "", 0};
        return;
    }
    if (F->depth)
        pb_num(F->depth, dp);
    else
        strcpy(dp, "no");                        /* (v4.65) off → no */
    L[1] = (pb_slot){"Rate", PB_LRATE[F->rate % PB_NLRATE], 0};
    L[2] = (pb_slot){"Depth", dp, 0};
    L[3] = (pb_slot){"Dest.", pb_ldest_name(F), 0};
}
static uint8_t pb_wrapu(uint32_t v, int32_t d, uint32_t n) { return (uint8_t)((((int32_t)v + d) % (int32_t)n + (int32_t)n) % (int32_t)n); }
static void pb_lfo_turn(uint32_t k, int32_t d, uint32_t g)
{
    pb_lfoset *F = &pb_lfo[pu.ppage == 2u ? pu.lmxc & 1u : pu.ppage & 1u];
    int32_t s = d > 0 ? 1 : -1;
    if (pu.ppage == 2u) {                        /* (0.70) la matriz: K1 la LFO, K2 el canal, K3 prof., K4 destino */
        if (k == 1u)
            pu.lmxc = (uint8_t)clamp((int32_t)(pu.lmxc & 1u) + s, 0, 1);
        else if (k == 2u)
            pu.mxr = (uint8_t)clamp((int32_t)(pu.mxr % 4u) + s, 0, 3);
        else if (k == 3u)
            F->depth = (uint8_t)clamp((int32_t)F->depth + d * (pb_sel_held() ? 1 : 5), 0, 100);
        else if (k == 4u)
            F->dest = pb_wrapu(F->dest, s, PB_NLD);
        return;
    }
    if (g && k != 1u) {                          /* (v4.65) K1 sigue siendo la forma */
        if (k == 2u) {                           /* (0.70) los de uno y todos, en loop (otras: en la matriz) */
            uint32_t i = 0;
            while (i < 5u && PB_LTGT_M[i] != (F->tgt & PB_LT_ALL))
                i++;
            F->tgt = PB_LTGT_M[i < 5u ? pb_wrapu(i, s, 5u) : 0u];
        }
        else if (k == 3u)
            F->sync = pb_wrapu(F->sync, s, 3u);
        return;
    }
    if (k == 1u)
        F->shape = pb_wrapu(F->shape, s, 5u);
    else if (k == 2u)
        F->rate = (uint8_t)clamp((int32_t)F->rate + s, 0, (int32_t)PB_NLRATE - 1);
    else if (k == 3u)
        F->depth = (uint8_t)clamp((int32_t)F->depth + d * (pb_sel_held() ? 1 : 5), 0, 100);
    else if (k == 4u)
        F->dest = pb_wrapu(F->dest, s, PB_NLD);
}

/* ------------------------------------------------------------------- FX --- */
/* FX como el prototipo (drawDly, drawRvb, drawMod, drawMst): arriba un dibujo de lo que hace, abajo los envíos de cada
 * instrumento (barras; SELECT 2 los mueve). P1 delay · P2 reverb · P3 modulación · P4 master */
static float pb_fexp2(float x);
static float pb_fsqrt(float x);
static float pb_flog2(float x)                   /* log2, para el dibujo (±0.01) */
{
    union { float f; uint32_t u; } v = {x};
    float e = (float)((int32_t)((v.u >> 23) & 255u) - 127), m;
    v.u = (v.u & 0x007FFFFFu) | 0x3F800000u;     /* 1..2 */
    m = v.f - 1.0f;
    return e + m * (1.3465f - 0.3465f * m);
}
static void pb_fx_plot(int32_t x0, int32_t y0, int32_t w, int32_t h) { cv_rect(x0, y0, w, h, PB_RGB(0x18, 0x18, 0x1a)); }
/* (Port 34, v4.65) los cuatro instrumentos y su envío a este efecto; en el grupo de envíos, el elegido (K2) en negrita,
 * y su barra en blanco al moverla (K3) */
/* (0.68) FX P6, la matriz de envíos: filas los canales (acordes, bajo, batería, melodía: el loop la sigue), columnas
 * los efectos. Cada casilla es el envío de Skiff de esa pista (P_DLY, P_REV, P_CHOR). Congelada la reverb, su columna
 * es lo que mandaban (vuelve al soltarla). El bajo con los acordes no tiene pista propia: su fila, con candado */
#define PB_SMX_R 4u
#define PB_SMX_C 3u
static const uint8_t PB_SMX_TRK[PB_SMX_R] = {PB_CHORD_TRK, PB_BASS_TRK, PB_DRUM_TRK, PB_MEL_TRK},
                     PB_SMX_FRZ[PB_SMX_R] = {0, 3, 2, 1}, PB_SMX_ID[PB_SMX_C] = {P_DLY, P_REV, P_CHOR};
static const char *const PB_SMX_RN[PB_SMX_R] = {"chords", "bass", "drums", "melody"},
                         *const PB_SMX_CN[PB_SMX_C] = {"delay", "reverb", "mod."};
static int16_t pb_smx_mem[PB_SMX_R][PB_SMX_C];    /* lo que mandaba antes de apagarla (OCT+ la vuelve a prender) */
static int pb_smx_lock(uint32_t r) { return r == 1u && !pb_bsep; }
static int16_t *pb_smx_ref(uint32_t r, uint32_t c)
{
    r %= PB_SMX_R;
    c %= PB_SMX_C;
    if (c == 1u && pb_frz.on)
        return &pb_frz.send[PB_SMX_FRZ[r]];
    return &trk[PB_SMX_TRK[r]].p[PB_SMX_ID[c]];
}
static void pb_smx_set(uint32_t r, uint32_t c, int32_t v)
{
    *pb_smx_ref(r, c) = (int16_t)clamp(v, 0, 127);
    if (r == 1u)
        pb_bsend_own = 1;
}
static void pb_smx_toggle(void)                   /* OCT+: apagada ↔ lo que mandaba (o la mitad) */
{
    uint32_t r = pu.mxr % PB_SMX_R, c = pu.mxc % PB_SMX_C;
    int16_t *v = pb_smx_ref(r, c);
    char t[48];
    if (pb_smx_lock(r)) {
        pb_toast("the bass plays with the chords");
        return;
    }
    if (*v) {
        pb_smx_mem[r][c] = *v;
        pb_smx_set(r, c, 0);
    } else
        pb_smx_set(r, c, pb_smx_mem[r][c] ? pb_smx_mem[r][c] : 64);
    strcpy(t, PB_SMX_RN[r]);
    strcat(t, " → ");
    strcat(t, PB_SMX_CN[c]);
    strcat(t, *v ? ": yes" : ": no");
    pb_toast(t);
}
static void pb_smx_turn(uint32_t k, int32_t d)
{
    uint32_t r = pu.mxr % PB_SMX_R, c = pu.mxc % PB_SMX_C;
    if (k == 1u)
        pu.mxc = (uint8_t)clamp((int32_t)c + d, 0, PB_SMX_C - 1);
    else if (k == 2u)
        pu.mxr = (uint8_t)clamp((int32_t)r + d, 0, PB_SMX_R - 1);
    else if (k == 3u && !pb_smx_lock(r))
        pb_smx_set(r, c, *pb_smx_ref(r, c) + d * (pb_sel_held() ? 1 : 4));
}
static uint32_t pb_smx_pct(int32_t v) { return (uint32_t)(clamp(v, 0, 127) * 100 + 63) / 127u; }
static void pb_smx_legend(pb_slot *L)
{
    static char v[8];
    uint32_t r = pu.mxr % PB_SMX_R, c = pu.mxc % PB_SMX_C;
    if (pb_smx_lock(r))
        strcpy(v, "—");
    else {
        pb_num(pb_smx_pct(*pb_smx_ref(r, c)), v);
        strcat(v, "%");
    }
    L[0] = (pb_slot){"Effect", PB_SMX_CN[c], 0};
    L[1] = (pb_slot){"Channel", PB_SMX_RN[r], 0};
    L[2] = (pb_slot){"Send", v, (uint8_t)pb_smx_lock(r)};
}
static void pb_draw_sendmx(void)
{
    uint32_t r, c, sr = pu.mxr % PB_SMX_R, sc = pu.mxc % PB_SMX_C;
    int32_t x0 = 84, cw = 50, y0 = 34, rh = 28;
    char b[48];
    pb_head("FX", "sends", 0, PB_GRAY);
    for (c = 0; c < PB_SMX_C; c++)
        pb_text(x0 + (int32_t)c * cw + cw / 2, y0 + 10, &AF_S, PB_SMX_CN[c], c == sc ? PB_INK : PB_GRAY, PB_BG, 'c');
    for (r = 0; r < PB_SMX_R; r++) {
        int32_t y = y0 + 16 + (int32_t)r * rh;
        uint32_t lk = (uint32_t)pb_smx_lock(r);
        pb_text(8, y + 18, r == sr ? &AF_M : &AF_S, PB_SMX_RN[r], r == sr ? PB_INK : PB_GRAY, PB_BG, 'l');
        for (c = 0; c < PB_SMX_C; c++) {
            int32_t x = x0 + (int32_t)c * cw, v = *pb_smx_ref(r, c), on = r == sr && c == sc;
            uint16_t bg = on ? PB_SELBG : PB_RGB(0x18, 0x18, 0x1a);
            cv_rect(x + 2, y + 2, cw - 4, rh - 4, bg);
            if (lk) {
                pb_text(x + cw / 2, y + 18, &AF_S, "—", PB_GRAY, bg, 'c');
                continue;
            }
            if (v > 0) {
                cv_rect(x + 4, y + rh - 7, (cw - 8) * clamp(v, 0, 127) / 127, 3, c == 1u && pb_frz.on ? PB_GRAY : PB_ACC);
                pb_num(pb_smx_pct(v), b);
                pb_text(x + cw / 2, y + 17, &AF_S, b, on ? 0xFFFFu : PB_INK, bg, 'c');
            } else
                pb_text(x + cw / 2, y + 17, &AF_S, "·", PB_GRAY, bg, 'c');
        }
    }
    strcpy(b, PB_SMX_RN[sr]);
    if (sr == 3u)
        strcat(b, " (and the loop)");
    strcat(b, " → ");
    strcat(b, PB_SMX_CN[sc]);
    if (sc == 1u && pb_frz.on)
        strcat(b, " · frozen");
    pb_clip(8, 180, &AF_S, pb_smx_lock(sr) ? "the bass plays with the chords" : b, PB_GRAY, PB_BG, 224);
    pb_hint("OCT+ on or off · K3 how much", PB_GRAY);
}
/* (Port 34, v4.65) los cuatro instrumentos y su envío a este efecto; (0.68) sólo para ver: se cambian en P6 */
static void pb_fx_sends(uint32_t id, int32_t y)
{
    uint32_t i, c = id == P_DLY ? 0u : id == P_REV ? 1u : 2u;
    for (i = 0; i < PB_SMX_R; i++) {
        int32_t x = 8 + (int32_t)i * 57, w = 52, v = pb_smx_lock(i) ? 0 : *pb_smx_ref(i, c);
        pb_text(x, y, &AF_S, PB_SMX_RN[i], PB_GRAY, PB_BG, 'l');
        cv_rect(x, y + 4, w, 4, PB_LINE);
        cv_rect(x, y + 4, w * clamp(v, 0, 127) / 127, 4, PB_ACC);
    }
}
static float pb_rev_sec(int32_t size) { return 0.5f * pb_fexp2((float)size * 0.0333f); }   /* HALL: 0.5 s .. 4 s a 90 .. 9 s */
static void pb_filt_plot(uint32_t ti, int32_t x0, int32_t y0, int32_t w, int32_t h);
static void pb_draw_fx(void)
{
    uint32_t pg = pu.ppage % 6u, k;
    int32_t x0 = 8, y0 = 26, w = 224, h = 96;
    char b[48], n[12];
    const pb_ppage *G = pb_pp();
    if (pg == 5u) {                              /* (0.68) la matriz de envíos */
        pb_draw_sendmx();
        return;
    }
    strcpy(b, G->name);
    if (pg != 3u) {                              /* (0.62) el filtro: de cuál instrumento */
        pb_ps_text(&G->s[0][0], n);
        strcat(b, " · ");
        strcat(b, n);
    }
    pb_head("FX", b, 0, PB_GRAY);
    pb_fx_plot(x0, y0, w, h);
    if (pg == 0u) {                              /* delay: los ecos en 4 negras */
        uint32_t bs = beat_samples(), ds = delay_samples(), pp = song.g[G_DMODE] == DM_PING;
        float a = 0.7f, fb = (float)song.g[G_DFDBK] / 128.0f * 0.9f, span = 4.0f * (float)bs;
        for (k = 0; k <= 4u; k++)
            cv_rect(x0 + (int32_t)k * (w - 1) / 4, y0, 1, h, PB_LINE);
        cv_rect(x0 + 2, y0 + 8, 4, h - 16, PB_INK);
        for (k = 1; (float)(ds * k) < span && a > 0.01f && k < 64u; k++, a *= fb) {
            int32_t x = x0 + 2 + (int32_t)((float)(ds * k) / span * (float)w), hh = (int32_t)((float)(h - 16) * (a * 1.2f > 1.0f ? 1.0f : a * 1.2f) * (pp ? 0.5f : 1.0f));
            int32_t yb = pp ? ((k & 1u) ? y0 + h / 2 : y0 + h - 8) : y0 + h - 8;
            cv_rect(x, yb - hh, 4, hh, ux_mix(PB_LINE, pb_fxs[0] == 3 ? PB_RGB(0xC9, 0xA3, 0x6A) : PB_ACC,
                                              (int32_t)(35.0f + 65.0f * (a / 0.7f > 1.0f ? 1.0f : a / 0.7f))));
        }
        if (pp) {
            pb_text(x0 + w - 8, y0 + 14, &AF_S, "L", PB_GRAY, PB_BG, 'c');
            pb_text(x0 + w - 8, y0 + h / 2 + 14, &AF_S, "R", PB_GRAY, PB_BG, 'c');
        }
        pb_num(ds * 1000u / 44100u, b);
        strcat(b, " ms at ");
        pb_num(pb.song.bpm, n);
        strcat(b, n);
        strcat(b, " BPM");
        if (pb_fxs[0] == 3)
            strcat(b, " · tape: wow and saturation");
        pb_text(8, 140, &AF_S, b, PB_GRAY, PB_BG, 'l');
        pb_fx_sends(P_DLY, 160);
        pb_hint("sends: FX P6", PB_GRAY);
    } else if (pg == 1u) {                       /* reverb: la cola en 10 s */
        int32_t sz = pb_frz.on ? pb_frz.size : song.g[G_RSIZE], top = h - 20, i, bri = 30 + 70 * (127 - song.g[G_RDAMP]) / 127;
        float sec = pb_rev_sec(sz), tail = pb_frz.on ? 10.0f : sec, pre = (float)pb_fxs[3] * 0.0018f;
        for (i = 1; i < 10; i++)
            cv_rect(x0 + i * w / 10, y0, 1, h, PB_LINE);
        cv_rect(x0 + 2, y0 + 8, 3, h - 16, PB_INK);
        for (i = 0; i < w - 6; i++) {
            float t = (float)i / (float)(w - 6) * 10.0f - pre, u = t / tail;
            int32_t hh;
            if (t < 0.0f)
                continue;
            if (u >= 1.0f)
                break;
            hh = pb_frz.on ? top * 6 / 10 : (int32_t)((float)top * (1.0f - u) * (1.0f - u) * (1.0f - u));
            cv_rect(x0 + 5 + i, y0 + h - 8 - hh, 1, hh, ux_mix(PB_BG, pb_fxs[1] == 3 ? PB_RGB(0x9A, 0xD8, 0xF0) : PB_ACC, bri));
        }
        if (pb_frz.on)
            strcpy(b, "frozen · SEL + FX releases it");
        else {
            int32_t ds = (int32_t)(sec * 10.0f + 0.5f);
            strcpy(b, "tail ");
            pb_num((uint32_t)(ds / 10), n);
            strcat(b, n);
            if (ds < 100) {
                strcat(b, ",");
                pb_num((uint32_t)(ds % 10), n);
                strcat(b, n);
            }
            strcat(b, " s");
            if (pb_fxs[1] == 3)
                strcat(b, " · up an octave");
        }
        pb_text(8, 140, &AF_S, b, pb_frz.on ? PB_ACC : PB_GRAY, PB_BG, 'l');
        pb_fx_sends(P_REV, 160);
        pb_hint("sends: FX P6 · SEL+FX freezes", PB_GRAY);
    } else if (pg == 2u) {                       /* modulación: la onda que mueve el retardo */
        static const char *const D[4] = {"a voice that drifts and returns", "feedback makes the whistle",
                                         "sweeps phases: a hollow swirl", "three voices, to the sides"};
        float cyc = 1.0f + (float)song.g[G_CRATE] / 127.0f * 8.0f, amp = (float)(h / 2 - 10) * (0.15f + 0.85f * (float)song.g[G_CDEPTH] / 127.0f);
        int32_t i, py = 0;
        for (i = 0; i <= w - 2; i++) {
            float x = (float)i / (float)w * cyc;
            int32_t y = y0 + h / 2 - (int32_t)((float)sine_i((uint32_t)((x - (float)(int32_t)x) * 4294967295.0f)) / 32767.0f * amp);
            if (i)
                pb_line2(x0 + i - 1, py, x0 + i, y, pb_hot(2) || pb_hot(3) ? PB_HOTC : PB_ACC);
            py = y;
        }
        if (pb_fxs[2] == 3)                      /* ensamble: otra voz, a un tercio */
            for (i = 0; i <= w - 2; i++) {
                float x = (float)i / (float)w * cyc + 0.3333f;
                int32_t y = y0 + h / 2 - (int32_t)((float)sine_i((uint32_t)((x - (float)(int32_t)x) * 4294967295.0f)) / 32767.0f * amp);
                if (i)
                    pb_line2(x0 + i - 1, py, x0 + i, y, PB_RGB(0x8F, 0x7D, 0xE0));
                py = y;
            }
        pb_text(8, 140, &AF_S, D[pb_fxs[2] & 3], PB_GRAY, PB_BG, 'l');
        pb_fx_sends(P_CHOR, 160);
        pb_hint("sends: FX P6", PB_GRAY);
    } else if (pg == 3u) {                       /* master: la respuesta (filtro DJ y brillo) */
        float lp = pb_mst[0] < 0 ? 20000.0f * pb_fexp2((float)-pb_mst[0] / 50.0f * -7.4f) : 20000.0f,
              hp = pb_mst[0] > 0 ? 10.0f * pb_fexp2((float)pb_mst[0] / 50.0f * 8.64f) : 10.0f, Q = pb_mst[0] > 3 || pb_mst[0] < -3 ? 4.0f : 0.7f;
        int32_t i, py = 0;
        static const int32_t F[3] = {100, 1000, 10000};
        for (i = 0; i < 3; i++)
            cv_rect(x0 + (int32_t)(pb_flog2((float)F[i] / 20.0f) / 9.966f * (float)w), y0, 1, h, PB_LINE);
        for (i = 0; i <= w - 2; i++) {
            float f = 20.0f * pb_fexp2((float)i / (float)w * 9.966f), r1 = f / lp, r2 = f / hp, m, db, y;
            m = 1.0f / pb_fsqrt((1.0f - r1 * r1) * (1.0f - r1 * r1) + (r1 / Q) * (r1 / Q));
            m *= r2 * r2 / pb_fsqrt((1.0f - r2 * r2) * (1.0f - r2 * r2) + (r2 / Q) * (r2 / Q));
            if (f > 4000.0f)
                m *= pb_fexp2((float)pb_mst[3] / 50.0f);   /* ±6 dB */
            db = m > 1e-6f ? 6.0206f * pb_flog2(m) : -120.0f;
            db = db < -36.0f ? -36.0f : db > 18.0f ? 18.0f : db;
            y = (float)(y0 + 6) + (18.0f - db) / 54.0f * (float)(h - 12);
            if (i)
                pb_line2(x0 + i - 1, py, x0 + i, (int32_t)y, pb_hot(1) ? PB_HOTC : PB_ACC);
            py = (int32_t)y;
        }
        pb_text(8, 140, &AF_S, "on the whole mix, at the end", PB_GRAY, PB_BG, 'l');
        for (i = 0; i < 2; i++) {
            int32_t x = 8 + i * 114, v = pb_mst[1 + i];
            pb_text(x, 160, &AF_S, i ? "compression" : "saturation", pb_hot((uint32_t)i + 2u) ? PB_ACC : PB_GRAY, PB_BG, 'l');
            cv_rect(x, 164, 108, 4, PB_LINE);
            cv_rect(x, 164, 108 * v / 100, 4, pb_hot((uint32_t)i + 2u) ? PB_HOTC : PB_ACC);
        }
        pb_hint("K1 ← low-pass · high-pass →", PB_GRAY);
    } else {                                     /* (0.62) el filtro del instrumento (antes en EDIT) y su drive */
        uint32_t ti = pb_ins_trk(pu.filti & 1u);
        pb_filt_plot(ti, x0, y0, w, h);
        pb_tp_text(ti, P_DIST, n);
        strcpy(b, "drive ");
        strcat(b, n);
        pb_text(8, 140, &AF_S, b, pb_grp() == 1u && pb_hot(2u) ? PB_ACC : PB_GRAY, PB_BG, 'l');
        pb_hint(pb_grp() ? "saturation · SELECT filter" : "after the sound · SELECT drive", PB_GRAY);
    }
}



static void pb_filt_start(uint32_t ti)       /* el filtro se enciende al tocarlo: abierto, sin resonancia, pasa bajos */
{
    track_t *t = &trk[ti];
    if (pb_filt_on(ti))
        return;
    t->p[P_ITYPE] = IT_FILTER;
    t->p[P_IA] = 127;
    t->p[P_IB] = 0;
    t->p[P_IC] = 0;
}
static void pb_filt_text(uint32_t ti, uint32_t k, char *b)
{
    if (k == 3u)
        pb_tp_text(ti, P_DIST, b);
    else if (k == 0u)
        strcpy(b, PB_FTYPE[pb_filt_on(ti) ? pb_ftype(ti) : 0u]);
    else if (!pb_filt_on(ti))
        strcpy(b, k == 1u ? "open" : "0%");
    else
        pb_tp_text(ti, k == 1u ? P_IA : P_IB, b);
}
static void pb_filt_turn(uint32_t ti, uint32_t k, int32_t d)   /* (0.62) 0 tipo, 1 corte, 2 resonancia, 3 drive */
{
    if (k == 3u) {
        pb_tp_turn(ti, P_DIST, d);
        return;
    }
    pb_filt_start(ti);                            /* el filtro se enciende al tocarlo */
    if (!k)
        trk[ti].p[P_IC] = PB_FSHAPE[clamp((int32_t)pb_ftype(ti) + (d > 0 ? 1 : -1), 0, 2)];
    else
        pb_tp_turn(ti, k == 1u ? P_IA : P_IB, d);
}
/* una barra vertical (v4.65: sin rótulo abajo, el pie lo dice; la que se mueve, en blanco); fac: dónde estaba de
 * fábrica (una marca gris al lado), o −1 */
static void pb_vbar_c(int32_t cx, uint32_t pct, int32_t fac, uint16_t c)
{
    int32_t top = 88, bot = 166, y = bot - (int32_t)(pct > 100u ? 100u : pct) * (bot - top) / 100;
    cv_rect(cx - 1, top, 2, bot - top, PB_RGB(0x2c, 0x2c, 0x2a));
    cv_rect(cx - 5, y, 10, bot - y, c);
    cv_rect(cx - 13, y - 1, 26, 3, c);
    if (fac >= 0 && fac != (int32_t)pct)
        cv_rect(cx + 15, bot - (fac > 100 ? 100 : fac) * (bot - top) / 100 - 1, 6, 2, PB_GRAY);
}
static int32_t pb_lg2q8(uint32_t v)          /* log2 en Q8 (la mantisa, lineal) */
{
    int32_t n = 0;
    while ((v >> n) > 1u)
        n++;
    return n * 256 + (int32_t)(((v << 8) >> n) - 256u);
}
/* la curva del filtro (filterPlot): 20 Hz a 20 kHz, −36 a +18 dB; un esbozo (12 dB por octava y la resonancia como
 * un pico en el corte), no la respuesta exacta de fx.c */
static void pb_filt_plot(uint32_t ti, int32_t x0, int32_t y0, int32_t w, int32_t h)
{
    static const uint16_t GRID[3] = {100, 1000, 10000};
    int32_t on = pb_filt_on(ti), lg20 = pb_lg2q8(20), oct = pb_lg2q8(20000) - lg20;
    int32_t xc = (pb_lg2q8(on ? CUTOFF_HZ[trk[ti].p[P_IA] & 127] : 20000u) - lg20) * w / oct;
    int32_t pk = on ? trk[ti].p[P_IB] * 15 * 256 / 127 : 0, ty = on ? (int32_t)pb_ftype(ti) : 0, x, py = -1, i;
    cv_rect(x0, y0, w, h, PB_RGB(0x18, 0x18, 0x1a));
    for (i = 0; i < 3; i++)
        cv_rect(x0 + (pb_lg2q8(GRID[i]) - lg20) * w / oct, y0, 1, h, PB_RGB(0x2c, 0x2c, 0x2a));
    for (x = 0; x < w; x++) {
        int32_t o = (x - xc) * oct / w, ao = o < 0 ? -o : o, db, y;   /* octavas desde el corte, Q8 */
        db = ty == 0 ? (o > 0 ? -12 * o : 0) : ty == 2 ? (o < 0 ? 12 * o : 0) : -6 * ao;
        if (ao < 128)
            db += pk * (128 - ao) / 128;
        db = db < -36 * 256 ? -36 * 256 : db > 18 * 256 ? 18 * 256 : db;
        y = y0 + 6 + (18 * 256 - db) * (h - 12) / (54 * 256);
        if (py < 0)
            py = y;
        cv_rect(x0 + x, y < py ? y : py, 1, (y < py ? py - y : y - py) + 2,
                pu.scr == PB_PAR && pb_grp() == 0u && (pb_hot(2u) || pb_hot(3u) || pb_hot(4u)) ? PB_HOTC : PB_ACC);   /* (v4.65) */
        py = y;
    }
}
static void pb_fac_take(uint32_t d)
{
    uint32_t ti = pb_ins_trk(d), me = pb_mac_eng(ti), k;
    for (k = 0; k < 4u; k++)
        pb_fac[d][k] = (int16_t)pb_mac_get(ti, PB_MAC_ID[me][k]);   /* (Port 36) también las propias */
}
static int pb_edited(uint32_t d)
{
    uint32_t ti = pb_ins_trk(d), me = pb_mac_eng(ti), k;
    for (k = 0; k < 4u; k++)
        if (pb_mac_get(ti, PB_MAC_ID[me][k]) != pb_fac[d][k])
            return 1;
    return 0;
}
static void pb_fac_restore(uint32_t d)
{
    uint32_t ti = pb_ins_trk(d), me = pb_mac_eng(ti), k;
    for (k = 0; k < 4u; k++)
        pb_mac_put(ti, PB_MAC_ID[me][k], pb_fac[d][k]);
}
static void pb_kit_step(int32_t d)           /* (0.62) K2 / PRESETS en la batería: estilo, acústica … tambores, en loop; se escucha */
{
    uint32_t ds = pb.song.part[pb.part].drum & PV_DRUM_STYLE;
    char t[40];
    pb_kit = (uint8_t)((((int32_t)pb_kit + d) % (int32_t)(PV_NKIT + 1) + (int32_t)(PV_NKIT + 1)) % (int32_t)(PV_NKIT + 1));
    pb_drum_kit(ds ? ds : 1u);
    pb_audition(ds ? ds : 1u, pb.song.part[pb.part].dseed, 0);
    strcpy(t, "drums: ");
    strcat(t, pb_kit ? PB_KITS[pb_kit - 1u] : "the style's");
    pb_toast(t);
}
/* (0.62) EDIT, el mezclador: los cinco canales (como la mezcla de antes) y SELECT elige uno: K1 su volumen, K2–K4 su
 * sonido (las tres primeras macros; la batería: kit, tono, caída; el loop, sólo el volumen). Arriba, su sonido; PRESETS y
 * ALGORITHM lo cambian. La barra va de apagada (abajo) a +6 dB; la marca gris, 0 dB (lo de fábrica) */
static uint32_t pb_mx_pct(int32_t o)
{
    return o == PB_MX_OFF ? 0u : (uint32_t)clamp((o - PB_MX_MIN + 1) * 100 / (PB_MX_MAX - PB_MX_MIN + 1), 0, 100);
}
static const char *const PB_MX_NM[PB_NMX] = {"chords", "bass", "drums", "loop", "melody"};
static void pb_mx_sound(uint32_t c, char *b, uint32_t n)   /* el sonido del canal, en una línea */
{
    b[0] = 0;
    if (c == PB_MX_DRUM) {
        uint32_t ds = pb.song.part[pb.part].drum & PV_DRUM_STYLE;
        strcpy(b, PB_KITS[pb_kit_now(ds)]);
        if (!pb_kit)
            strcat(b, " · the style's");
    } else if (c == PB_MX_LOOP)
        strcpy(b, "the melody's sound");
    else if (c == PB_MX_BASS) {
        if (pb_bas_pre()->eng == PB_BASS_CHORDS)
            strcpy(b, "plays with the chords");
        else {
            strcpy(b, PB_BFAMS[pb_bas.fam % PB_NBFAM].name);
            strcat(b, " · ");
            strncat(b, pb_bas_name(), n - strlen(b) - 1u);
        }
    } else {
        uint32_t d = c == PB_MX_MEL ? 1u : 0u;
        strcpy(b, PB_FAMS[pb_ins_fam(d)].name);
        strcat(b, " · ");
        strncat(b, pb_snd_preset_name(d), n - strlen(b) - 2u);
        if (pb_edited(d))
            strcat(b, "*");
    }
}
static void pb_draw_edit(void)
{
    static const int16_t X[PB_NMX] = {28, 74, 120, 166, 212};
    uint32_t sel = pu.epage % PB_NMX, c;
    char b[48];
    pb_head("EDIT", "mix", 0, PB_GRAY);   /* el canal va en el tag */
    pb_mx_sound(sel, b, sizeof b);
    pb_clip(8, 42, &AF_S, b, PB_ACC, PB_BG, 224);
    for (c = 0; c < PB_NMX; c++) {
        uint32_t on = c == sel, lk = pb_mx_lock(c);
        int32_t o = pb_mx_get(c);
        uint16_t bg = on ? PB_RGB(0x24, 0x24, 0x27) : PB_BG;
        if (on)
            cv_rect(X[c] - 22, 50, 44, 120, bg);
        pb_text(X[c], 62, &AF_S, PB_MX_NM[c], on ? PB_INK : PB_GRAY, bg, 'c');
        if (lk)
            strcpy(b, "chords");
        else
            pb_mx_text(o, b);
        pb_text(X[c], 78, &AF_S, b, on && !lk ? PB_ACC : PB_GRAY, bg, 'c');
        pb_vbar_c(X[c], lk ? 0u : pb_mx_pct(o), (int32_t)pb_mx_pct(0), !on || lk ? PB_RGB(0x4a, 0x4a, 0x46)
                  : pb_hot(1u) ? 0xFFFFu : PB_ACC);
    }
    pb_hint(sel == PB_MX_LOOP ? "SELECT channel · the loop, in LOOP" : sel == PB_MX_DRUM ? "SELECT channel · PRESETS kit"
            : sel != PB_MX_BASS && pb_edited(sel == PB_MX_MEL ? 1u : 0u) ? "SELECT channel · SEL+ALGORITHM factory"
            : "SELECT channel · PRESETS sound", PB_GRAY);
}
static void pb_edit_legend(uint32_t g, pb_slot *L)
{
    static char v[4][16];
    uint32_t c = pu.epage % PB_NMX, ti = pb_ed_trk(), k, me, lk = (uint32_t)pb_mx_lock(c);
    (void)g;
    if (lk)
        strcpy(v[0], "chords");
    else
        pb_mx_text(pb_mx_get(c), v[0]);
    L[0] = (pb_slot){"Volume", v[0], (uint8_t)lk};
    if (c == PB_MX_DRUM) {                              /* kit, tono, caída */
        L[1] = (pb_slot){"Kit", pb_kit ? PB_KITS[(pb_kit - 1u) % PV_NKIT] : "Style", 0};
        for (k = 0; k < 2u; k++) {
            pb_tp_text(ti, PB_DRUM_ID[k], v[k + 2u]);
            L[k + 2u] = (pb_slot){PB_DRUM_L[k], v[k + 2u], 0};
        }
        return;
    }
    if (c == PB_MX_LOOP || lk)
        return;
    me = pb_mac_eng(ti);
    for (k = 0; k < 3u; k++) {
        pb_tp_text(ti, PB_MAC_ID[me][k], v[k + 1u]);
        L[k + 1u] = (pb_slot){PB_MAC_L[me][k], v[k + 1u], 0};
    }
}
static void pb_edit_turn(uint32_t k, int32_t d, uint32_t g)
{
    uint32_t c = pu.epage % PB_NMX, ti = pb_ed_trk();
    (void)g;
    if (k == 1u) {                                /* el volumen (con SEL, fino) */
        pb_mx_turn(c, d);
        return;
    }
    if (k < 2u || k > 4u)
        return;
    if (c == PB_MX_DRUM) {
        if (k == 2u)
            pb_kit_step(d > 0 ? 1 : -1);
        else
            pb_tp_turn(ti, PB_DRUM_ID[k - 3u], d);
        return;
    }
    if (c == PB_MX_LOOP || pb_mx_lock(c))
        return;
    pb_tp_turn(ti, PB_MAC_ID[pb_mac_eng(ti)][k - 2u], d);
}
/* (0.62) el teclado toca el canal elegido: acordes, bajo o melodía (la batería y el loop lo dejan como está). Al salir de
 * EDIT vuelve el de antes (pibot_input) */
static void pb_edit_kb(void)
{
    static const int8_t KB[PB_NMX] = {0, PB_KB_BASS, -1, -1, PB_KB_MEL};
    int8_t m = KB[pu.epage % PB_NMX];
    if (m >= 0 && pb.mel != (uint8_t)m)
        pb_set_mel((uint32_t)m);
}
static void pb_legend0(uint32_t g, pb_slot *L)
{
    static char v1[24], v2[24];   /* (0.54) v2: también un largo («12 compases», «255 corcheas») */
    uint32_t i, nt = pb.song.npart;
    for (i = 0; i < 4u; i++)
        L[i] = (pb_slot){"", "", 0};
    L[0].l = "Part";                                        /* (Port 31, v4.60) K1 con nombre: recorre las partes */
    if (pu.scr == PB_LOOP) {                                 /* (Port 30) */
        pl_legend(g, L);
        return;
    }
    if (pu.scr == PB_PAR && pu.pfam == PB_FX && pu.ppage % 6u == 5u) {   /* (0.68) la matriz de envíos */
        pb_smx_legend(L);
        return;
    }
    if (pu.scr == PB_PAR) {
        pb_par_legend(g, L);
        return;
    }
    if (pu.scr == PB_ARP) {
        pb_arp_legend(g, L);
        return;
    }
    if (pu.scr == PB_EDIT) {
        pb_edit_legend(g, L);
        return;
    }
    if (pu.scr == PB_SAVE) {                                 /* canciones, plantillas: K1 recorre */
        L[0].l = pu.spage == PB_SONGS ? "Place" : "Pick";   /* (0.73) y K2 la acción */
        if (pu.spage == PB_SONGS) {
            L[1].l = "Action";
            L[1].v = PB_SA_NAME[pu.sact % PB_NSA];
        }
        return;
    }
    if (pu.scr == PB_GLO) {                                  /* (Port 33, v4.65) de las mismas filas que la lista */
        L[0].l = "";
        pb_glo_legend(g, L);
        return;
    }
    if (pu.scr == PB_SEQ) {                                  /* la sección, un acorde o "+" */
        const pv_prog *P = &pb.song.prog[pb.sprog];
        int32_t c = pb.csel;
        if (pb.seqnew) {
            L[0].l = "";
            L[1] = (pb_slot){"Role", pv_role_label(pb.song.naming, pu.addrole), 0};
            return;
        }
        L[0].l = c == -1 ? "Section" : "Chord";
        if (c == -1) {
            uint32_t u = pb_uses(pb.sprog);
            if (g == 1u) {
                static char tq[2], tl[2];
                uint32_t all, w = pb_sec_way(pb.sprog, &all);   /* (0.66) la de todos sus acordes, o «varias» */
                tq[0] = w ? (char)('A' + w - 1u) : 0;
                tq[1] = 0;
                tl[0] = (char)('0' + PB_PL(P));
                tl[1] = 0;
                L[1] = (pb_slot){"Copy", pu.bdup ? "yes" : "no", 0};
                L[2] = (pb_slot){"Way", !all ? "mixed" : w ? tq : "—", 0};   /* (0.50; 0.54: el nombre de ARP) */
                L[3] = (pb_slot){"Bass", PB_PL(P) ? tl : "note", 0};   /* (0.60) su línea de bajo (ARP P3); (0.65) «nota» */
            }
            else if (g == 2u)
                L[1] = (pb_slot){"Delete", u ? "in use" : pu.bkill ? "yes" : "no", (uint8_t)(u ? 1 : 0)};
            else {
                pb_dur(pb_base_len(P), v1);
                L[1] = (pb_slot){"Role", pv_role_label(pb.song.naming, P->role), 0};
                L[2] = (pb_slot){"Base", v1, 0};
                L[3] = (pb_slot){"Meter", pv_meter_name(pv_pmeter(P)), 0};   /* (0.49) */
            }
            return;
        }
        if (c >= (int32_t)P->n)
            return;
        if (g == 1u) {
            static const char *const NC[PV_NNC] = {"yes", "bass", "N.C."};
            pb_cdeg(pb_seq_key(), &P->ch[c], v1);     /* (Port 40) el grado solo; y si suena */
            L[1] = (pb_slot){"Degree", v1, 0};
            L[2] = (pb_slot){"Plays", NC[pv_chord_nc(&P->ch[c])], 0};
            {                                     /* (0.50) cómo se toca: A..H o (0.66) «—», la fija */
                static char tq[2];
                uint32_t a = PB_CW(&P->ch[c]);
                tq[0] = (char)('A' + (a ? a - 1u : 0u) % PV_NARP);
                tq[1] = 0;
                L[3] = (pb_slot){"Way", a ? tq : "—", 0};
            }
        } else if (g == 2u) {
            static char tl[16];                   /* (0.60) su línea de bajo: "secc. 2", "nota" o la suya */
            pb_seq_line_name(P, &P->ch[c], tl);
            L[1] = (pb_slot){"Delete", pu.ckill ? "yes" : "no", 0};
            L[2] = (pb_slot){"Bass", tl, 0};
            L[3] = (pb_slot){"Open", P->ch[c].ext & PV_X_OPEN ? "yes" : "no", 0};   /* (0.75) */
        }
        else {
            int ty = pv_chord_type(&P->ch[c]);
            if (P->flags & PV_PG_EXACT)           /* (0.54) tiempos exactos: el largo real, como en su bloque */
                pb_dur(pv_chord_steps(pv_pmeter(P), P, (int)c), v2);
            else
                pb_mul(P->ch[c].mul, v2);
            L[1] = (pb_slot){"Dur.", v2, 0};
            L[2] = (pb_slot){"Type", ty >= 0 ? pv_type_name(ty) : "other", 0};
            L[3] = (pb_slot){"Inv.", P->ch[c].inv >= 0 && P->ch[c].inv < 4 ? PB_INV_SHORT[P->ch[c].inv] : "—", 0};
        }
        return;
    }
    if (pu.scr == PB_PIVOT) {                                /* la modulación hacia la siguiente */
        uint32_t sp = pb.part;
        pv_modspec M = pv_mod_spec(&pb.song, (int)sp);
        if (!pb_mod_active(sp))
            return;
        if (g == 1u) {
            pb_mod_txt(sp, v1);
            L[1] = (pb_slot){"Pivot", v1, 0};
            L[2] = (pb_slot){"V7", M.v7 ? "yes" : "no", 0};
            return;
        }
        L[1] = (pb_slot){"Style", PB_MSTYLE_SHORT[pb_mstyle(sp) % PV_NMS], 0};
        L[2] = (pb_slot){"Type", PB_MOD_SHORT[M.trans % PV_NTR], 0};
        if (M.trans == PV_TR_PEDAL) {
            int ped = pv_mod_pedal(&pb.song, (int)sp);
            L[3] = (pb_slot){"Pedal", ped >= 0 ? PB_NOTE[ped] : "—", 0};
        } else if (M.trans)
            L[3] = (pb_slot){"Place", PB_PLACE_SHORT[M.place % PV_NPL], 0};
        return;
    }
    if (pu.scr == PB_DRUM) {                                 /* la batería de la parte */
        uint32_t sp = pb.part, ds = pb_dstyle(sp);
        if (!ds) {
            L[1] = (pb_slot){"Style", "no", 0};
            return;
        }
        if (g == 1u) {
            L[1] = (pb_slot){"Fill", pb_dfill(sp) ? "yes" : "no", 0};
            return;
        }
        v2[0] = (char)('A' + pb.song.part[sp].dseed % 4u);
        v2[1] = 0;
        L[1] = (pb_slot){"Style", ds < sizeof PB_DRUM_SHORT / sizeof PB_DRUM_SHORT[0] ? PB_DRUM_SHORT[ds] : pv_drum_name((int)ds), 0};
        L[2] = (pb_slot){"Var.", v2, 0};
        L[3] = (pb_slot){"Energy", PB_ENERGY_NAME[pb_denergy(sp) % 3u], 0};
        return;
    }
    if (pu.row >= nt) {
        pb_add_label(v1, sizeof v1);
        L[1] = (pb_slot){"Add", v1, 0};
        return;
    }
    {
        const pv_part *pt = &pb.song.part[pu.row];
        uint8_t lk = (pt->flags & PV_PF_LOCK) != 0;
        if (g == 1u) {
            L[1] = (pb_slot){"Mode", PB_MSHORT[pt->key.mode % PV_NMODES], lk};
            L[2] = (pb_slot){"Lock", lk ? "yes" : "no", 0};
        } else if (g == 2u)
            L[1] = (pb_slot){"Delete", pu.kill ? "yes" : "no", lk};
        else {
            if (pt->loops)
                pb_num(pt->loops, v2);
            else
                memcpy(v2, "\xE2\x88\x9E", 4);
            L[1] = (pb_slot){"Section", pb.song.prog[pt->prog].name, lk};
            L[2] = (pb_slot){"Key", PB_NOTE[pt->key.tonic % 12u], lk};
            L[3] = (pb_slot){"Loops", v2, lk};
        }
    }
}
/* (0.64) el modo de REC ya no va en K4: se elige manteniendo REC (pb_draw_recmenu) */
static void pb_legend(uint32_t g, pb_slot *L) { pb_legend0(g, L); }
static int pb_shift_view(void) { return pu.sel_down && fm1_ms - pu.sel_t > 260u; }
/* SEL mantenido (shiftPanel del prototipo): qué hace SEL con cada botón; K1 "mover" donde mueve */
static void pb_shift_panel(pb_slot *L)
{
    static const char *const C[][2] = {{"PLAY", "panic"}, {"OCT", "octave mel."}, {"SAVE", "save"}, {"REC", "undo"},
                                       {"SEQ", "silence"}, {"FX", "freeze"}, {"sustain", "tonic"}};
    uint32_t i, nc = pb.mel ? 6u : 7u, nt = pb.song.npart;
    uint32_t mover = (pu.scr < PB_NSCR && pu.scr != PB_LOOP && (pu.scr != PB_HOME || pu.row < nt)) ||
                     (pu.scr == PB_SEQ && !pb.seqnew && pb.csel >= 0 && pb.csel < (int)pb.song.prog[pb.sprog].n);
    cv_rect(0, 158, 240, 49, PB_BAR);
    cv_rect(0, 158, 240, 1, PB_RGB(0x2E, 0x7D, 0x6B));
    pb_text(8, 172, &AF_M, "SEL +", PB_ACC, PB_BAR, 'l');
    pb_text(232, 172, &AF_S, pb.mel == PB_KB_BASS ? "release unused: keyboard → chords" : pb.mel ? "release unused: keyboard → bass"
            : "release unused: keyboard → melody",
            PB_GRAY, PB_BAR, 'r');
    for (i = 0; i < nc; i++) {
        int32_t x = 8 + (int32_t)(i % 3u) * 76, y = 189 + (int32_t)(i / 3u) * 14;
        x += pb_text(x, y, &AF_M, C[i][0], PB_INK, PB_BAR, 'l') + 4;
        pb_text(x, y, &AF_S, i == 1u && pb.mel == PB_KB_BASS ? "bass oct." : C[i][1], PB_GRAY, PB_BAR, 'l');
    }
    for (i = 0; i < 4u; i++)
        L[i] = (pb_slot){"", "", 0};
    if (mover)
        L[0] = (pb_slot){"move", "", 0};
}
/* la leyenda del pie y cuántos grupos hay (SELECT). (0.57) Sin nombres de grupo: decían la primera perilla del grupo,
 * no qué era el grupo, y se leían como rótulos de K2–K4 */
#define PB_MAP_N 24u                                      /* (0.78) el mapa: los controles (más abajo) */
static const char *const PB_MAP_NAME[PB_MAP_N + 1u];
static uint32_t pb_footer_legend(pb_slot *L)
{
    if (pu.map) {                                 /* (0.78) el mapa: K1 recorre los controles */
        const char *v = pu.mapc == 3u ? "ALGO" : pu.mapc == 20u ? "PLAY" : pu.mapc == 22u ? "Whites"   /* (los que no caben) */
                        : pu.mapc == 23u ? "Blacks" : pu.mapc < PB_MAP_N ? PB_MAP_NAME[pu.mapc] : "—";
        L[0] = (pb_slot){"Control", v, 0};
        L[1] = L[2] = L[3] = (pb_slot){"", "", 0};
        return 1;
    }
    pb_legend(pb_grp(), L);
    return pb_grp_count();
}
static int pb_no_knobs(const pb_slot *L, uint32_t gn)   /* (Port 33, v4.65) la página no tiene perillas: sin pie */
{
    return gn <= 1u && !L[0].l[0] && !L[1].l[0] && !L[2].l[0] && !L[3].l[0];
}
/* (Port 34, v4.65) el rótulo de una perilla: «K#» chico (AF_X) y el rótulo a su lado, centrados en cx; si no cabe en la
 * casilla (55 px) se recorta con … y se anota en pb_footlong (las pruebas lo revisan) */
static uint32_t pb_footlong;
static void pb_klabel(uint32_t i, int32_t cx, int32_t y, const char *l, const aafont_t *f, uint16_t c, uint16_t bg)
{
    char kk[3] = "K1";
    int32_t w1, w2, x1;
    kk[1] = (char)('1' + i);
    w1 = pb_w(&AF_X, kk);
    w2 = l[0] ? pb_w(f, l) : 0;
    if (w1 + 3 + w2 > 55) {
        w2 = 55 - w1 - 3;
        pb_footlong++;
    }
    x1 = l[0] ? cx - (w1 + 3 + w2) / 2 : cx - w1 / 2;
    pb_noseen = 1;
    pb_text(x1, y, &AF_X, kk, c, bg, 'l');
    pb_noseen = 0;
    if (l[0])
        pb_clip(x1 + w1 + 3, y, f, l, c, bg, w2 + 1);
}
static void pb_footer(void)
{
    pb_slot L[4];
    uint32_t i, gn = pb_footer_legend(L), gi = pb_grp(), fl = pb_hot(PB_HOT_SELECT);
    if (pb_shift_view()) {
        pb_shift_panel(L);
        gn = 1;
    } else if (pb_no_knobs(L, gn))
        return;
    if (gn > 1u) {                                    /* (0.57) una barra por grupo, a todo el ancho del pie; al girar SELECT, */
        int32_t x0 = 4, w = 231, gap = 4, sw = (w - gap * ((int32_t)gn - 1)) / (int32_t)gn;   /* las otras se aclaran */
        for (i = 0; i < gn; i++)
            cv_rect(x0 + (int32_t)i * (sw + gap), 204, i + 1u < gn ? sw : x0 + w - (x0 + (int32_t)i * (sw + gap)), 3,
                    i == gi ? PB_ACC : fl ? PB_RGB(0x5f, 0x5e, 0x5a) : PB_RGB(0x3a, 0x3a, 0x37));
    }
    cv_rect(0, 207, 240, 33, PB_BAR);
    for (i = 0; i < 4u; i++) {
        int32_t x = 4 + (int32_t)i * 58, cx = x + 28;
        uint32_t hot = L[i].l[0] && pb_hot(i + 1u);
        uint16_t bg = PB_BAR;
        if (i)
            cv_rect(x - 2, 211, 1, 25, PB_LINE);
        if (L[i].lock) {
            uint32_t f2 = pb_hot(i + 1u) && pb_lockflash();
            if (f2) {
                cv_rect(x - 1, 209, 57, 29, PB_PINK);
                bg = PB_PINK;
            }
            pb_lock(x + 2, 222, f2 ? PB_DARK : PB_GRAY);
            pb_text(cx + 6, 219, &AF_S, L[i].l, f2 ? PB_DARK : PB_GRAY, bg, 'c');
            pb_clip(cx - pb_w(&AF_M, L[i].v) / 2 < x ? x : cx - pb_w(&AF_M, L[i].v) / 2, 235, &AF_M, L[i].v,
                    f2 ? PB_DARK : PB_GRAY, bg, 54);
            continue;
        }
        if (hot) {
            cv_rect(x - 1, 209, 57, 29, PB_ACC);
            bg = PB_ACC;
        }
        if (!L[i].l[0]) {                                 /* (Port 34, v4.65) perilla sin uso: «K#» y «—» */
            pb_klabel(i, cx, 219, "", &AF_S, PB_UNUSED, bg);
            pb_text(cx, 234, &AF_M, "—", PB_UNUSED, bg, 'c');
            continue;
        }
        if (i == 0u && !L[0].v[0]) {                      /* (Port 31, v4.60) K1 que recorre: su nombre, solo y en grande */
            pb_klabel(i, cx, 227, L[0].l, &AF_M, hot ? PB_DARK : PB_GRAY, bg);
            continue;
        }
        pb_klabel(i, cx, 219, L[i].l, &AF_S, hot ? PB_DARK : PB_GRAY, bg);
        if (L[i].v[0])
            pb_clip(cx - pb_w(&AF_M, L[i].v) / 2 < x ? x : cx - pb_w(&AF_M, L[i].v) / 2, 235, &AF_M, L[i].v,
                    hot ? PB_DARK : PB_INK, bg, 54);
    }
}

/* un aviso: una línea corta sobre el pie */
static void pb_toast_draw(void)
{
    if ((int32_t)(pu.toast_until - fm1_ms) <= 0 || pb_shift_view())   /* (con SEL mantenido, el panel de SEL) */
        return;
    cv_rect(6, 186, 228, 20, PB_LINE);
    pb_clip(12, 200, &AF_S, pu.toast, PB_INK, PB_LINE, 216);
}

/* ------------------------------------------------------ cuentas de dibujo --- */
/* (hito 5) las visuales al tocar (el arte, 16 escenas) se sacaron para el FM-1: ocupaban ~11 KB de flash y 8 KB de
 * RAM y pool, y dibujaban con float por software mientras se toca. Quedan estas dos cuentas, que usan los dibujos
 * de ENV, LFO y FX */
static float pb_fsqrt(float x)
{
    union { float f; uint32_t u; } v;
    float y;
    if (x <= 0.0f)
        return 0.0f;
    v.f = x;
    v.u = 0x1FBD1DF5u + (v.u >> 1);
    y = v.f;
    y = 0.5f * (y + x / y);
    return 0.5f * (y + x / y);
}
static float pb_fexp2(float x)                   /* 2^x */
{
    int32_t i = (int32_t)(x < 0.0f ? x - 1.0f : x);
    float f = x - (float)i, p = 1.0f + f * (0.6931472f + f * (0.2402265f + f * 0.0555041f));
    for (; i > 0; i--)
        p *= 2.0f;
    for (; i < 0; i++)
        p *= 0.5f;
    return p;
}

/* ------------------------------------------------------------ ARRANQUE --- */
/* como el prototipo (drawBoot): al encender, 2,6 s del logo de πbot en fósforo, como un computador que enciende. El
 * robot línea a línea (como una impresora; los ojos parpadean), "πbot" grande, "firmware de acordes · FM-1" y
 * "> listo_". Cualquier botón, tecla o perilla lo corta y hace lo suyo. Sin el brillo difuso ni las líneas de barrido
 * del navegador (el lienzo no tiene transparencias): un borde verde oscuro hace de brillo, y el fondo va a rayas */
#define PB_BOOT_MS 2600u
static struct { uint8_t on; } pb_boot = {1};
static const char *const PB_LOGO[6] = {"      .", "   ___|___", " [=(o)=(o)=]", "    |   |", "    |   |", "   _|   |_"};
#define PB_BOOT_INK PB_RGB(0x7C, 0xFF, 0xB2)
#define PB_BOOT_GLOW PB_RGB(0x1E, 0x4A, 0x32)
#define PB_BOOT_BG PB_RGB(0x0a, 0x12, 0x0d)
static void pb_boot_end(void) { pb_boot.on = 0; }
static int pb_boot_live(void)
{
    if (!pb_boot.on)
        return 0;
    if (fm1_ms - pb_boot_t0 >= PB_BOOT_MS)
        pb_boot.on = 0;
    return pb_boot.on;
}
static void pb_boot_text(int32_t x, int32_t y, const char *s)   /* con su brillo: el mismo texto oscuro alrededor */
{
    pb_text(x - 1, y, &AF_S, s, PB_BOOT_GLOW, PB_BOOT_BG, 'l');
    pb_text(x + 1, y, &AF_S, s, PB_BOOT_GLOW, PB_BOOT_BG, 'l');
    pb_text(x, y, &AF_S, s, PB_BOOT_INK, PB_BOOT_BG, 'l');
}
static void pb_boot_ctext(int32_t x, int32_t y, const char *s)   /* centrado */
{
    pb_noseen = 1;
    pb_boot_text(x - pb_w(&AF_S, s) / 2, y, s);
    pb_noseen = 0;
}
static void pb_draw_boot(void)
{
    uint32_t t = fm1_ms - pb_boot_t0, shown = t * 9u / 1000u, i, j;
    int32_t y;
    for (y = 0; y < 240; y += 2) {               /* el fondo, a rayas */
        cv_rect(0, y, 240, 1, PB_BOOT_BG);
        cv_rect(0, y + 1, 240, 1, PB_RGB(0x06, 0x0c, 0x09));
    }
    if (shown > 6u)
        shown = 6u;
    for (i = 0; i < shown; i++) {                /* el robot, en celdas de 8 px (es dibujo de letras: va a ancho fijo) */
        const char *s = i == 2u && (t * 3u / 1000u) % 5u == 4u ? " [=(-)=(-)=]" : PB_LOGO[i];
        for (j = 0; s[j]; j++) {
            char c[2] = {s[j], 0};
            int32_t x = 52 + (int32_t)j * 8 + 4;
            if (c[0] == ' ')
                continue;
            pb_text(x - 1, 52 + (int32_t)i * 15, &AF_S, c, PB_BOOT_GLOW, PB_BOOT_BG, 'c');
            pb_text(x + 1, 52 + (int32_t)i * 15, &AF_S, c, PB_BOOT_GLOW, PB_BOOT_BG, 'c');
            pb_text(x, 52 + (int32_t)i * 15, &AF_S, c, PB_BOOT_INK, PB_BOOT_BG, 'c');
        }
    }
    if (t > 800u) {                              /* πbot: letras de píxel, de 4 px */
        uint32_t k, r, q;
        for (q = 0; q < 2u; q++)                 /* primero el brillo, después la tinta */
            for (k = 0; k < 4u; k++)
                for (r = 0; r < 7u; r++)
                    for (j = 0; j < 5u; j++)
                        if (PB_BIG[k][r] >> (4u - j) & 1u) {
                            int32_t x = 74 + (int32_t)(k * 24u + j * 4u), yy = 146 + (int32_t)r * 4;
                            if (q)
                                cv_rect(x, yy, 4, 4, PB_BOOT_INK);
                            else
                                cv_rect(x - 1, yy - 1, 6, 6, PB_BOOT_GLOW);
                        }
    }
    if (t > 1100u)                               /* (Port 33, v4.64) la firma: igual en los dos idiomas */
        pb_boot_ctext(120, 192, "Modular Formulaic Song Builder");
    if (t > 1250u)
        pb_boot_ctext(120, 205, "by CCMUTE");
    if (t > 1500u)
        pb_boot_text(50, 226, (t * 5u / 2000u) % 2u ? "> ready_" : "> ready");
}

/* ------------------------------------------------------------ el mapa --- */
/* (0.78) GLO mantenido: el FM-1 dibujado (la disposición «wide» de web/panel.js, a 21/100) y lo que hace cada control.
 * El que se aprieta o se gira se ilumina y se explica abajo, en vez de hacer lo suyo; K1 los recorre todos; las teclas
 * siguen sonando (se explican según el teclado); GLO cierra (Carlo, 2026-12-22: «tocar para saber») */
/* PB_MAP_N (arriba): los controles; PB_MAP_N mismo, la presentación */
#define PB_MAP_WK 22u
#define PB_MAP_BK 23u
#define PB_MS(v) ((int32_t)(v) * 21 / 100)
#define PB_MX0 15
#define PB_MY0 27
static const char *const PB_MAP_NAME[PB_MAP_N + 1u] = {
    "MASTER", "SELECT", "PRESETS", "ALGORITHM", "OCT\xE2\x88\x92", "OCT+", "K1", "K2", "K3", "K4",
    "FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY / STOP", "REC", "White keys", "Black keys",
    "FM-1 map"};
static const char *const PB_MAP_TXT[PB_MAP_N + 1u][2] = {
    {"Master volume of the whole FM-1.", ""},
    {"Changes the knob group (K2\xE2\x80\x93K4).", "In EDIT: picks the channel."},
    {"The sound family of the instrument", "the keyboard plays (Piano, EP, Pad\xE2\x80\xA6)."},
    {"The variant inside that sound family.", "SEL + ALGORITHM: back to factory."},
    {"Cancels or goes back.", "SEL + OCT\xE2\x88\x92: melody (or bass) octave down."},
    {"Does what the screen offers: add,", "delete, save\xE2\x80\xA6 SEL + OCT+: octave up."},
    {"First knob: rows, parts, chords.", "SEL + K1 moves the chosen one."},
    {"The footer shows what each knob does", "and its value \xC2\xB7 SEL + knob: fine steps."},
    {"The footer shows what each knob does", "and its value \xC2\xB7 SELECT: next group."},
    {"The footer shows what each knob does", "and its value \xC2\xB7 SEL + knob: fine steps."},
    {"Effects: delay, reverb, chorus, filter.", "SEL + FX: freezes the reverb."},
    {"Tap: keyboard chords \xE2\x86\x92 melody \xE2\x86\x92 bass.", "Hold: shortcuts with other buttons."},
    {"Envelopes: attack, decay, sustain", "and release of each instrument."},
    {"Modulations: two LFOs and the matrix", "of what they move."},
    {"The mixer: chords, bass, drums, loop", "and melody \xC2\xB7 SELECT picks the channel."},
    {"Settings, first steps, the keys, about.", "Hold: this map."},
    {"The song: its parts in order. Again:", "pivots, drums and the loop."},
    {"8 places for songs, and structure", "templates \xC2\xB7 SEL + SAVE: quick save."},
    {"How chords are played (ways A\xE2\x80\x93H)", "and the bass lines (P3, P4)."},
    {"Sections and their chords. Hold: the", "keys, to try another key or mode."},
    {"Plays from the chosen part; in SEQ,", "the section alone \xC2\xB7 SEL + PLAY: panic."},
    {"Tap: records where you are. Hold: pick", "what to record \xC2\xB7 SEL + REC: undo."},
    {"Each white key: a chord of the key", "(I ii iii IV V vi vii, and on up)."},
    {"With a white key: the chord's color.", "Open and sustain: a tap leaves them on."},
    {"Press or turn any control to see", "what it does \xC2\xB7 K1: all \xC2\xB7 GLO closes."}};
static const int16_t PB_MAP_KNOB[8][3] = {{105, 100, 24}, {215, 100, 24}, {105, 205, 24}, {215, 205, 24},
                                         {610, 100, 22}, {714, 100, 22}, {818, 100, 22}, {922, 100, 22}};
static const uint8_t PB_MAP_BAFTER[11] = {0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14};   /* la blanca tras la que va cada negra */
static void pb_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t dy, w;
    for (dy = -r; dy <= r; dy++) {
        for (w = r; w > 0 && w * w + dy * dy > r * r + r / 2; w--)
            ;
        cv_rect(cx - w, cy + dy, 2 * w + 1, 1, c);
    }
}
static void pb_map_box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)   /* en unidades de panel.js */
{
    int32_t X = PB_MX0 + PB_MS(x), Y = PB_MY0 + PB_MS(y), W = PB_MS(w), H = PB_MS(h);
    cv_rect(X + 1, Y, W - 2, H, c);                       /* las esquinas, apenas redondas */
    cv_rect(X, Y + 1, W, H - 2, c);
}
static void pb_draw_map(void)
{
    static const uint16_t TRAY = PB_RGB(0x1c, 0x1c, 0x1b);
    uint32_t c = pu.mapc <= PB_MAP_N ? pu.mapc : PB_MAP_N, i;
    int32_t pitch2 = (928 - 24) * 2 / 16;                 /* el paso de las teclas, en medias unidades */
    char t[48];
    pb_head("GLO", "FM-1 map", 0, PB_GRAY);
    pb_map_box(0, 0, 1000, 624, PB_LINE);                 /* el cuerpo, las bandejas, la pantalla */
    pb_map_box(50, 250, 220, 50, TRAY);
    pb_map_box(568, 160, 400, 140, TRAY);
    pb_map_box(36, 332, 928, 256, TRAY);
    pb_map_box(292, 44, 256, 256, PB_BG);
    pb_map_box(310, 62, 220, 22, PB_LINE);                /* (en la pantalla, el encabezado) */
    for (i = 0; i < 8u; i++) {                            /* las perillas: MASTER SELECT PRESETS ALGORITHM, K1..K4 */
        uint32_t id = i < 4u ? i : i + 2u;
        pb_disc(PB_MX0 + PB_MS(PB_MAP_KNOB[i][0]), PB_MY0 + PB_MS(PB_MAP_KNOB[i][1]), PB_MS(PB_MAP_KNOB[i][2]),
                c == id ? PB_ACC : PB_OFF);
    }
    pb_map_box(60, 258, 90, 34, c == 4u ? PB_ACC : PB_OFF);   /* OCT− OCT+ */
    pb_map_box(170, 258, 90, 34, c == 5u ? PB_ACC : PB_OFF);
    for (i = 0; i < 12u; i++)                             /* los botones: FX SEL ENV LFO EDIT GLO / HOME SAVE ARP SEQ PLAY REC */
        pb_map_box(582 + (int32_t)(i % 6u) * 63, 174 + (int32_t)(i / 6u) * 62, 54, 48,
                   c == 10u + i ? PB_ACC : i == 11u ? PB_RGB(0x6a, 0x2a, 0x26) : PB_OFF);
    for (i = 0; i < 16u; i++)                             /* las blancas, abajo; las negras, arriba */
        pb_map_box(36 + 12 + ((int32_t)i * 2 + 1) * pitch2 / 4 - 22, 470, 44, 108, c == PB_MAP_WK ? PB_ACC : PB_GRAY);
    for (i = 0; i < 11u; i++)
        pb_map_box(36 + 12 + ((int32_t)PB_MAP_BAFTER[i] + 1) * pitch2 / 2 - 22, 342, 44, 108, c == PB_MAP_BK ? PB_ACC : PB_OFF);
    pb_text(8, 177, &AF_M, PB_MAP_NAME[c], c < PB_MAP_N ? PB_ACC : PB_INK, PB_BG, 'l');
    if ((c == PB_MAP_WK || c == PB_MAP_BK) && pb.mel) {   /* la melodía o el bajo: las teclas son notas */
        strcpy(t, pb.mel == PB_KB_BASS ? "Bass: " : "Melody: ");
        strcat(t, !pb.lock ? "notes, as on any keyboard." : c == PB_MAP_WK ? "the scale, from the tonic." : "notes out of the scale.");
        pb_clip(8, 191, &AF_S, t, PB_INK, PB_BG, 224);
        pb_clip(8, 204, &AF_S, "SEL: chords \xE2\x86\x92 melody \xE2\x86\x92 bass.", PB_GRAY, PB_BG, 224);
        return;
    }
    pb_clip(8, 191, &AF_S, PB_MAP_TXT[c][0], PB_INK, PB_BG, 224);
    if (PB_MAP_TXT[c][1][0])
        pb_clip(8, 204, &AF_S, PB_MAP_TXT[c][1], PB_GRAY, PB_BG, 224);
}
static void pb_map_pick(uint32_t c) { pu.mapc = (uint8_t)c; }
static void pb_map_browse(int32_t d)                      /* K1: todos, en loop (la presentación no) */
{
    int32_t c = (pu.mapc < PB_MAP_N ? (int32_t)pu.mapc : d > 0 ? -1 : 0) + d;
    pu.mapc = (uint8_t)((c % (int32_t)PB_MAP_N + (int32_t)PB_MAP_N) % (int32_t)PB_MAP_N);
}
static void pb_map_open(void)
{
    pu.map = 1;
    pu.mapc = PB_MAP_N;
    pu.mapn = fm1_in.notes;
}

static int pb_rmenu_on(void);
static void pb_draw_recmenu(void);
static void pb_page(void)
{
    if (pb_boot_live()) {
        pb_draw_boot();
        return;
    }
    if (pb_rmenu_on()) {                          /* (0.64) REC mantenido: la lista */
        pb_draw_recmenu();
        pb_toast_draw();
        return;
    }
    if (pu.map) {                                 /* (0.78) GLO mantenido: el mapa */
        pb_draw_map();
        pb_footer();
        pb_toast_draw();
        pb_pet_draw();
        return;
    }
    if (pu.scr == PB_SEQ)
        pb_draw_seq();
    else if (pu.scr == PB_GLO)
        pb_draw_glo();
    else if (pu.scr == PB_EDIT)
        pb_draw_edit();
    else if (pu.scr == PB_PAR)
        pb_draw_par();
    else if (pu.scr == PB_ARP)
        pb_draw_arp();
    else if (pu.scr == PB_SAVE && pu.spage == PB_SONGS)
        pb_draw_songs();
    else if (pu.scr == PB_SAVE)
        pb_draw_tpl();
    else if (pu.scr == PB_PIVOT)
        pb_draw_pivot();
    else if (pu.scr == PB_DRUM)
        pb_draw_drum();
    else if (pu.scr == PB_LOOP)
        pb_draw_loop();
    else {
        pb_head_home();
        pb_list();
    }
    pb_footer();
    pb_toast_draw();
    pb_pet_draw();
    /* (0.58) sin el borde de la melodía de la 0.54: Carlo lo encontró confuso (había que explicarlo) */
}

#define PB_RHOLD_MS 350u
static const char *const PB_RPICK[5] = {"chords · adds", "chords · fixed", "chords · in time", "melody (in the loop)",
                                        "bass line"};
static int pb_rmenu_on(void) { return pu.rdown && !pu.rdone && fm1_ms - pu.rdown_t >= PB_RHOLD_MS; }
static void pb_draw_recmenu(void)                 /* (0.64) cinco teclas blancas, cada una con lo que graba */
{
    uint32_t i, cur = pb.rec && pu.scr == PB_SEQ ? pb.rec : pls.rec ? 4u : pb_bt.on ? 5u : 0u;   /* lo que ya graba */
    char b[40], n[4];
    pb_head("REC", "record what?", 0, PB_GRAY);
    for (i = 0; i < 5u; i++) {
        int32_t y = 30 + (int32_t)i * 32;
        cv_rect(12, y, 20, 28, 0xFFFFu);
        pb_num(i + 1u, n);
        pb_text(22, y + 20, &AF_M, n, PB_BG, 0xFFFFu, 'c');
        strcpy(b, PB_RPICK[i]);
        if (i == 4u) {
            strcat(b, " ");
            pb_num(pu.brow % PB_NFIG + 1u, b + strlen(b));
        }
        pb_text(44, y + 19, &AF_M, b, i + 1u == cur ? PB_ACC : PB_INK, PB_BG, 'l');
    }
    pb_hint("white key: records there · release REC: nothing", PB_GRAY);
}
/* lo que se ve: si nada cambió, la pantalla queda como está */
static uint32_t pb_signature(void)
{
    const pv_player *P = &pb.pl;
    uint32_t h = 2166136261u, i;
    const uint8_t *s = (const uint8_t *)&pb.song;
#define PB_MIX(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
    for (i = 0; i < sizeof pb.song; i++)
        PB_MIX(s[i]);
    if (pb_boot_live())                                   /* el arranque se anima */
        PB_MIX(0xB007u + fm1_ms / 40u);
    PB_MIX(pu.row);
    PB_MIX(pb.playing);
    {                                                     /* (0.48) el acorde del encabezado */
        char cn[24];
        if (pb_now_chord(cn))
            for (i = 0; cn[i]; i++)
                PB_MIX((uint8_t)cn[i]);
    }
    if (pb.playing) {
        PB_MIX(P->part);
        PB_MIX(P->loop);
        PB_MIX(P->idx);
        PB_MIX(P->pos);
        PB_MIX(P->in_mod);
    }
    PB_MIX(pb_hot(1) | pb_hot(2) << 1 | pb_hot(3) << 2 | pb_hot(4) << 3 | pu.hot << 4);
    PB_MIX(pb_lockflash());
    PB_MIX(pu.scr);
    PB_MIX(pb_grp());
    PB_MIX(pb.part);
    PB_MIX((int32_t)(pu.flash_until - fm1_ms) > 0);
    if (pb.playing && pu.scr == PB_DRUM)
        PB_MIX(pb.pl.lpos);
    PB_MIX(pu.kill);
    PB_MIX(pu.add);
    PB_MIX(pb.seq | pb.seqnew << 1 | pb.rec << 6 | pu.ckill << 3 | pu.bdup << 4 | pu.bkill << 5);
    PB_MIX(pb_tk.on ? (uint32_t)pb_tk.on | (uint32_t)(pb_tk.t16 + 4096) << 2 : 0u);   /* (0.52) la toma */
    PB_MIX(pb.sprog);
    PB_MIX(pb.csel);
    PB_MIX(pu.addrole);
    PB_MIX(pb.pl.solo);
    PB_MIX(pu.pfam | pu.ppage << 2 | pu.apage << 4 | (uint32_t)pu.arow << 8);   /* (0.50) la manera que se edita */
    PB_MIX(pb_aw);
    for (i = 0; i < sizeof pb_arps; i++)                  /* (0.49) las 12 maneras */
        PB_MIX(((const uint8_t *)pb_arps)[i]);
    for (i = 0; i < sizeof pb_figs; i++)                  /* (0.60) las figuras de bajo y su toma */
        PB_MIX(((const uint8_t *)pb_figs)[i]);
    PB_MIX(pb_bt.on | (uint32_t)pb_al << 2 | (uint32_t)pu.brow << 6 | (uint32_t)pu.lkill << 9 | (uint32_t)pu.bstep << 10 |
           (uint32_t)pu.lhear << 18 | (uint32_t)pu.lnew << 19 | (uint32_t)pb_hearing << 20);   /* (0.72) */
    if (pu.scr == PB_ARP && pu.apage >= 2u)          /* (0.67) el paso que suena; (0.72) también en P3 */
        PB_MIX(pa.fnote ? pa.fi : 255u);   /* (0.60) la toma, la línea que suena, la elegida */
    for (i = 0; i < sizeof pb_bt.st; i++)
        PB_MIX(pb_bt.st[i]);
    for (i = 0; i < sizeof pb_lfo; i++)
        PB_MIX(((const uint8_t *)pb_lfo)[i]);
    if (pu.scr == PB_ARP && pb.playing)
        PB_MIX(pb.chords);
    if (pu.scr == PB_PAR && pu.pfam == PB_FX) {            /* (0.68) los envíos (P6 y las barras de cada efecto) */
        uint32_t r, c;
        PB_MIX(pu.mxc | (uint32_t)pu.mxr << 2 | (uint32_t)pb_bsep << 4);
        for (r = 0; r < PB_SMX_R; r++)
            for (c = 0; c < PB_SMX_C; c++)
                PB_MIX((uint16_t)*pb_smx_ref(r, c));
    }
    if (pu.scr == PB_PAR) {                               /* los valores de la página */
        const pb_ppage *G = pb_pp();
        uint32_t g2, k2;
        const param_desc_t *dd;
        for (g2 = 0; g2 < G->ng; g2++)
            for (k2 = 0; k2 < 4u; k2++)
                if (pb_ps_on(&G->s[g2][k2]))
                    PB_MIX((uint16_t)*pb_ps_ref(&G->s[g2][k2], &dd));
        if (pu.pfam == PB_ENV)
            PB_MIX((uint16_t)pb_fenv_amt(pb_env_trk()) | (uint32_t)pu.envi << 8 | (uint32_t)pb_bas.fam << 10 | (uint32_t)pb_bas.var << 14);
        if (pu.pfam == PB_LFO)                    /* (0.70) la matriz: la casilla elegida y el candado del bajo */
            PB_MIX(pu.lmxc | (uint32_t)pu.mxr << 1 | (uint32_t)pb_bsep << 4);
        if (pu.pfam == PB_LFO && pu.ppage < 2u && pb_lfo[pu.ppage & 1u].depth)   /* el punto se mueve */
            PB_MIX((uint16_t)(pb_lf.ph[pu.ppage & 1u] >> 25) ^ (uint16_t)pb_lf.cyc[pu.ppage & 1u]);
    }
    if (pu.scr == PB_EDIT) {
        const int16_t *tp = trk[pb_ed_trk()].p;
        for (i = 0; i < P_COUNT; i++)
            PB_MIX((uint16_t)tp[i]);
        PB_MIX(pb_kit | (uint32_t)trk[pb_ed_trk()].eng_req << 4);
        for (i = 0; i < PB_NMX; i++)                      /* (Port 41) la mezcla */
            PB_MIX((uint32_t)pb_mx_get(i) & 0xFFu);
    }
    PB_MIX(pu.epage | pb_snd[0].fam << 2 | pb_snd[0].var << 6 | pb_snd[1].fam << 9 | pb_snd[1].var << 13 |
           (uint32_t)pb_bas.fam << 16 | (uint32_t)pb_bas.var << 18);
    PB_MIX(pb.mix | pb_frz.on << 2 | (uint32_t)pb_unsaved() << 3 | (uint32_t)pb_rmenu_on() << 4 | (uint32_t)pu.map << 5 |
           (uint32_t)pu.mapc << 6);   /* (0.64) la lista de REC; (0.78) el mapa */   /* (0.64) la lista de REC */
    PB_MIX(pb.mel | pb.lock << 2 | (uint32_t)(uint8_t)pb.oct << 3 | (uint32_t)pb_shift_view() << 11 |
           (uint32_t)(uint8_t)pb.boct << 12);
    PB_MIX(pu.spage | pu.scur << 2 | pu.tsel << 8 | (uint32_t)pu.sact << 16 | (uint32_t)pu.sarm << 18 | (uint32_t)pb_slot_cur << 20);
    {                                                     /* (0.73) los lugares; la tragamonedas gira */
        const uint8_t *q = (const uint8_t *)pb_slots;
        for (i = 0; i < sizeof pb_slots; i++)
            PB_MIX(q[i]);
        if (pu.scr == PB_SAVE && pb_rolling())
            PB_MIX(fm1_ms / 60u);
    }
    PB_MIX(pu.gpage | (uint32_t)(uint8_t)pu.transp << 2 | (uint32_t)pb.metro << 10 | (uint32_t)pb.countin << 11 | (uint32_t)pu.grow << 13);
    if (pu.scr == PB_GLO && pu.gpage == 2u)       /* (0.53) teclas: lo apretado se ilumina */
        PB_MIX(pb.prev);
    PB_MIX(pb_hot(PB_HOT_SELECT));
    PB_MIX(pb.lat);                                       /* (0.83) */
    PB_MIX(pb_bat.on ? pb_bat.pct + 1u : 0u);             /* (0.82) la batería */
    if (pu.scr == PB_LOOP)                                /* (Port 30) */
        PB_MIX(pl_sig());
    if ((int32_t)(pu.toast_until - fm1_ms) > 0)
        for (i = 0; pu.toast[i]; i++)
            PB_MIX(pu.toast[i]);
    else
        PB_MIX(0xA5u);
#undef PB_MIX
    return h;
}

#define PB_PET_BAND 24                                    /* la franja de la mascota: el encabezado */
static void pibot_draw(void)
{
    uint32_t sig, psig, b;
    pb_pet_tick();
    sig = pb_signature();
    psig = pb_pet_sig();
    if (pu.drawn && sig == pu.sig) {
        if (psig == pu.pet_sig || pb_boot_live())
            return;
        pu.pet_sig = psig;                                /* sólo se movió la mascota: sólo su franja */
        cv_begin(240, PB_PET_BAND, PB_BG);
        pb_page();
        cv_blit(0, 0);
        return;
    }
    pu.sig = sig;
    pu.pet_sig = psig;
    pu.drawn = 1;
    for (b = 0; b < 240u; b += PB_BAND) {
        cv_begin(240, PB_BAND, PB_BG);
        cv_oy = -(int32_t)b;
        pb_page();
        cv_oy = 0;
        cv_blit(0, b);
    }
}

/* ------------------------------------------------------------- deshacer --- */
/* SEL + REC (undoable / undo del prototipo): antes de cada cambio, la canción como estaba. Girar la misma perilla
 * (o el mismo control) seguido, dentro de 1,5 s, cuenta como un solo cambio. 8 pasos (el prototipo guarda 40: en el
 * FM-1 cada uno es una canción entera en RAM) */
#define PB_NUNDO 8u
/* (Port 30) un paso es la canción como estaba o, si fue el LOOP (una vuelta grabada, una edición), ese gajo o esa toma
 * como estaba; los dos guardan además las llaves del loop (qué gajo o toma está en qué lugar: al borrar o mover partes
 * cambian con la canción). Ocupan lo mismo: el gajo cabe donde va la canción */
typedef struct { uint8_t km, n; pl_note notes[PL_SMAX]; } pb_undo_lp;
typedef struct {
    uint8_t kind, slot;                           /* 0 la canción, 1 un gajo o toma (slot), 2 (0.61) una línea de bajo
                                                   * (slot): grabada o borrada */
    pl_key keys[PL_NSLOT];
    union { pv_song song; pb_undo_lp lp; pb_bfig line; } u;
} pb_undo_t;
static pb_undo_t pb_undo[PB_NUNDO] PB_POOL;
static pv_song pb_undo_prev PB_POOL;
static struct {
    uint8_t n, top;                               /* cuántos hay; dónde va el próximo */
    uint16_t tag, ftag, last;                     /* el control de este cuadro / del anterior / del último guardado */
    uint32_t t;
} pu_u;
static void pb_undo_clear(void)
{
    pu_u.n = 0;
    pu_u.last = 0;
    pb_undo_prev = pb.song;
    pl_keys_sync();
    pl_gc();
}
static pb_undo_t *pb_undo_push(uint32_t kind)
{
    pb_undo_t *E = &pb_undo[pu_u.top];
    pu_u.top = (uint8_t)((pu_u.top + 1u) % PB_NUNDO);
    if (pu_u.n < PB_NUNDO)
        pu_u.n++;
    E->kind = (uint8_t)kind;
    memcpy(E->keys, pl.kprev, sizeof E->keys);
    return E;
}
static pb_undo_t *pb_undo_top(void) { return pu_u.n ? &pb_undo[(pu_u.top + PB_NUNDO - 1u) % PB_NUNDO] : 0; }
/* (Port 30) el deshacer guarda el lugar s del loop: no se recoge ni se usa para otra cosa */
static int pb_undo_uses(uint32_t s)
{
    uint32_t i;
    for (i = 0; i < pu_u.n; i++) {
        const pb_undo_t *E = &pb_undo[(pu_u.top + PB_NUNDO - 1u - i) % PB_NUNDO];
        if (E->keys[s].ty != PL_FREE || (E->kind == 1u && E->slot == s))
            return 1;
    }
    return 0;
}
/* al empezar cada cuadro: si la canción (o las llaves del loop, que la siguen) cambió desde el anterior (por un control o
 * por REC), lo de antes se guarda */
static void pb_undo_frame(void)
{
    int ch = memcmp(&pb_undo_prev, &pb.song, sizeof pb.song) || pl_keys_changed();
    if (pb_tk.ustep == 2u && !pb_tk.on && !ch)    /* (0.52) la toma de REC TIEMPO terminó: un solo paso */
        pb_tk.ustep = 0;
    if (!ch)
        return;
    if (pb_tk.ustep != 2u && (pb_tk.ustep || !(pu_u.tag == pu_u.last && fm1_ms - pu_u.t < 1500u)))
        pb_undo_push(0)->u.song = pb_undo_prev;
    if (pb_tk.ustep) {
        pb_tk.ustep = pb_tk.on ? 2u : 0u;
        pu_u.last = 0;
    } else
        pu_u.last = pu_u.tag;
    pu_u.t = fm1_ms;
    pb_undo_prev = pb.song;
    pl_keys_sync();
}
/* (Port 30) antes de cambiar un gajo o una toma del loop: cómo estaba. La misma perilla sobre lo mismo, seguida (1,5 s),
 * es un solo paso; cada vuelta grabada, uno */
static void pb_undo_loop(uint32_t s, uint16_t tag)
{
    pb_undo_t *E = pb_undo_top();
    if (!(E && E->kind == 1u && E->slot == s && tag == pu_u.last && fm1_ms - pu_u.t < 1500u)) {
        E = pb_undo_push(1);
        E->slot = (uint8_t)s;
        E->u.lp.km = pl.km[s];
        E->u.lp.n = pl.n[s];
        memcpy(E->u.lp.notes, pl_notes(s), pl.n[s] * sizeof(pl_note));
    }
    pu_u.last = tag;
    pu_u.t = fm1_ms;
}
/* (0.61) antes de grabar o borrar una línea de bajo: cómo estaba (un paso) */
static void pb_undo_line(uint32_t f, const pb_bfig *was)
{
    pb_undo_t *E = pb_undo_push(2);
    E->slot = (uint8_t)(f % PB_NFIG);
    E->u.line = *was;
    pu_u.last = 0;
    pu_u.t = fm1_ms;
}
/* (0.67) al editar la línea en ARP P4: la misma perilla sobre la misma línea, seguida (1,5 s), es un solo paso */
static void pb_undo_line_k(uint32_t f, const pb_bfig *was, uint16_t tag)
{
    pb_undo_t *E = pb_undo_top();
    if (!(E && E->kind == 2u && E->slot == f % PB_NFIG && tag == pu_u.last && fm1_ms - pu_u.t < 1500u)) {
        E = pb_undo_push(2);
        E->slot = (uint8_t)(f % PB_NFIG);
        E->u.line = *was;
    }
    pu_u.last = tag;
    pu_u.t = fm1_ms;
}
static void pb_undo_do(void)
{
    char t[32] = "undone (";
    if (pb_bt.on) {                              /* (0.61) durante la toma de bajo: la cancela */
        pb_bt_cancel();
        pb_toast("take cancelled");
        return;
    }
    if (!pu_u.n) {
        pb_toast("nothing to undo");
        return;
    }
    pb_stop_now();
    pu_u.top = (uint8_t)((pu_u.top + PB_NUNDO - 1u) % PB_NUNDO);
    pu_u.n--;
    {
        const pb_undo_t *E = &pb_undo[pu_u.top];
        memcpy(pl.key, E->keys, sizeof pl.key);  /* (Port 30) las llaves del loop, como estaban */
        if (E->kind == 2u)                       /* (0.61) una línea de bajo */
            pb_figs[E->slot % PB_NFIG] = E->u.line;
        else if (E->kind) {                      /* un gajo o una toma */
            pl_set(E->slot, E->u.lp.notes, E->u.lp.n);
            pl.km[E->slot] = E->u.lp.km;
        } else
            pb.song = E->u.song;
        pl_keys_sync();
    }
    pb_undo_prev = pb.song;
    pu_u.last = 0;
    if (pb.part >= pb.song.npart)
        pb.part = (uint8_t)(pb.song.npart - 1u);
    if (pu.row > pb.song.npart)
        pu.row = pb.song.npart;
    if (pb.sprog >= pb.song.nprog)
        pb.sprog = (uint8_t)(pb.song.nprog - 1u);
    if (pb.csel > (int)pb.song.prog[pb.sprog].n)
        pb.csel = (int8_t)pb.song.prog[pb.sprog].n;
    song.g[G_BPM] = pb.song.bpm;
    pu.kill = pu.ckill = pu.bdup = pu.bkill = pu.lkill = pu.lcopy = 0;
    pb_num(pu_u.n, t + strlen(t));
    strcat(t, " more)");
    pb_toast(t);
}

/* -------------------------------------------------------------- entrada --- */
static void pb_row(uint32_t r)                    /* listRow del prototipo */
{
    uint32_t nt = pb.song.npart;
    pu.kill = 0;
    pu.row = (uint8_t)(r > nt ? nt : r);
    if (pu.row < nt)
        pb.part = pu.row;
}

static int pb_sel_held(void) { return (fm1_in.buttons >> panel.btn[B_SCL]) & 1u; }

/* (0.55) REC en SEQ: un toque lo prende en el último modo y otro lo apaga; (0.64) el modo se elige manteniendo REC
 * (REC agrega y avanza · FIJO reemplaza y se queda · TIEMPO graba cuándo se toca cada acorde). REC escribe acordes: el
 * teclado vuelve a acordes */
static void pb_rec_set(uint32_t m)
{
    pb.rec = (uint8_t)m;
    if (m)
        pb.recm = (uint8_t)m;
    if (m == PB_REC_TIME && pb.playing)
        pb_stop_now();                            /* (0.52) el próximo PLAY cuenta y graba */
    if (m && pb.csel < 0)
        pb.csel = 0;
    if (m && pb.mel) {                            /* (0.81) REC escribe acordes: si el teclado cambia, lo dice */
        pb_set_mel(0);
        pb_toast("keyboard: chords · REC on");
    }
}
/* SEQ: abrir una sección. csel: -1 la sección, n "+"; rec: escribir con el teclado (0.55: en el último modo) */
static void pb_seq_open(uint32_t prog, int32_t csel, uint32_t rec)
{
    pu.scr = PB_SEQ;
    pu.ckill = pu.bdup = pu.bkill = 0;
    pb.sprog = (uint8_t)prog;
    pb.seqnew = 0;
    pb.csel = (int8_t)csel;
    pb.rec = 0;
    pb.seq = 1;
    if (rec)
        pb_rec_set(pb_rec_mode());
}
static void pb_seq_close(void)                    /* HOME: vuelve a la canción */
{
    pb.seq = pb.rec = 0;
    pu.scr = PB_HOME;
    pu.row = pb.part;
    pu.flash_until = fm1_ms + 1400u;
    pu.kill = 0;
}

/* SEQ: K1 recorre la sección (-1), los acordes y "+"; SEL + K1 mueve el acorde. K2–K4 según el grupo (SELECT) */
static void pb_seq_turn(uint32_t k, int32_t d, uint32_t g)
{
    pv_prog *P = &pb.song.prog[pb.sprog];
    int32_t n = P->n, c = pb.csel;
    if (pb.seqnew) {
        if (k == 2u)
            pu.addrole = (uint8_t)((((int32_t)pu.addrole + d) % PV_NROLES + PV_NROLES) % PV_NROLES);
        return;
    }
    if (k == 1u && pb_sel_held() && c >= 0 && c < n) {
        int32_t j = c + (d > 0 ? 1 : -1);
        if (j >= 0 && j < n) {
            pv_chord t = P->ch[c];
            P->ch[c] = P->ch[j];
            P->ch[j] = t;
            pb.csel = (int8_t)j;
        }
        return;
    }
    if (k == 1u) {
        pb.csel = (int8_t)(((c + 1 + d) % (n + 2) + (n + 2)) % (n + 2) - 1);
        pu.ckill = pu.bdup = pu.bkill = 0;
        return;
    }
    if (c == -1) {                                /* la sección */
        if (g == 0u && k == 2u)
            pv_prog_set_role(&pb.song, pb.sprog, (uint8_t)((((int32_t)P->role + d) % PV_NROLES + PV_NROLES) % PV_NROLES));
        else if (g == 0u && k == 3u) {
            int32_t i = 0;
            while (i < PV_NBASE - 1 && PV_BASES[i] < P->base)
                i++;
            i += d;
            P->base = PV_BASES[i < 0 ? 0 : i >= PV_NBASE ? PV_NBASE - 1 : i];
        } else if (g == 0u && k == 4u) {          /* (0.49) el compás de la sección; las nuevas toman el último elegido */
            char b[64], m[64];
            P->meter = (uint8_t)(((pv_pmeter(P) + d) % PV_NMETER + PV_NMETER) % PV_NMETER);
            pb.song.meter = P->meter;
            strcpy(b, pv_meter_name(P->meter));
            if (pb_meter_mute(pb.sprog, m, 0)) {
                strcat(b, " · ");
                strncat(b, m, sizeof b - strlen(b) - 1u);
            }
            pb_toast(b);
        } else if (g == 1u && k == 2u)
            pu.bdup = d > 0;
        else if (g == 1u && k == 3u) {            /* (0.66) la manera de todos sus acordes de una vez: «—» o A..H */
            uint32_t w = (uint32_t)clamp((int32_t)pb_sec_way(pb.sprog, 0) + d, 0, PV_NARP), i;
            for (i = 0; i < P->n; i++)
                P->ch[i].arp = (uint8_t)((P->ch[i].arp & 0xF0u) | w);
        }
        else if (g == 1u && k == 4u)              /* (0.60) su línea de bajo: ninguna o 1..8 */
            P->arp = (uint8_t)(PB_PW(P) | (uint32_t)clamp((int32_t)PB_PL(P) + d, 0, PB_NFIG) << 4);
        else if (g == 2u && k == 2u) {
            if (d > 0 && pb_uses(pb.sprog))
                pu.lock_until = fm1_ms + 900u;
            else
                pu.bkill = d > 0;
        }
    } else if (c < n) {                           /* un acorde */
        pv_chord *C = &P->ch[c];
        if (g == 0u && k == 2u) {
            int32_t i = 0;
            while (i < PV_NMUL - 1 && PV_MULS[i] < C->mul)
                i++;
            i += d;
            C->mul = PV_MULS[i < 0 ? 0 : i >= PV_NMUL ? PV_NMUL - 1 : i];
        } else if (g == 0u && k == 3u) {
            int t = pv_chord_type(C);
            pv_chord_set_type(C, t < 0 ? 0 : ((t + d) % PV_NTYPES + PV_NTYPES) % PV_NTYPES);
        } else if (g == 0u && k == 4u) {
            int nt = pv_chord_ntones(C);
            C->inv = (int8_t)(((C->inv + d) % nt + nt) % nt);
        } else if (g == 1u && k == 2u) {
            C->deg = (uint8_t)((C->deg & PV_NC_BITS) | (((pv_chord_deg(C) + d) % 7 + 7) % 7));   /* (Port 40) su N.C. queda */
            C->alt = 0;
            if (C->inv >= pv_chord_ntones(C))
                C->inv = 0;
        } else if (g == 1u && k == 3u)            /* (Port 40) suena · sólo bajo · N.C. */
            pv_chord_set_nc(C, (int)clamp((int32_t)pv_chord_nc(C) + (d > 0 ? 1 : -1), PV_NC_ON, PV_NC_SIL));
        else if (g == 1u && k == 4u)              /* (0.50) cómo se toca: (0.66) «—» o una manera A..H */
            C->arp = (uint8_t)((C->arp & 0xF0u) | (uint32_t)clamp((int32_t)PB_CW(C) + d, 0, PV_NARP));
        else if (g == 2u && k == 2u)
            pu.ckill = d > 0;
        else if (g == 2u && k == 3u)              /* (0.60) su línea de bajo: la de su sección, ninguna o 1..8 */
            C->arp = (uint8_t)(PB_CW(C) | (uint32_t)clamp((int32_t)PB_CL(C) + d, 0, PB_NFIG + 1u) << 4);
        else if (g == 2u && k == 4u)              /* (0.75) voicing abierto, sin volver a grabar el acorde */
            C->ext = (uint8_t)(d > 0 ? C->ext | PV_X_OPEN : C->ext & ~PV_X_OPEN);
    }
}

/* SEQ: OCT+ crea la sección nueva, duplica, borra la sección o el acorde; OCT− cancela */
/* (0.81) OCT+ donde no hay nada que hacer: lo dice (antes, en silencio), y dónde está la octava */
static void pb_oct_none(int d)
{
    if (d > 0)
        pb_toast("nothing to do · octave: SEL + OCT+");
}
static void pb_seq_oct(int d)
{
    pv_prog *P = &pb.song.prog[pb.sprog];
    int r;
    if (pb.seqnew) {
        if (d > 0) {
            r = pv_prog_add(&pb.song, pu.addrole);
            if (r < 0)
                pb_toast("bank full (12)");
            else {
                pb.sprog = (uint8_t)r;
                pb.seqnew = 0;
                pb.csel = 0;
            }
        }
        return;
    }
    if (pb.csel == -1) {
        if (pu.bdup && d > 0) {
            r = pv_prog_variant(&pb.song, pb.sprog);
            if (r < 0)
                pb_toast("bank full (12)");
            else
                pb.sprog = (uint8_t)r;
        } else if (pu.bkill && d > 0) {
            if (pb.playing)                       /* (πbot) la audición toca esta sección: primero detenerla */
                pb_toast("stop the audition to delete");
            else if (pv_prog_delete(&pb.song, pb.sprog) < 0)
                pb_toast("in the song");
            else {
                pl_prog_gone(pb.sprog);           /* (Port 30) los gajos siguen a su sección */
                pb.sprog = (uint8_t)(pb.sprog ? pb.sprog - 1u : 0u);
            }
        } else
            pb_oct_none(d);
        pu.bdup = pu.bkill = 0;
        return;
    }
    if (pb.csel >= P->n || !pu.ckill) {
        pb_oct_none(d);
        return;
    }
    if (d > 0) {
        int32_t j;
        for (j = pb.csel; j + 1 < P->n; j++)
            P->ch[j] = P->ch[j + 1];
        P->n--;
        if (pb.csel > (int32_t)P->n - 1)
            pb.csel = (int8_t)(P->n ? P->n - 1 : 0);
    }
    pu.ckill = 0;
}

/* (0.69) GLO ajustes: K1 la fila; K2 su valor (los de sí/no cambian a cada paso). Las otras páginas: sin perillas */
static void pb_glo_turn(uint32_t k, int32_t d, uint32_t g)
{
    (void)g;
    if (pu.gpage == 2u && k == 4u) {              /* (0.79) teclas, K4: piano o la escala */
        pb.lock = d > 0;
        return;
    }
    if (pu.gpage == 2u && (k == 2u || k == 3u) && pb.part < pb.song.npart) {   /* (0.75) teclas: K2 tono, K3 modo */
        pv_part *pt = &pb.song.part[pb.part];
        if (pb_locked(pb.part))
            pu.lock_until = fm1_ms + 900u;
        else if (k == 2u)
            pt->key.tonic = (uint8_t)((((int32_t)pt->key.tonic + d) % 12 + 12) % 12);
        else
            pt->key.mode = (uint8_t)((((int32_t)pt->key.mode + d) % PV_NMODES + PV_NMODES) % PV_NMODES);
        return;
    }
    if (pu.gpage)                                 /* (v4.64) primeros pasos y acerca de: sin perillas */
        return;
    if (k == 1u) {
        pu.grow = (uint8_t)clamp((int32_t)(pu.grow % PB_GLO_N) + d, 0, PB_GLO_N - 1);
        return;
    }
    if (k != 2u)
        return;
    switch (pu.grow % PB_GLO_N) {
    case 0: {                                     /* el tempo (el rango de Skiff: 40–240) */
        int32_t b = (int32_t)pb.song.bpm + d;
        b = b < GP[G_BPM].min ? GP[G_BPM].min : b > GP[G_BPM].max ? GP[G_BPM].max : b;
        pb.song.bpm = (uint8_t)b;
        song.g[G_BPM] = (int16_t)b;
        break;
    }
    case 1:                                       /* transponer: de a un semitono */
        pv_song_transpose(&pb.song, d > 0 ? 1 : -1);
        pu.transp = (int8_t)(pu.transp + (d > 0 ? 1 : -1));
        break;
    case 2:
        pb.song.end_stop = !pb.song.end_stop;
        break;
    case 3: {                                     /* la cuenta de entrada: sin, 1 o 2 compases */
        int32_t c = (int32_t)pb.countin + d;
        pb.countin = (uint8_t)(c < 0 ? 0 : c > 2 ? 2 : c);
        break;
    }
    case 4:
        pv_song_set_naming(&pb.song, (uint8_t)((pb.song.naming + 1u) % 2u));
        break;
    case 5:                                       /* el metrónomo (pb_tick, con el clic de Skiff) */
        pb.metro = !pb.metro;
        break;
    case 6:                                       /* (0.79) las teclas de la melodía y el bajo: piano o la escala */
        pb.lock = !pb.lock;
        break;
    case 7: {
        int32_t o = pb.oct + d;
        pb.oct = (int8_t)(o < -2 ? -2 : o > 2 ? 2 : o);
        break;
    }
    default:
        break;
    }
}

/* SAVE: K1 recorre los lugares (K2 su acción) o las plantillas */
static void pb_save_turn(uint32_t k, int32_t d)
{
    if (pu.spage == PB_SONGS) {                   /* (0.73) K1 el lugar, K2 la acción */
        if (k == 1u)
            pu.scur = (uint8_t)((((int32_t)pu.scur + d) % (int32_t)PB_NSLOT + (int32_t)PB_NSLOT) % (int32_t)PB_NSLOT);
        else if (k == 2u)
            pu.sact = (uint8_t)((((int32_t)pu.sact + d) % (int32_t)PB_NSA + (int32_t)PB_NSA) % (int32_t)PB_NSA);
        pu.sarm = 0;
        return;
    }
    if (pu.spage == PB_TPL) {
        int32_t n = pv_template_count();
        if (k == 1u)
            pu.tsel = (uint8_t)((((int32_t)pu.tsel + d) % n + n) % n);
        return;
    }
}

/* SAVE: OCT+ ejecuta (guarda o carga la canción, aplica la plantilla); OCT− vuelve */
static void pb_save_oct(int d)
{
    if (d <= 0) {
        if (pu.spage == PB_SONGS)
            pb_seq_close();
        else
            pu.spage = PB_SONGS;
        return;
    }
    if (pu.spage == PB_SONGS && pu.sact == PB_SA_SAVE) {   /* (0.73) guardar aquí; encima de otra, OCT+ otra vez */
        int named;
        if (pb_slots[pu.scur].used && pu.scur != pb_slot_cur && !pu.sarm) {
            pu.sarm = 1;
            return;
        }
        pu.sarm = 0;
        if (pb_slot_save(pu.scur, &named))
            pb_toast("couldn't save");
        else if (named) {                         /* un nombre nuevo: la tragamonedas */
            pu.roll_i = pu.scur;
            pu.roll_t = fm1_ms | 1u;
        } else
            pb_toast("saved");
    } else if (pu.spage == PB_SONGS && pu.sact == PB_SA_DEL) {   /* (0.73) borrar: OCT+ dos veces */
        if (!pb_slots[pu.scur].used)
            return;
        if (!pu.sarm) {
            pu.sarm = 1;
            return;
        }
        pu.sarm = 0;
        pb_toast(pb_slot_del(pu.scur) ? "couldn't delete" : "deleted");
    } else if (pu.spage == PB_SONGS && pu.sact == PB_SA_OPEN) {   /* abrir */
        char t[48] = "song: ";
        if (!pb_slots[pu.scur].used)
            return;
        pb_stop_now();
        if (!pb_slot_load(pu.scur)) {
            pb_toast("couldn't open");
            return;
        }
        pb_undo_clear();
        pb.part = 0;
        pu.transp = 0;
        pb_seq_close();
        strncat(t, pb.song.name, sizeof t - strlen(t) - 1u);
        pb_toast(t);
    } else if (pu.spage == PB_SONGS) {             /* (Port 43) nueva: como al encender sin nada guardado */
        char t[48] = "song: ";
        pb_stop_now();
        pv_song_clean(&pb.song);
        pb_slot_cur = PB_SLOT_NONE;               /* (0.73) de ningún lugar: al guardarla, su nombre */
        pl_clear();                               /* (Port 30) otra canción: el loop, vacío */
        pb_undo_clear();                          /* otra canción: lo de antes no se deshace */
        song.g[G_BPM] = pb.song.bpm;
        pb.part = 0;
        pu.transp = 0;
        pb_seq_close();
        strncat(t, pb.song.name, sizeof t - strlen(t) - 1u);
        pb_toast(t);
    } else if (pu.spage == PB_TPL) {
        int r;
        pb_stop_now();
        r = pv_template_apply(&pb.song, pu.tsel, pb.song.part[0].key);
        if (r < 0)
            pb_toast("the bank has no room for the new progressions");
        else {
            char t[48] = "template ";
            pl_clear();                           /* (Port 30) */
            pb.part = 0;
            pb_seq_close();
            strncat(t, pv_template_name(pu.tsel), sizeof t - strlen(t) - 12u);
            strcat(t, " applied");
            pb_toast(t);
        }
    }
}

static void pb_turn(uint32_t k, int32_t d)
{
    uint32_t nt = pb.song.npart, g = pb_grp();
    pv_part *pt = &pb.song.part[pu.row < nt ? pu.row : 0u];
    if (!d)
        return;
    if (pb_sel_held())
        pb.shift_used = 1;
    pb_boot_end();
    pb_pet_poke();
    pu_u.ftag = (uint16_t)k;
    pu.hot = (uint8_t)k;
    pu.hot_until = fm1_ms + PB_HOT_MS;
    if (k == PB_HOT_SELECT && pu.scr == PB_EDIT) {   /* (0.62) SELECT: el canal; el teclado lo sigue */
        pu.epage = (uint8_t)((((int32_t)pu.epage + d) % (int32_t)PB_NMX + (int32_t)PB_NMX) % (int32_t)PB_NMX);
        pb_edit_kb();
        return;
    }
    if (k == PB_HOT_SELECT) {                     /* SELECT: el grupo de K2–K4 */
        uint32_t n = pb_grp_count();
        if (n > 1u)
            pu.grps[pu.scr] = (uint8_t)((((int32_t)g + d) % (int32_t)n + (int32_t)n) % (int32_t)n);
        pu.kill = pu.ckill = pu.bdup = pu.bkill = pu.lkill = pu.lcopy = 0;
        pl_grp_reset();
        return;
    }
    if (pu.scr == PB_LOOP) {                      /* (Port 30) */
        pl_turn(k, d, g);
        return;
    }
    if (pu.scr == PB_SEQ) {
        pb_seq_turn(k, d, g);
        return;
    }
    if (pu.scr == PB_GLO) {
        pb_glo_turn(k, d, g);
        return;
    }
    if (pu.scr == PB_SAVE) {
        pb_save_turn(k, d);
        return;
    }
    if (pu.scr == PB_EDIT) {
        pb_edit_turn(k, d, g);
        return;
    }
    if (pu.scr == PB_ARP) {
        pb_arp_turn(k, d, g);
        return;
    }
    if (pu.scr == PB_PAR && pu.pfam == PB_ENV) {
        pb_env_turn(k, d, g);
        return;
    }
    if (pu.scr == PB_PAR && pu.pfam == PB_LFO) {
        pb_lfo_turn(k, d, g);
        return;
    }
    if (pu.scr == PB_PAR && pu.pfam == PB_FX && pu.ppage % 6u == 5u) {   /* (0.68) la matriz de envíos */
        pb_smx_turn(k, d);
        return;
    }
    if (pu.scr == PB_PAR) {                       /* (las de 0–127 de a 4; con SEL, de a 1) */
        const param_desc_t *dd;
        const pb_ppage *G = pb_pp();
        int32_t st = d;
        if (g < G->ng && k >= 1u && k <= 4u && pb_ps_on(&G->s[g][k - 1u]) && G->s[g][k - 1u].who != PB_W_FILT) {   /* (0.62) el
                                                                         * filtro: pb_tp_turn ya va de a 4 */
            pb_ps_ref(&G->s[g][k - 1u], &dd);
            if (dd->fmt != F_ENUM && dd->max - dd->min >= 100 && !pb_sel_held())
                st = d * 4;
        }
        pb_par_turn(k, st, g);
        return;
    }
    if (pu.scr != PB_HOME && k == 1u && !pb_sel_held()) {   /* P2, P3: K1 recorre las partes, sin fin */
        pb_row((uint32_t)((((int32_t)pb.part + d) % (int32_t)nt + (int32_t)nt) % (int32_t)nt));
        return;
    }
    if (pu.scr == PB_PIVOT) {                     /* K2 estilo · K3 tipo · K4 lugar · grupo 2: K2 pivote · K3 V7 */
        uint32_t sp = pb.part;
        pv_part *P = &pb.song.part[sp];
        if (k == 1u || !pb_mod_active(sp))
            goto move;
        if (g == 0u && k == 2u) {
            int32_t v = ((int32_t)pb_mstyle(sp) + d) % PV_NMS;
            v = v < 0 ? v + PV_NMS : v;
            P->flags = (uint8_t)((P->flags & ~PV_PF_STYLE) | (v << PV_PF_STYLE_SH));
            return;
        }
        if (P->flags & PV_PF_STYLE) {             /* tocar tipo, lugar, pivote o V7 lo deja en "personal" */
            pv_modspec M = pv_mod_spec(&pb.song, (int)sp);
            P->trans = M.trans;
            P->pivot_pick = -1;
            P->flags = (uint8_t)((P->flags & ~(PV_PF_STYLE | PV_PF_PLACE | PV_PF_NOV7)) | (M.place << PV_PF_PLACE_SH) |
                                 (M.v7 ? 0 : PV_PF_NOV7));
        }
        if (g == 0u && k == 3u) {
            int32_t t = (int32_t)P->trans + d;
            P->trans = (uint8_t)(t < 0 ? 0 : t > PV_NTR - 1 ? PV_NTR - 1 : t);
        } else if (g == 0u && k == 4u && P->trans && P->trans != PV_TR_PEDAL) {
            int32_t v = (int32_t)((P->flags & PV_PF_PLACE) >> PV_PF_PLACE_SH) + d;
            v = v < 0 ? 0 : v > PV_NPL - 1 ? PV_NPL - 1 : v;
            P->flags = (uint8_t)((P->flags & ~PV_PF_PLACE) | (v << PV_PF_PLACE_SH));
        } else if (g == 1u && k == 2u && P->trans == PV_TR_PIVOT) {
            int n = pb_pivots(sp), v = P->pivot_pick + (d > 0 ? 1 : -1);
            P->pivot_pick = (int8_t)(v < -1 ? -1 : v > n - 1 ? n - 1 : v);
        } else if (g == 1u && k == 3u && P->trans == PV_TR_PIVOT)
            P->flags = (uint8_t)(d > 0 ? P->flags & ~PV_PF_NOV7 : P->flags | PV_PF_NOV7);
        return;
    }
    if (pu.scr == PB_DRUM) {                      /* K2 estilo · K3 variación · K4 energía · grupo 2: K2 relleno */
        uint32_t sp = pb.part, ds = pb_dstyle(sp), nd = (uint32_t)pv_drum_count();
        pv_part *P = &pb.song.part[sp];
        if (k == 1u)
            goto move;
        if (g == 1u) {
            if (ds && k == 2u)
                P->drum = (uint8_t)(d > 0 ? P->drum & ~PV_DRUM_NOFILL : P->drum | PV_DRUM_NOFILL);
            return;
        }
        if (k == 2u) {                            /* sólo los estilos que existen en la métrica */
            int32_t v = (int32_t)ds;
            do
                v = ((v + d) % (int32_t)(nd + 1u) + (int32_t)(nd + 1u)) % (int32_t)(nd + 1u);
            while (v && !pv_drum_avail(v, pb_pmeter(P->prog)));   /* (0.49) la de su sección */
            P->drum = (uint8_t)((P->drum & ~PV_DRUM_STYLE) | (uint32_t)v);
        } else if (ds && k == 3u)
            P->dseed = (uint8_t)((((int32_t)P->dseed + d) % PV_DRUM_NVAR + PV_DRUM_NVAR) % PV_DRUM_NVAR);
        else if (ds && k == 4u) {
            int32_t o = 0, q;
            for (q = 0; q < 3; q++)
                if (PB_ENERGY_ORDER[q] == pb_denergy(sp))
                    o = q;
            o += d;
            o = o < 0 ? 0 : o > 2 ? 2 : o;
            P->drum = (uint8_t)((P->drum & ~PV_DRUM_ENERGY) | (PB_ENERGY_ORDER[o] << PV_DRUM_ESHIFT));
        } else
            return;
        pb_audition(pb_dstyle(sp), P->dseed, pb_denergy(sp));
        return;
    }
move:
    if (k == 1u && pb_sel_held() && pb.part < nt && (pu.scr != PB_HOME || pu.row < nt)) {   /* SEL + K1: mueve la parte */
        if (pb.playing)
            pb_toast("stop the song to move");
        else {
            int i0 = pu.scr == PB_HOME ? pu.row : pb.part, j = pv_part_move(&pb.song, i0, d > 0 ? 1 : -1);
            if (j != i0)
                pl_part_swap((uint32_t)i0, (uint32_t)j);   /* (Port 30) */
            if (j >= 0)
                pb_row((uint32_t)j);
            pb_toast("part moved");
        }
        return;
    }
    if (k == 1u) {                                /* K1: las partes y la fila "+", sin fin */
        int32_t R = (int32_t)nt + 1;
        pb_row((uint32_t)((((int32_t)pu.row + d) % R + R) % R));
        return;
    }
    if (pu.row >= nt) {                           /* "+": K2 elige qué agregar */
        if (k == 2u) {
            int32_t n = (int32_t)pb_add_count();
            pu.add = (uint8_t)((((int32_t)pu.add + d) % n + n) % n);
        }
        return;
    }
    if (pb_locked(pu.row) && (g == 0u ? k >= 2u : k == 2u)) {   /* bloqueada: no cambia (el candado parpadea) */
        pu.lock_until = fm1_ms + 900u;
        return;
    }
    if (g == 2u) {                                /* borrar: K2 pone "sí", OCT+ confirma */
        if (k == 2u)
            pu.kill = d > 0;
        return;
    }
    if (g == 1u) {                                /* modo y bloqueo */
        if (k == 2u)
            pt->key.mode = (uint8_t)((((int32_t)pt->key.mode + d) % PV_NMODES + PV_NMODES) % PV_NMODES);
        else if (k == 3u)
            pt->flags = (uint8_t)(d > 0 ? pt->flags | PV_PF_LOCK : pt->flags & ~PV_PF_LOCK);
        return;
    }
    if (k == 2u) {
        int32_t np = pb.song.nprog;
        pt->prog = (uint8_t)((((int32_t)pt->prog + d) % np + np) % np);
    } else if (k == 3u)
        pt->key.tonic = (uint8_t)((((int32_t)pt->key.tonic + d) % 12 + 12) % 12);
    else if (k == 4u) {
        int32_t l = (int32_t)pt->loops + d;
        pt->loops = (uint8_t)(l < 0 ? 0 : l > 32 ? 32 : l);
    }
}

/* OCT+ ejecuta, OCT− vuelve: en "+" agrega la parte; con "¿borrar?" la borra (OCT− cancela) */
static void pb_oct(int d)
{
    uint32_t nt = pb.song.npart;
    if (pu.scr == PB_PAR && pu.pfam == PB_FX && pu.ppage % 6u == 5u) {   /* (0.68) OCT+ prende o apaga el envío */
        if (d > 0)
            pb_smx_toggle();
        return;
    }
    if (pu.scr == PB_PAR && pu.pfam == PB_LFO && pu.ppage == 2u) {   /* (0.70) OCT+ marca o quita */
        if (d > 0)
            pb_lmx_toggle();
        return;
    }
    if (pu.scr == PB_ARP && pu.apage == 3u && (pu.lkill || pu.lnew)) {   /* (0.72) ARP P4: borrar o agregar la nota */
        if (d > 0)
            pb_ld_oct();
        pu.lkill = pu.lnew = 0;
        return;
    }
    if (pu.scr == PB_ARP && pu.apage == 2u) {     /* (0.61) ARP P3: OCT+ borra la línea elegida; OCT−, no */
        uint32_t f = pu.brow % PB_NFIG;
        if (pu.lkill && d > 0 && pb_figs[f].len && !pb_bt.on) {
            char t[32] = "line ";
            uint8_t bars = pb_figs[f].bars;
            pb_undo_line(f, &pb_figs[f]);
            memset(&pb_figs[f], 0, sizeof pb_figs[f]);
            pb_figs[f].bars = bars;               /* (0.72) sus compases quedan */
            pb_num(f + 1u, t + strlen(t));
            strcat(t, " deleted");
            pb_toast(t);
        }
        if (pu.lcopy && d > 0 && pb_figs[f].len && !pb_bt.on) {   /* (0.76) a la primera libre, que queda elegida */
            uint32_t j = pb_line_free();
            if (j >= PB_NFIG)
                pb_toast("no free line");
            else {
                char t[40] = "line ";
                pb_undo_line(j, &pb_figs[j]);
                pb_figs[j] = pb_figs[f];
                pu.brow = (uint8_t)j;
                pb_num(f + 1u, t + strlen(t));
                strcat(t, " copied to ");
                pb_num(j + 1u, t + strlen(t));
                pb_toast(t);
            }
        }
        if (!pu.lkill && !pu.lcopy)
            pb_oct_none(d);
        pu.lkill = pu.lcopy = 0;
        return;
    }
    if (pu.scr == PB_SEQ) {
        pb_seq_oct(d);
        return;
    }
    if (pu.scr == PB_SAVE) {
        pb_save_oct(d);
        return;
    }
    if (pu.scr == PB_LOOP) {                      /* (Port 30) */
        pl_oct(d);
        return;
    }
    if (pu.scr == PB_DRUM) {                      /* OCT+: esta batería en todas las partes */
        uint32_t i, sp = pb.part;
        if (d <= 0)
            return;
        for (i = 0; i < nt; i++) {
            pb.song.part[i].drum = pb.song.part[sp].drum;
            pb.song.part[i].dseed = pb.song.part[sp].dseed;
        }
        pb_toast(pb_dstyle(sp) ? "this drum style in every part" : "no drums in any part");
        return;
    }
    if (pu.scr != PB_HOME) {
        pb_oct_none(d);
        return;
    }
    if (pu.row >= nt) {
        uint32_t i = pu.add % pb_add_count();
        int p = (int)i, a;
        if (d <= 0)
            return;
        if (i >= pb.song.nprog) {
            p = i - pb.song.nprog < PV_NROLES ? pv_prog_add(&pb.song, (uint8_t)(i - pb.song.nprog)) : pv_prog_add_nc(&pb.song);
            if (p < 0) {
                pb_toast("bank full (12)");
                return;
            }
        }
        a = pv_part_add(&pb.song, p, pb.song.part[nt - 1u].key, -1);
        if (a >= 0 && pv_prog_is_nc(&pb.song.prog[p])) {   /* (Port 40) la parte N.C.: una vuelta, sin batería */
            pb.song.part[a].loops = 1;
            pb.song.part[a].drum = 0;
        }
        if (a >= 0)
            pl_part_ins((uint32_t)a);             /* (Port 30; al final: nada que correr) */
        if (a < 0) {
            pb_toast("24 parts max");
            return;
        }
        pb_row((uint32_t)a);
        return;
    }
    if (pu.kill) {
        if (d > 0) {
            if (nt <= 1u)
                pb_toast("only one part left");
            else {
                if (pb.playing)
                    transport_req = 2;
                pl_part_gone(pu.row);             /* (Port 30) */
                pv_part_delete(&pb.song, pu.row);
                pb_row(pu.row < nt - 1u ? pu.row : nt - 2u);
            }
        } else
            pu.kill = 0;
    } else
        pb_oct_none(d);
}

/* (Port 23) las luces de los botones que son de πbot (ui_input.c ui_leds las junta con las de Skiff): SEL encendido con el
 * teclado de melodía */
static void pb_leds(uint8_t *nl)
{
    led_clear(nl, panel.btn[B_SCL]);
    if (pb.mel)
        led_put(nl, panel.btn[B_SCL], 1);
}
/* los botones de pantalla (FX · ENV · LFO · ARP · EDIT · SAVE · GLO · HOME): abren su pantalla; en ella, pasan a la página
 * siguiente, en loop */
static uint8_t pb_wrap(uint32_t v, uint32_t n) { return (uint8_t)((v + 1u) % n); }
static int pb_page_same(uint32_t b)
{
    if (b == B_FX || b == B_ENV || b == B_LFO)
        return pu.scr == PB_PAR && pu.pfam == (b == B_FX ? PB_FX : b == B_ENV ? PB_ENV : PB_LFO);
    return b == B_ARP ? pu.scr == PB_ARP : b == B_EDIT ? pu.scr == PB_EDIT : b == B_SAVE ? pu.scr == PB_SAVE
         : b == B_GLO ? pu.scr == PB_GLO : b == B_HOME ? pu.scr < PB_NSCR : 0;
}
/* SEQ (un toque): en SEQ, la sección siguiente (tras la última, "+ nueva"); desde otra pantalla, la sección de la parte
 * elegida, en "+" */
static void pb_seq_tap(void)
{
    if (pu.scr == PB_SEQ) {
        uint32_t np = pb.song.nprog, cur = pb.seqnew ? np : pb.sprog, nx = (cur + 1u) % (np + 1u);
        pb.seqnew = nx == np;
        if (!pb.seqnew)
            pb.sprog = (uint8_t)nx;
        pb.csel = -1;
        pb.rec = 0;
        pu.ckill = pu.bdup = pu.bkill = 0;
    } else {
        uint32_t p = pb.song.part[pb.part].prog;
        pb_seq_open(p, pb.song.prog[p].n, 0);
    }
}
/* (0.75) SEQ mantenido: GLO › teclas, donde K2 y K3 cambian el tono y el modo de la parte (se oye al tocar, antes de
 * grabar). Desde SEQ, la parte es la primera que usa la sección abierta (la tonalidad con que SEQ la toca) */
static void pb_keys_open(void)
{
    uint32_t i;
    if (pu.scr == PB_SEQ && !pb.seqnew && pb.song.part[pb.part].prog != pb.sprog)
        for (i = 0; i < pb.song.npart; i++)
            if (pb.song.part[i].prog == pb.sprog) {
                pb_row(i);
                break;
            }
    pb.seq = pb.rec = 0;
    pu.scr = PB_GLO;
    pu.gpage = 2;
}
static void pb_page_btn(uint32_t b)
{
    uint32_t same = (uint32_t)pb_page_same(b);
    if (b == B_FX || b == B_ENV || b == B_LFO) {   /* FX (delay → reverb → modulación), ENV, LFO */
        uint32_t f = b == B_FX ? PB_FX : b == B_ENV ? PB_ENV : PB_LFO;
        if (pu.scr == PB_PAR)
            pu.pgrp[pu.pfam][pu.ppage] = pu.grps[PB_PAR];
        if (same)
            pu.ppage = pb_wrap(pu.ppage, PB_PF_N[f]);
        else {
            pb.seq = pb.rec = 0;
            pu.scr = PB_PAR;
            pu.pfam = (uint8_t)f;
            pu.ppage = 0;
            if (f == PB_ENV)                      /* (0.63) ENV abre en el que toca el teclado */
                pu.envi = (uint8_t)(pb.mel == PB_KB_BASS ? 2u : pb.mel ? 1u : 0u);
        }
        pu.grps[PB_PAR] = pu.pgrp[pu.pfam][pu.ppage];
    }
    else if (b == B_ARP) {                        /* ARP: patrón → detalle → (0.60) líneas de bajo → (0.67) la línea */
        pu.lkill = 0;
        if (same)
            pu.apage = pb_wrap(pu.apage, 4u);
        else {
            pb.seq = pb.rec = 0;
            pu.scr = PB_ARP;
            pu.apage = 0;
        }
    }
    else if (b == B_EDIT) {                       /* (0.62) EDIT: el mezclador; otra vez, el canal siguiente */
        if (same)
            pu.epage = (uint8_t)((pu.epage + 1u) % PB_NMX);
        else {
            pb.seq = pb.rec = 0;
            pu.scr = PB_EDIT;
            pu.ekb = (uint8_t)(pb.mel + 1u);     /* el teclado se presta: vuelve al salir */
            pu.epage = pb.mel == PB_KB_BASS ? PB_MX_BASS : pb.mel ? PB_MX_MEL : PB_MX_CHORD;   /* el que toca el teclado */
        }
        pb_edit_kb();
    }
    else if (b == B_SAVE) {                       /* SAVE: canciones → plantillas, en loop */
        if (same)
            pu.spage = pb_wrap(pu.spage, PB_NSAVE);
        else {
            pb.seq = pb.rec = 0;
            pu.scr = PB_SAVE;
            pu.spage = PB_SONGS;
        }
        if (pu.spage == PB_SONGS) {               /* (0.73) los lugares, como están; en el que suena */
            pb_slots_scan();
            if (!same && pb_slot_cur < PB_NSLOT)
                pu.scur = pb_slot_cur;
            pu.sarm = 0;
        }
    }
    else if (b == B_GLO) {                        /* GLO: (0.69) ajustes › primeros pasos › teclas (0.53) › acerca de */
        if (same)
            pu.gpage = pb_wrap(pu.gpage, 4u);
        else {
            pb.seq = pb.rec = 0;
            pu.scr = PB_GLO;
            pu.gpage = 0;
        }
    }
    else if (b == B_HOME) {                       /* HOME: la página siguiente de HOME, en loop */
        pu.scr = pb_wrap(pu.scr, PB_NSCR);
        pu.kill = 0;
        if (pu.scr != PB_HOME)
            pu.row = pb.part;
    }
    pu.flash_until = fm1_ms + 1400u;              /* los nombres de las páginas, al llegar */
}
static void pb_rec_tap(void)                      /* REC: escribir acordes con el teclado en la sección */
{
    if (pu.scr == PB_LOOP)                /* (Port 30) en LOOP: grabar la melodía encima */
        pl_rec_toggle();
    else if (pb_bt.on)                    /* (0.60) la toma de la línea de bajo: otra vez, termina */
        pb_bt_end();
    else if (pb.mel == PB_KB_BASS || (pu.scr == PB_ARP && pu.apage >= 2u)) {   /* (0.60) graba la línea elegida
                                                                               * en ARP P3, con el teclado en bajo */
        char t[44] = "line ";
        if (pb.mel != PB_KB_BASS)
            pb_set_mel(PB_KB_BASS);
        pb_bt_arm(pu.brow);
        pb_num(pu.brow % PB_NFIG + 1u, t + strlen(t));
        strcat(t, !pb_bt.own ? ": from the next bar" : pb_figs[pb_bt.fig].bars == 2u ? ": counts in, records 2 bars"
                  : ": counts in, records 1 bar");
        pb_toast(t);
    }
    else if (pu.scr == PB_SEQ && pb.seqnew)
        pb_toast("first create the section: OCT+");
    else if (pu.scr == PB_SEQ)
        pb_rec_set(pb.rec ? 0u : pb_rec_mode());   /* (0.55) un toque prende y apaga; (0.64) el modo, REC mantenido */
    else
        pb_seq_open(pb.song.part[pb.part].prog, 0, 1);
}
/* (0.64) REC mantenido: la lista de todo lo que se graba; la blanca 1..5 elige y empieza a grabar donde corresponde (el
 * atajo para capturar una idea desde cualquier pantalla). Soltarlo sin tecla, nada; su toque corto, como siempre */
static void pb_rec_pick(uint32_t i)
{
    static const uint8_t M[3] = {1u, PB_REC_FIX, PB_REC_TIME};
    if (pb_bt.on)                                 /* lo que estaba grabando termina */
        pb_bt_end();
    if (i <= 3u) {                                /* los acordes: SEQ con REC en ese modo */
        if (pu.scr != PB_SEQ)
            pb_seq_open(pb.song.part[pb.part].prog, 0, 0);
        if (pb.seqnew) {
            pb_toast("first create the section: OCT+");
            return;
        }
        pb_rec_set(M[i - 1u]);
    } else if (i == 4u) {                         /* la melodía: LOOP grabando */
        pb.seq = pb.rec = 0;
        pl_rec_go();
    } else {                                      /* la línea de bajo elegida: ARP P3, la toma */
        char t[44] = "line ";
        pb.seq = pb.rec = 0;
        pu.scr = PB_ARP;
        pu.apage = 2u;
        pu.lkill = 0;
        if (pb.mel != PB_KB_BASS)
            pb_set_mel(PB_KB_BASS);
        pb_bt_arm(pu.brow);
        pb_num(pu.brow % PB_NFIG + 1u, t + strlen(t));
        strcat(t, !pb_bt.own ? ": from the next bar" : pb_figs[pb_bt.fig].bars == 2u ? ": counts in, records 2 bars"
                  : ": counts in, records 1 bar");
        pb_toast(t);
    }
}
static void pibot_input(void)
{
    static const char *const NAME[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY",
                                         "REC", "OCT-", "OCT+"};
    uint32_t pressed = fm1_input_edges(0), b, held = (uint32_t)pb_sel_held(), m0;
    (void)fm1_input_note_edges();                 /* (las teclas las lee pibot_block) */
    if (pressed || fm1_in.notes) {                /* el arranque: cualquier botón o tecla lo corta */
        pb_boot_end();
        pb_pet_poke();                            /* (y despierta a la mascota) */
    }
    pb_lfo_slots();                               /* las LFO de πbot en la matriz de cada pista */
    if (pu.scr != PB_ARP)                         /* (0.72) «Oír» se apaga al salir de ARP */
        pu.lhear = 0;
    pb_hear_want = (uint8_t)(pu.lhear && pu.scr == PB_ARP && pu.apage >= 2u && pb_figs[pu.brow % PB_NFIG].len
                             ? pu.brow % PB_NFIG + 1u : 0u);
    if (!held && (pressed & (1u << B_EDIT | 1u << B_FX | 1u << B_ENV | 1u << B_LFO | 1u << B_ARP | 1u << B_GLO)))
        pu.flash_until = fm1_ms + 1400u;          /* (Port 34, v4.65) los nombres de las páginas, al llegar, en todas */
    pl_snd_apply();                               /* (Port 38) el loop, con el instrumento de la melodía */
    pb.shift = (uint8_t)held;
    pb_undo_frame();
    pl_frame();                                   /* (Port 30) el LOOP: guarda lo grabado, el foco */
    pu_u.ftag = 0;
    if (held && !pu.sel_down) {                   /* SEL: apretado; mantenido es SHIFT */
        pu.sel_down = 1;
        pu.sel_t = fm1_ms;
        pb.shift_used = 0;
    } else if (!held && pu.sel_down) {            /* soltado sin usarlo: el teclado cambia (acordes ↔ melodía) */
        pu.sel_down = 0;
        if (!pb.shift_used) {
            uint32_t off = !pb.mel && pb.rec;     /* (0.54) si apaga REC, lo dice */
            if (off)
                pb.rec = 0;
            pb_set_mel((pb.mel + 1u) % 3u);       /* (0.59) acordes → melodía → bajo → acordes */
            pu.ekb = 0;                           /* (0.62) elegido a mano: se queda al salir de EDIT */
            pb_toast(pb.mel == PB_KB_BASS ? "keyboard: bass" : pb.mel ? (off ? "keyboard: melody · REC off" : "keyboard: melody")
                     : "keyboard: chords");
        }
    }
    if (pb.lat_toast) {                           /* (0.83) abierto o sostén, puesto o quitado con un toque */
        uint32_t q = pb.lat_toast;
        pb.lat_toast = 0;
        pb_toast(q & PB_LAT_OPEN ? (q & 4u ? "open: on · tap again: off" : "open: off")
                 : q & 4u ? "sustain: on · tap again: off" : "sustain: off");
    }
    if (pb.ped_toast) {
        pb.ped_toast = 0;
        pb_toast("pedal + bass on the tonic");
    }
    m0 = pb.mel;
    for (b = 0; b < NB; b++) {
        if (!((pressed >> panel.btn[b]) & 1u))
            continue;
        if (pu.map) {                             /* (0.78) el mapa: el botón se explica; GLO cierra */
            static const uint8_t ID[NB] = {10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 4, 5};
            if (b == B_GLO)
                pu.map = 0;
            else
                pb_map_pick(ID[b]);
            if (b == B_SCL)
                pb.shift_used = 1;                /* (soltarlo no cambia el teclado) */
            continue;
        }
        pu_u.ftag = (uint16_t)(0x100u + (fm1_ms & 0xFFu) * 16u + b);   /* cada toque de botón, un cambio aparte */
        if (held && b != B_SCL) {                 /* SEL + botón: la función secundaria */
            pb.shift_used = 1;
            if (b == B_PLAY) {
                pb_panic();
                pb_freeze(0);
                pb_toast("panic: all silent");
            } else if ((b == B_OCTUP || b == B_OCTDN) && pb.mel == PB_KB_BASS) {   /* (0.59) la octava del bajo */
                char t[32] = "bass octave ";
                int32_t o = pb.boct + (b == B_OCTUP ? 1 : -1);
                pb_keys_off();
                pb.boct = (int8_t)(o < -1 ? -1 : o > 1 ? 1 : o);
                pb_snum(pb.boct, t + strlen(t));
                pb_toast(t);
            } else if (b == B_OCTUP || b == B_OCTDN) {
                char t[32] = "melody octave ";
                int32_t o = pb.oct + (b == B_OCTUP ? 1 : -1);
                pb.oct = (int8_t)(o < -2 ? -2 : o > 2 ? 2 : o);
                pb_snum(pb.oct, t + strlen(t));
                pb_toast(t);
            } else if (b == B_SAVE) {
                int slot = 0, named = 0, r = pb_save_song(&slot, &named);   /* (0.73) en su lugar o en uno libre */
                if (r == -2)
                    pb_toast("no empty place: SAVE");
                else if (r)
                    pb_toast("couldn't save");
                else if (named) {
                    char t[48] = "saved in ";
                    pb_num((uint32_t)slot + 1u, t + strlen(t));
                    strcat(t, ": ");
                    strcat(t, pb.song.name);
                    pb_toast(t);
                } else
                    pb_toast("saved");
            } else if (b == B_REC) {
                pb_undo_do();
            } else if (b == B_FX) {
                pb_freeze(!pb_frz.on);
                pb_toast(pb_frz.on ? "reverb frozen · SEL + FX releases it" : "reverb released");
            } else if (b == B_SEQ) {              /* silencio rápido (mixSet): todo → sin acordes → sin batería */
                static const char *const T[3] = {"everything plays", "no chords: drums and melody",
                                                 "no drums: chords and melody"};
                pb.mix = (uint8_t)((pb.mix + 1u) % 3u);
                perf_cut = (uint8_t)(pb.mix == 1u ? 1u << PB_CHORD_TRK | 1u << PB_BASS_TRK   /* (Port 22) con su bajo */
                                     : pb.mix == 2u ? 1u << PB_DRUM_TRK : 0u);
                pb_toast(T[pb.mix]);
            } else {
                char t[32] = "SEL + ";
                strcat(t, NAME[b]);
                strcat(t, ": no function");
                pb_toast(t);
            }
            continue;
        }
        if (b == B_PLAY) {                 /* PLAY: la canción desde la parte elegida; otra vez, para */
            if (song.playing || seq_counting())
                transport_req = 2;
            else if (pu.scr == PB_SEQ) {          /* en SEQ: la sección sola, en loop */
                if (!pb.seqnew) {
                    char t[48] = "audition: ";
                    strcat(t, pb.song.prog[pb.sprog].name);
                    pb_toast(t);
                    transport_req = 1;
                }
            } else {
                if (pu.row < pb.song.npart)
                    pb.part = pu.row;
                transport_req = 1;
            }
        } else if (b == B_OCTUP || b == B_OCTDN)
            pb_oct(b == B_OCTUP ? 1 : -1);
        else if (b == B_HOME && (pu.scr == PB_SEQ || pu.scr == PB_GLO || pu.scr == PB_SAVE || pu.scr == PB_EDIT ||
                                 pu.scr == PB_PAR || pu.scr == PB_ARP))
            pb_seq_close();
        else if (b == B_FX || b == B_ENV || b == B_LFO || b == B_ARP || b == B_EDIT || b == B_SAVE || b == B_HOME)
            pb_page_btn(b);
        else if (b == B_GLO) {                    /* (0.78) GLO: al soltarlo, su página; mantenido, el mapa */
            pu.gdown = 1;
            pu.gdone = 0;
            pu.gdown_t = fm1_ms;
        }
        else if (b == B_SEQ) {                    /* (0.75) SEQ: al soltarlo, su toque (pb_seq_tap); mantenido, las teclas */
            pu.qdown = 1;
            pu.qdone = 0;
            pu.qdown_t = fm1_ms;
        } else if (b == B_REC) {                  /* (0.64) REC: al soltarlo, su toque (pb_rec_tap); mantenido, la lista */
            pu.rdown = 1;
            pu.rdone = 0;
            pu.rdown_t = fm1_ms;
            pb.rpick = 0;
            pb.rhold = 1;
        }
        else if (b != B_SCL) {                    /* (SEL: mantenido, con K1 mueve; su toque, más adelante) */
            char t[32];
            size_t n = strlen(NAME[b]);
            memcpy(t, NAME[b], n);
            memcpy(t + n, ": unused yet", sizeof ": unused yet");
            pb_toast(t);
        }
    }
    if (pu.rdown) {                               /* (0.64) REC apretado: una blanca elige y graba; suelto, su toque */
        if (pb.rpick && !pu.rdone) {
            uint32_t i = pb.rpick;
            pu.rdone = 1;
            pb.rhold = 0;
            pb.rpick = 0;
            pb_rec_pick(i);
        }
        if (!((fm1_in.buttons >> panel.btn[B_REC]) & 1u)) {
            if (!pu.rdone && fm1_ms - pu.rdown_t < PB_RHOLD_MS)
                pb_rec_tap();
            pu.rdown = pu.rdone = 0;
            pb.rhold = 0;
            pb.rpick = 0;
        }
    }
    if (pu.qdown) {                               /* (0.75) SEQ apretado: mantenido abre las teclas; suelto antes, su toque */
        if (!pu.qdone && fm1_ms - pu.qdown_t >= PB_RHOLD_MS) {
            pu.qdone = 1;
            pb_keys_open();
        }
        if (!((fm1_in.buttons >> panel.btn[B_SEQ]) & 1u)) {
            if (!pu.qdone)
                pb_seq_tap();
            pu.qdown = pu.qdone = 0;
        }
    }
    if (pu.gdown) {                               /* (0.78) GLO apretado: mantenido abre el mapa; suelto antes, su página */
        if (!pu.gdone && fm1_ms - pu.gdown_t >= PB_RHOLD_MS) {
            pu.gdone = 1;
            pb_map_open();
        }
        if (!((fm1_in.buttons >> panel.btn[B_GLO]) & 1u)) {
            if (!pu.gdone)
                pb_page_btn(B_GLO);
            pu.gdown = pu.gdone = 0;
        }
    }
    if (pu.map) {                                 /* (0.78) el mapa: la tecla que se aprieta se explica (y suena) */
        uint32_t n = fm1_in.notes & ((1u << 27) - 1u), nw = n & ~pu.mapn, k;
        pu.mapn = n;
        for (k = 0; k < 27u; k++)
            if (nw >> k & 1u)
                pb_map_pick((0x5AD5AD5u >> k & 1u) ? PB_MAP_WK : PB_MAP_BK);
    }
    pb_autosave_tick();
    pu_u.tag = pu_u.ftag ? pu_u.ftag : 0xFFFFu;   /* (sin control: el teclado, REC) */
    if (pu.ekb && pu.scr != PB_EDIT) {           /* (0.62) fuera de EDIT, el teclado de antes (si nadie lo cambió) */
        if (pb.mel == m0 && pb.mel != pu.ekb - 1u)
            pb_set_mel(pu.ekb - 1u);
        pu.ekb = 0;
    }
    if (pb_bt.res) {                             /* (0.60) cómo terminó la toma de la línea de bajo */
        char t[44] = "line ";
        if (pb_bt.res == 1u)                     /* (0.61) la toma es un paso del deshacer */
            pb_undo_line(pb_bt.fig, &pb_bt.keep);
        pb_num(pb_bt.fig + 1u, t + strlen(t));
        strcat(t, pb_bt.res == 2u ? ": nothing recorded" : !pb_way_roles(0, pb_bt.fig + 1u) ? " recorded · unused" : " recorded");
        pb_toast(t);
        pb_bt.res = 0;
    }
    if (pb.cin_toast) {
        pb.cin_toast = 0;
        pb_toast(pb.countin == 2u ? "count-in: 2 bars" : "count-in: 1 bar");   /* (0.54) como su perilla */
    }
    if (pb.full) {
        pb.full = 0;
        pb_toast("16 chords max");
    }
    if (pu.map) {                                 /* (0.78) el mapa: K1 recorre; las otras perillas se explican */
        static const uint8_t EID[7] = {1, 3, 2, 6, 7, 8, 9};   /* EN_SELECT, EN_ALGO, EN_PRESET, EN_K1..EN_K4 */
        int32_t d;
        for (b = 0; b < 7u; b++)
            if ((d = panel_enc(EN_SELECT + b)) != 0) {
                if (b == 3u)
                    pb_map_browse(d > 0 ? 1 : -1);
                else
                    pb_map_pick(EID[b]);
            }
        return;
    }
    pb_snd_turn(1, panel_enc(EN_PRESET));
    pb_snd_turn(0, panel_enc(EN_ALGO));
    pb_turn(PB_HOT_SELECT, panel_enc(EN_SELECT));
    for (b = 0; b < 4u; b++)
        pb_turn(b + 1u, panel_enc(EN_K1 + b));
}

#ifndef __wasm__
/* (hito 5) en el aparato, lo que en el simulador hace tests/hostsim.c (host_tracks_init, host_drums), para que pibot_boot
 * deje lo mismo: los parámetros de las pistas y los globales en sus valores de fábrica y los pasos de Skiff vacíos (su
 * secuenciador no toca nada propio). El MASTER no: en el aparato lo pone la perilla (master.c) */
static void host_tracks_init(void)
{
    uint32_t i, k;
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    for (k = 0; k < NTRK; k++) {
        for (i = 0; i < P_E0; i++)
            trk[k].p[i] = TP[i].def;
        for (i = 0; i < NSTEP; i++)
            trk[k].step[i].time = ST_REST;
    }
}
/* la batería: el kit de fábrica de DRUM (host_preset(t, ENGI_DRUM, 0)); el motor cambia en el audio, como en Skiff */
static void host_drums(track_t *t)
{
    set_engine_of(t, ENGI_DRUM);
    apply_preset_to(t, 0);
}
#endif
