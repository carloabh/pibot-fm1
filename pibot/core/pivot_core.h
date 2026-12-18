/* PIVOT — núcleo armónico portable (C99, sin malloc, sin libc).
 * Mismo código para el prototipo web (WASM) y para el firmware del FM-1.
 */
#ifndef PIVOT_CORE_H
#define PIVOT_CORE_H

#include <stdint.h>

/* ---------- Modos ---------- */
enum { PV_MAJOR, PV_MINOR, PV_DORIAN, PV_PHRYGIAN, PV_LYDIAN, PV_MIXOLYDIAN, PV_NMODES };

/* ---------- Calidad de acorde ---------- */
enum {
    PV_Q_AUTO = 0,          /* diatónico: se deduce de la escala */
    PV_Q_MAJ, PV_Q_MIN, PV_Q_DIM, PV_Q_AUG, PV_Q_SUS2, PV_Q_SUS4,
    PV_Q_MAJ7, PV_Q_MIN7, PV_Q_DOM7, PV_Q_HDIM7, PV_Q_DIM7
};

/* Extensiones (bits) */
#define PV_X_SEV  1   /* agregar 7ª diatónica           */
#define PV_X_NINE 2   /* agregar 9ª                     */
#define PV_X_PAR  4   /* tomar el grado del modo paralelo (intercambio modal) */
#define PV_X_SIX  8   /* agregar 6ª (con 9ª: 6/9)        */
#define PV_X_ELEV 16  /* agregar #11 (acorde mayor) u 11 (menor) */
#define PV_X_OPEN 32  /* voicing abierto: notas repartidas en dos octavas */
#define PV_X_PED  64  /* pedal: el bajo queda en la tónica de la tonalidad */
#define PV_X_FIVE 128 /* power chord: fundamental y 5ª, sin 3ª */

/* Funciones armónicas */
enum { PV_FN_T, PV_FN_S, PV_FN_D, PV_FN_X };

/* Transiciones entre secciones */
/* modulación hacia la parte siguiente: se aplica en la última vuelta, reemplazando sus últimos acordes */
enum { PV_TR_DIRECT, PV_TR_PIVOT, PV_TR_DOMINANT, PV_TR_IIV, PV_TR_PEDAL, PV_NTR };

typedef struct { uint8_t tonic; uint8_t mode; } pv_key;

/* Un acorde se guarda relativo a la tonalidad (grado + alteración),
 * así una progresión se transporta o pivotea sin reescribirla. */
typedef struct {
    uint8_t deg;    /* 0..6                                   */
    int8_t  alt;    /* -1 bemol, 0, +1 sostenido               */
    uint8_t qual;   /* PV_Q_*                                 */
    uint8_t ext;    /* PV_X_*                                 */
    int8_t  inv;    /* 0 fundamental, 1 primera, 2 segunda... */
    uint8_t mul;    /* multiplicador de la base en cuartos: 4 = ×1, 7 = ×1.75 */
    uint8_t arp;    /* (0.49) cómo se toca. Bits 0-3: 0 = la manera de su sección, 1..PV_NARP = la manera A..H de la
                     * canción. (0.60) Bits 4-7: su línea de bajo, 0 = la de su sección, 1 = ninguna, 2..9 = la 1..8 */
} pv_chord;
#define PV_NARP 8   /* (0.49) maneras de tocar un acorde por canción (A..H; 0.60: eran 12); las guarda la app, no el
                     * núcleo, como las líneas de bajo */

/* N.C. (sin acorde): un acorde puede callar la armonía y dejar sólo el bajo (la nota grave que tendría: su
 * fundamental, o la de su inversión), o callar todo. La batería no depende de esto. El estado va en los bits 4-5 de
 * deg (el grado usa 0..6): cabe en las canciones guardadas, cuyos acordes quedan todos en «suena». Leer el grado
 * siempre con pv_chord_deg */
enum { PV_NC_ON, PV_NC_BASS, PV_NC_SIL, PV_NNC };
#define PV_NC_SHIFT 4
#define PV_NC_BITS  0x30
#define pv_chord_deg(c) ((c)->deg & 7)
int  pv_chord_nc(const pv_chord *c);
void pv_chord_set_nc(pv_chord *c, int nc);

#define PV_MAX_CHORDS   16
#define PV_MAX_PROGS    12
#define PV_MAX_PARTS    24
#define PV_MAX_NOTES    7

/* Roles de una progresión dentro de la canción */
enum { PV_R_INTRO, PV_R_VERSO, PV_R_PRE, PV_R_CORO, PV_R_PUENTE, PV_R_SOLO, PV_R_OUTRO, PV_NROLES };

