/* PIVOT · generador procedural de progresiones
 *
 * Cada estilo es una tabla: un vocabulario de acordes (relativos a la tónica de la sección, con un peso y una
 * marca de "raro" = fuera de lo diatónico) y unas preferencias de movimiento de la fundamental (semitonos).
 * Las reglas de rol dicen dónde empezar y dónde cerrar. La rareza controla cuánto pesan los acordes raros.
 * Sin malloc ni libc: apto para el firmware.
 */
#include "pivot_core.h"

#define A PV_Q_AUTO
#define S7 PV_X_SEV
#define N9 PV_X_NINE
#define PAR PV_X_PAR
#define SIX PV_X_SIX
#define OPN PV_X_OPEN
#define PED PV_X_PED
#define P5 PV_X_FIVE

typedef struct { uint8_t deg; int8_t alt; uint8_t qual, ext, w, odd; } gv;    /* acorde del vocabulario */

#define ELV PV_X_ELEV
#define MJ PV_Q_MAJ
#define MN PV_Q_MIN
#define M7 PV_Q_MAJ7
#define m7 PV_Q_MIN7
#define D7 PV_Q_DOM7

/* mecanismo: cómo se arma la progresión además de la tabla */
enum { G_MARKOV,      /* acorde a acorde, por pesos y saltos                                   */
       G_PLANE,       /* shoegaze: a veces una misma forma de mano se desplaza (movimiento paralelo) */
       G_SWAY,        /* dream pop: vaivén A–B, a veces A–B–A–C                                 */
       G_PEDAL,       /* pedal: el bajo se queda en la tónica y arriba cambia el color           */
       G_MEDIANT,     /* mediantes: tríadas encadenadas por P, L, R y terceras cromáticas        */
       G_JAZZ,        /* jazz: hacia atrás desde la tónica, con preparaciones (ii–V, V/V, sustituto tritonal) */
       G_SCHEMA };    /* neoclásico: esquemas galantes encadenados, con sus inversiones          */

/*                                 deg alt qual    ext        w odd */
static const gv V_POP[] = { {0,0,A,0,9,0}, {3,0,A,0,9,0}, {4,0,A,0,8,0}, {5,0,A,0,8,0}, {1,0,A,0,4,0}, {2,0,A,0,3,0},
                            {6,-1,MJ,0,4,1}, {3,0,A,PAR,3,1} };
/* rock (corpus Rolling Stone 200): I IV V bVII VI bIII bVI; quintas en ambos sentidos; bVII→I fuerte */
static const gv V_ROCK[] = { {0,0,MJ,0,9,0}, {3,0,MJ,0,9,0}, {4,0,MJ,0,7,0}, {6,-1,MJ,0,7,0}, {5,0,A,0,5,0},
                             {2,-1,MJ,0,5,1}, {5,-1,MJ,0,5,1}, {1,0,MJ,0,3,1}, {0,0,MJ,P5,4,0}, {3,0,MJ,P5,3,0} };
/* alternativo: plagal 3,5 veces más que V→I, iv→I, mayor/menor paralelos, uno o dos raros a propósito */
static const gv V_ALT[] = { {0,0,A,0,9,0}, {3,0,A,0,8,0}, {5,0,A,0,5,0}, {4,0,A,0,3,0}, {3,0,A,PAR,7,0}, {2,0,A,0,3,0},
                            {1,-1,MJ,0,4,1}, {2,-1,MJ,0,5,1}, {5,-1,MJ,0,5,1}, {6,-1,MJ,0,4,1}, {2,0,MJ,0,3,1}, {0,0,A,PAR,3,1} };
static const gv V_SHOE[] = { {0,0,PV_Q_SUS2,OPN,9,0}, {3,0,PV_Q_SUS2,OPN,8,0}, {4,0,A,OPN,5,0}, {5,0,A,OPN,6,0},
                             {6,-1,MJ,OPN,6,1}, {2,-1,MJ,OPN,4,1}, {5,-1,MJ,OPN,4,1}, {1,0,A,OPN|N9,4,0} };
static const gv V_DREAM[] = { {0,0,M7,N9,9,0}, {3,0,M7,0,9,0}, {1,0,m7,N9,7,0}, {5,0,m7,0,6,0}, {2,0,m7,0,4,0},
                              {0,0,A,SIX|N9,5,0}, {3,0,A,PAR,4,1}, {5,-1,M7,0,4,1}, {1,0,MJ,0,3,1} };
