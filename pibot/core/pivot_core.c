/* PIVOT — núcleo armónico. Ver pivot_core.h */
#include "pivot_core.h"

/* ================= Escalas y modos ================= */

static const uint8_t SCALES[PV_NMODES][7] = {
    {0, 2, 4, 5, 7, 9, 11},  /* mayor      */
    {0, 2, 3, 5, 7, 8, 10},  /* menor      */
    {0, 2, 3, 5, 7, 9, 10},  /* dórico     */
    {0, 1, 3, 5, 7, 8, 10},  /* frigio     */
    {0, 2, 4, 6, 7, 9, 11},  /* lidio      */
    {0, 2, 4, 5, 7, 9, 10},  /* mixolidio  */
};
/* distancia desde la tónica jónica (mayor relativa) */
static const uint8_t MODE_SHIFT[PV_NMODES] = {0, 9, 2, 4, 5, 7};

const uint8_t *pv_scale(uint8_t mode) { return SCALES[mode < PV_NMODES ? mode : 0]; }

uint8_t pv_parallel_mode(uint8_t mode) {
    switch (mode) {
    case PV_MAJOR: case PV_LYDIAN: case PV_MIXOLYDIAN: return PV_MINOR;
    default: return PV_MAJOR;
    }
}

static int iabs(int x) { return x < 0 ? -x : x; }
static int mod12(int x) { x %= 12; return x < 0 ? x + 12 : x; }

static uint8_t tri_from(int third, int fifth) {
    if (third == 4 && fifth == 7) return PV_Q_MAJ;
    if (third == 3 && fifth == 7) return PV_Q_MIN;
    if (third == 3 && fifth == 6) return PV_Q_DIM;
    if (third == 4 && fifth == 8) return PV_Q_AUG;
    if (third == 2) return PV_Q_SUS2;
    if (third == 5) return PV_Q_SUS4;
    return PV_Q_MAJ;
}

void pv_resolve(pv_key key, const pv_chord *c, pv_resolved *o) {
    uint8_t mode = (c->ext & PV_X_PAR) ? pv_parallel_mode(key.mode) : key.mode;
    const uint8_t *sc = pv_scale(mode);
    int d = pv_chord_deg(c) % 7;
    int dt = mod12(sc[(d + 2) % 7] - sc[d]);
    int df = mod12(sc[(d + 4) % 7] - sc[d]);
    int ds = mod12(sc[(d + 6) % 7] - sc[d]);
    int third = dt, fifth = df, sev = 0;
    int want7 = (c->ext & PV_X_SEV) != 0;

    switch (c->qual) {
    case PV_Q_AUTO:  if (want7) sev = ds; break;
    case PV_Q_MAJ:   third = 4; fifth = 7; if (want7) sev = 11; break;
    case PV_Q_MIN:   third = 3; fifth = 7; if (want7) sev = 10; break;
    case PV_Q_DIM:   third = 3; fifth = 6; if (want7) sev = 10; break;
    case PV_Q_AUG:   third = 4; fifth = 8; if (want7) sev = 10; break;
    case PV_Q_SUS2:  third = 2; fifth = 7; if (want7) sev = 10; break;
    case PV_Q_SUS4:  third = 5; fifth = 7; if (want7) sev = 10; break;
    case PV_Q_MAJ7:  third = 4; fifth = 7; sev = 11; break;
    case PV_Q_MIN7:  third = 3; fifth = 7; sev = 10; break;
    case PV_Q_DOM7:  third = 4; fifth = 7; sev = 10; break;
    case PV_Q_HDIM7: third = 3; fifth = 6; sev = 10; break;
    case PV_Q_DIM7:  third = 3; fifth = 6; sev = 9;  break;
    }
    o->root_pc = (uint8_t)mod12(key.tonic + sc[d] + c->alt);
    o->n = 0;
    o->iv[o->n++] = 0;
    o->iv[o->n++] = (uint8_t)third;
    o->iv[o->n++] = (uint8_t)fifth;
    if (sev) o->iv[o->n++] = (uint8_t)sev;
    if (c->ext & PV_X_FIVE) {                                  /* power chord: sólo fundamental y 5ª */
        o->n = 1; o->iv[0] = 0; o->iv[o->n++] = (uint8_t)fifth; o->tri = PV_Q_MAJ; o->sev = 0; return;
    }
    if (c->ext & PV_X_NINE) o->iv[o->n++] = 14;
    if (c->ext & PV_X_SIX) o->iv[o->n++] = 9;
    if (c->ext & PV_X_ELEV) o->iv[o->n++] = (uint8_t)(third == 4 ? 18 : 17);
    o->tri = tri_from(third, fifth);
    o->sev = (uint8_t)sev;
}

uint8_t pv_function(pv_key key, const pv_chord *c) {
    static const uint8_t FN[12] = {
        PV_FN_T, PV_FN_S, PV_FN_S, PV_FN_T, PV_FN_T, PV_FN_S,
        PV_FN_D, PV_FN_D, PV_FN_S, PV_FN_T, PV_FN_S, PV_FN_D};
    pv_resolved r;
    pv_resolve(key, c, &r);
    return FN[mod12(r.root_pc - key.tonic)];
}

uint8_t pv_snap(pv_key key, uint8_t note) {
    static const int TRY[5] = {0, -1, 1, -2, 2};
    const uint8_t *sc = pv_scale(key.mode);
    for (int t = 0; t < 5; t++) {
        int n = (int)note + TRY[t];
        if (n < 0 || n > 127) continue;
        int pc = mod12(n - key.tonic);
        for (int i = 0; i < 7; i++)
            if (sc[i] == pc) return (uint8_t)n;
    }
    return note;
}

/* ================= Nombres ================= */

static const char *const N_FLAT[12]  = {"C","Db","D","Eb","E","F","Gb","G","Ab","A","Bb","B"};
static const char *const N_SHARP[12] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
static const char *const N_C[12]     = {"C","Db","D","Eb","E","F","F#","G","Ab","A","Bb","B"};

static int put(char *b, int at, const char *s) {
    while (*s) b[at++] = *s++;
    b[at] = 0;
    return at;
}

int pv_note_name(pv_key key, uint8_t pc, char *buf) {
    int ion = mod12(key.tonic - MODE_SHIFT[key.mode < PV_NMODES ? key.mode : 0]);
    const char *const *t = N_FLAT;
    if (ion == 0) t = N_C;
    else if (ion == 7 || ion == 2 || ion == 9 || ion == 4 || ion == 11) t = N_SHARP;
    return put(buf, 0, t[pc % 12]);
}

int pv_key_name(pv_key key, char *buf) {
    static const char *const MS[PV_NMODES] = {"", "m", " dor", " phr", " lyd", " mix"};
    int n = pv_note_name(key, key.tonic, buf);
    return put(buf, n, MS[key.mode < PV_NMODES ? key.mode : 0]);
}

static int suffix(const pv_resolved *r, uint8_t ext, char *b, int at) {
    int sus = r->tri == PV_Q_SUS2 || r->tri == PV_Q_SUS4;
    if (ext & PV_X_FIVE) return put(b, at, "5");
    /* (0.81) con sus, la 6 va antes: «C6/9sus4» (salía «Csus46/9») */
    if (sus && (ext & PV_X_SIX) && !r->sev) at = put(b, at, (ext & PV_X_NINE) ? "6/9" : "6");
    switch (r->tri) {
    case PV_Q_MAJ:
        if (r->sev == 11) at = put(b, at, "maj7");
        else if (r->sev == 10) at = put(b, at, "7");
        break;
    case PV_Q_MIN:
        at = put(b, at, "m");
        if (r->sev == 10) at = put(b, at, "7");
        else if (r->sev == 11) at = put(b, at, "Maj7");
        break;
    case PV_Q_DIM:
        if (r->sev == 10) at = put(b, at, "m7b5");
        else if (r->sev == 9) at = put(b, at, "dim7");
        else at = put(b, at, "dim");
        break;
    case PV_Q_AUG:  at = put(b, at, "+"); if (r->sev) at = put(b, at, "7"); break;
    case PV_Q_SUS2: if (r->sev) at = put(b, at, "7"); at = put(b, at, "sus2"); break;
    case PV_Q_SUS4: if (r->sev) at = put(b, at, "7"); at = put(b, at, "sus4"); break;
    }
    if ((ext & PV_X_SIX) && !r->sev) at = sus ? at : put(b, at, (ext & PV_X_NINE) ? "6/9" : "6");
    else if (ext & PV_X_SIX) at = put(b, at, "(13)");
    if ((ext & PV_X_NINE) && !((ext & PV_X_SIX) && !r->sev)) at = put(b, at, r->sev ? "(9)" : "add9");
    if (ext & PV_X_ELEV) at = put(b, at, r->tri == PV_Q_MAJ || r->tri == PV_Q_AUG ? "(#11)" : "(11)");
    return at;
}