/* Banco: una progresión es material sin tonalidad fija (grados) */
typedef struct {
    char     name[10];
    uint8_t  role;
    uint8_t  base;        /* duración base en semicorcheas (4 = un tiempo) */
    uint8_t  n;
    pv_chord ch[PV_MAX_CHORDS];
    uint8_t  meter;       /* (0.49) la métrica de la sección: PV_M44, PV_M34, PV_M68 */
    uint8_t  arp;         /* (0.49) cómo se tocan sus acordes. Bits 0-3: 0..PV_NARP-1 = la manera A..H.
                           * (0.60) Bits 4-7: su línea de bajo, 0 = ninguna, 1..8 = la 1..8 */
    uint8_t  flags;       /* (0.52) PV_PG_*                                                   */
} pv_prog;
#define PV_PG_EXACT 0x01  /* (0.52) los largos son semicorcheas reales, sin ajustarlos a la métrica (REC TIEMPO) */
#define PV_PG_MASK  0x01

/* Estructura: una parte pone una progresión en un lugar, con tonalidad propia */
typedef struct {
    uint8_t  prog;
    pv_key   key;
    uint8_t  loops;       /* 0 = infinito */
    uint8_t  trans;       /* transición hacia la parte siguiente */
    int8_t   pivot_pick;  /* -1 auto, >=0 índice en la lista de pivotes */
    uint8_t  flags;       /* PV_PF_*: bloqueo y opciones del puente */
    uint8_t  drum;        /* batería: bits 0-4 estilo (0 = sin batería), bit 5 sin relleno */
    uint8_t  dseed;       /* variación del ritmo (0..99) */
} pv_part;
#define PV_DRUM_STYLE   0x1F   /* dseed: variación 0..3 (A, B, C, D) */
#define PV_DRUM_NOFILL  0x20
#define PV_DRUM_ENERGY  0xC0   /* bits 6-7: 0 media, 1 suave, 2 fuerte */
#define PV_DRUM_ESHIFT  6

/* opciones de la parte (pv_part.flags) */
#define PV_PF_LOCK      0x01   /* sección, tono, modo y vueltas no se pueden cambiar */
#define PV_PF_NOV7      0x02   /* modulación por pivote sin el V7 de la tonalidad nueva */
#define PV_PF_PLACE_SH  2      /* bits 2-3: dónde suena la modulación (PV_PL_*) */
#define PV_PF_PLACE     0x0C
#define PV_PF_STYLE_SH  4      /* bits 4-6: estilo de modulación (PV_MS_*); 0 = personal, usa tipo/lugar/V7 guardados */
#define PV_PF_STYLE     0x70
#define PV_PF_MASK      0x7F
enum { PV_PL_BEFORE, PV_PL_SPLIT, PV_PL_AFTER, PV_NPL };
/* Estilos de modulación: reglas que eligen tipo, V7 y lugar según el salto entre las dos tonalidades */
enum { PV_MS_PERSONAL, PV_MS_POP, PV_MS_CLASSIC, PV_MS_JAZZ, PV_MS_DREAM, PV_MS_SHOEGAZE, PV_MS_FILM, PV_NMS };
typedef struct { uint8_t trans, v7, place; } pv_modspec;
/* parámetros efectivos de la modulación de la parte i (los del estilo, o los guardados si es personal) */
/* lugar — antes: última vuelta · repartida · después: primera vuelta de la siguiente */


typedef struct {
    char    name[16];
    uint8_t bpm;
    uint8_t end_stop;     /* 0: al terminar vuelve al inicio, 1: se detiene */
    uint8_t naming;       /* estilo de nombres de las secciones: PV_NAME_POP o PV_NAME_CLASSIC */
    uint8_t nprog, npart;
    pv_prog prog[PV_MAX_PROGS];
    pv_part part[PV_MAX_PARTS];
    uint8_t meter;        /* (0.49) la métrica que toman las secciones nuevas (cada sección tiene la suya: pv_prog.meter) */
} pv_song;

/* Métrica. Un compás dura 16 semicorcheas (4/4) o 12 (3/4 y 6/8). Las duraciones de los acordes se escriben como
   en 4/4 (base 16 = un compás) y suenan como fracción del compás de la métrica, ajustadas a sus tiempos. */