/* pedal: la tónica abajo; arriba cambian el color y algunos grados cercanos (el bajo lo fija el mecanismo) */
static const gv V_PED[] = { {0,0,A,OPN,9,0}, {0,0,A,OPN|N9,7,0}, {0,0,PV_Q_SUS2,OPN,6,0}, {0,0,PV_Q_SUS4,OPN,4,0},
                            {3,0,A,OPN|N9,7,0}, {5,0,A,OPN,6,0}, {4,0,PV_Q_SUS4,OPN,4,0}, {1,0,A,OPN|N9,4,0},
                            {6,-1,MJ,OPN,5,1}, {2,-1,MJ,OPN,5,1}, {5,-1,MJ,OPN,4,1} };
/* mediantes: sólo como respaldo de pv_generate; en auto manda el mecanismo de transformaciones */
static const gv V_MED[] = { {0,0,MJ,0,9,0}, {2,-1,MJ,0,6,0}, {5,-1,MJ,0,6,0}, {2,0,MJ,0,5,0}, {5,0,MJ,0,5,0},
                            {5,0,MN,0,5,0}, {2,0,MN,0,5,0}, {0,0,MN,0,4,0} };
static const gv V_NEO[] = { {5,0,A,SIX|N9,8,0}, {0,0,A,SIX|N9,8,0}, {3,0,A,N9,7,0}, {2,0,A,0,5,0}, {4,0,A,0,5,0}, {1,0,A,S7,4,0},
                            {3,0,A,PAR,4,1}, {1,-1,MJ,0,3,1} };
static const gv V_JAZZ[] = { {1,0,A,S7,9,0}, {4,0,A,S7,9,0}, {0,0,A,S7|N9,9,0}, {5,0,A,S7,6,0}, {2,0,A,S7,4,0}, {3,0,A,S7,5,0},
                             {1,-1,D7,0,2,1}, {1,0,D7,0,3,1}, {6,-1,D7,0,2,1}, {3,0,m7,PAR,3,1} };
/* neo soul / nu jazz: novenas, maj7#11, ii–V que no resuelve, bajadas por grado */
static const gv V_SOUL[] = { {0,0,M7,N9,9,0}, {1,0,m7,N9,9,0}, {2,0,m7,0,6,0}, {3,0,M7,ELV,8,0}, {5,0,m7,N9,7,0}, {4,0,m7,N9,4,0},
                             {3,0,m7,PAR|N9,5,1}, {2,-1,M7,0,4,1}, {6,-1,M7,0,4,1}, {1,0,D7,N9,3,1}, {5,-1,M7,ELV,3,1} };
static const gv V_RAP[] = { {0,0,m7,0,9,0}, {3,0,m7,0,7,0}, {5,-1,M7,0,8,0}, {6,-1,MJ,0,6,0}, {4,0,m7,0,5,0},
                            {2,-1,M7,0,5,0}, {1,0,m7,0,5,0}, {1,0,PV_Q_HDIM7,0,3,1}, {4,0,D7,0,3,1}, {1,-1,M7,0,3,1} };

typedef struct {
    const char *name;
    const gv *v; uint8_t nv;
    uint8_t move[12];      /* preferencia del salto de la fundamental, en semitonos hacia arriba (0 = repetir) */
    uint8_t mul;           /* duración típica (4 = un compás de base) */
    uint8_t repeat;        /* 1: tiende a ostinato (repite el arranque) */
    uint8_t mech;          /* G_* */
    uint8_t rare_max;      /* acordes raros por loop */
    uint8_t distinct_min;  /* acordes distintos como mínimo (si el largo da) */
} gstyle2;
#define VV(x) x, sizeof x / sizeof(gv)
/* preferencias de salto (semitonos hacia arriba): 0 1 2 3 4 5 6 7 8 9 10 11
 * +5 = V→I (cadencia auténtica), +7 = IV→I (plagal), +2 = bVII→I, 10 = bajar un tono */
static const gstyle2 STY[] = {
    {"pop",         VV(V_POP),   {0,1,5,3,3,8,1,8,3,4,4,1}, 4, 0, G_MARKOV,  1, 3},
    {"rock",        VV(V_ROCK),  {0,1,6,5,3,8,1,8,5,4,6,1}, 4, 0, G_MARKOV,  1, 3},
    {"alternativo", VV(V_ALT),   {1,6,4,6,5,4,2,9,6,4,4,5}, 4, 0, G_MARKOV,  2, 3},
    {"shoegaze",    VV(V_SHOE),  {1,1,6,3,3,8,1,5,3,3,7,1}, 8, 0, G_PLANE,   1, 2},
    {"dream pop",   VV(V_DREAM), {1,1,5,4,5,8,1,7,4,5,4,2}, 8, 0, G_SWAY,    1, 2},
    {"pedal",       VV(V_PED),   {8,2,6,3,3,6,1,5,3,4,6,2}, 8, 1, G_PEDAL,   1, 2},
    {"mediantes",   VV(V_MED),   {0,1,2,8,8,3,1,3,8,8,2,1}, 4, 0, G_MEDIANT, 9, 3},
    {"neoclásico",  VV(V_NEO),   {1,1,5,5,5,7,1,6,5,5,4,2}, 8, 0, G_SCHEMA,  9, 3},
    {"jazz",        VV(V_JAZZ),  {0,2,3,1,2,9,3,4,1,3,3,4}, 4, 0, G_JAZZ,    2, 3},
    {"neo soul",    VV(V_SOUL),  {0,3,6,4,3,8,2,5,4,4,8,3}, 4, 0, G_MARKOV,  2, 2},
    {"rap",         VV(V_RAP),   {0,2,4,3,2,7,1,5,7,3,5,2}, 4, 0, G_MARKOV,  1, 2},
};
#define gstyle gstyle2
#define NSTY ((int)(sizeof STY / sizeof STY[0]))