static int letter_of(char ch) { static const char L[] = "CDEFGAB"; for (int i = 0; i < 7; i++) if (L[i] == ch) return i; return 0; }

/* Deletrea una nota del acorde según la letra de la fundamental: en A7, la 3ª es C#, no Db */
static int spell_tone(pv_key key, const pv_resolved *r, int k, char *b, int at) {
    static const uint8_t NAT[7] = {0, 2, 4, 5, 7, 9, 11};
    static const uint8_t STEPS[15] = {0, 1, 1, 2, 2, 3, 4, 4, 4, 6, 6, 6, 0, 1, 1};
    char rn[8];
    pv_note_name(key, r->root_pc, rn);
    int iv = r->iv[k] % 15, letter = (letter_of(rn[0]) + STEPS[iv]) % 7;
    int pc = mod12(r->root_pc + r->iv[k]), acc = mod12(pc - NAT[letter]);
    b[at++] = "CDEFGAB"[letter];
    if (acc == 1) b[at++] = '#'; else if (acc == 2) { b[at++] = '#'; b[at++] = '#'; }
    else if (acc == 11) b[at++] = 'b'; else if (acc == 10) { b[at++] = 'b'; b[at++] = 'b'; }
    b[at] = 0;
    return at;
}

int pv_chord_name(pv_key key, const pv_chord *c, char *buf) {
    pv_resolved r;
    pv_resolve(key, c, &r);
    int at = pv_note_name(key, r.root_pc, buf);
    at = suffix(&r, c->ext, buf, at);
    if ((c->ext & PV_X_PED) && r.root_pc != key.tonic % 12) {     /* pedal: /tónica */
        at = put(buf, at, "/");
        char tn[8]; pv_note_name(key, key.tonic, tn); at = put(buf, at, tn);
    } else if (c->inv > 0 && c->inv < r.n) {
        at = put(buf, at, "/");
        at = spell_tone(key, &r, c->inv, buf, at);
    }
    return at;
}

int pv_roman(pv_key key, const pv_chord *c, char *buf) {
    static const char *const R[12] = {"I","bII","II","bIII","III","IV","#IV","V","bVI","VI","bVII","VII"};
    pv_resolved r;
    pv_resolve(key, c, &r);
    static const char *const D[7] = {"I","II","III","IV","V","VI","VII"};
    int off = mod12(r.root_pc - key.tonic);
    const char *s = R[off];
    const uint8_t *ks = pv_scale(key.mode);
    char rn[8], tn[8], pre[3] = {0, 0, 0};
    pv_note_name(key, r.root_pc, rn);
    pv_note_name(key, key.tonic, tn);
    int dg = (letter_of(rn[0]) - letter_of(tn[0]) + 7) % 7, acc = off - ks[dg];
    if (acc > 6) acc -= 12;
    if (acc < -6) acc += 12;
    int minor_lt = (key.mode == PV_MINOR && dg == 6 && acc == 1);   /* sensible del menor armónico: sin alteración */
    if (acc >= -1 && acc <= 1) {
        s = D[dg];
        if (acc == -1) pre[0] = 'b';
        else if (acc == 1 && !minor_lt) pre[0] = '#';
    }
    int low = (r.tri == PV_Q_MIN || r.tri == PV_Q_DIM), sus = r.tri == PV_Q_SUS2 || r.tri == PV_Q_SUS4;
    int at = 0;
    for (int q = 0; pre[q]; q++) buf[at++] = pre[q];
    for (; *s; s++) {
        char ch = *s;
        if (low && (ch == 'I' || ch == 'V')) ch = (char)(ch + 32);
        buf[at++] = ch;
    }
    buf[at] = 0;
    if (r.tri == PV_Q_DIM) {
        if (r.sev == 10) at = put(buf, at, "\xC3\xB8" "7");      /* ø7 */
        else at = put(buf, at, r.sev == 9 ? "\xC2\xB0" "7" : "\xC2\xB0"); /* °7 / ° */
    } else if (r.tri == PV_Q_AUG) {
        at = put(buf, at, "+");
    } else if (sus) {
        if ((c->ext & PV_X_SIX) && !r.sev && !(c->ext & PV_X_FIVE))   /* (0.81) «I6/9sus4»: salía «Isus46/9» */
            at = put(buf, at, (c->ext & PV_X_NINE) ? "6/9" : "6");
        at = put(buf, at, r.tri == PV_Q_SUS2 ? "sus2" : "sus4");
    } else if (r.sev == 11) {
        at = put(buf, at, "maj7");
    } else if (r.sev == 10) {
        at = put(buf, at, "7");
    }
    if (c->ext & PV_X_FIVE) return put(buf, at, "5");
    if ((c->ext & PV_X_SIX) && !r.sev) at = sus ? at : put(buf, at, (c->ext & PV_X_NINE) ? "6/9" : "add6");
    else if (c->ext & PV_X_NINE) at = put(buf, at, "(9)");
    if (c->ext & PV_X_ELEV) at = put(buf, at, (r.tri == PV_Q_MAJ || r.tri == PV_Q_AUG) ? "(#11)" : "(11)");
    if ((c->ext & PV_X_PED) && r.root_pc != key.tonic % 12) at = put(buf, at, "/I");
    if ((c->ext & PV_X_PED) || (c->ext & (PV_X_SIX | PV_X_ELEV))) return at;
    if (r.n == 3 || (r.n == 4 && (c->ext & PV_X_NINE))) {
        if (c->inv == 1) at = put(buf, at, sus ? "(6)" : "6");   /* (0.81) «Isus4(6)»: salía «Isus46» */
        else if (c->inv == 2) at = put(buf, at, sus ? "(64)" : "64");
    } else if (c->inv > 0) {
        at = put(buf, at, c->inv == 1 ? "/3" : c->inv == 2 ? "/5" : "/7");
    }
    return at;
}

/* ================= Voicing ================= */

int pv_voice(pv_key key, const pv_chord *c, pv_voice_state *vs, uint8_t *notes) {
    pv_resolved r;
    pv_resolve(key, c, &r);

    int binv = (c->inv > 0 && c->inv < r.n) ? r.iv[c->inv] : 0;
    int bass = 36 + mod12(r.root_pc + binv);
    if (c->ext & PV_X_PED) bass = 36 + key.tonic % 12;        /* pedal de tónica */
    if (bass > 44) bass -= 12;
    int nc = pv_chord_nc(c);                                  /* N.C.: nada, o sólo el bajo; la conducción de voces */
    if (nc == PV_NC_SIL) return 0;                            /* sigue desde el último acorde que sonó */
    if (nc == PV_NC_BASS) { notes[0] = (uint8_t)bass; return 1; }

    int pcs[7], m = 0;
    for (int i = 0; i < r.n; i++) {
        int pc = mod12(r.root_pc + r.iv[i]);
        int dup = 0;
        for (int j = 0; j < m; j++) if (pcs[j] == pc) dup = 1;
        if (!dup) pcs[m++] = pc;
    }

    int best[PV_MAX_NOTES], bestc = 0x7fffffff;
    int psum = 0;
    for (int i = 0; i < vs->nup; i++) psum += vs->upper[i];

    for (int L = 52; L <= 64; L++) {
        int lpc = L % 12, ok = 0;
        for (int j = 0; j < m; j++) if (pcs[j] == lpc) ok = 1;
        if (!ok || ((c->ext & PV_X_FIVE) && lpc != pcs[0])) continue;   /* (0.74) power chord: la fundamental abajo */
        int cand[PV_MAX_NOTES], k = 0;
        for (int step = 0; step < 12 && k < m; step++)
            for (int j = 0; j < m; j++)
                if (pcs[j] == (lpc + step) % 12) cand[k++] = L + step;
        int sum = 0;
        for (int i = 0; i < m; i++) sum += cand[i];
        int cost;
        if (vs->nup == m) {
            cost = 0;
            for (int i = 0; i < m; i++) cost += iabs(cand[i] - vs->upper[i]);
        } else if (vs->nup > 0) {
            cost = iabs(sum * vs->nup - psum * m) / vs->nup;
        } else {
            cost = iabs(sum - 62 * m);
        }
        if (cost < bestc) {
            bestc = cost;
            for (int i = 0; i < m; i++) best[i] = cand[i];
        }
    }
    if ((c->ext & PV_X_FIVE) && m == 2) best[m++] = best[0] + 12;   /* (0.74) fundamental, quinta y octava */
    if (c->ext & PV_X_OPEN) {                                 /* abierto: una nota sí, una no, sube una octava */
        for (int i = 1; i < m; i += 2) best[i] += 12;
        for (int i = 1; i < m; i++) for (int j = i; j > 0 && best[j] < best[j - 1]; j--) { int t = best[j]; best[j] = best[j - 1]; best[j - 1] = t; }
        while (best[m - 1] > 86) for (int i = 0; i < m; i++) best[i] -= 12;
    }
    notes[0] = (uint8_t)bass;
    for (int i = 0; i < m; i++) {
        notes[1 + i] = (uint8_t)best[i];
        vs->upper[i] = (uint8_t)best[i];
    }
    vs->nup = (uint8_t)m;
    return 1 + m;
}

