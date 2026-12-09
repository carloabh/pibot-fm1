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

static struct {
    uint8_t row;                             /* la fila elegida: una parte, o npart = la fila "+" */
    uint8_t grp;                             /* el grupo de K2–K4 (SELECT): 0 sección·tono·vueltas, 1 modo·bloqueo, 2 borrar */
    uint8_t kill;                            /* borrar: "sí" puesto, OCT+ confirma */
    uint8_t add;                             /* fila "+": qué agrega (las secciones que existen, luego "nueva: rol") */
    uint8_t hot;                             /* 1..4 K1–K4, 5 SELECT: lo que se giró hace poco */
    uint32_t hot_until, lock_until, toast_until;   /* fm1_ms */
    char toast[48];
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

/* UTF-8 a los códigos de la fuente: Latin-1 por su código, ∞ = 0x87, … = 0x85; el resto, '?' */
static const char *pb_txt(const char *s)
{
    static char b[4][48];
    static uint32_t k;
    char *o = b[k++ & 3u], *e = o + sizeof b[0] - 1;
    const uint8_t *p = (const uint8_t *)s;
    while (*p && o < e) {
        if (*p < 0x80u)
            *o++ = (char)*p++;
        else if ((*p & 0xE0u) == 0xC0u && p[1]) {
            *o++ = (char)(((*p & 0x1Fu) << 6) | (p[1] & 0x3Fu));
            p += 2;
        } else if (p[0] == 0xE2u && p[1] == 0x88u && p[2] == 0x9Eu) {
            *o++ = '\x87';
            p += 3;
        } else if (p[0] == 0xE2u && p[1] == 0x80u && p[2] == 0xA6u) {
            *o++ = '\x85';
            p += 3;
        } else {
            *o++ = '?';
            while (*++p && (*p & 0xC0u) == 0x80u)
                ;
        }
    }
    *o = 0;
    return b[(k - 1u) & 3u];
}

/* texto con la línea base en y (como el canvas del prototipo); al = 'l', 'r' o 'c'; devuelve el ancho */
static int32_t pb_text(int32_t x, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg, char al)
{
    const char *t = pb_txt(s);
    int32_t w = text_w(f, t);
    if (al == 'r')
        x -= w;
    else if (al == 'c')
        x -= w / 2;
    cv_text_on(x, y - f->asc, f, t, fg, bg);
    return w;
}
static int32_t pb_w(const aafont_t *f, const char *s) { return text_w(f, pb_txt(s)); }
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
static uint32_t pb_grp_count(void) { return pb_on_part() ? 3u : 1u; }
static uint32_t pb_grp(void) { return pu.grp < pb_grp_count() ? pu.grp : pb_grp_count() - 1u; }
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
static void pb_head(void)
{
    const pv_player *P = &pb.pl;
    char r[24];
    uint16_t rc = PB_GRAY;
    int32_t x = 8 + pb_text(8, 14, &AF_M, "HOME", PB_INK, PB_BG, 'l') + 6, rw;
    if (pb.playing && P->in_mod) {
        char a[8];
        memcpy(r, "modula ", 8);
        pb_num((uint32_t)P->in_mod, a);
        strcat(r, a);
        strcat(r, "/");
        pb_num(P->mod_n, a);
        strcat(r, a);
        rc = PB_PINK;
    } else if (pb.playing) {
        char a[8];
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
    rw = pb_w(&AF_S, r) + 8;
    pb_clip(x, 14, &AF_S, pb.song.name, PB_GRAY, PB_BG, 218 - x - rw);
    pb_text(218, 14, &AF_S, r, rc, PB_BG, 'r');
    pb_face(224, 5);
    cv_rect(0, 19, 240, 1, PB_BAR);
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
    L[0].l = "â";                                 /* ↕ */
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
                memcpy(v2, "â", 4);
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
    pb_head();
    pb_list();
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
    PB_MIX(pu.grp);
    PB_MIX(pu.kill);
    PB_MIX(pu.add);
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
            pu.grp = (uint8_t)((((int32_t)g + d) % (int32_t)n + (int32_t)n) % (int32_t)n);
        pu.kill = 0;
        return;
    }
    if (k == 1u && pb_sel_held() && pu.row < nt) {     /* SEL + K1: mueve la parte */
        if (pb.playing)
            pb_toast("detén la canción para mover");
        else {
            int j = pv_part_move(&pb.song, pu.row, d > 0 ? 1 : -1);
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
            else {
                if (pu.row < pb.song.npart)
                    pb.part = pu.row;
                transport_req = 1;
            }
        } else if (b == B_OCTUP || b == B_OCTDN)
            pb_oct(b == B_OCTUP ? 1 : -1);
        else if (b != B_SCL) {                    /* (SEL: mantenido, con K1 mueve; su toque, más adelante) */
            char t[32];
            size_t n = strlen(NAME[b]);
            memcpy(t, NAME[b], n);
            memcpy(t + n, ": sin uso todavía", sizeof ": sin uso todavía");
            pb_toast(t);
        }
    }
    pb_turn(PB_HOT_SELECT, panel_enc(EN_SELECT));
    for (b = 0; b < 4u; b++)
        pb_turn(b + 1u, panel_enc(EN_K1 + b));
}