/* ritmo armónico: cada estilo tiene unos patrones de duración (en cuartos de compás: 2 = 2 tiempos, 4 = 1 compás, 8 = 2) */
typedef struct { uint8_t n, mul[8]; } gpat;
static const gpat P_POP[]   = { {4, {4,4,4,4}}, {4, {4,4,4,4}}, {8, {2,2,2,2,2,2,2,2}}, {3, {4,4,8}} };
static const gpat P_ROCK[]  = { {4, {4,4,4,4}}, {4, {2,2,2,2}}, {4, {4,2,2,8}}, {3, {4,4,8}} };
static const gpat P_ALT[]   = { {3, {6,6,4}}, {4, {4,4,4,4}}, {4, {6,2,4,4}}, {4, {8,8,8,8}} };
static const gpat P_SHOE[]  = { {2, {8,8}}, {3, {8,4,4}}, {4, {4,4,4,4}} };
static const gpat P_DREAM[] = { {2, {8,8}}, {4, {8,8,8,8}}, {4, {4,4,4,4}}, {3, {8,4,4}} };
static const gpat P_PED[]   = { {2, {8,8}}, {3, {8,8,16}}, {4, {8,8,8,8}} };
static const gpat P_MED[]   = { {4, {4,4,4,4}}, {4, {8,8,8,8}}, {3, {8,4,4}}, {6, {4,4,4,4,4,4}} };
static const gpat P_NEO[]   = { {4, {8,8,8,8}}, {4, {4,4,4,4}}, {8, {4,4,4,4,4,4,4,4}}, {3, {8,4,4}} };
static const gpat P_JAZZ[]  = { {4, {4,4,4,4}}, {4, {8,2,2,4}}, {6, {4,4,2,2,2,2}}, {8, {4,4,4,4,2,2,2,2}}, {4, {2,2,2,2}} };
static const gpat P_SOUL[]  = { {4, {4,4,4,4}}, {2, {8,8}}, {4, {8,8,8,8}}, {4, {4,4,2,6}} };
static const gpat P_RAP[]   = { {2, {8,8}}, {2, {4,4}}, {4, {4,4,4,4}}, {3, {8,4,4}} };
#define PP(x) {x, sizeof x / sizeof(gpat)}
static const struct { const gpat *p; uint8_t n; } PATS[] = {   /* mismo orden que STY */
    PP(P_POP), PP(P_ROCK), PP(P_ALT), PP(P_SHOE), PP(P_DREAM), PP(P_PED), PP(P_MED), PP(P_NEO), PP(P_JAZZ), PP(P_SOUL), PP(P_RAP) };
typedef char pats_match_styles[(sizeof PATS / sizeof PATS[0]) == NSTY ? 1 : -1];

int pv_gen_style_count(void) { return NSTY; }
const char *pv_gen_style_name(int s) { return STY[s < 0 || s >= NSTY ? 0 : s].name; }

/* xorshift32: sólo enteros de 32 bits, mismo resultado en el navegador (WASM) y en el FM-1 */
static uint32_t rng(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; *s = x; return x >> 8; }

/* fundamental en semitonos desde la tónica, en mayor (basta para medir saltos) */
static int root_of(const gv *g) { static const uint8_t M[7] = {0, 2, 4, 5, 7, 9, 11}; return (M[g->deg % 7] + g->alt + 12) % 12; }
static int is_tonic(const gv *g) { return g->deg == 0 && g->alt == 0; }
#define R_LOOP 0xF0   /* rol interno del generador simple: progresión pensada para sonar en loop */

static void put(const gv *g, pv_chord *c, uint8_t mul) {
    c->deg = g->deg; c->alt = g->alt; c->qual = g->qual; c->ext = g->ext; c->inv = 0; c->mul = mul;
    c->arp = 0;                                    /* (0.60) la manera y la línea de su sección (antes quedaba sin valor) */
}