/* ================= Pivotes ================= */

static uint8_t pivot_score(uint8_t deg_a, uint8_t fn_b, uint8_t deg_b) {
    uint8_t s;
    if (fn_b == PV_FN_S) s = 3;                   /* predominante: el pivote clásico */
    else if (fn_b == PV_FN_T && deg_b != 0) s = 2; /* sustituto de tónica */
    else s = 1;                                   /* tónica o dominante directa */
    /* desempate: mejor si el pivote no es la tónica de partida */
    return (uint8_t)(s * 2 + (deg_a != 0));
}

int pv_find_pivots(pv_key a, pv_key b, pv_pivot *out) {
    int n = 0;
    for (int da = 0; da < 7; da++) {
        pv_chord ca = {(uint8_t)da, 0, PV_Q_AUTO, 0, 0, 4};
        pv_resolved ra;
        pv_resolve(a, &ca, &ra);
        if (ra.tri == PV_Q_DIM) continue;
        for (int db = 0; db < 7; db++) {
            pv_chord cb = {(uint8_t)db, 0, PV_Q_AUTO, 0, 0, 4};
            pv_resolved rb;
            pv_resolve(b, &cb, &rb);
            if (rb.root_pc != ra.root_pc || rb.tri != ra.tri) continue;
            pv_pivot p;
            p.deg_a = (uint8_t)da; p.deg_b = (uint8_t)db;
            p.root_pc = ra.root_pc; p.tri = ra.tri;
            p.fn_a = pv_function(a, &ca); p.fn_b = pv_function(b, &cb);
            p.score = pivot_score(p.deg_a, p.fn_b, p.deg_b);
            int i = n++;
            while (i > 0 && out[i - 1].score < p.score) { out[i] = out[i - 1]; i--; }
            out[i] = p;
        }
    }
    return n;
}

int pv_destinations(pv_key k, pv_key *out) {
    int n = 0;
    for (int d = 1; d < 7 && n < 5; d++) {
        pv_chord c = {(uint8_t)d, 0, PV_Q_AUTO, 0, 0, 4};
        pv_resolved r;
        pv_resolve(k, &c, &r);
        if (r.tri == PV_Q_MAJ) { out[n].tonic = r.root_pc; out[n].mode = PV_MAJOR; n++; }
        else if (r.tri == PV_Q_MIN) { out[n].tonic = r.root_pc; out[n].mode = PV_MINOR; n++; }
    }
    out[n].tonic = k.tonic;
    out[n].mode = pv_parallel_mode(k.mode);
    n++;
    return n;
}

int pv_bridge(pv_key a, pv_key b, int8_t pick, pv_chord *ch, pv_key *keys) { return pv_bridge_ex(a, b, pick, 1, ch, keys); }

int pv_bridge_ex(pv_key a, pv_key b, int8_t pick, int v7, pv_chord *ch, pv_key *keys) {
    pv_pivot pv[49];
    int n = pv_find_pivots(a, b, pv), k = 0;
    uint8_t fn_b = PV_FN_X;
    if (n > 0) {
        int i = (pick >= 0 && pick < n) ? pick : 0;
        pv_chord c = {pv[i].deg_a, 0, PV_Q_AUTO, 0, 0, 4};
        ch[k] = c; keys[k] = a; k++;
        fn_b = pv[i].fn_b;
    }
    if (v7 && fn_b != PV_FN_D) {
        pv_chord d7 = {4, 0, PV_Q_DOM7, 0, 0, 4};
        ch[k] = d7; keys[k] = b; k++;
    }
    return k;
}

/* ================= Tiempos ================= */

const uint8_t PV_MULS[PV_NMUL]   = {2, 3, 4, 5, 6, 7, 8, 12, 16};
const uint8_t PV_BASES[PV_NBASE] = {2, 4, 8, 16, 32, 64};

uint16_t pv_chord_len(const pv_prog *p, const pv_chord *c) {
    uint16_t m = c->mul ? c->mul : 4;
    uint16_t l = (uint16_t)((p->base * m + 2) / 4);
    return l ? l : 1;
}

/* La duración escrita (en 4/4) se lleva a la métrica: cada comienzo de acorde se escala al compás real y se
   ajusta al tiempo (negra en 3/4, pulso de tres corcheas en 6/8); si eso lo junta con el anterior, a la corchea;
   si tampoco, a la semicorchea. En 4/4 no cambia nada. */
int pv_layout(int meter, int base, const pv_chord *ch, int n, uint16_t *st) {
    int bar = pv_meter_bar(meter);
    static const uint8_t G[PV_NMETER][3] = {{1, 1, 1}, {4, 2, 1}, {6, 2, 1}};
    const uint8_t *g = G[meter >= 0 && meter < PV_NMETER ? meter : 0];
    uint32_t c = 0; int prev = 0; st[0] = 0;
    for (int i = 0; i < n; i++) {
        uint16_t m = ch[i].mul ? ch[i].mul : 4, l = (uint16_t)((base * m + 2) / 4);
        c += l ? l : 1;
        int q = prev + 1;
        for (int k = 0; k < 3; k++) {
            uint32_t den = 16u * g[k], num = c * (uint32_t)bar;
            int t = (int)((2 * num + den) / (2 * den)) * g[k];
            if (t > prev) { q = t; break; }
        }
        st[i + 1] = (uint16_t)q; prev = q;
    }
    return st[n];
}
void pv_song_set_meter(pv_song *s, int meter) {
    if (meter < 0 || meter >= PV_NMETER) return;
    s->meter = (uint8_t)meter;
    for (int i = 0; i < PV_MAX_PROGS; i++) s->prog[i].meter = (uint8_t)meter;
}
/* (0.52) una sección con tiempos exactos: cada acorde dura base × mul / 4 semicorcheas reales, sin ajustar */
static int layout_exact(const pv_prog *p, int n, uint16_t *st) {
    st[0] = 0;
    for (int i = 0; i < n; i++) {
        uint16_t m = p->ch[i].mul ? p->ch[i].mul : 4, l = (uint16_t)((p->base * m + 2) / 4);
        st[i + 1] = (uint16_t)(st[i] + (l ? l : 1));
    }
    return st[n];
}
uint16_t pv_chord_steps(int meter, const pv_prog *p, int i) {
    uint16_t st[PV_MAX_CHORDS + 1];
    if (i < 0 || i >= p->n) return 1;
    if (p->flags & PV_PG_EXACT) layout_exact(p, i + 1, st);
    else pv_layout(meter, p->base, p->ch, i + 1, st);
    return (uint16_t)(st[i + 1] - st[i]);
}
uint16_t pv_prog_steps(int meter, const pv_prog *p) {
    uint16_t st[PV_MAX_CHORDS + 1];
    if (p->flags & PV_PG_EXACT) return (uint16_t)layout_exact(p, p->n, st);
    return (uint16_t)pv_layout(meter, p->base, p->ch, p->n, st);
}

