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
#define PB_SELBG PB_RGB(0x3C, 0x34, 0x89)
#define PB_ACC PB_RGB(0x5D, 0xCA, 0xA5)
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
static const char *const PB_MSHORT[PV_NMODES] = {"mayor", "menor", "dórico", "frigio", "lidio", "mixol."};

/* las páginas de HOME (FAMILY.home del prototipo): canción, pivote, batería; HOME pasa a la siguiente, en loop */
enum { PB_HOME, PB_PIVOT, PB_DRUM, PB_NSCR, PB_SEQ = PB_NSCR };   /* SEQ: una pantalla sola, fuera del loop de HOME */
static const char *const PB_PAGE_NAME[PB_NSCR] = {"canción", "pivote", "batería"};
static const char *const PB_MOD_SHORT[PV_NTR] = {"directa", "pivote", "domin.", "ii–V", "pedal"};
static const char *const PB_PLACE_SHORT[PV_NPL] = {"antes", "repart.", "después"};
static const char *const PB_MSTYLE_SHORT[PV_NMS] = {"personal", "pop", "clásico", "jazz", "dream", "shoegaze", "cine"};
static const char *const PB_DRUM_SHORT[] = {"no", "pop", "rock", "altern.", "shoegaze", "dream", "balada", "cine", "jazz",
                                            "neo soul", "rap", "trap", "electro", "p.punk"};
static const char *const PB_ENERGY_NAME[3] = {"media", "suave", "fuerte"};
static const uint8_t PB_ENERGY_ORDER[3] = {1, 0, 2};      /* la perilla va suave → media → fuerte */
static const char *const PB_KITS[PV_NKIT] = {"acústica", "808", "lo-fi", "cuarto", "escobillas", "electro", "tambores"};