/* Rellena las posiciones no fijas de ch[0..len): fixed es una máscara de bits. Devuelve len. */
static int gen_core(int style, uint8_t role, int len, int odd, uint32_t seed, uint16_t fixed, pv_chord *ch, uint8_t *rare);
int pv_generate(int style, uint8_t role, int len, int odd, uint32_t seed, uint16_t fixed, pv_chord *ch) {
    return gen_core(style, role, len, odd, seed, fixed, ch, 0);
}
static int gen_core(int style, uint8_t role, int len, int odd, uint32_t seed, uint16_t fixed, pv_chord *ch, uint8_t *rare) {
    if (style < 0 || style >= NSTY) style = 0;
    if (len < 2) len = 2;
    if (len > 8) len = 8;
    const gstyle *S = &STY[style];
    /* la semilla se mezcla con estilo y rol: la misma semilla da progresiones distintas en cada estilo, pero siempre las mismas */
    uint32_t r = (seed + 1u) * 2654435761u ^ ((uint32_t)style << 24) ^ ((uint32_t)role << 16) ^ (uint32_t)len;
    if (!r) r = 0x9E3779B9u;
    for (int w = 0; w < 4; w++) rng(&r);
    int prev = -1;                                 /* índice de vocabulario del anterior */
    for (int i = 0; i < len; i++) {
        if (fixed & (1u << i)) {                   /* fijo: se respeta; se busca en el vocabulario para medir el salto */
            prev = -1;
            for (int k = 0; k < S->nv; k++) if (S->v[k].deg == ch[i].deg && S->v[k].alt == ch[i].alt) prev = k;
            continue;
        }
        if (S->repeat && i >= 2 && !(role == R_LOOP && i == len - 1 && i % 2 == 0) && (rng(&r) % 100) < 55) {   /* en loop el último no repite el primero */   /* ostinato: vuelve sobre el arranque */
            ch[i] = ch[i % 2]; if (rare) rare[i] = rare[i % 2];
            continue;
        }
        uint32_t w[16], tot = 0;
        for (int k = 0; k < S->nv; k++) {
            const gv *g = &S->v[k];
            uint32_t x = g->w * 10;
            if (g->odd) x = x * (uint32_t)(odd < 0 ? 0 : odd > 100 ? 100 : odd) / 50;   /* rareza 0: nunca · 50: tal cual · 100: el doble */
            if (prev >= 0) x = x * S->move[(root_of(g) - root_of(&S->v[prev]) + 12) % 12] / 4;
            /* reglas de rol */
            int first = i == 0, last = i == len - 1;
            if (first && (role == PV_R_CORO || role == PV_R_INTRO) && !is_tonic(g)) x /= 40;
            if (first && role == PV_R_PUENTE && is_tonic(g)) x /= 8;
            if (first && role == PV_R_VERSO && is_tonic(g)) x = x * 2 / 3;
            if (last && role == PV_R_PRE && !(g->deg == 4 && g->alt == 0) && !(g->deg == 3 && g->alt == 0)) x /= 15;
            if (last && (role == PV_R_VERSO || role == PV_R_PRE || role == PV_R_PUENTE) && is_tonic(g)) x /= 6;
            if (last && role == PV_R_OUTRO && !is_tonic(g)) x /= 8;
            /* loop: que la tónica se oiga al arrancar, que el último lleve de vuelta y no sea el mismo que el primero */
            if (first && role == R_LOOP && is_tonic(g)) x *= 3;
            if (last && role == R_LOOP && len > 2 && is_tonic(g)) x /= 4;
            if (last && role == R_LOOP && len > 1 && g->deg == ch[0].deg && g->alt == ch[0].alt) x /= 12;
            if (i + 1 < len && (fixed & (1u << (i + 1))) ) {        /* que conecte con el fijo siguiente */
                for (int q = 0; q < S->nv; q++) if (S->v[q].deg == ch[i + 1].deg && S->v[q].alt == ch[i + 1].alt) { x = x * S->move[(root_of(&S->v[q]) - root_of(g) + 12) % 12] / 4; break; }
            }
            if (prev == k && S->move[0] < 2) x /= 4;                /* no repetir salvo que el estilo lo pida */
            w[k] = (g->odd && odd <= 0) ? 0 : x + 1; tot += w[k];
        }
        if (!tot) { w[0] = tot = 1; }
        uint32_t pick = rng(&r) % tot, acc = 0; int k = 0;
        for (; k < S->nv - 1; k++) { acc += w[k]; if (pick < acc) break; }
        while (!w[k] && k > 0) k--;
        put(&S->v[k], &ch[i], S->mul); if (rare) rare[i] = S->v[k].odd;
        prev = k;
    }
    return len;
}