const char *pv_role_name(uint8_t r) { return pv_role_label(PV_NAME_POP, r); }

const char *pv_role_label(uint8_t naming, uint8_t r) {
    static const char *const R[PV_NNAMING][PV_NROLES] = {
        {"Intro", "Verse", "Pre", "Chorus", "Bridge", "Solo", "Outro"},
        {"Intro", "A", "Trans.", "B", "C", "D", "Coda"},
    };
    return R[naming < PV_NNAMING ? naming : 0][r < PV_NROLES ? r : 1];
}

/* ================= Tipos de acorde ================= */

static const struct { uint8_t qual, ext; const char *name; } TYPES[PV_NTYPES] = {
    {PV_Q_AUTO, 0, "diat."}, {PV_Q_AUTO, PV_X_SEV, "7th"}, {PV_Q_AUTO, PV_X_SEV | PV_X_NINE, "9th"},
    {PV_Q_AUTO, PV_X_NINE, "add9"}, {PV_Q_SUS2, 0, "sus2"}, {PV_Q_SUS4, 0, "sus4"},
    {PV_Q_MAJ, 0, "major"}, {PV_Q_MIN, 0, "minor"}, {PV_Q_DOM7, 0, "dom7"},
    {PV_Q_DIM, 0, "dim"}, {PV_Q_AUG, 0, "aug"},
};

const char *pv_type_name(int t) { return (t >= 0 && t < PV_NTYPES) ? TYPES[t].name : "other"; }

int pv_chord_type(const pv_chord *c) {
    uint8_t e = c->ext & (PV_X_SEV | PV_X_NINE);
    for (int t = 0; t < PV_NTYPES; t++) if (TYPES[t].qual == c->qual && TYPES[t].ext == e) return t;
    return -1;
}

void pv_chord_set_type(pv_chord *c, int t) {
    if (t < 0 || t >= PV_NTYPES) return;
    c->qual = TYPES[t].qual;
    /* (0.75) el tipo cambia la calidad, la 7ª y la 9ª; los colores pedidos (prestado, 6ª, 11/#11, abierto, pedal) se
     * quedan. El power chord no: elegir un tipo devuelve la tercera */
    c->ext = (uint8_t)((c->ext & (PV_X_PAR | PV_X_SIX | PV_X_ELEV | PV_X_OPEN | PV_X_PED)) | TYPES[t].ext);
    if (c->inv >= pv_chord_ntones(c)) c->inv = 0;
}

int pv_chord_ntones(const pv_chord *c) {
    pv_key k = {0, PV_MAJOR};
    pv_resolved r;
    pv_resolve(k, c, &r);
    return r.n > 4 ? 4 : r.n;   /* la 9ª no se usa como bajo */
}

/* ================= Banco y estructura ================= */

static void sname(char *dst, const char *src, int max) {
    int i = 0;
    for (; src[i] && i < max - 1; i++) dst[i] = src[i];
    dst[i] = 0;
}
static int slen(const char *a) { int n = 0; while (a[n]) n++; return n; }

static void autoname(pv_song *s, int idx);

int pv_chord_nc(const pv_chord *c) {
    int v = (c->deg & PV_NC_BITS) >> PV_NC_SHIFT;
    return v < PV_NNC ? v : PV_NC_SIL;
}
void pv_chord_set_nc(pv_chord *c, int nc) {
    if (nc < 0 || nc >= PV_NNC) nc = PV_NC_ON;
    c->deg = (uint8_t)((c->deg & ~PV_NC_BITS) | (nc << PV_NC_SHIFT));
}
int pv_prog_is_nc(const pv_prog *p) {
    if (!p->n) return 0;
    for (int i = 0; i < p->n; i++) if (pv_chord_nc(&p->ch[i]) == PV_NC_ON) return 0;
    return 1;
}

int pv_prog_add(pv_song *s, uint8_t role) {
    if (s->nprog >= PV_MAX_PROGS) return -1;
    pv_prog *p = &s->prog[s->nprog];
    p->role = role; p->base = 16; p->n = 0;
    p->meter = s->meter < PV_NMETER ? s->meter : PV_M44; p->arp = 0; p->flags = 0;   /* (0.49, 0.52) */
    for (int i = 0; i < PV_MAX_CHORDS; i++) p->ch[i].arp = 0;           /* (0.50) nada de una sección anterior */
    s->nprog++;
    autoname(s, s->nprog - 1);
    return s->nprog - 1;
}

void pv_song_set_naming(pv_song *s, uint8_t naming) { if (naming < PV_NNAMING) s->naming = naming; }

/* nombre de una sección: el de su rol en el estilo de la canción, numerado si ya hay otra con ese rol */
static void autoname(pv_song *s, int idx) {
    pv_prog *p = &s->prog[idx];
    int count = 0;
    for (int i = 0; i < s->nprog; i++) if (i != idx && s->prog[i].role == p->role && !pv_prog_is_nc(&s->prog[i])) count++;
    sname(p->name, pv_role_label(s->naming, p->role), sizeof p->name);
    if (count) { int l = slen(p->name); if (l < 8) { p->name[l] = ' '; p->name[l + 1] = (char)('1' + count); p->name[l + 2] = 0; } }
}

/* la sección «N.C.» (rol puente, que no cuenta al numerar los puentes): un compás en silencio; «N.C. 2» si ya hay */
int pv_prog_add_nc(pv_song *s) {
    int count = 0;
    for (int i = 0; i < s->nprog; i++) if (pv_prog_is_nc(&s->prog[i])) count++;
    int idx = pv_prog_add(s, PV_R_PUENTE);
    if (idx < 0) return -1;
    pv_prog *p = &s->prog[idx];
    pv_chord c = {0, 0, PV_Q_AUTO, 0, 0, 4};
    pv_chord_set_nc(&c, PV_NC_SIL);
    p->base = 16; p->n = 1; p->ch[0] = c;
    sname(p->name, "N.C.", sizeof p->name);
    if (count) { p->name[4] = ' '; p->name[5] = (char)('1' + (count > 8 ? 8 : count)); p->name[6] = 0; }
    return idx;
}

void pv_prog_set_role(pv_song *s, int idx, uint8_t role) {
    if (idx < 0 || idx >= s->nprog || role >= PV_NROLES) return;
    s->prog[idx].role = role;
    autoname(s, idx);
}

int pv_prog_variant(pv_song *s, int src) {
    if (src < 0 || src >= s->nprog || s->nprog >= PV_MAX_PROGS) return -1;
    pv_prog *p = &s->prog[s->nprog];
    *p = s->prog[src];
    int l = slen(p->name);
    if (l < 9) { p->name[l] = '\''; p->name[l + 1] = 0; } else p->name[8] = '\'';
    return s->nprog++;
}

int pv_prog_delete(pv_song *s, int p) {
    if (p < 0 || p >= s->nprog || s->nprog <= 1) return -1;
    for (int i = 0; i < s->npart; i++) if (s->part[i].prog == p) return -1;
    for (int i = p; i < s->nprog - 1; i++) s->prog[i] = s->prog[i + 1];
    s->nprog--;
    for (int i = 0; i < s->npart; i++) if (s->part[i].prog > p) s->part[i].prog--;
    return 0;
}

int pv_part_add(pv_song *s, int prog, pv_key key, int at) {
    if (s->npart >= PV_MAX_PARTS || prog < 0 || prog >= s->nprog) return -1;
    if (at < 0 || at > s->npart) at = s->npart;
    for (int i = s->npart; i > at; i--) s->part[i] = s->part[i - 1];
    pv_part *pt = &s->part[at];
    pt->prog = (uint8_t)prog; pt->key = key; pt->loops = 2; pt->trans = PV_TR_PIVOT; pt->pivot_pick = -1; pt->flags = 0;
    pt->drum = at > 0 ? s->part[at - 1].drum : 0; pt->dseed = at > 0 ? s->part[at - 1].dseed : 0;   /* hereda la batería de la anterior */
    s->npart++;
    return at;
}