enum { PV_M44, PV_M34, PV_M68, PV_NMETER };
int  pv_meter_bar(int meter);                 /* semicorcheas por compás */
const char *pv_meter_name(int meter);
/* comienzo (en semicorcheas reales) de cada acorde; st[n] = largo de la vuelta. Devuelve st[n]. */
int  pv_layout(int meter, int base, const pv_chord *ch, int n, uint16_t *st);
#define pv_pmeter(P) ((P)->meter < PV_NMETER ? (int)(P)->meter : PV_M44)   /* (0.49) la métrica de una sección */
void pv_song_set_meter(pv_song *s, int meter);   /* (0.49) la misma métrica en todas las secciones y en las nuevas */
uint16_t pv_chord_steps(int meter, const pv_prog *p, int i);   /* lo que suena el acorde i */
uint16_t pv_prog_steps(int meter, const pv_prog *p);           /* largo de la vuelta */

pv_modspec pv_mod_spec(const pv_song *s, int i);
/* Modulación por pedal: nota común a las dos tonalidades que queda en el bajo en los últimos acordes de la
   parte y los primeros de la siguiente (-1 si no hay o si la parte no modula así) */
#define PV_PEDAL_SPAN 2
int  pv_common_tone(pv_key a, pv_key b);
int  pv_mod_pedal(const pv_song *s, int i);

/* Modulación de la parte i hacia la siguiente: los acordes que ocupan el lugar de los últimos de su última vuelta.
   directa: ninguno · dominante: V7 de la tonalidad nueva · pivote: acorde común (+ V7 si no está apagado).
   Devuelve cuántos (0..2); cada uno dura lo que el acorde al que reemplaza. */
int  pv_modulation(const pv_song *s, int i, pv_chord *ch, pv_key *keys);
/* de los m acordes de la modulación, cuántos suenan antes de la frontera (el resto, en la primera vuelta de la siguiente) */
int  pv_mod_before(const pv_song *s, int i, int m);

/* Multiplicadores disponibles (en cuartos) y bases (en semicorcheas) */
#define PV_NMUL  9
#define PV_NBASE 6
extern const uint8_t PV_MULS[PV_NMUL];    /* 2,3,4,5,6,7,8,12,16 */
extern const uint8_t PV_BASES[PV_NBASE];  /* 2,4,8,16,32,64      */
uint16_t pv_chord_len(const pv_prog *p, const pv_chord *c);   /* en semicorcheas */
const char *pv_role_name(uint8_t role);
/* Estilo de nombres: pop (Intro, Verso, Pre, Coro, Puente, Solo, Outro) o clásico (Intro, A, Trans., B, C, D, Coda) */
enum { PV_NAME_POP, PV_NAME_CLASSIC, PV_NNAMING };
const char *pv_role_label(uint8_t naming, uint8_t role);
/* Estilo de la lista de nombres para secciones nuevas; las existentes no cambian */
void pv_song_set_naming(pv_song *s, uint8_t naming);
/* Cambia el rol de una sección; su nombre pasa a ser el del rol (numerado si se repite) */
void pv_prog_set_role(pv_song *s, int idx, uint8_t role);

/* Tipos de acorde editables después de grabar (K4 en TIEMPOS) */
#define PV_NTYPES 11
const char *pv_type_name(int t);
int  pv_chord_type(const pv_chord *c);           /* índice 0..PV_NTYPES-1 o -1 si no coincide */
void pv_chord_set_type(pv_chord *c, int t);
int  pv_chord_ntones(const pv_chord *c);         /* para el rango de inversiones */

/* Edición del banco y la estructura (devuelven índice o -1) */
int  pv_prog_add(pv_song *s, uint8_t role);
int  pv_prog_variant(pv_song *s, int p);
int  pv_prog_delete(pv_song *s, int p);          /* -1 si alguna parte la usa */
int  pv_part_add(pv_song *s, int prog, pv_key key, int at);
int  pv_prog_add_nc(pv_song *s);           /* una sección «N.C.»: un compás en silencio; su índice o -1 */
int  pv_prog_is_nc(const pv_prog *p);      /* la sección no tiene ningún acorde que suene entero */
int  pv_part_add_role(pv_song *s, uint8_t role, pv_key key, int at); /* reusa o crea progresión */
void pv_part_delete(pv_song *s, int i);
int  pv_part_move(pv_song *s, int i, int dir);
void pv_song_transpose(pv_song *s, int semis);      /* transpone todas las partes */
pv_key pv_prog_context_key(const pv_song *s, int p); /* tonalidad de la 1ª parte que la usa */