/* ---------- mediantes: transformaciones sobre tríadas (raíz en semitonos desde la tónica, mayor/menor) ---------- */
static void pc_to_chord(int pc, int minor, pv_chord *c) {
    static const uint8_t DEG[12] = {0,1,1,2,2,3,3,4,5,5,6,6};
    static const int8_t  ALT[12] = {0,-1,0,-1,0,0,1,0,-1,0,-1,0};
    pc = (pc % 12 + 12) % 12;
    c->deg = DEG[pc]; c->alt = ALT[pc]; c->qual = minor ? PV_Q_MIN : PV_Q_MAJ; c->ext = 0; c->inv = 0;
}
/* las 7 vecinas de una tríada: P, R, L y cuatro mediantes cromáticas (misma cualidad, ±3 y ±4 semitonos) */
static void neighbors(int pc, int mi, int *npc, int *nmi, uint8_t *w) {
    npc[0] = pc;                          nmi[0] = !mi; w[0] = 3;   /* P: C ↔ Cm             */
    npc[1] = mi ? pc + 3 : pc + 9;        nmi[1] = !mi; w[1] = 4;   /* R: C ↔ Am             */
    npc[2] = mi ? pc + 8 : pc + 4;        nmi[2] = !mi; w[2] = 4;   /* L: C ↔ Em             */
    npc[3] = pc + 3; nmi[3] = mi; w[3] = 3;                         /* C → Eb                */
    npc[4] = pc + 9; nmi[4] = mi; w[4] = 3;                         /* C → A                 */
    npc[5] = pc + 4; nmi[5] = mi; w[5] = 3;                         /* C → E                 */
    npc[6] = pc + 8; nmi[6] = mi; w[6] = 4;                         /* C → Ab (cadencia de cine) */
    for (int k = 0; k < 7; k++) npc[k] = (npc[k] % 12 + 12) % 12;
}
static int gen_mediant(int len, uint32_t *r, pv_chord *ch) {
    int pc = 0, mi = 0;
    pc_to_chord(0, 0, &ch[0]);
    for (int i = 1; i < len; i++) {
        int npc[7], nmi[7]; uint8_t w[7]; uint32_t tot = 0, ww[7];
        neighbors(pc, mi, npc, nmi, w);
        for (int k = 0; k < 7; k++) {
            uint32_t x = w[k] * 4u;
            if (npc[k] == 0 && i < len - 1) x /= 3;                          /* no volver a I a mitad de camino */
            for (int j = 0; j < i; j++) { pv_chord t; pc_to_chord(npc[k], nmi[k], &t);
                if (t.deg == ch[j].deg && t.alt == ch[j].alt && t.qual == ch[j].qual) { x /= 4; break; } }
            if (i == len - 1) {                                              /* el último tiene que volver a I con una transformación */
                int b[7], bm[7]; uint8_t bw[7], ok = 0; neighbors(npc[k], nmi[k], b, bm, bw);
                for (int q = 0; q < 7; q++) if (b[q] == 0 && !bm[q]) ok = 1;
                if (!ok || (npc[k] == 0 && !nmi[k])) x = 0;
            }
            ww[k] = x; tot += x;
        }
        int k = 0;
        if (tot) { uint32_t pick = rng(r) % tot, acc = 0; for (; k < 6; k++) { acc += ww[k]; if (pick < acc) break; } while (!ww[k] && k > 0) k--; }
        pc = npc[k]; mi = nmi[k]; pc_to_chord(pc, mi, &ch[i]);
    }
    return len;
}

/* ---------- jazz: se arma hacia atrás desde la tónica. Cada acorde prepara al que viene (el último prepara la
   vuelta a la tónica del compás 1): a un acorde de llegada lo prepara su dominante (o el sustituto tritonal), a una
   dominante la prepara su ii7 (o otra dominante: cadena de dominantes), a un ii7 lo prepara su V7 o el vi7. ---------- */