int pv_part_add_role(pv_song *s, uint8_t role, pv_key key, int at) {
    int prog = -1;
    for (int i = 0; i < s->nprog; i++) if (s->prog[i].role == role) { prog = i; break; }
    if (prog < 0) prog = pv_prog_add(s, role);
    if (prog < 0) return -1;
    return pv_part_add(s, prog, key, at);
}

void pv_part_delete(pv_song *s, int i) {
    if (i < 0 || i >= s->npart || s->npart <= 1) return;
    for (int j = i; j < s->npart - 1; j++) s->part[j] = s->part[j + 1];
    s->npart--;
}

int pv_part_move(pv_song *s, int i, int dir) {
    int j = i + dir;
    if (i < 0 || i >= s->npart || j < 0 || j >= s->npart) return i;
    pv_part t = s->part[i]; s->part[i] = s->part[j]; s->part[j] = t;
    return j;
}

void pv_song_transpose(pv_song *s, int semis) {
    for (int i = 0; i < s->npart; i++) s->part[i].key.tonic = (uint8_t)mod12(s->part[i].key.tonic + semis);
}

pv_key pv_prog_context_key(const pv_song *s, int p) {
    for (int i = 0; i < s->npart; i++) if (s->part[i].prog == p) return s->part[i].key;
    pv_key c = {0, PV_MAJOR};
    return c;
}

/* ================= Plantillas ================= */

#define I PV_R_INTRO
#define V PV_R_VERSO
#define P PV_R_PRE
#define C PV_R_CORO
#define B PV_R_PUENTE
#define O PV_R_OUTRO
static const pv_tpl_item T0[] = {{V,2,0},{C,2,0},{V,2,0},{C,2,0}};
static const pv_tpl_item T1[] = {{I,1,0},{V,2,0},{C,2,0},{V,2,0},{C,2,0},{B,1,0},{C,2,0},{O,1,0}};
static const pv_tpl_item T2[] = {{V,2,0},{P,1,0},{C,2,0},{V,2,0},{P,1,0},{C,2,0},{B,1,0},{C,2,0},{C,2,0}};
static const pv_tpl_item T3[] = {{V,1,0},{V,1,0},{B,1,0},{V,1,0}};
static const pv_tpl_item T4[] = {{V,2,0},{C,2,0},{V,2,0},{C,2,0},{B,1,0},{C,2,2}};
static const pv_tpl_item T5[] = {{I,1,0},{P,2,0},{C,2,0},{B,1,0},{P,2,0},{C,2,0},{O,1,0}};
static const pv_tpl_item T6[] = {{V,2,0},{C,2,0},{V,2,0},{B,2,0},{V,2,0}};
static const pv_tpl_item T7[] = {{V,0,0}};
#undef I
#undef V
#undef P
#undef C
#undef B
#undef O
static const struct { const char *name; const pv_tpl_item *it; uint8_t n; } TPL[] = {
    {"Verse-Chorus", T0, 4}, {"Pop", T1, 8}, {"With pre-chorus", T2, 9}, {"AABA", T3, 4},
    {"Final lift", T4, 6}, {"Build / drop", T5, 7}, {"Rondo", T6, 5}, {"Loop", T7, 1},
};
#define NTPL (int)(sizeof TPL / sizeof TPL[0])

int pv_template_count(void) { return NTPL; }
const char *pv_template_name(int t) { return (t >= 0 && t < NTPL) ? TPL[t].name : ""; }
int pv_template_items(int t, const pv_tpl_item **items) {
    if (t < 0 || t >= NTPL) return 0;
    *items = TPL[t].it;
    return TPL[t].n;
}

int pv_template_apply(pv_song *s, int t, pv_key key) {
    if (t < 0 || t >= NTPL) return -1;
    /* comprobar espacio para progresiones nuevas antes de tocar nada */
    int need = 0;
    for (int r = 0; r < PV_NROLES; r++) {
        int used = 0, have = 0;
        for (int j = 0; j < TPL[t].n; j++) if (TPL[t].it[j].role == r) used = 1;
        for (int i = 0; i < s->nprog; i++) if (s->prog[i].role == r) have = 1;
        if (used && !have) need++;
    }
    if (s->nprog + need > PV_MAX_PROGS) return -1;
    s->npart = 0;
    for (int j = 0; j < TPL[t].n; j++) {
        pv_key k = key;
        k.tonic = (uint8_t)mod12(key.tonic + TPL[t].it[j].semis);
        int i = pv_part_add_role(s, TPL[t].it[j].role, k, -1);
        if (i >= 0) s->part[i].loops = TPL[t].it[j].loops;
    }
    return s->npart;
}

/* ================= Paleta ================= */

/* (πbot 0.74) en menor, las dos últimas blancas dan IV mayor (préstamo dórico; con 7, IV7) y V7 (menor armónico; el v
 * de la blanca 5 sigue menor). Dórico, frigio y mixolidio, según la tabla aprobada por Carlo; mayor y lidio como antes */
void pv_palette_chord(uint8_t w, uint16_t mods, int8_t inv, uint8_t mode, pv_chord *o) {
    /* (0.74) las dos últimas blancas, por modo: mayor/lidio iv · bVI; menor IV · V7; dórico bVI · V7;
     * frigio I mayor · V7; mixolidio iv · V7. Con 7, el IV del menor, el I del frigio y el V del mixolidio son dominantes */
    int dom = 0, v7 = mode == PV_MINOR || mode == PV_DORIAN || mode == PV_PHRYGIAN;
    o->alt = 0; o->qual = PV_Q_AUTO; o->ext = 0; o->inv = inv; o->mul = 4;
    if (w < 7) o->deg = w;
    else if (w < 14) { o->deg = (uint8_t)(w - 7); o->ext |= PV_X_SEV; }
    else if (w == 14) {
        o->deg = 3;
        if (mode == PV_DORIAN) { o->deg = 5; o->alt = -1; o->qual = PV_Q_MAJ; }   /* bVI del eólico (maj7 con 7) */
        else if (mode == PV_PHRYGIAN) { o->deg = 0; o->qual = PV_Q_MAJ; dom = 1; } /* frigio dominante */
        else if (mode == PV_MINOR) { o->qual = PV_Q_MAJ; dom = 1; }                /* IV dórico */
        else o->ext |= PV_X_PAR;                                                     /* iv del menor */
    }
    else if (v7) { o->deg = 4; o->ext |= PV_X_PAR | PV_X_SEV; }   /* el V del mayor paralelo, con su 7ª: V7 */
    else if (mode == PV_MIXOLYDIAN) { o->deg = 4; o->qual = PV_Q_MAJ; o->ext |= PV_X_SEV; dom = 1; }
    else { o->deg = 5; o->ext |= PV_X_PAR; }
    if (mods & PV_MOD_SEV) o->ext |= PV_X_SEV;
    if (mods & PV_MOD_NINE) o->ext |= PV_X_NINE;
    if (mods & PV_MOD_SUS) o->qual = PV_Q_SUS4;
    if (mods & PV_MOD_SUS2) o->qual = PV_Q_SUS2;
    if (dom && o->qual == PV_Q_MAJ && (o->ext & PV_X_SEV)) { o->qual = PV_Q_DOM7; o->ext &= (uint8_t)~PV_X_SEV; }
    if ((mods & (PV_MOD_SUS | PV_MOD_SUS2)) == (PV_MOD_SUS | PV_MOD_SUS2)) {   /* (0.74) sus2 + sus4: power chord */
        o->qual = PV_Q_AUTO;
        o->ext |= PV_X_FIVE;
    }
    if (mods & PV_MOD_SIX) o->ext |= PV_X_SIX | PV_X_NINE;
    if (mods & PV_MOD_ELEV) o->ext |= PV_X_ELEV;
    if (mods & PV_MOD_OPEN) o->ext |= PV_X_OPEN;
    if (mods & PV_MOD_PED) o->ext |= PV_X_PED;
    if (mods & PV_MOD_PAR) o->ext |= PV_X_PAR;
}

/* ================= Reproductor ================= */

static const pv_prog *cur_prog(const pv_player *p) {
    if (p->solo >= 0) return &p->song->prog[p->solo];
    return &p->song->prog[p->song->part[p->part].prog];
}

