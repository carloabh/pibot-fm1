/* (Port 31) el idioma de la pantalla: español o inglés (prototipo v4.61, TT y trTry en index.src.html).
 * El código escribe en español y la traducción ocurre al dibujar: pb_txt (pibot_ui.c), por donde pasan pb_text, pb_w y
 * pb_clip, llama a pb_tr. En español pb_tr no hace nada. El diccionario es pibot/i18n/strings.json, el mismo del
 * prototipo, que pibot/tools/gen_strings.py convierte en build/pibot-gen/pibot_strings.h al compilar:
 *   PB_TRW  texto entero → inglés, ordenado para buscar por bisección; «pantalla|texto» gana sobre el general
 *           (pb_tr_ctx: Tono es Key en HOME, Tone en FX, Tune en el kit);
 *   PB_TRT  plantillas con {} por cada parte variable, que a su vez se traduce ("{} compases" → "{} bars").
 * Si el texto no está entero, se prueba como el prototipo: plantillas; trozos separados por « · », «: », « — », «, »;
 * un número al final; un prefijo de números o flechas; uno de perilla o botón («K2 …», «SEL + …»); un paréntesis al
 * final; y palabra por palabra. Los textos de trabajo salen de una memoria fija (pb_tra), no de la pila.
 * Se incluye después de pibot_app.c y antes de pibot_ui.c (web/emu/felucca_web.c). */
#include "pibot_strings.h"

static uint8_t pb_lang;                          /* 0 español, 1 inglés (GLO P2, K4 Idioma; va en el autoguardado) */
static uint8_t pb_tr_raw;
#ifdef __wasm__
static char pb_trmiss[64][48];                   /* (sólo el simulador) los textos sin traducción */
static uint32_t pb_trmiss_n;
#endif                        /* pb_clip: el texto ya viene traducido */
static const char *pb_tr_ctx(void);              /* pibot_ui.c: "dly", "rvb", "sndd", "glo", "gen" o "" */

#define PB_TRN 96                                /* el texto más largo que se traduce, con su 0 */
#define PB_TRDEPTH 16                            /* niveles de trozos dentro de trozos */
static char pb_tra[PB_TRDEPTH][PB_TRN] PB_POOL;          /* un texto de trabajo por nivel */
static uint32_t pb_tr_lv;
#define PB_CONT(c) (((uint8_t)(c) & 0xC0u) == 0x80u)

static int pb_tr_try(const char *s, size_t n, char *o);