typedef struct { int8_t pc; uint8_t q; } jz;
static void jz_put(jz j, pv_chord *c, int ninth) {
    pc_to_chord(j.pc, 0, c); c->qual = j.q; c->ext = (ninth && (j.q == PV_Q_MAJ7 || j.q == PV_Q_MIN7)) ? PV_X_NINE : 0;
}
static int gen_jazz(int len, uint32_t *r, pv_chord *ch, uint8_t *rare) {
    jz seq[8]; int n = len < 2 ? 2 : len > 8 ? 8 : len;
    seq[0].pc = 0; seq[0].q = PV_Q_MAJ7;
    if ((rng(r) % 100) < 20) { seq[0].pc = 4; seq[0].q = PV_Q_MIN7; }        /* a veces arranca en iii7 (sustituto de I) */
    for (int i = 0; i < n; i++) rare[i] = 0;
    for (int i = n - 1; i >= 1; i--) {
        jz t = (i == n - 1) ? (jz){0, PV_Q_MAJ7} : seq[i + 1], p; int x = rng(r) % 100;
        if (t.q == PV_Q_DOM7) {
            if (x < 70) { p.pc = (int8_t)((t.pc + 7) % 12); p.q = PV_Q_MIN7; }                  /* su ii7 */
            else { p.pc = (int8_t)((t.pc + 7) % 12); p.q = PV_Q_DOM7; }                          /* cadena de dominantes */
        } else if (t.q == PV_Q_MIN7 && t.pc != 0) {
            if (x < 50) { p.pc = (int8_t)((t.pc + 7) % 12); p.q = PV_Q_DOM7; }                  /* V7 del ii */
            else { p.pc = (int8_t)((t.pc + 7) % 12); p.q = (p.pc == 9 || p.pc == 2 || p.pc == 4) ? PV_Q_MIN7 : PV_Q_DOM7; }   /* vi7 → ii7 por quintas */
        } else {
            if (x < 70) { p.pc = (int8_t)((t.pc + 7) % 12); p.q = PV_Q_DOM7; }                  /* su V7 */
            else { p.pc = (int8_t)((t.pc + 1) % 12); p.q = PV_Q_DOM7; rare[i] = 1; }             /* sustituto tritonal */
        }
        seq[i] = p;
    }
    /* si la cadena llegó a un acorde muy lejano para el arranque, se cambia por un IV o un vi diatónico */
    for (int i = 1; i < n; i++) { int pc = seq[i].pc; if ((pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10) && seq[i].q != PV_Q_DOM7) { seq[i].pc = 5; seq[i].q = PV_Q_MAJ7; } }
    for (int i = 0; i < n; i++) jz_put(seq[i], &ch[i], (rng(r) % 100) < 35);
    return n;
}

/* ---------- neoclásico: esquemas galantes (Gjerdingen). Cada uno trae su bajo, por eso las inversiones. ---------- */
typedef struct { uint8_t deg, qual, ext; int8_t inv; } sc;
typedef struct { const char *name; uint8_t n; sc c[4]; } schema;
#define D7 PV_Q_DOM7
static const schema SCH[] = {
    {"Romanesca",  4, {{0, A, 0, 0}, {4, A, 0, 1}, {5, A, 0, 0}, {0, A, 0, 1}}},           /* I  V6  vi  I6       (bajo 1-7-6-3) */
    {"Prinner",    4, {{3, A, 0, 0}, {0, A, 0, 1}, {4, D7, 0, 2}, {0, A, 0, 0}}},          /* IV  I6  V4/3  I     (bajo 4-3-2-1) */
    {"Fonte",      4, {{5, D7, 0, 1}, {1, A, 0, 0}, {4, D7, 0, 1}, {0, A, 0, 0}}},         /* V6/5/ii  ii  V6/5  I */
    {"Monte",      4, {{0, D7, 0, 1}, {3, A, 0, 0}, {1, D7, 0, 1}, {4, A, 0, 0}}},         /* V6/5/IV  IV  V6/5/V  V */
    {"Meyer",      4, {{0, A, 0, 0}, {4, D7, 0, 2}, {4, D7, 0, 1}, {0, A, 0, 0}}},         /* I  V4/3  V6/5  I */
    {"Quiescenza", 4, {{0, D7, 0, 0}, {3, A, 0, 2}, {6, PV_Q_DIM7, PV_X_PED, 0}, {0, A, 0, 0}}},   /* sobre pedal de tónica */
    {"Convergente",4, {{0, A, 0, 1}, {1, A, PV_X_SEV, 1}, {1, D7, 0, 1}, {4, A, 0, 0}}},   /* I6  ii6/5  V6/5/V  V */
    {"Fenaroli",   4, {{4, D7, 0, 1}, {0, A, 0, 0}, {4, D7, 0, 2}, {0, A, 0, 1}}},         /* V6/5  I  V4/3  I6 */
    {"Do-Re-Mi",   3, {{0, A, 0, 0}, {4, A, 0, 1}, {0, A, 0, 1}}},                          /* I  V6  I6 */
    {"Romanesca·saltos", 4, {{0, A, 0, 0}, {4, A, 0, 0}, {5, A, 0, 0}, {2, A, 0, 0}}},      /* I  V  vi  iii       (bajo 1-5-6-3) */
    {"Prinner·vii",4, {{3, A, 0, 0}, {0, A, 0, 1}, {6, A, 0, 1}, {0, A, 0, 0}}},           /* IV  I6  vii°6  I */
    {"Lamento",    4, {{0, A, 0, 0}, {4, A, 0, 1}, {3, A, 0, 1}, {4, A, 0, 0}}},           /* I  V6  IV6  V        (bajo 1-7-6-5) */
    {"Ponte",      4, {{4, A, 0, 0}, {4, D7, 0, 0}, {1, A, 0, 2}, {4, D7, 0, 0}}},         /* sobre la dominante: V  V7  ii6/4  V7 */
};
#undef D7
#define NSCH ((int)(sizeof SCH / sizeof SCH[0]))
/* encadenamientos típicos: abrir (Romanesca, Do-Re-Mi, Meyer) → secuencia (Fonte, Monte) → cerrar (Prinner, Convergente) */
static const uint8_t SCH_OPEN[] = {0, 4, 7, 9, 11, 8}, SCH_MID[] = {2, 3, 5, 12}, SCH_CLOSE[] = {1, 6, 10};   /* el 8 (Do-Re-Mi, 3 acordes) va al final: sólo para loops cortos */
static void sc_put(const sc *x, pv_chord *c) { c->deg = x->deg; c->alt = 0; c->qual = x->qual; c->ext = x->ext; c->inv = x->inv; }
static int gen_schema(int len, uint32_t *r, pv_chord *ch, uint8_t *rare) {
    int n = 0, want = len < 3 ? 3 : len > 8 ? 8 : len;
    uint8_t plan[3]; int np = 0;
    if (want <= 4) plan[np++] = (uint8_t)((rng(r) % 2) ? SCH_OPEN[rng(r) % 5] : (rng(r) % 2 ? SCH_CLOSE[rng(r) % 3] : SCH_MID[rng(r) % 4]));
    else { plan[np++] = SCH_OPEN[rng(r) % 5]; plan[np++] = (rng(r) % 2) ? SCH_MID[rng(r) % 4] : SCH_CLOSE[rng(r) % 3]; }
    for (int k = 0; k < np && n < want; k++) {
        const schema *S = &SCH[plan[k]];
        for (int i = 0; i < S->n && n < want; i++) sc_put(&S->c[i], &ch[n++]);
    }
    while (n < want) { const schema *S = &SCH[SCH_CLOSE[rng(r) % 3]]; for (int i = 0; i < S->n && n < want; i++) sc_put(&S->c[i], &ch[n++]); }
    if (want == 3 && plan[0] != 8) { const schema *S = &SCH[8]; for (int i = 0; i < 3; i++) sc_put(&S->c[i], &ch[i]); }
    /* para que el loop avance: si termina igual que empieza, el último pasa a V (semicadencia) */
    if (ch[n - 1].deg == ch[0].deg && ch[n - 1].inv == ch[0].inv) { ch[n - 1].deg = 4; ch[n - 1].qual = PV_Q_DOM7; ch[n - 1].ext = 0; ch[n - 1].inv = 0; }
    /* color neoclásico: novena o 6/9 en tónica y subdominante en posición fundamental, a veces */
    for (int i = 0; i < n; i++) if (ch[i].qual == PV_Q_AUTO && !ch[i].inv && !ch[i].ext && (ch[i].deg == 0 || ch[i].deg == 3 || ch[i].deg == 5)) {
        uint32_t x = rng(r) % 100; if (x < 25) ch[i].ext = PV_X_NINE; else if (x < 40 && ch[i].deg != 5) ch[i].ext = PV_X_SIX | PV_X_NINE; }
    for (int i = 0; i < n; i++) rare[i] = 0;
    return n;
}