static void voice_cur(pv_player *p) {
    p->nnotes = (uint8_t)pv_voice(p->cur_key, &p->cur, &p->vs, p->notes);
    p->pos = 0;
}

static int next_playable(const pv_song *s, int from);

/* nota común: primero la tónica vieja, luego su 5ª, su 3ª y el resto de su escala, si están en la escala nueva */
int pv_common_tone(pv_key a, pv_key b) {
    static const uint8_t ORD[7] = {0, 4, 2, 3, 5, 1, 6};
    const uint8_t *sa = pv_scale(a.mode), *sb = pv_scale(b.mode);
    for (int k = 0; k < 7; k++) {
        int pc = (a.tonic + sa[ORD[k]]) % 12;
        for (int j = 0; j < 7; j++) if ((b.tonic + sb[j]) % 12 == pc) return pc;
    }
    return -1;
}

pv_modspec pv_mod_spec(const pv_song *s, int i) {
    const pv_part *P = &s->part[i];
    pv_modspec o = { P->trans, !(P->flags & PV_PF_NOV7), (uint8_t)((P->flags & PV_PF_PLACE) >> PV_PF_PLACE_SH) };
    int nx = (i + 1) % s->npart;
    {   /* N.C.: si la parte termina sin acorde o la siguiente empieza sin acorde, el cambio de tonalidad es directo */
        const pv_prog *pa = &s->prog[P->prog], *pb = &s->prog[s->part[nx].prog];
        if ((pa->n && pv_chord_nc(&pa->ch[pa->n - 1]) != PV_NC_ON) || (pb->n && pv_chord_nc(&pb->ch[0]) != PV_NC_ON)) {
            o.trans = PV_TR_DIRECT;
            return o;
        }
    }
    int st = (P->flags & PV_PF_STYLE) >> PV_PF_STYLE_SH;
    if (!st || st >= PV_NMS) return o;
    pv_key a = P->key, b = s->part[nx].key;
    int iv = (b.tonic - a.tonic + 12) % 12, par = a.mode != b.mode;
    int step = !par && (iv == 1 || iv == 2), med = iv == 3 || iv == 4 || iv == 8 || iv == 9 || (iv == 0 && par);
    o.v7 = 1; o.place = PV_PL_BEFORE;
    switch (st) {
    case PV_MS_POP:      o.trans = step ? PV_TR_DIRECT : PV_TR_DOMINANT; break;      /* subidas de tono de golpe; si no, el V7 */
    case PV_MS_CLASSIC:  o.trans = PV_TR_PIVOT; break;                               /* acorde común + V7 */
    case PV_MS_JAZZ:     o.trans = PV_TR_IIV; o.place = PV_PL_SPLIT; break;          /* ii–V que cruza la frontera */
    case PV_MS_DREAM:    if (pv_common_tone(a, b) >= 0) o.trans = PV_TR_PEDAL; else { o.trans = PV_TR_PIVOT; o.v7 = 0; } break;   /* nota que se sostiene */
    case PV_MS_SHOEGAZE: o.trans = pv_common_tone(a, b) >= 0 ? PV_TR_PEDAL : PV_TR_DIRECT; break;                    /* drone o bloque */
    case PV_MS_FILM:     if (med) o.trans = PV_TR_DIRECT; else { o.trans = PV_TR_DOMINANT; o.place = PV_PL_AFTER; } break;   /* el V7 abre la parte nueva */
    }
    return o;
}

int pv_modulation(const pv_song *s, int i, pv_chord *ch, pv_key *keys) {
    if (i < 0 || i >= s->npart) return 0;
    const pv_part *P = &s->part[i];
    pv_modspec M = pv_mod_spec(s, i);
    if (M.trans == PV_TR_DIRECT || M.trans >= PV_NTR) return 0;
    if (s->end_stop && i + 1 >= s->npart) return 0;
    int nx = next_playable(s, (i + 1) % s->npart);
    if (nx < 0) return 0;
    pv_key a = P->key, b = s->part[nx].key;
    if (a.tonic == b.tonic && a.mode == b.mode) return 0;
    if (M.trans == PV_TR_PEDAL) return 0;                    /* no cambia acordes: sólo el bajo */
    pv_chord d7 = {4, 0, PV_Q_DOM7, 0, 0, 4};
    if (M.trans == PV_TR_DOMINANT) { ch[0] = d7; keys[0] = b; return 1; }
    if (M.trans == PV_TR_IIV) { pv_chord ii = {1, 0, PV_Q_AUTO, PV_X_SEV, 0, 4}; ch[0] = ii; keys[0] = b; ch[1] = d7; keys[1] = b; return 2; }
    return pv_bridge_ex(a, b, (P->flags & PV_PF_STYLE) ? -1 : P->pivot_pick, M.v7, ch, keys);
}

int pv_mod_pedal(const pv_song *s, int i) {
    if (i < 0 || i >= s->npart || pv_mod_spec(s, i).trans != PV_TR_PEDAL) return -1;
    if (s->end_stop && i + 1 >= s->npart) return -1;
    int nx = next_playable(s, (i + 1) % s->npart);
    if (nx < 0) return -1;
    pv_key a = s->part[i].key, b = s->part[nx].key;
    if (a.tonic == b.tonic && a.mode == b.mode) return -1;
    return pv_common_tone(a, b);
}

int pv_mod_before(const pv_song *s, int i, int m) {
    int pl = pv_mod_spec(s, i).place;
    if (pl == PV_PL_AFTER) return 0;
    if (pl == PV_PL_SPLIT) return m >= 2 ? m - 1 : m;
    return m;
}

/* al empezar la última vuelta de una parte se arma su modulación: lo que va antes reemplaza sus últimos
   acordes; lo que va después queda pendiente para la primera vuelta de la parte siguiente */
static void arm_mod(pv_player *p) {
    p->mod_n = 0; p->pend_n = 0; p->ped_n = 0; p->pend_ped_n = 0;
    if (p->solo >= 0) return;
    const pv_part *P = &p->song->part[p->part];
    if (!P->loops || p->loop + 1 < P->loops) return;
    int pc = pv_mod_pedal(p->song, p->part);
    if (pc >= 0) { p->ped_pc = (int8_t)pc; p->ped_n = PV_PEDAL_SPAN; p->pend_ped_pc = (int8_t)pc; p->pend_ped_n = PV_PEDAL_SPAN; return; }
    pv_chord ch[3]; pv_key ks[3];
    int m = pv_modulation(p->song, p->part, ch, ks), bf = pv_mod_before(p->song, p->part, m), n = cur_prog(p)->n;
    int k0 = 0;
    if (bf > n) { k0 = bf - n; bf = n; }                     /* sección corta: se quedan los últimos */
    for (int j = 0; j < bf; j++) { p->mod[j] = ch[k0 + j]; p->mod_keys[j] = ks[k0 + j]; }
    p->mod_n = (uint8_t)bf;
    for (int j = k0 + bf; j < m; j++) { p->pend[p->pend_n] = ch[j]; p->pend_keys[p->pend_n] = ks[j]; p->pend_n++; }
}

static void load_chord(pv_player *p) {
    const pv_prog *pr = cur_prog(p);
    if (p->idx >= pr->n) p->idx = 0;            /* la progresión pudo editarse mientras suena */
    if (p->idx == 0) { if (p->loop > 0) { p->post_n = 0; p->post_ped_n = 0; } arm_mod(p); }
    p->cur = pr->ch[p->idx];
    p->cur_key = p->key;
    p->len = pv_chord_steps(pv_pmeter(pr), pr, p->idx);
    p->in_mod = 0;
    if (p->post_n && p->loop == 0 && p->idx < p->post_n) {   /* primera vuelta: abre con lo que dejó la modulación anterior */
        p->cur = p->post[p->idx]; p->cur_key = p->post_keys[p->idx]; p->in_mod = (uint8_t)(p->idx + 1);
    } else if (p->mod_n && p->idx >= pr->n - p->mod_n) {      /* última vuelta: los últimos acordes modulan */
        int k = p->idx - (pr->n - p->mod_n);
        p->cur = p->mod[k]; p->cur_key = p->mod_keys[k]; p->in_mod = (uint8_t)(k + 1);
    }
    voice_cur(p);
    /* pedal de la modulación: la nota común en el bajo, al final de la última vuelta y al comienzo de la siguiente parte */
    int ped = -1;
    if (p->ped_n && p->idx >= pr->n - p->ped_n) ped = p->ped_pc;
    if (p->post_ped_n && p->loop == 0 && p->idx < p->post_ped_n) ped = p->post_ped_pc;
    if (ped >= 0 && p->nnotes) { int b = 36 + ped; if (b > 44) b -= 12; p->notes[0] = (uint8_t)b; if (!p->in_mod) p->in_mod = 1; }
}