/* Acorde resuelto: alturas concretas */
typedef struct {
    uint8_t root_pc;            /* 0..11 */
    uint8_t n;                  /* nº de intervalos */
    uint8_t iv[7];              /* intervalos desde la fundamental (0,3/4,...) */
    uint8_t tri;                /* calidad de tríada resultante (MAJ/MIN/DIM/AUG/SUS2/SUS4) */
    uint8_t sev;                /* 0, 10 (7 menor), 11 (7 mayor), 9 (7 disminuida) */
} pv_resolved;

typedef struct {
    uint8_t deg_a, deg_b;       /* grado en tonalidad A y en B */
    uint8_t root_pc, tri;
    uint8_t fn_a, fn_b;
    uint8_t score;
} pv_pivot;

/* ---------- Teoría ---------- */
const uint8_t *pv_scale(uint8_t mode);                 /* 7 semitonos */
uint8_t pv_parallel_mode(uint8_t mode);
void    pv_resolve(pv_key key, const pv_chord *c, pv_resolved *out);
uint8_t pv_function(pv_key key, const pv_chord *c);
uint8_t pv_snap(pv_key key, uint8_t note);              /* bloqueo de escala */

/* Etiquetas (escriben en buf, devuelven largo) */
int pv_note_name(pv_key key, uint8_t pc, char *buf);
int pv_chord_name(pv_key key, const pv_chord *c, char *buf);
int pv_roman(pv_key key, const pv_chord *c, char *buf);
int pv_key_name(pv_key key, char *buf);

/* ---------- Voicing ---------- */
typedef struct { uint8_t upper[PV_MAX_NOTES]; uint8_t nup; } pv_voice_state;
/* Devuelve nº de notas MIDI (bajo + voces superiores con conducción de voces) */
int pv_voice(pv_key key, const pv_chord *c, pv_voice_state *vs, uint8_t *notes);

/* ---------- Pivotes ---------- */
int  pv_find_pivots(pv_key a, pv_key b, pv_pivot *out);     /* ordenados por puntaje */
int  pv_destinations(pv_key k, pv_key *out);                /* 6 tonalidades vecinas */
/* Construye el puente A->B: pivote (+ V7 de B). Devuelve nº de acordes.
 * keys[i] dice en qué tonalidad se interpreta cada acorde. */
int  pv_bridge(pv_key a, pv_key b, int8_t pick, pv_chord *ch, pv_key *keys);
/* igual, pero sin el V7 si v7 = 0 */
int  pv_bridge_ex(pv_key a, pv_key b, int8_t pick, int v7, pv_chord *ch, pv_key *keys);

/* ---------- Paleta del teclado ---------- */
#define PV_PALETTE 16
#define PV_MOD_SEV  1
#define PV_MOD_NINE 2
#define PV_MOD_SUS  4
#define PV_MOD_SIX  8     /* teclas de color: 6ª, #11, sus2, abierto, pedal, prestado */
#define PV_MOD_ELEV 16
#define PV_MOD_SUS2 32
#define PV_MOD_OPEN 64
#define PV_MOD_PED  128
#define PV_MOD_PAR  256
void pv_palette_chord(uint8_t white_idx, uint16_t mods, int8_t inv, uint8_t mode, pv_chord *out);   /* (0.74) mode: el
                                                     * de la tonalidad (en menor, las blancas 15 y 16 dan IV y V7) */

/* ---------- Reproductor (por semicorcheas) ---------- */
#define PV_EV_CHORD   1
#define PV_EV_SECTION 2
#define PV_EV_BRIDGE  4
#define PV_EV_STOP    8

typedef struct {
    const pv_song *song;
    uint8_t  playing, started;
    uint8_t  part, loop, idx;
    pv_key   key;            /* tonalidad sonando */
    uint16_t pos, len;       /* semicorchea dentro del acorde actual */
    int8_t   solo;           /* >=0: repite sólo esta progresión (audición desde EDIT) */
    uint8_t  mod_n, in_mod;   /* modulación armada para la última vuelta / sonando ahora */
    pv_chord mod[3];
    pv_key   mod_keys[3];
    int8_t   ped_pc, ped_n, post_ped_pc, post_ped_n, pend_ped_pc, pend_ped_n;   /* pedal de la modulación: aquí / al entrar */
    uint8_t  post_n, pend_n;    /* acordes de la modulación anterior que abren esta parte / guardados para la siguiente */
    pv_chord post[3], pend[3];
    pv_key   post_keys[3], pend_keys[3];
    pv_chord cur;            /* acorde actual */
    pv_key   cur_key;        /* tonalidad en que se interpreta el actual */
    uint8_t  notes[PV_MAX_NOTES + 1];
    uint8_t  nnotes;
    pv_voice_state vs;
    uint16_t lpos, llen;     /* semicorchea dentro de la vuelta / largo de la vuelta (para la batería) */
} pv_player;