/* ---------- curación: medir un candidato y quedarse con el primero que pasa ---------- */
static int same_chord(const pv_chord *a, const pv_chord *b) { return a->deg == b->deg && a->alt == b->alt && a->qual == b->qual && a->ext == b->ext; }
static int same_root(const pv_chord *a, const pv_chord *b) { return a->deg == b->deg && a->alt == b->alt; }
static int score(const gstyle *S, int style, const pv_chord *ch, const uint8_t *rare, int n) {
    int sc = 100, distinct = 0, nrare = 0, reps = 0;
    for (int i = 0; i < n; i++) {
        int seen = 0; for (int j = 0; j < i; j++) if (same_chord(&ch[i], &ch[j])) seen = 1;
        if (!seen) distinct++;
        if (rare[i]) nrare++;
        if (i && same_chord(&ch[i], &ch[i - 1])) reps++;
    }
    int need = S->distinct_min < n ? S->distinct_min : n;
    if (distinct < need) sc -= 40 * (need - distinct);
    if (nrare > S->rare_max) sc -= 30 * (nrare - S->rare_max);
    if (reps) sc -= 25 * reps;
    if (n > 1 && same_chord(&ch[0], &ch[n - 1])) sc -= 40;             /* la vuelta quedaría pegada */
    /* cliché del pop: I–V–vi–IV en cualquier rotación; permitido, pero no dominante */
    if (style == 0 && n == 4) {
        static const uint8_t C[4] = {0, 4, 5, 3};
        for (int o = 0; o < 4; o++) { int hit = 1; for (int i = 0; i < 4; i++) if (ch[i].deg != C[(i + o) % 4] || ch[i].alt) hit = 0; if (hit) sc -= 30; }
    }
    return sc;
}
static uint32_t sub_seed(int style, uint32_t seed, int attempt) {
    uint32_t h = 0x9E3779B9u ^ ((uint32_t)style << 24) ^ (seed << 8) ^ (uint32_t)attempt;
    h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu; h ^= h >> 16;
    return h ? h : 0xA5A5A5A5u;
}