void pv_player_start(pv_player *p, const pv_song *s, uint8_t from) {
    p->song = s;
    p->part = from < s->npart ? from : 0;
    p->key = s->part[p->part].key;
    p->loop = p->idx = 0;
    p->pos = p->len = 0;
    p->vs.nup = 0;
    p->nnotes = 0;
    p->started = 0;
    p->solo = -1;
    p->mod_n = p->in_mod = p->post_n = p->pend_n = 0;
    p->ped_n = p->post_ped_n = p->pend_ped_n = 0;
    p->playing = 1;
}

void pv_player_start_solo(pv_player *p, const pv_song *s, uint8_t prog, pv_key key) {
    pv_player_start(p, s, 0);
    p->solo = (int8_t)(prog < s->nprog ? prog : 0);
    p->key = key;
}

void pv_player_stop(pv_player *p) { p->playing = 0; p->nnotes = 0; }

/* salta partes cuya progresión está vacía; devuelve -1 si ninguna suena */
static int next_playable(const pv_song *s, int from) {
    for (int k = 0; k < s->npart; k++) {
        int i = (from + k) % s->npart;
        if (s->prog[s->part[i].prog].n) return i;
    }
    return -1;
}

static void loop_len(pv_player *p) {
    p->llen = pv_prog_steps(pv_pmeter(cur_prog(p)), cur_prog(p)); p->lpos = 0;
}
static int enter_part(pv_player *p, int next, pv_key key) {
    if (p->solo >= 0) {
        if (!p->song->prog[p->solo].n) { pv_player_stop(p); return PV_EV_STOP; }
        p->key = key; p->idx = 0; p->loop = 0;
        loop_len(p);
        load_chord(p);
        return PV_EV_CHORD | PV_EV_SECTION;
    }
    int i = next_playable(p->song, next);
    if (i < 0) { pv_player_stop(p); return PV_EV_STOP; }
    p->part = (uint8_t)i; p->key = p->song->part[i].key;
    p->idx = 0; p->loop = 0;
    p->post_n = p->pend_n; for (int j = 0; j < p->pend_n; j++) { p->post[j] = p->pend[j]; p->post_keys[j] = p->pend_keys[j]; }
    if (p->post_n > p->song->prog[p->song->part[i].prog].n) p->post_n = p->song->prog[p->song->part[i].prog].n;
    p->pend_n = 0;
    p->post_ped_pc = p->pend_ped_pc; p->post_ped_n = p->pend_ped_n; p->pend_ped_n = 0;
    loop_len(p);
    load_chord(p);
    return PV_EV_CHORD | PV_EV_SECTION;
}

static int advance(pv_player *p) {
    const pv_part *P = &p->song->part[p->part];
    const pv_prog *pr = cur_prog(p);
    if (!pr->n) { pv_player_stop(p); return PV_EV_STOP; }
    if (++p->idx < pr->n) { load_chord(p); return PV_EV_CHORD; }
    p->idx = 0;
    p->loop++; p->lpos = 0;
    if (p->solo >= 0) { load_chord(p); return PV_EV_CHORD; }
    if (P->loops && p->loop >= P->loops) {
        if (p->song->end_stop && p->part + 1 >= p->song->npart) { pv_player_stop(p); return PV_EV_STOP; }
        int next = next_playable(p->song, (p->part + 1) % p->song->npart);
        if (next < 0) { pv_player_stop(p); return PV_EV_STOP; }
        return enter_part(p, next, p->song->part[next].key);
    }
    load_chord(p);
    return PV_EV_CHORD;
}

int pv_player_tick(pv_player *p) {
    if (!p->playing) return 0;
    if (!p->started) {
        p->started = 1;
        return enter_part(p, p->part, p->solo >= 0 ? p->key : p->song->part[p->part].key);
    }
    p->lpos++;
    if (++p->pos < p->len) return 0;
    return advance(p);
}

int pv_player_drum(const pv_player *p, uint8_t *vel) {
    for (int i = 0; i < PV_NDV; i++) vel[i] = 0;
    if (!p->playing || !p->song) return 0;
    const pv_part *P = &p->song->part[p->part];
    if (p->solo >= 0) {                     /* audición de una sección en SEQ: la batería de la primera parte que la usa */
        int k = -1; for (int i = 0; i < p->song->npart; i++) if (p->song->part[i].prog == p->solo) { k = i; break; }
        if (k < 0) return 0;
        P = &p->song->part[k];
        int s2 = P->drum & PV_DRUM_STYLE; if (!s2) return 0;
        return pv_drum_hits_m(s2, P->dseed, (P->drum & PV_DRUM_ENERGY) >> PV_DRUM_ESHIFT, pv_pmeter(cur_prog(p)), p->lpos, p->llen, 0, 0, vel);
    }
    int st = P->drum & PV_DRUM_STYLE;
    if (!st) return 0;
    int last = P->loops && p->loop + 1 >= P->loops;
    int fill = last && !(P->drum & PV_DRUM_NOFILL);
    return pv_drum_hits_m(st, P->dseed, (P->drum & PV_DRUM_ENERGY) >> PV_DRUM_ESHIFT, pv_pmeter(cur_prog(p)), p->lpos, p->llen, fill, p->loop == 0 && p->lpos == 0, vel);
}


/* ================= Canciones de fábrica =================
 * Las progresiones de los temas de referencia son aproximaciones
 * basadas en análisis publicados; afinarlas de oído. */

/* las secciones de fábrica se nombran como cualquier otra: por su rol */
static int prog(pv_song *g, uint8_t role, uint8_t base) {
    int i = pv_prog_add(g, role);
    g->prog[i].base = base;
    return i;
}

static void add(pv_song *g, int pi, uint8_t deg, int8_t alt, uint8_t qual, uint8_t ext, int8_t inv, uint8_t mul) {
    pv_prog *s = &g->prog[pi];
    if (s->n >= PV_MAX_CHORDS) return;
    pv_chord *c = &s->ch[s->n++];
    c->deg = deg; c->alt = alt; c->qual = qual; c->ext = ext; c->inv = inv; c->mul = mul; c->arp = 0;
}

static void part(pv_song *g, int pi, uint8_t tonic, uint8_t mode, uint8_t loops, uint8_t trans) {
    pv_key k = {tonic, mode};
    int i = pv_part_add(g, pi, k, -1);
    if (i >= 0) { g->part[i].loops = loops; g->part[i].trans = trans; }
}

/* (port 22) la batería de una canción de fábrica: un estilo en todas las partes; la energía por papel (intro y outro
 * suaves, coro fuerte) y la variación por progresión, para que cada sección se distinga */
static void fdrums(pv_song *g, uint8_t style, uint8_t base_energy) {
    for (int i = 0; i < g->npart; i++) {
        uint8_t r = g->prog[g->part[i].prog].role, e = base_energy;
        if (r == PV_R_INTRO || r == PV_R_OUTRO) e = 1;
        else if (r == PV_R_CORO && base_energy == 0) e = 2;
        g->part[i].drum = (uint8_t)(style | e << PV_DRUM_ESHIFT);
        g->part[i].dseed = (uint8_t)(g->part[i].prog & (PV_DRUM_NVAR - 1));
    }
}

#define A PV_Q_AUTO
#define S7 PV_X_SEV
#define PIV PV_TR_PIVOT
#define DIR PV_TR_DIRECT

/* (0.73) PV_NO_FACTORY: sin las canciones de fábrica (el firmware del FM-1 no las usa y su enlace no quita lo que
   nadie llama: ocupaban 1,8 KB de flash). El simulador y las pruebas las tienen */