static void pb_tr_cat(char *o, const char *s, size_t n)          /* agrega s[0..n) a o, sin pasarse */
{
    size_t l = strlen(o);
    if (l + n >= PB_TRN)
        n = PB_TRN - 1u - l;
    memcpy(o + l, s, n);
    o[l + n] = 0;
}
/* hay alguna letra (como /[a-zñáéíóú]/i): si no, el texto se deja igual */
static int pb_tr_letters(const char *s, size_t n)
{
    size_t i;
    for (i = 0; i < n; i++) {
        uint8_t c = (uint8_t)s[i];
        if ((c | 0x20u) >= 'a' && (c | 0x20u) <= 'z')
            return 1;
        if (c == 0xC3u && i + 1u < n) {
            uint8_t d = (uint8_t)s[i + 1] | 0x20u;   /* minúscula de Ñ Á É Í Ó Ú */
            if (d == 0xB1u || d == 0xA1u || d == 0xA9u || d == 0xADu || d == 0xB3u || d == 0xBAu)
                return 1;
        }
    }
    return 0;
}
/* «words»: el inglés de s[0..n), o 0 */
static const char *pb_tr_word(const char *s, size_t n)
{
    size_t lo = 0, hi = PB_NTRW;
    while (lo < hi) {
        size_t m = (lo + hi) / 2u;
        int c = strncmp(PB_TRW[m].es, s, n);
        if (!c && PB_TRW[m].es[n])
            c = 1;
        if (!c)
            return PB_TRW[m].en;
        if (c < 0)
            lo = m + 1u;
        else
            hi = m;
    }
    return 0;
}
/* TT: el texto traducido, o el mismo si no se puede; agrega a o */
static void pb_tr_tt(const char *s, size_t n, char *o)
{
    char *t;
    if (!pb_tr_letters(s, n) || pb_tr_lv >= PB_TRDEPTH) {
        pb_tr_cat(o, s, n);
        return;
    }
    t = pb_tra[pb_tr_lv++];
    t[0] = 0;
    if (pb_tr_try(s, n, t))
        pb_tr_cat(o, t, strlen(t));
    else
        pb_tr_cat(o, s, n);
    pb_tr_lv--;
}
/* trTry de s[0..n), agregado a o si se sabe */
static int pb_tr_sub(const char *s, size_t n, char *o)
{
    char *t;
    int r;
    if (pb_tr_lv >= PB_TRDEPTH)
        return 0;
    t = pb_tra[pb_tr_lv++];
    t[0] = 0;
    r = pb_tr_try(s, n, t);
    if (r)
        pb_tr_cat(o, t, strlen(t));
    pb_tr_lv--;
    return r;
}
/* una plantilla: p (con {}) calza con s[0..n) entero; cada {} toma lo menos posible (como (.+?)) */
static int pb_tr_match(const char *p, const char *s, size_t n, const char **cs, size_t *cn, uint32_t k)
{
    size_t i;
    while (*p && !(p[0] == '{' && p[1] == '}')) {
        if (!n || *p != *s)
            return 0;
        p++, s++, n--;
    }
    if (!*p)
        return n == 0u;
    if (k >= 4u)
        return 0;
    p += 2;
    for (i = 1; i <= n; i++) {
        if (i < n && PB_CONT(s[i]))
            continue;
        cs[k] = s;
        cn[k] = i;
        if (pb_tr_match(p, s + i, n - i, cs, cn, k + 1u))
            return 1;
    }
    return 0;
}
/* un carácter de número: [\d\/∞×+\-−.,%#] (y ' si q); su largo en bytes, o 0 */
static size_t pb_tr_num(const char *s, size_t n, int q)
{
    uint8_t c = (uint8_t)s[0];
    if ((c >= '0' && c <= '9') || c == '/' || c == '+' || c == '-' || c == '.' || c == ',' || c == '%' || c == '#' ||
        (q && c == '\''))
        return 1;
    if (n >= 2u && c == 0xC3u && (uint8_t)s[1] == 0x97u)                       /* × */
        return 2;
    if (n >= 3u && c == 0xE2u && (uint8_t)s[1] == 0x88u && ((uint8_t)s[2] == 0x9Eu || (uint8_t)s[2] == 0x92u))   /* ∞ − */
        return 3;
    return 0;
}
/* una flecha o punto del prefijo: [▶▸•·→←↕\s]; su largo, o 0 */
static size_t pb_tr_mark(const char *s, size_t n)
{
    uint8_t c = (uint8_t)s[0];
    if (c == ' ' || c == '\t')
        return 1;
    if (n >= 2u && c == 0xC2u && (uint8_t)s[1] == 0xB7u)                       /* · */
        return 2;
    if (n >= 3u && c == 0xE2u) {
        uint8_t a = (uint8_t)s[1], b = (uint8_t)s[2];
        if ((a == 0x96u && (b == 0xB6u || b == 0xB8u)) || (a == 0x80u && b == 0xA2u) ||
            (a == 0x86u && (b == 0x92u || b == 0x90u || b == 0x95u)))
            return 3;
    }
    return 0;
}
static const char *pb_tr_find(const char *s, size_t n, const char *sep)  /* sep dentro de s[0..n), o 0 */
{
    size_t m = strlen(sep), i;
    for (i = 0; i + m <= n; i++)
        if (!memcmp(s + i, sep, m))
            return s + i;
    return 0;
}