/* Una sola perilla: el estilo decide cuántos acordes, cuánto dura cada uno y cuáles. Reproducible por semilla:
 * se prueban hasta 8 candidatos derivados de la semilla y se queda el primero que pasa (o el mejor). */
#define GEN_TRIES 8
int pv_generate_auto(int style, uint32_t seed, pv_chord *ch) {
    if (style < 0 || style >= NSTY) style = 0;
    const gstyle *S = &STY[style];
    pv_chord best[8]; int best_n = 0, best_sc = -100000;
    for (int t = 0; t < GEN_TRIES; t++) {
        uint32_t r = sub_seed(style, seed, t);
        for (int w = 0; w < 3; w++) rng(&r);
        const gpat *P = &PATS[style].p[rng(&r) % PATS[style].n];
        pv_chord c[8]; uint8_t rare[8] = {0};
        int n = P->n;
        if (S->mech == G_MEDIANT) {
            gen_mediant(n, &r, c);
            for (int i = 0; i < n; i++) rare[i] = 0;
        } else if (S->mech == G_JAZZ) {
            n = gen_jazz(n, &r, c, rare);
        } else if (S->mech == G_SCHEMA) {
            n = gen_schema(n, &r, c, rare);
        } else {
            n = gen_core(style, R_LOOP, n, 35, rng(&r), 0, c, rare);
        }
        if (S->mech == G_PLANE && (rng(&r) % 100) < 55) {             /* una sola forma que se desplaza */
            static const uint8_t SQ[4] = {PV_Q_MAJ, PV_Q_SUS2, PV_Q_MAJ, PV_Q_MAJ};
            static const uint8_t SX[4] = {PV_X_OPEN, PV_X_OPEN, PV_X_OPEN | PV_X_FIVE, PV_X_OPEN | PV_X_NINE};
            int sh = rng(&r) % 4;
            for (int i = 0; i < n; i++) { c[i].qual = SQ[sh]; c[i].ext = SX[sh]; rare[i] = 0; }
        }
        if (S->mech == G_SWAY && n == 4 && (rng(&r) % 100) < 60) {     /* A–B–A–C */
            c[2] = c[0]; rare[2] = rare[0];
            if (same_root(&c[3], &c[1]) || same_root(&c[3], &c[0])) { c[3] = c[1]; c[3].ext ^= PV_X_NINE; }
        }
        if (S->mech == G_PEDAL)                                         /* bajo en la tónica salvo en la propia tónica */
            for (int i = 0; i < n; i++) if (c[i].deg || c[i].alt) c[i].ext |= PV_X_PED;
        for (int i = 0; i < n; i++) { c[i].mul = P->mul[i]; c[i].arp = 0; }   /* (0.60) la arp: de su sección */
        int sc = score(S, style, c, rare, n);
        if (sc > best_sc) { best_sc = sc; best_n = n; for (int i = 0; i < n; i++) best[i] = c[i]; }
        if (sc >= 100) break;
    }
    for (int i = 0; i < best_n; i++) ch[i] = best[i];
    return best_n;
}

/* Estira o encoge las duraciones para que el loop dure `bars` compases, conservando las proporciones
 * (resto mayor: la suma queda exacta). Mínimo un tiempo por acorde. Devuelve el total en cuartos de compás. */
int pv_gen_fit(pv_chord *ch, int n, int bars) {
    if (n <= 0 || bars <= 0) return 0;
    int T = bars * 4, N = 0;
    for (int i = 0; i < n; i++) N += ch[i].mul ? ch[i].mul : 4;
    if (T < n) T = n;
    int sum = 0, rem[8] = {0};
    for (int i = 0; i < n && i < 8; i++) {
        int m = ch[i].mul ? ch[i].mul : 4, x = m * T;
        ch[i].mul = (uint8_t)(x / N); rem[i] = x % N;
        if (!ch[i].mul) { ch[i].mul = 1; rem[i] = -1; }
        sum += ch[i].mul;
    }
    while (sum < T) { int b = 0; for (int i = 1; i < n; i++) if (rem[i] > rem[b]) b = i; ch[b].mul++; rem[b] = -1000000; sum++; }
    while (sum > T) { int b = -1; for (int i = 0; i < n; i++) if (ch[i].mul > 1 && (b < 0 || ch[i].mul > ch[b].mul)) b = i; if (b < 0) break; ch[b].mul--; sum--; }
    return sum;
}