#if PV_NO_FACTORY
int pv_factory_count(void) { return 0; }
#else
int pv_factory_count(void) { return 5; }
#endif

/* (port 37) el comienzo limpio: una sección vacía (Verso) en C mayor, a 90 BPM, sin batería. Lo que se toque y escriba
   es lo único que hay; las canciones de fábrica siguen en SAVE */
void pv_song_clean(pv_song *g) {
    int a;
    g->nprog = 0; g->npart = 0; g->end_stop = 0; g->naming = PV_NAME_POP; g->meter = PV_M44;
    sname(g->name, "New", sizeof g->name); g->bpm = 90;
    a = prog(g, PV_R_VERSO, 16);
    part(g, a, 0, PV_MAJOR, 2, PIV);
}

#if PV_NO_FACTORY
void pv_factory_load(int i, pv_song *g) { (void)i; pv_song_clean(g); }
#else
void pv_factory_load(int i, pv_song *g) {
    int a, b, c;
    g->nprog = 0; g->npart = 0; g->end_stop = 0; g->naming = PV_NAME_POP; g->meter = PV_M44;
    switch (i) {
    default:
    case 0:
        sname(g->name, "Pivot demo", sizeof g->name); g->bpm = 90;
        a = prog(g, PV_R_VERSO, 16);
        add(g, a, 1, 0, A, S7, 0, 4); add(g, a, 4, 0, A, S7, 0, 4); add(g, a, 0, 0, A, S7, 0, 4); add(g, a, 5, 0, A, S7, 0, 4);
        b = prog(g, PV_R_CORO, 16);
        add(g, b, 0, 0, A, 0, 0, 4); add(g, b, 2, 0, A, 0, 0, 4); add(g, b, 3, 0, A, 0, 0, 4); add(g, b, 4, 0, A, 0, 0, 4);
        c = prog(g, PV_R_PUENTE, 16);
        add(g, c, 0, 0, A, 0, 0, 4); add(g, c, 5, 0, A, 0, 0, 4); add(g, c, 2, 0, A, 0, 0, 4); add(g, c, 6, 0, A, 0, 0, 4);
        part(g, a, 0, PV_MAJOR, 2, PIV); part(g, b, 7, PV_MAJOR, 2, PIV);
        part(g, c, 4, PV_MINOR, 2, PIV); part(g, b, 9, PV_MAJOR, 2, PIV); /* último coro un tono arriba */
        fdrums(g, 1, 0);                                         /* pop */
        break;
    case 1: /* Everything In Its Right Place (aprox.): 124 BPM, ciclos de 10 tiempos (6+4), centro en C con bII y bIII del frigio.
               ~52 ciclos = 4:12 (la grabación dura 4:11). Reparto de tiempos y forma: estimados. */
        sname(g->name, "Right Place", sizeof g->name); g->bpm = 124;
        a = prog(g, PV_R_INTRO, 16);
        add(g, a, 0, 0, A, 0, 0, 6); add(g, a, 1, -1, PV_Q_MAJ, 0, 0, 2); add(g, a, 2, -1, PV_Q_MAJ, 0, 0, 2);
        b = prog(g, PV_R_CORO, 16);
        add(g, b, 3, 0, A, 0, 0, 3); add(g, b, 0, 0, A, 0, 0, 3);
        add(g, b, 1, -1, PV_Q_MAJ, 0, 0, 2); add(g, b, 2, -1, PV_Q_MAJ, 0, 0, 2);
        c = prog(g, PV_R_VERSO, 16);
        add(g, c, 1, -1, PV_Q_MAJ, 0, 0, 3); add(g, c, 0, 0, A, 0, 0, 3);
        add(g, c, 2, -1, PV_Q_MAJ, 0, 0, 2); add(g, c, 1, -1, PV_Q_MAJ, 0, 0, 2);
        part(g, a, 0, PV_MAJOR, 7, DIR); part(g, b, 0, PV_MAJOR, 8, DIR); part(g, c, 0, PV_MAJOR, 8, DIR);
        part(g, b, 0, PV_MAJOR, 8, DIR); part(g, c, 0, PV_MAJOR, 8, DIR); part(g, b, 0, PV_MAJOR, 8, DIR);
        part(g, a, 0, PV_MAJOR, 5, DIR);
        g->end_stop = 1;
        fdrums(g, 12, 0);                                        /* electro */
        break;
    case 2: /* On the Nature of Daylight: Bb menor, 61 BPM, i – v6 – III6 – VI – VII (Hooktheory).
               Un compás por acorde (estimado); 18 vueltas = 5:54 (la grabación dura 6:11). */
        sname(g->name, "Daylight", sizeof g->name); g->bpm = 61;
        a = prog(g, PV_R_VERSO, 16);
        add(g, a, 0, 0, A, 0, 0, 4); add(g, a, 4, 0, A, 0, 1, 4); add(g, a, 2, 0, A, 0, 1, 4);
        add(g, a, 5, 0, A, 0, 0, 4); add(g, a, 6, 0, A, 0, 0, 4);
        part(g, a, 10, PV_MINOR, 18, DIR);
        g->end_stop = 1;
        fdrums(g, 7, 1);                                         /* cine, suave */
        break;
    case 3: /* American Beauty, "Dead Already" (aprox.): ostinato en C dórico con Eb–F; cambio Eb Ab Cm7 Fsus2.
               85 BPM (detección automática); 70 compases = 3:18 (la grabación dura 3:19). Forma: estimada. */
        sname(g->name, "Beauty", sizeof g->name); g->bpm = 85;
        a = prog(g, PV_R_VERSO, 16);
        add(g, a, 0, 0, A, S7, 0, 4); add(g, a, 2, 0, A, 0, 0, 2); add(g, a, 3, 0, A, 0, 0, 2);
        b = prog(g, PV_R_PUENTE, 16);
        add(g, b, 0, 0, A, 0, 0, 4); add(g, b, 3, 0, A, 0, 0, 4); add(g, b, 5, 0, A, S7, 0, 4); add(g, b, 1, 0, PV_Q_SUS2, 0, 0, 4);
        part(g, a, 0, PV_DORIAN, 8, DIR); part(g, b, 3, PV_MAJOR, 2, DIR);
        part(g, a, 0, PV_DORIAN, 8, DIR); part(g, b, 3, PV_MAJOR, 2, DIR);
        part(g, a, 0, PV_DORIAN, 11, DIR);
        g->end_stop = 1;
        fdrums(g, 9, 1);                                         /* neo soul, suave */
        break;
    case 4: /* Eple (Röyksopp): F menor, 107 BPM, 4/4 (Hooktheory).
               Instrumental: i7 – v7 – VI(2ª inv) – v7(1ª inv). Puente: i – v7(1ª inv) – vii°7 – iv7(1ª inv) – #III7(1ª inv).
               Un compás por acorde y la forma son estimados; 100 compases = 3:44 (la grabación dura 3:51). */
        sname(g->name, "Eple", sizeof g->name); g->bpm = 107;
        a = prog(g, PV_R_VERSO, 16);
        add(g, a, 0, 0, A, S7, 0, 4); add(g, a, 4, 0, A, S7, 0, 4); add(g, a, 5, 0, A, S7, 2, 4); add(g, a, 4, 0, A, S7, 1, 4);
        b = prog(g, PV_R_PUENTE, 16);
        add(g, b, 0, 0, A, 0, 0, 4); add(g, b, 4, 0, A, S7, 1, 4); add(g, b, 6, 1, PV_Q_DIM7, 0, 0, 4);
        add(g, b, 3, 0, A, S7, 1, 4); add(g, b, 2, 1, PV_Q_DOM7, 0, 1, 4);
        part(g, a, 5, PV_MINOR, 2, DIR); part(g, a, 5, PV_MINOR, 4, DIR); part(g, b, 5, PV_MINOR, 2, DIR);
        part(g, a, 5, PV_MINOR, 4, DIR); part(g, b, 5, PV_MINOR, 2, DIR); part(g, a, 5, PV_MINOR, 6, DIR);
        part(g, a, 5, PV_MINOR, 4, DIR);
        g->end_stop = 1;
        fdrums(g, 12, 0);                                        /* electro */
        break;
    }
}
#endif