void pv_player_start(pv_player *p, const pv_song *s, uint8_t from_part);
void pv_player_start_solo(pv_player *p, const pv_song *s, uint8_t prog, pv_key key);
void pv_player_stop(pv_player *p);
int  pv_player_tick(pv_player *p);           /* llamar una vez por semicorchea; devuelve PV_EV_* */

/* ---------- Batería (pivot_drum.c) ----------
 * Cada parte puede tener batería: un estilo, una de sus cuatro variaciones (A–D) y una energía. Los ritmos están
 * escritos a mano por estilo y métrica, con las tres energías marcadas en la misma grilla; nada se sortea.
 * En el último compás de la última vuelta hay relleno (como la modulación, que también vive en la última vuelta)
 * y al entrar a una parte, platillo. El sonido (kit) lo sugiere el estilo y se ajusta en EDIT. */
enum { PV_DV_KICK, PV_DV_SNARE, PV_DV_HAT, PV_DV_OPEN, PV_DV_RIDE, PV_DV_CLAP, PV_DV_TOMLO, PV_DV_TOMHI, PV_DV_CRASH, PV_NDV };
enum { PV_KIT_ACOUSTIC, PV_KIT_808, PV_KIT_LOFI, PV_KIT_ROOM, PV_KIT_BRUSH, PV_KIT_ELECTRO, PV_KIT_TOMS, PV_NKIT };
int  pv_drum_count(void);                    /* estilos, sin contar el 0 = sin batería */
const char *pv_drum_name(int style);         /* 1..count */
int  pv_drum_kit(int style);                 /* kit sugerido por el estilo */
int  pv_drum_swing(int style);               /* swing de las corcheas/semicorcheas, 50 = recto */
/* golpes de esta semicorchea: lpos dentro de la vuelta, llen largo de la vuelta; fill: es la última vuelta y toca
   relleno; start: primera semicorchea de la parte. Llena vel[PV_NDV] (0..127) y devuelve la máscara de voces. */
int  pv_drum_hits(int style, int seed, int lpos, int llen, int fill, int start, uint8_t *vel);
/* lo mismo con energía: 0 media, 1 suave (menos golpes opcionales, más suave, sin platillo), 2 fuerte (más golpes y más fuerte) */
int  pv_drum_hits_e(int style, int seed, int energy, int lpos, int llen, int fill, int start, uint8_t *vel);
/* lo mismo en una métrica; var 0..3 = A..D */
int  pv_drum_hits_m(int style, int var, int energy, int meter, int lpos, int llen, int fill, int start, uint8_t *vel);
int  pv_drum_avail(int style, int meter);    /* el estilo tiene ritmos en esa métrica */
int  pv_drum_swing_m(int style, int meter);
/* la cadena escrita de una voz (var 4 = relleno); devuelve su largo, 0 si calla */
int  pv_drum_pattern(int style, int meter, int var, int voice, const char **out);
#define PV_DRUM_NVAR 4
/* lo mismo, leído del reproductor y la canción */
int  pv_player_drum(const pv_player *p, uint8_t *vel);

/* ---------- Plantillas de estructura ---------- */
typedef struct { uint8_t role, loops; int8_t semis; } pv_tpl_item;
int  pv_template_count(void);
const char *pv_template_name(int t);
int  pv_template_items(int t, const pv_tpl_item **items);
/* Reemplaza la estructura (el banco se conserva): reusa progresiones por rol o crea vacías */
int  pv_template_apply(pv_song *s, int t, pv_key key);

/* ---------- Canciones de fábrica ---------- */
int  pv_factory_count(void);
void pv_factory_load(int i, pv_song *out);
void pv_song_clean(pv_song *out);           /* (port 37) una sección vacía en C mayor, sin batería */

/* ================= Generador procedural (pivot_gen.c) =================
 * Estilos de género y de artista: vocabulario con pesos, preferencias de salto y reglas por rol.
 * Rellena las posiciones no fijas (máscara) de una progresión de 2 a 8 acordes; odd 0..100 = rareza. */
int  pv_gen_style_count(void);
const char *pv_gen_style_name(int style);
int  pv_generate(int style, uint8_t role, int len, int odd, uint32_t seed, uint16_t fixed, pv_chord *ch);
/* versión de una perilla: el estilo elige largo, ritmo armónico (mul) y acordes */
int  pv_generate_auto(int style, uint32_t seed, pv_chord *ch);
int  pv_gen_fit(pv_chord *ch, int n, int bars);   /* estira/encoge el loop a `bars` compases */

#endif