/* trTry: 1 y el inglés en o (vacío al entrar), o 0 si no se sabe */
static int pb_tr_try(const char *s, size_t n, char *o)
{
    static const char *const SEP[4] = {" \xC2\xB7 ", ": ", " \xE2\x80\x94 ", ", "};
    static const char *const PRE[14] = {"SEL + ", "OCT+ ", "OCT\xE2\x88\x92 ", "REC ", "PLAY ", "SELECT: ", "PRESETS: ",
                                        "SELECT ", "ALGORITHM ", "PRESETS ", "SEL+ALGORITHM ", "SEL+FX ", "EDIT ", "GLO "};   /* (v4.65) */
    const char *w, *cs[4];
    size_t cn[4], i, j;
    uint32_t t;
    {                                                /* entero: primero «pantalla|texto» */
        const char *cx = pb_tr_ctx();
        size_t cl = strlen(cx);
        if (cl && cl + 1u + n < PB_TRN && pb_tr_lv < PB_TRDEPTH) {
            char *k = pb_tra[pb_tr_lv];
            memcpy(k, cx, cl);
            k[cl] = '|';
            memcpy(k + cl + 1u, s, n);
            if ((w = pb_tr_word(k, cl + 1u + n)) != 0) {
                pb_tr_cat(o, w, strlen(w));
                return 1;
            }
        }
        if ((w = pb_tr_word(s, n)) != 0) {
            pb_tr_cat(o, w, strlen(w));
            return 1;
        }
    }
    for (t = 0; t < PB_NTRT; t++) {                  /* plantillas */
        const char *e;
        uint32_t k = 0;
        if (!pb_tr_match(PB_TRT[t].es, s, n, cs, cn, 0))
            continue;
        for (e = PB_TRT[t].en; *e; e++) {
            if (e[0] == '{' && e[1] == '}') {
                if (k < 4u)
                    pb_tr_tt(cs[k], cn[k], o);
                k++;
                e++;
            } else
                pb_tr_cat(o, e, 1);
        }
        return 1;
    }
    for (t = 0; t < 4u; t++) {                       /* por trozos */
        const char *p = s, *q, *end = s + n;
        size_t sl = strlen(SEP[t]);
        if (!pb_tr_find(s, n, SEP[t]))
            continue;
        while ((q = pb_tr_find(p, (size_t)(end - p), SEP[t])) != 0) {
            pb_tr_tt(p, (size_t)(q - p), o);
            pb_tr_cat(o, SEP[t], sl);
            p = q + sl;
        }
        pb_tr_tt(p, (size_t)(end - p), o);
        return 1;
    }
    for (i = 1; i < n; i++) {                        /* un número al final: «Coro 2/2» (lo menos posible antes) */
        size_t k = i, c = 0, m;
        if (PB_CONT(s[i]) || s[i - 1] == ' ')
            continue;
        while (k < n && s[k] == ' ')
            k++;
        while (k < n && (m = pb_tr_num(s + k, n - k, 1)) != 0)
            k += m, c++;
        if (!c)
            continue;
        if (k < n && !(k + 1u == n && ((s[k] | 0x20) >= 'a' && (s[k] | 0x20) <= 'z')))
            continue;
        if ((w = pb_tr_word(s, i)) == 0)
            break;                                   /* (el prototipo prueba sólo el primero que calza) */
        pb_tr_cat(o, w, strlen(w));
        pb_tr_cat(o, s + i, n - i);
        return 1;
    }
    {                                                /* un prefijo de números («2 ») o de flechas («▶ ») */
        size_t a = 0, b = 0, m;
        while (a < n && (m = pb_tr_num(s + a, n - a, 0)) != 0)
            a += m;
        if (a)
            while (a + b < n && (s[a + b] == ' ' || s[a + b] == '\t'))
                b++;
        if (a && b) {
            if (a + b == n && b > 1u)
                b--;
            j = a + b;
        } else {
            j = 0;
            while (j < n && (m = pb_tr_mark(s + j, n - j)) != 0)
                j += m;
            if (j == n && j) {                       /* (.+) necesita algo: devuelve el último */
                do
                    j--;
                while (j && PB_CONT(s[j]));
            }
        }
        if (j && j < n) {
            size_t l0 = strlen(o);
            pb_tr_cat(o, s, j);
            if (pb_tr_sub(s + j, n - j, o))
                return 1;
            o[l0] = 0;
        }
    }
    if (n > 1u && s[n - 1] == '*') {                 /* (v4.65) una variante editada: «SINE KEY*» */
        size_t l0 = strlen(o);
        if (pb_tr_sub(s, n - 1u, o)) {
            pb_tr_cat(o, "*", 1);
            return 1;
        }
        o[l0] = 0;
    }
    if (n > 1u && n < 40u && s[0] >= 'a' && s[0] <= 'z') {   /* (Port 34) en minúsculas: «copiar» como «Copiar» */
        char c[40];
        size_t l0 = strlen(o);
        memcpy(c, s, n);
        c[0] = (char)(c[0] - 32);
        if (pb_tr_sub(c, n, o)) {
            if (o[l0] >= 'A' && o[l0] <= 'Z')
                o[l0] = (char)(o[l0] + 32);
            return 1;
        }
        o[l0] = 0;
    }
    j = 0;                                           /* un prefijo de perilla o botón */
    if (n > 2u && s[0] == 'K' && s[1] >= '0' && s[1] <= '9' && (s[2] == ' ' || s[2] == '\t')) {
        j = 2;
        while (j < n && (s[j] == ' ' || s[j] == '\t'))
            j++;
        if (j == n)
            j--;
    } else
        for (t = 0; t < 14u; t++) {
            size_t l = strlen(PRE[t]);
            if (n > l && !memcmp(s, PRE[t], l)) {
                j = l;
                break;
            }
        }
    if (j && j < n) {
        size_t l0 = strlen(o);
        pb_tr_cat(o, s, j);
        if (pb_tr_sub(s + j, n - j, o))
            return 1;
        o[l0] = 0;
    }
    if (n > 2u && (s[n - 1] == ')' || s[n - 1] == ']')) {   /* un paréntesis al final: «x (y)» */
        for (i = 1; i < n; i++) {
            if (PB_CONT(s[i]))
                continue;
            j = i;
            while (j < n && s[j] == ' ')
                j++;
            if (j + 1u < n && (s[j] == '(' || s[j] == '['))
                break;
        }
        if (i < n && pb_tr_lv + 2u <= PB_TRDEPTH) {
            char *a = pb_tra[pb_tr_lv++], *b = pb_tra[pb_tr_lv++];
            int ok;
            a[0] = b[0] = 0;
            ok = pb_tr_try(s, i, a) && pb_tr_try(s + j + 1u, n - j - 2u, b);
            pb_tr_lv -= 2u;
            if (ok) {
                pb_tr_cat(o, a, strlen(a));
                pb_tr_cat(o, s + i, j + 1u - i);
                pb_tr_cat(o, b, strlen(b));
                pb_tr_cat(o, s + n - 1u, 1);
                return 1;
            }
        }
    }
    if (pb_tr_find(s, n, " ")) {                     /* palabra por palabra, si alguna se traduce */
        const char *p = s, *end = s + n, *q;
        int any = 0;
        o[0] = 0;
        for (;;) {
            q = pb_tr_find(p, (size_t)(end - p), " ");
            if (!q)
                q = end;
            w = pb_tr_word(p, (size_t)(q - p));
            if (w) {
                any = 1;
                pb_tr_cat(o, w, strlen(w));
            } else
                pb_tr_cat(o, p, (size_t)(q - p));
            if (q == end)
                break;
            pb_tr_cat(o, " ", 1);
            p = q + 1;
        }
        if (any)
            return 1;
        o[0] = 0;
    }
    return 0;
}

/* el texto en el idioma de la pantalla (para pb_txt) */
static const char *pb_tr(const char *s)
{
    static char b[4][PB_TRN];
    static uint32_t k;
    size_t n;
    char *o;
    if (!pb_lang || pb_tr_raw)
        return s;
    n = strlen(s);
    if (!n || n >= PB_TRN || !pb_tr_letters(s, n))
        return s;
    o = b[k++ & 3u];
    o[0] = 0;
    pb_tr_lv = 0;
    if (pb_tr_try(s, n, o))
        return o;
#ifdef __wasm__
    {                                            /* (Port 34) el simulador anota lo que no supo (TRMISS del prototipo) */
        uint32_t i;
        for (i = 0; i < pb_trmiss_n && strcmp(pb_trmiss[i], s); i++)
            ;
        if (i == pb_trmiss_n && i < 64u) {
            strncpy(pb_trmiss[i], s, sizeof pb_trmiss[0] - 1u);
            pb_trmiss_n++;
        }
    }
#endif
    return s;
}