static struct {
    uint8_t scr;                             /* la página (PB_HOME..) */
    uint8_t row;                             /* la fila elegida: una parte, o npart = la fila "+" (sólo en HOME P1) */
    uint8_t grps[PB_NSCR + 1];               /* el grupo de K2–K4 (SELECT) de cada página y de SEQ */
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

static void pb_toast(const char *s)
{
    size_t n = strlen(s);
    if (n >= sizeof pu.toast)
        n = sizeof pu.toast - 1u;
    memcpy(pu.toast, s, n);
    pu.toast[n] = 0;
    pu.toast_until = fm1_ms + PB_TOAST_MS;
}

/* UTF-8 a los códigos de la fuente: Latin-1 por su código; ∞ — – − … por los suyos (pibot/tools/gen_font.py); → y ⤵,
 * que la fuente no trae, como 0x88 y 0x89, que pb_text dibuja; el resto, '?' */
static const struct { uint8_t u[3]; char c; } PB_U3[] = {
    {{0xE2, 0x88, 0x9E}, '\x87'}, {{0xE2, 0x80, 0xA6}, '\x85'}, {{0xE2, 0x80, 0x94}, '\x97'}, {{0xE2, 0x80, 0x93}, '\x96'},
    {{0xE2, 0x88, 0x92}, '\x95'}, {{0xE2, 0x86, 0x92}, '\x88'}, {{0xE2, 0xA4, 0xB5}, '\x89'}};
static const char *pb_txt(const char *s)
{
    static char b[4][64];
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
static int pb_is_arrow(char c) { return c == '\x88' || c == '\x89'; }
/* ancho de un texto ya convertido, con las flechas dibujadas */
static int32_t pb_wc(const aafont_t *f, const char *t)
{
    char seg[64];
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
    } else {                                              /* ⤵: baja a la derecha */
        cv_rect(x + 1, y - 9, 4, 1, fg);
        cv_rect(x + 5, y - 8, 1, 6, fg);
        cv_rect(x + 3, y - 4, 5, 1, fg);
        cv_rect(x + 4, y - 3, 3, 1, fg);
        cv_rect(x + 5, y - 2, 1, 1, fg);
    }
}
/* texto con la línea base en y (como el canvas del prototipo); al = 'l', 'r' o 'c'; devuelve el ancho */
static int32_t pb_text(int32_t x, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg, char al)
{
    const char *t = pb_txt(s);
    int32_t w = pb_wc(f, t);
    char seg[64];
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
static void pb_clip(int32_t x, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg, int32_t max)
{
    char b[48];
    size_t n = strlen(s);
    if (n >= sizeof b - 4u)
        n = sizeof b - 4u;
    memcpy(b, s, n);
    b[n] = 0;
    while (n > 1u && pb_w(f, b) > max) {
        do
            n--;
        while (n > 1u && ((uint8_t)b[n] & 0xC0u) == 0x80u);
        memcpy(b + n, "\xE2\x80\xA6", 4);
    }
    pb_text(x, y, f, b, fg, bg, 'l');
}

static void pb_tri(int32_t x, int32_t y, int32_t h, uint16_t c)     /* ▶ (la fuente no lo trae): alto h, punta a la derecha */
{
    int32_t i;
    for (i = 0; i < h; i++) {
        int32_t d = i < h / 2 ? i : h - 1 - i;
        cv_rect(x, y + i, d + 1, 1, c);
    }
}
static void pb_updown(int32_t cx, int32_t y, uint16_t c)             /* ↕ */
{
    int32_t i;
    for (i = 0; i < 3; i++) {
        cv_rect(cx - i, y + i, 2 * i + 1, 1, c);
        cv_rect(cx - i, y + 9 - i, 2 * i + 1, 1, c);
    }
    cv_rect(cx, y + 3, 1, 4, c);
}
static void pb_lock(int32_t x, int32_t y, uint16_t c)                /* candado: y es la línea base */
{
    cv_frame(x + 2, y - 10, 5, 5, c);
    cv_rect(x, y - 6, 9, 6, c);
}

/* la firma: una π que es una carita de robot; parpadea y, mientras suena, mira al compás */
static void pb_face(int32_t x, int32_t y)
{
    uint32_t t = fm1_ms, blink = (t % 5300u) < 140u;
    int32_t look = pb.playing ? (int32_t)((t * pb.song.bpm / 60000u) & 1u) : 0;
    cv_rect(x + 5, y, 1, 1, PB_ACC);
    cv_rect(x, y + 2, 11, 3, PB_ACC);
    cv_rect(x + 3, y + 5, 1, 7, PB_ACC);
    cv_rect(x + 7, y + 5, 1, 7, PB_ACC);
    cv_rect(x + 2, y + 11, 1, 1, PB_ACC);
    cv_rect(x + 8, y + 11, 2, 1, PB_ACC);
    if (blink) {
        cv_rect(x + 2, y + 3, 2, 1, PB_DARK);
        cv_rect(x + 7, y + 3, 2, 1, PB_DARK);
    } else {
        cv_rect(x + 2 + look, y + 3, 1, 1, PB_DARK);
        cv_rect(x + 7 + look, y + 3, 1, 1, PB_DARK);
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
    if (pu.scr == PB_SEQ)                       /* la sección y cada acorde: 3 grupos; "+" y la nueva, uno */
        return pb.seqnew ? 1u : pb.csel < (int)pb.song.prog[pb.sprog].n ? 3u : 1u;
    if (pu.scr == PB_PIVOT)
        return pb_mod_active(sp) && pv_mod_spec(&pb.song, (int)sp).trans == PV_TR_PIVOT ? 2u : 1u;
    if (pu.scr == PB_DRUM)
        return (pb.song.part[sp].drum & PV_DRUM_STYLE) ? 2u : 1u;
    return pb_on_part() ? 3u : 1u;
}
static uint32_t pb_grp(void) { return pu.grps[pu.scr] < pb_grp_count() ? pu.grps[pu.scr] : pb_grp_count() - 1u; }
static uint32_t pb_add_count(void) { return pb.song.nprog + PV_NROLES; }
/* la fila "+": una sección que existe, o "nueva: rol" */
static void pb_add_label(char *b, uint32_t n)
{
    uint32_t i = pu.add % pb_add_count(), k = 0;
    const char *s;
    if (i < pb.song.nprog)
        s = pb.song.prog[i].name;
    else {
        memcpy(b, "nueva: ", 8);
        k = 7;
        s = pv_role_label(pb.song.naming, (uint8_t)(i - pb.song.nprog));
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
    return (uint32_t)pv_prog_steps(pb.song.meter, &pb.song.prog[p->prog]) * p->loops;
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

/* --------------------------------------------------------------- dibujo --- */
/* el encabezado (head del prototipo): nombre, la página "P1/3", el contexto y a la derecha lo que pasa; al cambiar de
 * página, un momento la tira de las páginas del botón con la actual en blanco; la carita; la línea */
static void pb_head(const char *name, const char *ctx, const char *right, uint16_t rc)
{
    int32_t x = 8 + pb_text(8, 14, &AF_M, name, PB_INK, PB_BG, 'l') + 6, rw = right ? pb_w(&AF_S, right) + 8 : 0;
    char pg[8] = "P1/3";
    int32_t w;
    if (pu.scr < PB_NSCR) {                              /* la página, sólo donde hay más de una */
        pg[1] = (char)('1' + pu.scr);
        w = pb_w(&AF_S, pg) + 8;
        cv_rect(x - 2, 4, w, 13, PB_SELBG);
        pb_text(x - 2 + w / 2, 14, &AF_S, pg, PB_INK, PB_SELBG, 'c');
        x += w + 4;
    }
    if ((int32_t)(pu.flash_until - fm1_ms) > 0) {        /* las páginas de HOME, la actual en blanco */
        uint32_t i;
        for (i = 0; i < PB_NSCR; i++) {
            x += pb_text(x, 14, i == pu.scr ? &AF_M : &AF_S, PB_PAGE_NAME[i], i == pu.scr ? PB_INK : PB_RGB(0x5f, 0x5e, 0x5a),
                         PB_BG, 'l');
            if (i + 1u < PB_NSCR)
                x += pb_text(x, 14, &AF_S, " · ", PB_RGB(0x5f, 0x5e, 0x5a), PB_BG, 'l');
        }
    } else {
        if (ctx)
            pb_clip(x, 14, &AF_S, ctx, PB_GRAY, PB_BG, 218 - x - rw);
        if (right)
            pb_text(218, 14, &AF_S, right, rc, PB_BG, 'r');
    }
    pb_face(224, 5);
    cv_rect(0, 19, 240, 1, PB_BAR);
}

/* HOME P1: a la derecha, el tempo; sonando, la vuelta, o "modula i/n" en rosa */
static void pb_head_home(void)
{
    const pv_player *P = &pb.pl;
    char r[24], a[8];
    uint16_t rc = PB_GRAY;
    if (pb.playing && P->in_mod) {
        memcpy(r, "modula ", 8);
        pb_num((uint32_t)P->in_mod, a);
        strcat(r, a);
        strcat(r, "/");
        pb_num(P->mod_n, a);
        strcat(r, a);
        rc = PB_PINK;
    } else if (pb.playing) {
        uint32_t lp = pb.song.part[P->part].loops;
        memcpy(r, "vuelta ", 8);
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
    uint32_t nt = pb.song.npart, R = nt + 1u, r, top, tot = 0, inf = 0, i, g = pb_grp();
    int32_t y = PB_LY0;
    char b[40];
    top = pu.row >= 2u ? pu.row - 2u : 0u;                /* las partes y la fila "+" */
    if (top + PB_LROWS > R)
        top = R > PB_LROWS ? R - PB_LROWS : 0u;
    for (i = 0; i < nt; i++) {
        uint32_t l = pb_part_len(i);
        if (l)
            tot += l;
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
            pb_add_label(b, sizeof b);
            pb_text(10, y, &AF_M, "+", PB_ACC, bg, 'l');
            if (on && pb_hot(2)) {
                int32_t nw = pb_w(pu.add % pb_add_count() < pb.song.nprog ? &AF_M : &AF_S, b);
                cv_rect(27, y - 15, nw + 6, 18, PB_ACC);
                pb_text(30, y, pu.add % pb_add_count() < pb.song.nprog ? &AF_M : &AF_S, b, PB_DARK, PB_ACC, 'l');
            } else
                pb_text(30, y, pu.add % pb_add_count() < pb.song.nprog ? &AF_M : &AF_S, b, on ? PB_INK : PB_GRAY, bg, 'l');
            if (on)
                pb_text(230, y, &AF_M, "OCT+", PB_ACC, bg, 'r');
            continue;
        }
        cv_rect(8, y - 10, 4, 11, PB_ROLEC[pg->role < PV_NROLES ? pg->role : 0]);
        if (now)
            pb_tri(16, y - 9, 9, PB_ACC);
        if (on && pu.kill) {
            pb_text(30, y, &AF_M, "¿borrar esta parte?", PB_PINK, bg, 'l');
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
            memcpy(tm, "vacía", 7);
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
    pb_text(8, 197, &AF_S, "total", PB_GRAY, PB_BG, 'l');
    if (inf)
        pb_text(230, 197, &AF_M, "\xE2\x88\x9E", PB_INK, PB_BG, 'r');
    else {
        int32_t w;
        pb_mmss(tot, b);
        w = pb_text(230, 197, &AF_M, b, PB_INK, PB_BG, 'r');
        pb_num(tot / (uint32_t)pv_meter_bar(pb.song.meter), b);
        strcat(b, " compases");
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
        strcpy(b, "sin pivote");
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
            pv_roman(pt->key, &pg->ch[c], L[ne].s);
            L[ne].c = pl ? PB_ACC : PB_INK;
            L[ne].box = 0;
            L[ne].under = (int)c >= rep_from || (int)c < inc;
            ne++;
        }
        if (!n) {
            strcpy(L[ne].s, "(vacía)");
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
            strcat(b, " · última parte");
            pb_text(8, 193, &AF_S, b, PB_INK, PB_BG, 'l');
            pb_text(8, 205, &AF_S, "la canción termina: no modula · GLO P1 K3", PB_GRAY, PB_BG, 'l');
        } else if (pb_same_key_next(sp)) {
            char pn[4];
            strcpy(b, pb.song.prog[pb.song.part[sp].prog].name);
            strcat(b, " · ");
            strcat(b, k1);
            strcat(b, " → parte ");
            pb_num(nx + 1u, pn);
            strcat(b, pn);
            strcat(b, " en ");
            strcat(b, k2);
            pb_clip(8, 193, &AF_S, b, PB_INK, PB_BG, 224);
            pb_text(8, 205, &AF_S, "misma tonalidad: no modula · tono: P1 K3", PB_GRAY, PB_BG, 'l');
        } else {
            pv_chord brc[3];
            pv_key brk[3];
            int tr = pv_mod_spec(&pb.song, (int)sp).trans, nb = pv_modulation(&pb.song, (int)sp, brc, brk),
                pdx = pv_mod_pedal(&pb.song, (int)sp), bfx = pv_mod_before(&pb.song, (int)sp, nb), q;
            char mt[48], nm[12];
            int32_t w;
            strcpy(b, k1);
            strcat(b, "→");
            strcat(b, k2);
            w = pb_text(8, 197, &AF_M, b, PB_INK, PB_BG, 'l');
            mt[0] = 0;
            if (tr == PV_TR_DIRECT)
                strcpy(mt, "directa");
            else if (tr == PV_TR_PEDAL) {
                if (pdx >= 0) {
                    strcpy(mt, PB_NOTE[pdx]);
                    strcat(mt, " en el bajo, a ambos lados");
                } else
                    strcpy(mt, "sin nota común: directa");
            } else {
                for (q = 0; q < nb; q++) {
                    if (q)
                        strcat(mt, q == bfx ? " | " : " ");
                    pv_chord_name(brk[q], &brc[q], nm);
                    strcat(mt, nm);
                }
                if (bfx == nb)
                    strcat(mt, " al final");
                else if (bfx == 0)
                    strcat(mt, " al inicio");
            }
            pb_clip(230 - pb_w(&AF_S, mt) < 8 + w + 8 ? 8 + w + 8 : 230 - pb_w(&AF_S, mt), 197, &AF_S, mt,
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
    int32_t bar = pv_meter_bar(pb.song.meter), off = (int32_t)which * bar, cl = pb.song.meter == PV_M68 ? 6 : 4, i, l, q;
    uint8_t hits[16][PV_NDV];
    for (i = 0; i < bar && i < 16; i++) {
        pv_drum_hits_m((int)style, (int)seed, (int)en, pb.song.meter, off + i, 8 * bar, 0, off + i == 0, hits[i]);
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
    pb_head("HOME", "batería", 0, PB_GRAY);
    for (i = top; i < nt && i < top + PB_LROWS; i++, y += PB_LRH) {
        uint32_t on = i == sp, d2 = pb_dstyle(i), hot, ok;
        uint16_t bg = on ? PB_SELBG : PB_BG;
        pb_row_head(i, y, on);
        pb_text(30, y, on ? &AF_M : &AF_S, pb.song.prog[pb.song.part[i].prog].name, on ? PB_RGB(0xff, 0xff, 0xff) : PB_INK, bg,
                'l');
        if (!d2) {
            pb_text(226, y, &AF_S, "—", PB_GRAY, bg, 'r');
            continue;
        }
        hot = on && (pb_hot(2) || pb_hot(3) || pb_hot(4));
        ok = pv_drum_avail((int)d2, pb.song.meter);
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
            strcat(b, " (calla)");
        pb_text(226, y, &AF_M, b, hot ? PB_ACC : ok ? PB_ORNG : PB_GRAY, bg, 'r');
    }
    pb_scroll(top, nt);
    cv_rect(8, 182, 224, 1, PB_LINE);
    ds = pb_dstyle(sp);
    if (!ds)
        pb_text(8, 198, &AF_S, "sin batería · K2 elige un estilo · OCT+ a todas", PB_GRAY, PB_BG, 'l');
    else {
        uint32_t on2 = pb.playing && pb.pl.part == sp, bar = (uint32_t)pv_meter_bar(pb.song.meter);
        int32_t cur = on2 ? (int32_t)(pb.pl.lpos % bar) : -1;
        uint32_t which = on2 ? (pb.pl.lpos / bar) & 1u : 0u;
        char v[24] = "A";
        v[0] = (char)('A' + pb.song.part[sp].dseed % 4u);
        if (pb.song.meter) {
            strcat(v, " · ");
            strcat(v, pv_meter_name(pb.song.meter));
        }
        pb_text(8, 194, &AF_S, PB_KITS[pv_drum_kit((int)ds) % PV_NKIT], PB_GRAY, PB_BG, 'l');
        pb_text(8, 205, &AF_S, v, PB_GRAY, PB_BG, 'l');
        if (pv_drum_avail((int)ds, pb.song.meter))
            pb_drum_grid(ds, pb.song.part[sp].dseed, 64, 184, 168, 5, cur, pb_denergy(sp), which);
        else {
            strcpy(b, pv_drum_name((int)ds));
            strcat(b, " no existe en ");
            strcat(b, pv_meter_name(pb.song.meter));
            strcat(b, ": calla · K2 otro");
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
static const char *const PB_INV_SHORT[4] = {"fund.", "1ª", "2ª", "3ª"};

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
    uint32_t bar = (uint32_t)pv_meter_bar(pb.song.meter);
    char t[12];
    if (s16 % bar == 0u) {
        pb_num(s16 / bar, b);
        strcat(b, s16 == bar ? " compás" : " compases");
    } else if (pb.song.meter == 2) {
        pb_num(s16 / 2u, b);
        strcat(b, s16 % 2u ? ",5" : ",0");
        strcat(b, s16 == 2u ? " corchea" : " corcheas");
    } else {
        pb_num(s16 / 4u, b);
        if (s16 % 4u == 2u)
            strcat(b, "\xC2\xBD");                        /* ½ */
        else if (s16 % 4u) {                              /* x.25 y x.75: toFixed(1) del prototipo */
            b[0] = 0;
            pb_num((s16 * 10u + 2u) / 4u / 10u, b);
            strcat(b, ".");
            pb_num(((s16 * 10u + 2u) / 4u) % 10u, t);
            strcat(b, t);
        }
        strcat(b, s16 == 4u ? " tiempo" : " tiempos");
    }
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

static void pb_draw_seq(void)
{
    const pv_prog *P;
    const pv_player *pl = &pb.pl;
    pv_key K;
    uint32_t n, i, tot, T, u, bar, click, start = 0;
    int32_t sel, x, y0 = 48, h = 46, avail = 224 - 22 - 4, ax;
    char b[48], t[24];
    if (pb.seqnew) {
        pb_head("SEQ", "nueva sección", 0, PB_GRAY);
        pb_seq_tabs(24);
        b[0] = '+';
        b[1] = ' ';
        strcpy(b + 2, pv_role_label(pb.song.naming, pu.addrole));
        pb_text(120, 104, &AF_M, b, PB_INK, PB_BG, 'c');
        pb_text(120, 130, &AF_S, "K2 rol · OCT+ la crea", PB_GRAY, PB_BG, 'c');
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
        strcat(t, "\xC3\x97 en la canción");
    }
    pb_head("SEQ", P->name, u ? t : "sin uso", u ? PB_GRAY : PB_ORNG);
    pb_seq_tabs(24);
    tot = pv_prog_steps(pb.song.meter, P);
    T = tot > 16u ? tot : 16u;
    bar = (uint32_t)pv_meter_bar(pb.song.meter);
    click = pb.song.meter == 2 ? 6u : 4u;
    for (i = 0; i <= tot; i += click)                     /* los tiempos; el compás, más largo */
        cv_rect(8 + (int32_t)(i * (uint32_t)avail / T), y0 + h + 4, 1, i % bar ? 4 : 8, PB_LINE);
    for (i = 0; i < n; i++) {
        uint32_t l = pv_chord_steps(pb.song.meter, P, (int)i), fn = pv_function(K, &P->ch[i]) & 3u;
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
        pv_roman(K, &P->ch[i], b);
        if (pb_w(&AF_M, b) <= w - 6)
            pb_text(x + 3, y0 + 22, &AF_M, b, on ? PB_DARK : PB_INK, bg, 'l');
        else
            pb_clip(x + 3, y0 + 22, &AF_S, b, on ? PB_DARK : PB_INK, bg, w - 4);
        pb_mul(P->ch[i].mul, b);
        pb_clip(x + 3, y0 + 39, &AF_S, b, on ? PB_DARK : PB_GRAY, bg, w - 4);
        start += l;
    }
    ax = 8 + (int32_t)(tot * (uint32_t)avail / T) + 2;
    pb_dashed(ax, y0, 22, h, sel >= (int32_t)n ? 0xFFFFu : PB_RGB(0x5f, 0x5e, 0x5a));
    pb_text(ax + 11, y0 + 29, &AF_M, "+", sel >= (int32_t)n ? 0xFFFFu : PB_RGB(0x5f, 0x5e, 0x5a), PB_BG, 'c');
    /* lo elegido */
    if (sel == -1) {
        if (pu.bdup) {
            strcpy(b, "¿duplicar ");
            strcat(b, P->name);
            strcat(b, "?");
            pb_clip(8, 128, &AF_M, b, PB_ACC, PB_BG, 224);
            pb_text(8, 146, &AF_S, "OCT+ crea una variante para editar aparte", PB_GRAY, PB_BG, 'l');
        } else if (pu.bkill) {
            strcpy(b, "¿borrar ");
            strcat(b, P->name);
            strcat(b, "?");
            pb_clip(8, 128, &AF_M, b, PB_PINK, PB_BG, 224);
            pb_text(8, 146, &AF_S, "OCT+ la borra", PB_GRAY, PB_BG, 'l');
        } else {
            const char *rl = pv_role_label(pb.song.naming, P->role);
            pb_clip(8, 128, &AF_M, P->name, PB_INK, PB_BG, 220 - pb_w(&AF_S, rl));
            pb_text(232, 128, &AF_S, rl, PB_ROLEC[P->role % PV_NROLES], PB_BG, 'r');
            strcpy(b, "base ");
            pb_dur(P->base, b + 5);
            strcat(b, " por acorde");
            pb_text(8, 146, &AF_S, b, PB_GRAY, PB_BG, 'l');
            if (u) {
                strcpy(b, "está ");
                pb_num(u, b + 6);
                strcat(b, u > 1u ? " veces en la canción" : " vez en la canción");
            } else
                strcpy(b, "no está en la canción");
            pb_text(8, 162, &AF_S, b, PB_GRAY, PB_BG, 'l');
        }
    } else if (sel >= (int32_t)n) {
        pb_text(8, 128, &AF_M, n ? "al final" : "sección vacía", PB_INK, PB_BG, 'l');
        pb_text(8, 146, &AF_S, pb.rec ? "blanca: agrega" : "REC: escribir con el teclado", pb.rec ? PB_RED : PB_GRAY,
                PB_BG, 'l');
    } else if (pu.ckill) {
        strcpy(b, "¿borrar ");
        pv_chord_name(K, &P->ch[sel], b + strlen(b));
        strcat(b, "?");
        pb_clip(8, 128, &AF_M, b, PB_PINK, PB_BG, 224);
        pb_text(8, 146, &AF_S, "OCT+ lo borra", PB_GRAY, PB_BG, 'l');
    } else {
        uint32_t fn = pv_function(K, &P->ch[sel]) & 3u;
        strcpy(t, "acorde ");
        pb_num((uint32_t)sel + 1u, t + 7);
        strcat(t, "/");
        pb_num(n, b);
        strcat(t, b);
        pv_chord_name(K, &P->ch[sel], b);
        pb_clip(8, 128, &AF_M, b, PB_INK, PB_BG, 220 - pb_w(&AF_S, t));
        pb_text(232, 128, &AF_S, t, PB_GRAY, PB_BG, 'r');
        pb_dur(pv_chord_steps(pb.song.meter, P, sel), b);
        pb_text(8, 146, &AF_S, b, PB_FNC[fn], PB_BG, 'l');
        pb_text(8, 162, &AF_S, pb.rec ? "blanca: lo reemplaza" : "SEL + K1 lo mueve", pb.rec ? PB_RED : PB_GRAY, PB_BG, 'l');
    }
    cv_rect(8, 182, 224, 1, PB_LINE);
    pv_key_name(K, b);
    pb_text(8, 197, &AF_S, b, PB_GRAY, PB_BG, 'l');
    if (n) {
        pb_dur(tot, b);
        strcat(b, " · ");
        pb_num(n, t);
        strcat(b, t);
        strcat(b, n > 1u ? " acordes" : " acorde");
    } else
        strcpy(b, "vacía");
    pb_text(230, 197, &AF_S, b, PB_INK, PB_BG, 'r');
}

/* el pie: lo que hace cada perilla (K1–K4) y su valor; la girada se ilumina, la bloqueada lleva candado (legendFor y
 * footer2 del prototipo). Sobre K2–K4, si hay grupos, una barra corta por grupo (SELECT) con el activo en verde; al girar
 * SELECT, el nombre de cada grupo encima */
typedef struct { const char *l, *v; uint8_t lock; } pb_slot;
static void pb_legend(uint32_t g, pb_slot *L)
{
    static char v1[24], v2[12];
    uint32_t i, nt = pb.song.npart;
    for (i = 0; i < 4u; i++)
        L[i] = (pb_slot){"", "", 0};
    L[0].l = "\xE2\x86\x95";                                 /* ↕ */
    if (pu.scr == PB_SEQ) {                                  /* la sección, un acorde o "+" */
        const pv_prog *P = &pb.song.prog[pb.sprog];
        int32_t c = pb.csel;
        if (pb.seqnew) {
            L[0].l = "";
            L[1] = (pb_slot){"Rol", pv_role_label(pb.song.naming, pu.addrole), 0};
            return;
        }
        if (c == -1) {
            uint32_t u = pb_uses(pb.sprog);
            if (g == 1u)
                L[1] = (pb_slot){"Duplicar", pu.bdup ? "sí" : "no", 0};
            else if (g == 2u)
                L[1] = (pb_slot){"Borrar", u ? "en uso" : pu.bkill ? "sí" : "no", (uint8_t)(u ? 1 : 0)};
            else {
                pb_dur(P->base, v1);
                L[1] = (pb_slot){"Rol", pv_role_label(pb.song.naming, P->role), 0};
                L[2] = (pb_slot){"Base", v1, 0};
            }
            return;
        }
        if (c >= (int32_t)P->n)
            return;
        if (g == 1u) {
            pv_roman(pb_seq_key(), &P->ch[c], v1);
            L[1] = (pb_slot){"Grado", v1, 0};
        } else if (g == 2u)
            L[1] = (pb_slot){"Borrar", pu.ckill ? "sí" : "no", 0};
        else {
            int ty = pv_chord_type(&P->ch[c]);
            pb_mul(P->ch[c].mul, v2);
            L[1] = (pb_slot){"Durac.", v2, 0};
            L[2] = (pb_slot){"Tipo", ty >= 0 ? pv_type_name(ty) : "otro", 0};
            L[3] = (pb_slot){"Invers.", P->ch[c].inv >= 0 && P->ch[c].inv < 4 ? PB_INV_SHORT[P->ch[c].inv] : "—", 0};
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
            L[1] = (pb_slot){"Pivote", v1, 0};
            L[2] = (pb_slot){"V7", M.v7 ? "sí" : "no", 0};
            return;
        }
        L[1] = (pb_slot){"Estilo", PB_MSTYLE_SHORT[pb_mstyle(sp) % PV_NMS], 0};
        L[2] = (pb_slot){"Tipo", PB_MOD_SHORT[M.trans % PV_NTR], 0};
        if (M.trans == PV_TR_PEDAL) {
            int ped = pv_mod_pedal(&pb.song, (int)sp);
            L[3] = (pb_slot){"Pedal", ped >= 0 ? PB_NOTE[ped] : "—", 0};
        } else if (M.trans)
            L[3] = (pb_slot){"Lugar", PB_PLACE_SHORT[M.place % PV_NPL], 0};
        return;
    }
    if (pu.scr == PB_DRUM) {                                 /* la batería de la parte */
        uint32_t sp = pb.part, ds = pb_dstyle(sp);
        if (!ds) {
            L[1] = (pb_slot){"Estilo", "no", 0};
            return;
        }
        if (g == 1u) {
            L[1] = (pb_slot){"Relleno", pb_dfill(sp) ? "sí" : "no", 0};
            return;
        }
        v2[0] = (char)('A' + pb.song.part[sp].dseed % 4u);
        v2[1] = 0;
        L[1] = (pb_slot){"Estilo", ds < sizeof PB_DRUM_SHORT / sizeof PB_DRUM_SHORT[0] ? PB_DRUM_SHORT[ds] : pv_drum_name((int)ds), 0};
        L[2] = (pb_slot){"Variac.", v2, 0};
        L[3] = (pb_slot){"Energía", PB_ENERGY_NAME[pb_denergy(sp) % 3u], 0};
        return;
    }
    if (pu.row >= nt) {
        pb_add_label(v1, sizeof v1);
        L[1] = (pb_slot){"Agregar", v1, 0};
        return;
    }
    {
        const pv_part *pt = &pb.song.part[pu.row];
        uint8_t lk = (pt->flags & PV_PF_LOCK) != 0;
        if (g == 1u) {
            L[1] = (pb_slot){"Modo", PB_MSHORT[pt->key.mode % PV_NMODES], lk};
            L[2] = (pb_slot){"Bloquear", lk ? "sí" : "no", 0};
        } else if (g == 2u)
            L[1] = (pb_slot){"Borrar", pu.kill ? "sí" : "no", lk};
        else {
            if (pt->loops)
                pb_num(pt->loops, v2);
            else
                memcpy(v2, "\xE2\x88\x9E", 4);
            L[1] = (pb_slot){"Sección", pb.song.prog[pt->prog].name, lk};
            L[2] = (pb_slot){"Tono", PB_NOTE[pt->key.tonic % 12u], lk};
            L[3] = (pb_slot){"Vueltas", v2, lk};
        }
    }
}
/* el nombre de un grupo: lo que dice su primera perilla con rótulo, en minúsculas */
static void pb_grp_name(uint32_t g, char *b, uint32_t n)
{
    pb_slot L[4];
    const char *s = "";
    uint32_t i, k = 0;
    pb_legend(g, L);
    for (i = 1; i < 4u && !L[i].l[0]; i++)
        ;
    if (i < 4u)
        s = L[i].l;
    for (; *s && k + 1u < n; s++)
        b[k++] = (char)(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s);
    b[k] = 0;
}
static void pb_footer(void)
{
    pb_slot L[4];
    uint32_t i, gn = pb_grp_count(), gi = pb_grp(), fl = pb_hot(PB_HOT_SELECT);
    pb_legend(gi, L);
    if (gn > 1u) {
        int32_t x0 = 64, w = 172, gap = 4, sw = (w - gap * ((int32_t)gn - 1)) / (int32_t)gn;
        for (i = 0; i < gn; i++)
            cv_rect(x0 + (int32_t)i * (sw + gap), 204, sw, 3,
                    i == gi ? PB_ACC : fl ? PB_RGB(0x5f, 0x5e, 0x5a) : PB_RGB(0x3a, 0x3a, 0x37));
        if (fl) {
            cv_rect(0, 184, 240, 19, PB_BAR);
            pb_text(8, 200, &AF_S, "SELECT", PB_RGB(0x5f, 0x5e, 0x5a), PB_BAR, 'l');
            for (i = 0; i < gn; i++) {
                char nm[16];
                pb_grp_name(i, nm, sizeof nm);
                pb_text(x0 + (int32_t)i * (sw + gap) + sw / 2, 200, i == gi ? &AF_M : &AF_S, nm,
                        i == gi ? PB_ACC : PB_GRAY, PB_BAR, 'c');
            }
        }
    }
    cv_rect(0, 207, 240, 33, PB_BAR);
    for (i = 0; i < 4u; i++) {
        int32_t x = 4 + (int32_t)i * 58, cx = x + 28;
        char kn[24] = "K1 ";
        uint32_t hot = L[i].l[0] && pb_hot(i + 1u);
        uint16_t bg = PB_BAR;
        kn[1] = (char)('1' + i);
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
        if (i == 0u && !L[0].l[0]) {                      /* K1 sin uso (SEQ "+ nueva") */
            pb_text(cx, 219, &AF_S, "K1", PB_OFF, bg, 'c');
            continue;
        }
        if (i == 0u) {                                    /* K1 ↕: recorre las filas */
            pb_text(cx - 4, 227, &AF_M, "K1", hot ? PB_DARK : PB_GRAY, bg, 'c');
            pb_updown(cx + 12, 216, hot ? PB_DARK : PB_GRAY);
            continue;
        }
        if (!L[i].l[0]) {
            pb_text(cx, 219, &AF_S, kn, PB_OFF, bg, 'c');
            continue;
        }
        strcat(kn, L[i].l);
        pb_text(cx, 219, &AF_S, kn, hot ? PB_DARK : PB_GRAY, bg, 'c');
        if (L[i].v[0])
            pb_clip(cx - pb_w(&AF_M, L[i].v) / 2 < x ? x : cx - pb_w(&AF_M, L[i].v) / 2, 235, &AF_M, L[i].v,
                    hot ? PB_DARK : PB_INK, bg, 54);
    }
}

/* un aviso: una línea corta sobre el pie */
static void pb_toast_draw(void)
{
    if ((int32_t)(pu.toast_until - fm1_ms) <= 0)
        return;
    cv_rect(6, 186, 228, 20, PB_LINE);
    pb_clip(12, 200, &AF_S, pu.toast, PB_INK, PB_LINE, 216);
}

static void pb_page(void)
{
    if (pu.scr == PB_SEQ)
        pb_draw_seq();
    else if (pu.scr == PB_PIVOT)
        pb_draw_pivot();
    else if (pu.scr == PB_DRUM)
        pb_draw_drum();
    else {
        pb_head_home();
        pb_list();
    }
    pb_footer();
    pb_toast_draw();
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
    PB_MIX(pu.row);
    PB_MIX(pb.playing);
    if (pb.playing) {
        PB_MIX(P->part);
        PB_MIX(P->loop);
        PB_MIX(P->idx);
        PB_MIX(P->pos);
        PB_MIX(P->in_mod);
        PB_MIX((fm1_ms * pb.song.bpm / 60000u) & 1u);     /* la carita mira al compás */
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
    PB_MIX(pb.seq | pb.seqnew << 1 | pb.rec << 2 | pu.ckill << 3 | pu.bdup << 4 | pu.bkill << 5);
    PB_MIX(pb.sprog);
    PB_MIX(pb.csel);
    PB_MIX(pu.addrole);
    PB_MIX(pb.pl.solo);
    PB_MIX(pb_hot(PB_HOT_SELECT));
    if ((int32_t)(pu.toast_until - fm1_ms) > 0)
        for (i = 0; pu.toast[i]; i++)
            PB_MIX(pu.toast[i]);
    else
        PB_MIX(0xA5u);
    PB_MIX((fm1_ms % 5300u) < 140u);                      /* parpadeo */
#undef PB_MIX
    return h;
}

static void pibot_draw(void)
{
    uint32_t sig = pb_signature(), b;
    if (pu.drawn && sig == pu.sig)
        return;
    pu.sig = sig;
    pu.drawn = 1;
    for (b = 0; b < 240u; b += PB_BAND) {
        cv_begin(240, PB_BAND, PB_BG);
        cv_oy = -(int32_t)b;
        pb_page();
        cv_oy = 0;
        cv_blit(0, b);
    }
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

/* SEQ: abrir una sección. csel: -1 la sección, n "+"; rec: escribir con el teclado */
static void pb_seq_open(uint32_t prog, int32_t csel, uint32_t rec)
{
    pu.scr = PB_SEQ;
    pu.ckill = pu.bdup = pu.bkill = 0;
    pb.sprog = (uint8_t)prog;
    pb.seqnew = 0;
    pb.csel = (int8_t)csel;
    pb.rec = (uint8_t)rec;
    pb.seq = 1;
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
        } else if (g == 1u && k == 2u)
            pu.bdup = d > 0;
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
            C->deg = (uint8_t)(((C->deg + d) % 7 + 7) % 7);
            C->alt = 0;
            if (C->inv >= pv_chord_ntones(C))
                C->inv = 0;
        } else if (g == 2u && k == 2u)
            pu.ckill = d > 0;
    }
}

/* SEQ: OCT+ crea la sección nueva, duplica, borra la sección o el acorde; OCT− cancela */
static void pb_seq_oct(int d)
{
    pv_prog *P = &pb.song.prog[pb.sprog];
    int r;
    if (pb.seqnew) {
        if (d > 0) {
            r = pv_prog_add(&pb.song, pu.addrole);
            if (r < 0)
                pb_toast("banco lleno (12)");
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
                pb_toast("banco lleno (12)");
            else
                pb.sprog = (uint8_t)r;
        } else if (pu.bkill && d > 0) {
            if (pb.playing)                       /* (πbot) la audición toca esta sección: primero detenerla */
                pb_toast("detén la audición para borrar");
            else if (pv_prog_delete(&pb.song, pb.sprog) < 0)
                pb_toast("está en la canción");
            else
                pb.sprog = (uint8_t)(pb.sprog ? pb.sprog - 1u : 0u);
        }
        pu.bdup = pu.bkill = 0;
        return;
    }
    if (pb.csel >= P->n || !pu.ckill)
        return;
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

static void pb_turn(uint32_t k, int32_t d)
{
    uint32_t nt = pb.song.npart, g = pb_grp();
    pv_part *pt = &pb.song.part[pu.row < nt ? pu.row : 0u];
    if (!d)
        return;
    pu.hot = (uint8_t)k;
    pu.hot_until = fm1_ms + PB_HOT_MS;
    if (k == PB_HOT_SELECT) {                     /* SELECT: el grupo de K2–K4 */
        uint32_t n = pb_grp_count();
        if (n > 1u)
            pu.grps[pu.scr] = (uint8_t)((((int32_t)g + d) % (int32_t)n + (int32_t)n) % (int32_t)n);
        pu.kill = pu.ckill = pu.bdup = pu.bkill = 0;
        return;
    }
    if (pu.scr == PB_SEQ) {
        pb_seq_turn(k, d, g);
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
            while (v && !pv_drum_avail(v, pb.song.meter));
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
            pb_toast("detén la canción para mover");
        else {
            int j = pv_part_move(&pb.song, pu.scr == PB_HOME ? pu.row : pb.part, d > 0 ? 1 : -1);
            if (j >= 0)
                pb_row((uint32_t)j);
            pb_toast("parte movida");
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
    if (pu.scr == PB_SEQ) {
        pb_seq_oct(d);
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
        pb_toast(pb_dstyle(sp) ? "esta batería en todas las partes" : "sin batería en todas las partes");
        return;
    }
    if (pu.scr != PB_HOME)
        return;
    if (pu.row >= nt) {
        uint32_t i = pu.add % pb_add_count();
        int p = (int)i, a;
        if (d <= 0)
            return;
        if (i >= pb.song.nprog) {
            p = pv_prog_add(&pb.song, (uint8_t)(i - pb.song.nprog));
            if (p < 0) {
                pb_toast("banco lleno (12)");
                return;
            }
        }
        a = pv_part_add(&pb.song, p, pb.song.part[nt - 1u].key, -1);
        if (a < 0) {
            pb_toast("máximo 24 partes");
            return;
        }
        pb_row((uint32_t)a);
        return;
    }
    if (pu.kill) {
        if (d > 0) {
            if (nt <= 1u)
                pb_toast("queda una sola parte");
            else {
                if (pb.playing)
                    transport_req = 2;
                pv_part_delete(&pb.song, pu.row);
                pb_row(pu.row < nt - 1u ? pu.row : nt - 2u);
            }
        } else
            pu.kill = 0;
    }
}

static void pibot_input(void)
{
    static const char *const NAME[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY",
                                         "REC", "OCT-", "OCT+"};
    uint32_t pressed = fm1_input_edges(0), b;
    (void)fm1_input_note_edges();                 /* (las teclas las lee pibot_block) */
    for (b = 0; b < NB; b++) {
        if (!((pressed >> panel.btn[b]) & 1u))
            continue;
        if (b == B_PLAY) {                        /* PLAY: la canción desde la parte elegida; otra vez, para */
            if (song.playing || seq_counting())
                transport_req = 2;
            else if (pu.scr == PB_SEQ) {          /* en SEQ: la sección sola, en loop */
                if (!pb.seqnew) {
                    char t[48] = "audición: ";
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
        else if (b == B_HOME && pu.scr == PB_SEQ)
            pb_seq_close();
        else if (b == B_HOME) {                   /* HOME: la página siguiente de HOME, en loop */
            pu.scr = (uint8_t)((pu.scr + 1u) % PB_NSCR);
            pu.flash_until = fm1_ms + 1400u;
            pu.kill = 0;
            if (pu.scr != PB_HOME)
                pu.row = pb.part;
        } else if (b == B_SEQ && pu.scr == PB_SEQ) {   /* SEQ otra vez: la sección siguiente; tras la última, "+ nueva" */
            uint32_t np = pb.song.nprog, cur = pb.seqnew ? np : pb.sprog, nx = (cur + 1u) % (np + 1u);
            pb.seqnew = nx == np;
            if (!pb.seqnew)
                pb.sprog = (uint8_t)nx;
            pb.csel = -1;
            pb.rec = 0;
            pu.ckill = pu.bdup = pu.bkill = 0;
        } else if (b == B_SEQ) {                  /* desde la canción: la sección de la parte elegida, en "+" */
            uint32_t p = pb.song.part[pb.part].prog;
            pb_seq_open(p, pb.song.prog[p].n, 0);
        } else if (b == B_REC) {                  /* REC: escribir acordes con el teclado en la sección */
            if (pu.scr == PB_SEQ && pb.seqnew)
                pb_toast("primero crea la sección: OCT+");
            else if (pu.scr == PB_SEQ) {
                pb.rec = !pb.rec;
                if (pb.rec && pb.csel < 0)
                    pb.csel = 0;
            } else
                pb_seq_open(pb.song.part[pb.part].prog, 0, 1);
        }
        else if (b != B_SCL) {                    /* (SEL: mantenido, con K1 mueve; su toque, más adelante) */
            char t[32];
            size_t n = strlen(NAME[b]);
            memcpy(t, NAME[b], n);
            memcpy(t + n, ": sin uso todavía", sizeof ": sin uso todavía");
            pb_toast(t);
        }
    }
    if (pb.full) {
        pb.full = 0;
        pb_toast("máximo 16 acordes");
    }
    pb_turn(PB_HOT_SELECT, panel_enc(EN_SELECT));
    for (b = 0; b < 4u; b++)
        pb_turn(b + 1u, panel_enc(EN_K1 + b));
}
