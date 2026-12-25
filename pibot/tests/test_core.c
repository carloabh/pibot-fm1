#include <stdio.h>
#include <string.h>
#include "../core/pivot_core.h"

static int fails = 0, total = 0;
#define CHECK(cond, ...) do { total++; if (!(cond)) { fails++; printf("FALLA %s:%d  ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void name(pv_key k, pv_chord c, const char *want) {
    char b[32]; pv_chord_name(k, &c, b);
    CHECK(strcmp(b, want) == 0, "nombre: %s esperado %s", b, want);
}
static void roman(pv_key k, pv_chord c, const char *want) {
    char b[32]; pv_roman(k, &c, b);
    CHECK(strcmp(b, want) == 0, "romano: %s esperado %s", b, want);
}

int main(void) {
    pv_key C = {0, PV_MAJOR}, G = {7, PV_MAJOR}, Am = {9, PV_MINOR}, Bm = {11, PV_MINOR};
    pv_key Eb = {3, PV_MAJOR}, Cdor = {0, PV_DORIAN};

    /* --- acordes diatónicos --- */
    name(C, (pv_chord){0,0,PV_Q_AUTO,0,0,4}, "C");
    name(C, (pv_chord){1,0,PV_Q_AUTO,PV_X_SEV,0,4}, "Dm7");
    name(C, (pv_chord){4,0,PV_Q_AUTO,PV_X_SEV,0,4}, "G7");
    name(C, (pv_chord){6,0,PV_Q_AUTO,0,0,4}, "Bdim");
    name(C, (pv_chord){6,0,PV_Q_AUTO,PV_X_SEV,0,4}, "Bm7b5");
    name(C, (pv_chord){0,0,PV_Q_AUTO,PV_X_SEV,0,4}, "Cmaj7");
    name(C, (pv_chord){1,-1,PV_Q_MAJ,0,0,4}, "Db");
    name(C, (pv_chord){2,-1,PV_Q_MAJ,0,0,4}, "Eb");
    name(C, (pv_chord){3,0,PV_Q_AUTO,PV_X_PAR,0,4}, "Fm");
    name(C, (pv_chord){5,0,PV_Q_AUTO,PV_X_PAR,0,4}, "Ab");
    name(G, (pv_chord){4,0,PV_Q_AUTO,0,0,4}, "D");
    name(G, (pv_chord){6,0,PV_Q_AUTO,0,0,4}, "F#dim");
    name(Bm, (pv_chord){4,0,PV_Q_AUTO,0,1,4}, "F#m/A");
    name(Eb, (pv_chord){1,0,PV_Q_SUS2,0,0,4}, "Fsus2");
    name(Cdor, (pv_chord){3,0,PV_Q_AUTO,0,0,4}, "F");
    name(Cdor, (pv_chord){0,0,PV_Q_AUTO,PV_X_SEV,0,4}, "Cm7");
    name(C, (pv_chord){1,0,PV_Q_AUTO,PV_X_SEV|PV_X_NINE,0,4}, "Dm7(9)");

    /* --- números romanos --- */
    roman(C, (pv_chord){1,0,PV_Q_AUTO,0,0,4}, "ii");
    roman(C, (pv_chord){4,0,PV_Q_AUTO,PV_X_SEV,0,4}, "V7");
    roman(C, (pv_chord){6,0,PV_Q_AUTO,0,0,4}, "vii\xC2\xB0");
    roman(C, (pv_chord){1,-1,PV_Q_MAJ,0,0,4}, "bII");
    roman(C, (pv_chord){3,0,PV_Q_AUTO,PV_X_PAR,0,4}, "iv");
    roman(Bm, (pv_chord){4,0,PV_Q_AUTO,0,1,4}, "v6");
    roman(Bm, (pv_chord){2,0,PV_Q_AUTO,0,1,4}, "III6");
    roman(Bm, (pv_chord){5,0,PV_Q_AUTO,0,0,4}, "VI");
    roman(Cdor, (pv_chord){2,0,PV_Q_AUTO,0,0,4}, "III");
    roman(C, (pv_chord){5,0,PV_Q_AUTO,PV_X_PAR,0,4}, "bVI");

    pv_key Fm = {5, PV_MINOR};
    name(Fm, (pv_chord){2,1,PV_Q_DOM7,0,1,4}, "A7/C#");
    roman(Fm, (pv_chord){2,1,PV_Q_DOM7,0,1,4}, "#III7/3");
    roman(Fm, (pv_chord){6,1,PV_Q_DIM7,0,0,4}, "vii\xC2\xB0" "7");
    roman(Fm, (pv_chord){4,0,PV_Q_DOM7,0,0,4}, "V7");

    /* --- funciones --- */
    CHECK(pv_function(C, &(pv_chord){0,0,0,0,0,4}) == PV_FN_T, "I es T");
    CHECK(pv_function(C, &(pv_chord){1,0,0,0,0,4}) == PV_FN_S, "ii es S");
    CHECK(pv_function(C, &(pv_chord){4,0,0,0,0,4}) == PV_FN_D, "V es D");
    CHECK(pv_function(C, &(pv_chord){5,0,0,0,0,4}) == PV_FN_T, "vi es T");

    /* --- destinos --- */
    pv_key d[6]; char kb[16];
    int nd = pv_destinations(C, d);
    const char *want[6] = {"Dm", "Em", "F", "G", "Am", "Cm"};
    CHECK(nd == 6, "6 destinos (%d)", nd);
    for (int i = 0; i < nd && i < 6; i++) {
        pv_key_name(d[i], kb);
        CHECK(strcmp(kb, want[i]) == 0, "destino %d: %s esperado %s", i, kb, want[i]);
    }
    nd = pv_destinations(Am, d);
    CHECK(nd == 6, "destinos de Am");

    /* --- pivotes C -> G --- */
    pv_pivot pv[49];
    int np = pv_find_pivots(C, G, pv);
    CHECK(np == 4, "C->G: 4 pivotes (C, Em, G, Am), hay %d", np);
    CHECK(pv[0].root_pc == 9 && pv[0].deg_b == 1, "mejor pivote C->G es Am (ii de G)");
    pv_chord br[3]; pv_key bk[3];
    int nb = pv_bridge(C, G, -1, br, bk);
    char b1[16], b2[16];
    pv_chord_name(bk[0], &br[0], b1); pv_chord_name(bk[1], &br[1], b2);
    CHECK(nb == 2 && !strcmp(b1, "Am") && !strcmp(b2, "D7"), "puente C->G = Am D7 (%d: %s %s)", nb, b1, b2);

    /* C dórico -> Eb mayor comparten acordes */
    np = pv_find_pivots(Cdor, Eb, pv);
    CHECK(np >= 3, "Cdor->Eb tiene pivotes (%d)", np);

    /* --- bloqueo de escala --- */
    CHECK(pv_snap(C, 61) == 60, "C# -> C en Do mayor");
    CHECK(pv_snap(C, 64) == 64, "E se queda");
    CHECK(pv_snap(Am, 68) == 67, "G# -> G en La menor natural");

    /* --- voicing con conducción de voces --- */
    pv_voice_state vs = {{0}, 0};
    uint8_t n1[8], n2[8];
    int c1 = pv_voice(C, &(pv_chord){0,0,0,0,0,4}, &vs, n1);
    int c2 = pv_voice(C, &(pv_chord){3,0,0,0,0,4}, &vs, n2);
    int move = 0;
    for (int i = 1; i < 4; i++) move += (n2[i] > n1[i]) ? n2[i] - n1[i] : n1[i] - n2[i];
    CHECK(c1 == 4 && c2 == 4, "tríada = bajo + 3");
    CHECK(move <= 4, "C->F se mueve poco (%d semitonos)", move);
    CHECK(n2[0] % 12 == 5, "bajo de F es F");

    /* --- paleta --- */
    pv_chord pc;
    pv_palette_chord(4, 0, 0, PV_MAJOR, &pc); name(C, pc, "G");
    pv_palette_chord(11, 0, 0, PV_MAJOR, &pc); name(C, pc, "G7");
    pv_palette_chord(14, 0, 0, PV_MAJOR, &pc); name(C, pc, "Fm");
    pv_palette_chord(15, 0, 0, PV_MAJOR, &pc); name(C, pc, "Ab");
    pv_palette_chord(1, PV_MOD_NINE, 0, PV_MAJOR, &pc); name(C, pc, "Dmadd9");
    pv_palette_chord(4, PV_MOD_SUS, 0, PV_MAJOR, &pc); name(C, pc, "Gsus4");

    /* --- tipo de acorde editable --- */
    pv_chord ty = {4,0,PV_Q_AUTO,0,0,4};
    CHECK(pv_chord_type(&ty) == 0, "G es diatónico");
    pv_chord_set_type(&ty, 1); name(C, ty, "G7");
    pv_chord_set_type(&ty, 5); name(C, ty, "Gsus4");
    pv_chord_set_type(&ty, 7); name(C, ty, "Gm");
    ty.inv = 3; pv_chord_set_type(&ty, 0);
    CHECK(ty.inv == 0, "inversión fuera de rango vuelve a 0");
    pv_chord par = {3,0,PV_Q_AUTO,PV_X_PAR,0,4};
    pv_chord_set_type(&par, 1); name(C, par, "Fm7");
    /* (0.75) el tipo no borra los colores pedidos; el power chord sí se va */
    pv_chord col = {0,0,PV_Q_AUTO,PV_X_OPEN | PV_X_PED | PV_X_ELEV | PV_X_SIX,0,4};
    pv_chord_set_type(&col, 1);
    CHECK((col.ext & (PV_X_OPEN | PV_X_PED | PV_X_ELEV | PV_X_SIX)) == (PV_X_OPEN | PV_X_PED | PV_X_ELEV | PV_X_SIX)
          && (col.ext & PV_X_SEV), "Tipo 7ª conserva abierto, pedal, 11 y 6");
    pv_chord_set_type(&col, 0);
    CHECK((col.ext & PV_X_OPEN) && !(col.ext & PV_X_SEV), "Tipo diat. quita la 7ª y deja abierto");
    pv_chord pw;
    pv_palette_chord(4, PV_MOD_SUS | PV_MOD_SUS2, 0, PV_MAJOR, &pw);
    CHECK(pw.ext & PV_X_FIVE, "sus2 + sus4: power chord");
    pv_chord_set_type(&pw, 6);
    CHECK(!(pw.ext & PV_X_FIVE), "Tipo mayor quita el power chord");

    /* --- tiempos estilo Scaler --- */
    pv_prog pr = {"x", PV_R_VERSO, 8, 0, {{0}}};
    pv_chord t1 = {0,0,0,0,0,7};   /* ×1.75 sobre base 2 tiempos = 3.5 tiempos = 14 semicorcheas */
    pv_chord t2 = {0,0,0,0,0,2};   /* ×0.5 = 1 tiempo */
    CHECK(pv_chord_len(&pr, &t1) == 14, "×1.75 de 2 tiempos = 14 semicorcheas (%d)", pv_chord_len(&pr, &t1));
    CHECK(pv_chord_len(&pr, &t2) == 4, "×0.5 de 2 tiempos = 4");

    /* --- banco y estructura --- */
    static pv_song song;
    pv_factory_load(0, &song);
    CHECK(song.nprog == 3 && song.npart == 4, "demo: 3 progresiones, 4 partes");
    CHECK(song.part[1].prog == song.part[3].prog, "el coro se reusa");
    CHECK(song.part[3].key.tonic == 9, "último coro en A (un tono arriba)");
    int np0 = song.nprog;
    int pi = pv_part_add_role(&song, PV_R_CORO, C, -1);
    CHECK(pi == 4 && song.nprog == np0 && song.part[4].prog == song.part[1].prog, "agregar parte Coro reusa la progresión");
    pi = pv_part_add_role(&song, PV_R_PRE, C, 1);
    CHECK(pi == 1 && song.nprog == np0 + 1 && song.prog[song.part[1].prog].role == PV_R_PRE, "Precoro nuevo crea progresión e inserta en 1");
    int v = pv_prog_variant(&song, song.part[2].prog);
    CHECK(v >= 0 && song.prog[v].name[strlen(song.prog[v].name) - 1] == '\'', "variante: %s", song.prog[v].name);
    CHECK(pv_prog_delete(&song, song.part[0].prog) == -1, "no se borra una progresión en uso");
    CHECK(pv_part_move(&song, 0, 1) == 1, "mover parte");
    pv_part_delete(&song, 4);
    CHECK(song.npart == 5, "borrar parte");

    /* --- reproductor: Demo pivote --- */
    pv_factory_load(0, &song);
    pv_player p;
    pv_player_start(&p, &song, 0);
    int ev, bridges = 0, parts = 0;
    char seq[600] = "";
    for (int t = 0; t < 900; t++) {
        ev = pv_player_tick(&p);
        if ((ev & PV_EV_CHORD) && p.in_mod == 1) bridges++;
        if ((ev & PV_EV_SECTION) && t > 0) parts++;
        if (ev & PV_EV_CHORD) {
            char b[16]; pv_chord_name(p.cur_key, &p.cur, b);
            if (strlen(seq) < 560) { strcat(seq, b); strcat(seq, " "); }
        }
    }
    CHECK(bridges >= 3, "hubo modulaciones (%d)", bridges);
    CHECK(parts >= 3, "cambió de parte (%d)", parts);
    CHECK(strncmp(seq, "Dm7 G7 Cmaj7 Am7 Dm7 G7 Am D7 G ", 32) == 0, "secuencia: %s", seq);
    CHECK(strstr(seq, "A C#m D E") != NULL, "el último coro suena en A");

    /* modulación: en la última vuelta reemplaza los últimos acordes, sin alargar la parte */
    {
        static pv_song o; pv_player q; char sq[300]; int t2;
        #define RUN(N) do { pv_player_start(&q, &o, 0); sq[0] = 0; for (t2 = 0; t2 < (N); t2++) { int e = pv_player_tick(&q); if (e & PV_EV_CHORD) { char b[16]; pv_chord_name(q.cur_key, &q.cur, b); strcat(sq, b); strcat(sq, " "); } } } while (0)
        pv_factory_load(0, &o); o.part[0].flags = PV_PF_NOV7; RUN(150);
        CHECK(strncmp(sq, "Dm7 G7 Cmaj7 Am7 Dm7 G7 Cmaj7 Am G ", 35) == 0, "pivote sin V7: %s", sq);
        pv_factory_load(0, &o); o.part[0].trans = PV_TR_DOMINANT; RUN(150);
        CHECK(strncmp(sq, "Dm7 G7 Cmaj7 Am7 Dm7 G7 Cmaj7 D7 G ", 35) == 0, "dominante: %s", sq);
        pv_factory_load(0, &o); o.part[0].trans = PV_TR_DIRECT; RUN(150);
        CHECK(strncmp(sq, "Dm7 G7 Cmaj7 Am7 Dm7 G7 Cmaj7 Am7 G ", 36) == 0, "directa: %s", sq);
        pv_factory_load(0, &o); o.part[0].trans = PV_TR_IIV; RUN(150);
        CHECK(strncmp(sq, "Dm7 G7 Cmaj7 Am7 Dm7 G7 Am7 D7 G ", 33) == 0, "ii-V: %s", sq);
        pv_factory_load(0, &o); o.part[0].flags = (uint8_t)(PV_PL_SPLIT << PV_PF_PLACE_SH); RUN(220);
        CHECK(strncmp(sq, "Dm7 G7 Cmaj7 Am7 Dm7 G7 Cmaj7 Am D7 Bm C D ", 43) == 0, "repartida: %s", sq);
        pv_factory_load(0, &o); o.part[0].flags = (uint8_t)(PV_PL_AFTER << PV_PF_PLACE_SH); RUN(220);
        CHECK(strncmp(sq, "Dm7 G7 Cmaj7 Am7 Dm7 G7 Cmaj7 Am7 Am D7 C D ", 43) == 0, "después: %s", sq);
        pv_factory_load(0, &o); o.part[0].flags = (uint8_t)(PV_MS_JAZZ << PV_PF_STYLE_SH); RUN(220);
        CHECK(strncmp(sq, "Dm7 G7 Cmaj7 Am7 Dm7 G7 Cmaj7 Am7 D7 Bm ", 40) == 0, "estilo jazz: %s", sq);
        pv_factory_load(0, &o); o.part[0].flags = (uint8_t)(PV_MS_POP << PV_PF_STYLE_SH); o.part[1].key.tonic = 2; RUN(150);
        CHECK(strncmp(sq, "Dm7 G7 Cmaj7 Am7 Dm7 G7 Cmaj7 Am7 D ", 36) == 0, "estilo pop: subida de tono directa: %s", sq);
        pv_factory_load(0, &o); o.part[0].flags = (uint8_t)(PV_MS_POP << PV_PF_STYLE_SH); RUN(150);
        CHECK(strstr(sq, "Cmaj7 D7 G") != NULL, "estilo pop a la dominante: V7: %s", sq);
        {   pv_key C0 = {0, PV_MAJOR}, G0 = {7, PV_MAJOR}, Ab = {8, PV_MAJOR}, Fs = {6, PV_MAJOR};
            CHECK(pv_common_tone(C0, G0) == 0, "nota común C→G: C");
            CHECK(pv_common_tone(C0, Ab) == 0, "nota común C→Ab: C");
            CHECK(pv_common_tone(C0, Fs) == 5, "nota común C→F#: F = E# (%d)", pv_common_tone(C0, Fs)); }
        pv_factory_load(0, &o); o.part[0].trans = PV_TR_PEDAL; pv_player_start(&q, &o, 0);
        { int bass[40], nb2 = 0; char s3[300] = ""; for (t2 = 0; t2 < 220; t2++) { int e = pv_player_tick(&q); if (e & PV_EV_CHORD) { char b[16]; pv_chord_name(q.cur_key, &q.cur, b); strcat(s3, b); strcat(s3, " "); if (nb2 < 40) bass[nb2++] = q.notes[0] % 12; } }
          CHECK(strncmp(s3, "Dm7 G7 Cmaj7 Am7 Dm7 G7 Cmaj7 Am7 G Bm ", 39) == 0, "pedal no cambia acordes: %s", s3);
          CHECK(bass[6] == 0 && bass[7] == 0 && bass[8] == 0 && bass[9] == 0 && bass[5] != 0, "pedal C en el bajo a ambos lados: %d %d %d %d", bass[6], bass[7], bass[8], bass[9]); }
        pv_chord mc[3]; pv_key mk[3];
        pv_factory_load(0, &o);
        CHECK(pv_modulation(&o, 0, mc, mk) == 2, "pivote + V7 = 2 acordes");
        #undef RUN
    }

    /* duración: un acorde de 4 tiempos dura 16 ticks */
    pv_player_start(&p, &song, 0);
    pv_player_tick(&p);
    int k = 1; while (!(pv_player_tick(&p) & PV_EV_CHORD) && k < 100) k++;
    CHECK(k == 16, "acorde de 4 tiempos = 16 semicorcheas (%d)", k);


    /* progresión vacía se salta */
    pv_factory_load(0, &song);
    pv_part_add_role(&song, PV_R_SOLO, C, 0);
    pv_player_start(&p, &song, 0);
    ev = pv_player_tick(&p);
    CHECK(p.playing && p.part == 1, "parte vacía se salta (parte %d)", p.part);

    /* audición de una progresión sola (PLAY desde EDIT) */
    pv_factory_load(0, &song);
    pv_player_start_solo(&p, &song, 1, G);
    int ch1 = 0; char sq[200] = "";
    for (int t = 0; t < 140; t++) if (pv_player_tick(&p) & PV_EV_CHORD) { char b[16]; pv_chord_name(p.cur_key, &p.cur, b); strcat(sq, b); strcat(sq, " "); ch1++; }
    CHECK(p.playing && strncmp(sq, "G Bm C D G Bm C D G", 19) == 0, "solo repite el coro en G: %s", sq);
    song.prog[1].ch[1].mul = 8;   /* editar mientras suena */
    song.prog[1].n = 2;
    for (int t = 0; t < 200; t++) pv_player_tick(&p);
    CHECK(p.playing && p.idx < 2, "editar la progresión sonando no rompe el reproductor");

    /* fin de canción: detenerse */
    pv_factory_load(0, &song);
    song.end_stop = 1;
    pv_player_start(&p, &song, 3);
    for (int t = 0; t < 400 && p.playing; t++) pv_player_tick(&p);
    CHECK(!p.playing, "con end_stop la canción se detiene al final");
    pv_song_transpose(&song, 2);
    CHECK(song.part[0].key.tonic == 2 && song.part[3].key.tonic == 11, "transponer toda la canción");

    /* plantillas */
    pv_factory_load(0, &song);
    int npb = song.nprog;
    CHECK(pv_template_apply(&song, 2, C) == 9, "plantilla con precoro: 9 partes");
    CHECK(song.nprog == npb + 1, "reusa Verso, Coro y Puente; crea sólo Pre (%d->%d)", npb, song.nprog);
    CHECK(song.prog[song.part[1].prog].role == PV_R_PRE && song.part[0].prog == 0, "parte 2 es Pre, parte 1 reusa el Verso");
    pv_template_apply(&song, 4, C);
    CHECK(song.part[5].key.tonic == 2, "subida final: último coro un tono arriba");
    pv_template_apply(&song, 7, C);
    CHECK(song.npart == 1 && song.part[0].loops == 0, "loop: una parte infinita");

    /* todas las canciones de fábrica se reproducen sin trabarse */
    for (int i = 0; i < pv_factory_count(); i++) {
        pv_factory_load(i, &song);
        pv_player_start(&p, &song, 0);
        int chords = 0;
        for (int t = 0; t < 1200; t++) if (pv_player_tick(&p) & PV_EV_CHORD) chords++;
        CHECK(chords > 10 && (p.playing || song.end_stop), "fábrica %d (%s) suena (%d acordes)", i, song.name, chords);
        /* duración total hasta detenerse */
        pv_player_start(&p, &song, 0);
        long ticks = 0; while (p.playing && ticks < 200000) { pv_player_tick(&p); ticks++; }
        if (song.end_stop) printf("  %-12s %3d BPM  %ld tiempos  %d:%02d\n", song.name, song.bpm, ticks / 4,
            (int)(ticks / 4.0 * 60 / song.bpm) / 60, (int)(ticks / 4.0 * 60 / song.bpm + 0.5) % 60);
    }
    printf("tamaño de una canción: %d bytes\n", (int)sizeof(pv_song));

    /* generador */
    {
        pv_chord g[8]; pv_key Ck = {0, PV_MAJOR}; char nm[24];
        CHECK(pv_gen_style_count() == 11, "estilos del generador");
        int ok = 1, coro_i = 0, pre_v = 0;
        for (int sd = 1; sd <= 40; sd++) {
            int n = pv_generate(0, PV_R_CORO, 4, 50, (uint32_t)sd, 0, g); if (n != 4) ok = 0;
            if (g[0].deg == 0 && g[0].alt == 0) coro_i++;
            pv_generate(0, PV_R_PRE, 4, 0, (uint32_t)sd, 0, g); if (g[3].deg == 4 || g[3].deg == 3) pre_v++;
        }
        CHECK(ok, "largo pedido");
        CHECK(coro_i >= 30, "coro tiende a empezar en I (%d/40)", coro_i);
        CHECK(pre_v >= 30, "pre tiende a cerrar en V o IV (%d/40)", pre_v);
        pv_generate(1, PV_R_VERSO, 4, 50, 7, 0, g); pv_chord_name(Ck, &g[0], nm);
        CHECK(strlen(nm) > 0, "rock: nombra el acorde (%s)", nm);
        pv_chord keep = g[1]; pv_generate(1, PV_R_VERSO, 4, 50, 99, 2, g);
        CHECK(g[1].deg == keep.deg && g[1].alt == keep.alt, "acorde fijo se respeta");
        int odd0 = 0; for (int sd = 1; sd <= 30; sd++) { pv_generate(2, PV_R_VERSO, 6, 0, (uint32_t)sd, 0, g); for (int i = 0; i < 6; i++) if (g[i].alt) odd0++; }
        CHECK(odd0 == 0, "rareza 0: nada fuera de la escala (%d)", odd0);
        { pv_chord g2[8]; int same = 1, diff = 0;
          pv_generate(4, PV_R_CORO, 6, 60, 427, 0, g); pv_generate(4, PV_R_CORO, 6, 60, 427, 0, g2);
          for (int i = 0; i < 6; i++) if (g[i].deg != g2[i].deg || g[i].alt != g2[i].alt || g[i].ext != g2[i].ext) same = 0;
          CHECK(same, "misma semilla, misma progresión");
          for (int sd = 0; sd < 20; sd++) { pv_generate(4, PV_R_CORO, 6, 60, (uint32_t)sd, 0, g); pv_generate(4, PV_R_CORO, 6, 60, (uint32_t)sd + 1, 0, g2);
            for (int i = 0; i < 6; i++) if (g[i].deg != g2[i].deg || g[i].alt != g2[i].alt) { diff++; break; } }
          CHECK(diff >= 15, "semillas vecinas dan progresiones distintas (%d/20)", diff); }
        { int nn = pv_generate_auto(10, 5, g), ok2 = nn >= 2 && nn <= 8, mx = 0, mn = 99;
          for (int i = 0; i < nn; i++) { if (g[i].mul > mx) mx = g[i].mul; if (g[i].mul < mn) mn = g[i].mul; }
          CHECK(ok2 && mn >= 2, "auto: largo y duraciones del estilo (n=%d, mul %d..%d)", nn, mn, mx);
          int varied = 0; for (int sd = 0; sd < 20; sd++) { int a1 = pv_generate_auto(0, (uint32_t)sd, g); if (a1 != 4 || g[0].mul != 4) varied = 1; }
          CHECK(varied, "auto: el ritmo armónico cambia entre semillas"); }
        { pv_chord ga[8]; int bad = 0;                /* (0.60) lo generado sigue a su sección: arp en 0 */
          for (int st2 = 0; st2 < pv_gen_style_count(); st2++) {
            memset(ga, 0xFF, sizeof ga); int nn = pv_generate_auto(st2, 9, ga);
            for (int i = 0; i < nn; i++) bad += ga[i].arp != 0;
            memset(ga, 0xFF, sizeof ga); pv_generate(st2, PV_R_CORO, 4, 40, 9, 0, ga);
            for (int i = 0; i < 4; i++) bad += ga[i].arp != 0; }
          CHECK(bad == 0, "generado: cada acorde con su arp en 0 (la manera y la línea de su sección) (%d)", bad); }
        { pv_chord f[3] = {{0,0,0,0,0,4}, {3,0,0,0,0,4}, {4,0,0,0,0,8}}; int tot;
          tot = pv_gen_fit(f, 3, 2); CHECK(tot == 8 && f[0].mul == 2 && f[2].mul == 4, "estirar: 4 compases → 2 (%d %d %d)", f[0].mul, f[1].mul, f[2].mul);
          tot = pv_gen_fit(f, 3, 6); CHECK(tot == 24 && f[0].mul == 6 && f[2].mul == 12, "estirar: → 6 (%d %d %d)", f[0].mul, f[1].mul, f[2].mul);
          pv_chord h[8]; for (int i = 0; i < 8; i++) { h[i] = f[0]; h[i].mul = 2; }
          tot = pv_gen_fit(h, 8, 2); int mn = 99; for (int i = 0; i < 8; i++) if (h[i].mul < mn) mn = h[i].mul;
          CHECK(tot == 8 && mn == 1, "encoger: 8 acordes en 2 compases, un tiempo cada uno");
          pv_chord q[3] = {{0,0,0,0,0,4}, {3,0,0,0,0,4}, {4,0,0,0,0,4}};
          tot = pv_gen_fit(q, 3, 2); CHECK(tot == 8 && q[0].mul + q[1].mul + q[2].mul == 8, "resto: suma exacta (%d %d %d)", q[0].mul, q[1].mul, q[2].mul); }
        { int ton = 0, same = 0, tot = 0;
          for (int st2 = 0; st2 < pv_gen_style_count(); st2++) for (int sd = 0; sd < 200; sd++) {
              int nn = pv_generate_auto(st2, (uint32_t)sd, g); tot++;
              if (g[0].deg == 0 && g[0].alt == 0) ton++;
              if (nn > 1 && g[0].deg == g[nn - 1].deg && g[0].alt == g[nn - 1].alt) same++; }
          CHECK(ton * 100 / tot >= 30, "loop: arranca en I a menudo (%d%%)", ton * 100 / tot);
          CHECK(same * 100 / tot <= 5, "loop: el último no repite el primero (%d%%)", same * 100 / tot); }
        { int prep = 0, inv = 0, tot2 = 0;
          for (int sd = 0; sd < 200; sd++) {
              int nn = pv_generate_auto(8, (uint32_t)sd, g); tot2++;                  /* jazz: el último prepara la vuelta a I */
              if (g[nn - 1].qual == PV_Q_DOM7 && ((g[nn - 1].deg == 4 && !g[nn - 1].alt) || (g[nn - 1].deg == 1 && g[nn - 1].alt == -1))) prep++;
              nn = pv_generate_auto(7, (uint32_t)sd, g);                               /* neoclásico: esquemas con inversiones */
              for (int i = 0; i < nn; i++) if (g[i].inv) { inv++; break; } }
          CHECK(prep * 100 / tot2 >= 90, "jazz: termina en V7 o sustituto de I (%d%%)", prep * 100 / tot2);
          CHECK(inv * 100 / tot2 >= 70, "neoclásico: usa inversiones (%d%%)", inv * 100 / tot2); }
    }

    /* batería */
    {
        uint8_t v1[PV_NDV], v2[PV_NDV]; int m1, m2, same = 1, diff = 0;
        CHECK(pv_drum_count() >= 10, "estilos de batería (%d)", pv_drum_count());
        { int st = pv_drum_count(), g[3] = {0, 0, 0}; uint8_t a[PV_NDV];   /* (0.74) breakbeat, el último: sólo 4/4 */
          CHECK(strcmp(pv_drum_name(st), "breakbeat") == 0 && pv_drum_avail(st, PV_M44) && !pv_drum_avail(st, PV_M34) && !pv_drum_avail(st, PV_M68),
                "breakbeat: el estilo %d, sólo en 4/4 (%s)", st, pv_drum_name(st));
          for (int e = 0; e < 3; e++) for (int i = 0; i < 32; i++) if (pv_drum_hits_e(st, 0, e, i, 64, 0, 0, a) & (1 << PV_DV_SNARE)) g[e]++;
          CHECK(g[1] < g[0] && g[0] <= g[2], "breakbeat A: la caja fantasma entra en media (suave %d, media %d, fuerte %d)", g[1], g[0], g[2]); }
        for (int st = 1; st <= pv_drum_count(); st++) for (int i = 0; i < 32; i++) {
            m1 = pv_drum_hits(st, 7, i, 64, 0, 0, v1); m2 = pv_drum_hits(st, 7, i, 64, 0, 0, v2);
            if (m1 != m2 || memcmp(v1, v2, PV_NDV)) same = 0; }
        CHECK(same, "batería: misma variación, mismos golpes");
        for (int sd = 0; sd < 20; sd++) for (int i = 0; i < 16; i++) if (pv_drum_hits(1, sd, i, 64, 0, 0, v1) != pv_drum_hits(1, sd + 1, i, 64, 0, 0, v2)) diff++;
        CHECK(diff > 0, "batería: las variaciones cambian algo (%d)", diff);
        int k4 = 0; for (int i = 0; i < 16; i += 4) if (pv_drum_hits(12, 0, i, 64, 0, 0, v1) & 1) k4++;
        CHECK(k4 == 4, "electro: bombo en los cuatro tiempos");
        int sn = pv_drum_hits(2, 0, 4, 64, 0, 0, v1); CHECK((sn & 2) && v1[PV_DV_SNARE] > 60, "rock: caja en el 2");
        m1 = pv_drum_hits(2, 0, 0, 64, 0, 1, v1); CHECK((m1 & (1 << PV_DV_CRASH)) && (m1 & 1), "al entrar: platillo y bombo");
        int fillDiff = 0; for (int i = 56; i < 64; i++) if (pv_drum_hits(2, 0, i, 64, 1, 0, v1) != pv_drum_hits(2, 0, i, 64, 0, 0, v2)) fillDiff++;
        CHECK(fillDiff > 0, "relleno en el último compás (%d)", fillDiff);
        int early = 0; for (int i = 0; i < 48; i++) if (pv_drum_hits(2, 0, i, 64, 1, 0, v1) != pv_drum_hits(2, 0, i, 64, 0, 0, v2)) early++;
        CHECK(early == 0, "relleno sólo al final de la vuelta");
        CHECK(pv_drum_hits(0, 0, 0, 64, 0, 1, v1) == 0, "sin batería: nada");
        { int lo = 0, mid = 0, hi = 0, vl = 0, vh = 0;
          for (int st = 1; st <= pv_drum_count(); st++) for (int sd = 0; sd < 10; sd++) for (int i = 0; i < 32; i++) {
              uint8_t a[PV_NDV]; int m;
              m = pv_drum_hits_e(st, sd, 1, i, 64, 0, 0, a); for (int v = 0; v < PV_NDV; v++) if (m >> v & 1) { lo++; vl += a[v]; }
              m = pv_drum_hits_e(st, sd, 0, i, 64, 0, 0, a); for (int v = 0; v < PV_NDV; v++) if (m >> v & 1) mid++;
              m = pv_drum_hits_e(st, sd, 2, i, 64, 0, 0, a); for (int v = 0; v < PV_NDV; v++) if (m >> v & 1) { hi++; vh += a[v]; } }
          CHECK(lo < mid && mid < hi, "energía: suave < media < fuerte en golpes (%d %d %d)", lo, mid, hi);
          CHECK(vl / lo < vh / hi, "energía: suave suena más bajo que fuerte");
          uint8_t a[PV_NDV]; CHECK(!(pv_drum_hits_e(2, 0, 1, 0, 64, 0, 1, a) & (1 << PV_DV_CRASH)), "energía suave: sin platillo al entrar"); }

        /* en el reproductor: vuelta de la parte, relleno sólo en la última vuelta */
        pv_song sg; pv_factory_load(0, &sg); pv_player pp;
        for (int i = 0; i < sg.npart; i++) { sg.part[i].drum = 2; sg.part[i].dseed = 0; }
        pv_player_start(&pp, &sg, 0);
        int lp = sg.part[0].loops, ticks = 0, crash0 = 0, fills = 0, lposOk = 1; uint8_t vv[PV_NDV];
        pv_player_tick(&pp); if (pv_player_drum(&pp, vv) & (1 << PV_DV_CRASH)) crash0 = 1;
        int L = pp.llen;
        for (ticks = 1; ticks < L * lp; ticks++) {
            pv_player_tick(&pp); if (pp.lpos != ticks % L) lposOk = 0;
            uint8_t a[PV_NDV], b2[PV_NDV]; int mm = pv_player_drum(&pp, a);
            if (mm != pv_drum_hits(2, 0, pp.lpos, L, 0, 0, b2)) { if (pp.loop + 1 >= lp) fills++; else lposOk = 0; }
        }
        CHECK(crash0, "reproductor: platillo al entrar a la parte");
        CHECK(lposOk && L == 64, "reproductor: posición dentro de la vuelta (largo %d)", L);
        CHECK(fills > 0, "reproductor: relleno en la última vuelta (%d)", fills);
        sg.part[0].drum |= PV_DRUM_NOFILL; pv_player_start(&pp, &sg, 0); fills = 0;
        for (ticks = 0; ticks < L * lp; ticks++) { pv_player_tick(&pp); uint8_t a[PV_NDV], b2[PV_NDV]; if (pp.lpos && pv_player_drum(&pp, a) != pv_drum_hits(2, 0, pp.lpos, L, 0, 0, b2)) fills++; }
        CHECK(fills == 0, "sin relleno si está apagado");
        { pv_player sp; uint8_t a[PV_NDV]; int any = 0; pv_key ky = {0, PV_MAJOR};
          sg.part[0].drum = 2; pv_player_start_solo(&sp, &sg, sg.part[0].prog, ky);
          for (int t2 = 0; t2 < 32; t2++) { pv_player_tick(&sp); if (pv_player_drum(&sp, a)) any = 1; }
          CHECK(any, "audición de sección: suena la batería de la parte que la usa"); }
    }

    /* ritmos curados y métrica */
    {
        int badLen = 0, badCh = 0, missing = 0, dup = 0, extra = 0;
        for (int st = 1; st <= pv_drum_count(); st++) for (int me = 0; me < PV_NMETER; me++) {
            int bar = pv_meter_bar(me), av = pv_drum_avail(st, me);
            if (me == PV_M44 && !av) missing++;
            if (!av) { for (int v = 0; v <= 4; v++) for (int vo = 0; vo < PV_NDV; vo++) { const char *q; if (pv_drum_pattern(st, me, v, vo, &q)) extra++; } continue; }
            for (int v = 0; v <= 4; v++) {
                int any = 0;
                for (int vo = 0; vo < PV_NDV; vo++) {
                    const char *q; int n = pv_drum_pattern(st, me, v, vo, &q);
                    if (!q) continue;
                    any = 1;
                    if (v < 4 ? (n != bar && n != 2 * bar) : n != bar / 2) { badLen++; printf("   largo %s %s %c voz %d: %d\n", pv_drum_name(st), pv_meter_name(me), "ABCDF"[v], vo, n); }
                    for (int k = 0; k < n; k++) if (!strchr(".XxgMmhFfqAaNnSs", q[k])) badCh++;
                }
                if (!any) missing++;
            }
            for (int a = 0; a < 4; a++) for (int b = a + 1; b < 4; b++) {     /* las cuatro variaciones suenan distinto */
                int same = 1; uint8_t x1[PV_NDV], x2[PV_NDV];
                for (int i = 0; i < 2 * bar; i++) { int m1 = pv_drum_hits_m(st, a, 0, me, i, 4 * bar, 0, 0, x1), m2 = pv_drum_hits_m(st, b, 0, me, i, 4 * bar, 0, 0, x2); if (m1 != m2) same = 0; }
                if (same) { dup++; printf("   iguales %s %s %c=%c\n", pv_drum_name(st), pv_meter_name(me), 'A' + a, 'A' + b); }
            }
        }
        CHECK(!badLen && !badCh && !missing && !extra, "ritmos escritos: largos, signos y variaciones completos (%d %d %d %d)", badLen, badCh, missing, extra);
        CHECK(!dup, "las cuatro variaciones de cada estilo son distintas (%d)", dup);
        CHECK(!pv_drum_avail(11, PV_M68) && !pv_drum_avail(10, PV_M34) && pv_drum_avail(8, PV_M34) && pv_drum_avail(6, PV_M68), "trap y rap sólo en 4/4; jazz en 3/4, balada en 6/8");
        { uint8_t a[PV_NDV]; int ok = 1; for (int i = 0; i < 64; i++) if (pv_drum_hits_m(11, 0, 0, PV_M68, i, 48, 1, i == 0, a)) ok = 0; CHECK(ok, "estilo sin ritmo en esa métrica: calla"); }
        { uint8_t a[PV_NDV]; CHECK(pv_drum_hits_m(6, 0, 0, PV_M34, 0, 48, 0, 0, a) & 1, "vals: bombo en el 1");
          int m = pv_drum_hits_m(6, 0, 1, PV_M44, 4, 64, 0, 0, a), m2 = pv_drum_hits_m(6, 0, 0, PV_M44, 4, 64, 0, 0, a);
          CHECK((m & (1 << PV_DV_CLAP)) && !(m & 2) && (m2 & 2), "balada suave: aro en vez de caja"); }
        { uint8_t a[PV_NDV]; int f = 0; for (int i = 42; i < 48; i++) if (pv_drum_hits_m(2, 0, 0, PV_M68, i, 48, 1, 0, a) != pv_drum_hits_m(2, 0, 0, PV_M68, i, 48, 0, 0, a)) f++;
          int e = 0; for (int i = 36; i < 42; i++) if (pv_drum_hits_m(2, 0, 0, PV_M68, i, 48, 1, 0, a) != pv_drum_hits_m(2, 0, 0, PV_M68, i, 48, 0, 0, a)) e++;
          CHECK(f > 0 && e == 0, "6/8: relleno en la segunda mitad del último compás (%d, %d antes)", f, e); }
        CHECK(pv_drum_swing_m(8, PV_M68) == 50 && pv_drum_swing_m(8, PV_M34) > 60, "6/8 sin swing; vals de jazz con swing");
        /* acordes en la métrica */
        pv_chord c4[4] = {{0,0,0,0,0,4},{3,0,0,0,0,4},{4,0,0,0,0,4},{0,0,0,0,0,4}}, c2[2] = {{0,0,0,0,0,2},{4,0,0,0,0,2}}, c1[4] = {{0,0,0,0,0,1},{1,0,0,0,0,1},{2,0,0,0,0,1},{3,0,0,0,0,1}};
        uint16_t t[17];
        CHECK(pv_layout(PV_M44, 16, c4, 4, t) == 64 && t[1] == 16, "4/4: igual que antes");
        CHECK(pv_layout(PV_M34, 16, c4, 4, t) == 48 && t[1] == 12 && t[3] == 36, "3/4: un compás = 12");
        pv_layout(PV_M34, 16, c2, 2, t); CHECK(t[1] == 8 && t[2] == 12, "3/4: medio compás + medio = 2 tiempos + 1 (%d %d)", t[1], t[2]);
        pv_layout(PV_M68, 16, c2, 2, t); CHECK(t[1] == 6 && t[2] == 12, "6/8: medio compás = un pulso (%d)", t[1]);
        { int ok = 1; for (int me = 0; me < PV_NMETER; me++) { pv_layout(me, 16, c1, 4, t); for (int i = 0; i < 4; i++) if (t[i + 1] <= t[i]) ok = 0; } CHECK(ok, "acordes cortos nunca quedan en cero"); }
        static pv_song sm; pv_factory_load(0, &sm); pv_song_set_meter(&sm, PV_M68); pv_player pm;
        for (int i = 0; i < sm.npart; i++) { sm.part[i].drum = 1; sm.part[i].dseed = 0; }
        pv_player_start(&pm, &sm, 0); pv_player_tick(&pm);
        CHECK(pm.llen == pv_prog_steps(PV_M68, &sm.prog[sm.part[0].prog]) && pm.llen % 12 == 0 && pm.len == 12, "reproductor en 6/8: vuelta %d, acorde %d", pm.llen, pm.len);
        int hits = 0; for (int i = 0; i < 48; i++) { uint8_t a[PV_NDV]; if (pv_player_drum(&pm, a)) hits++; pv_player_tick(&pm); }
        CHECK(hits > 10, "reproductor en 6/8: suena la batería (%d)", hits);
        /* (0.49) la métrica es de cada sección: la primera en 3/4, las demás en 4/4 */
        static pv_song sx; pv_factory_load(0, &sx); pv_player px;
        int p0 = sx.part[0].prog, p1 = -1;
        for (int i = 1; i < sx.npart && p1 < 0; i++) if (sx.part[i].prog != p0) p1 = i;
        sx.prog[p0].meter = PV_M34; sx.part[0].loops = 1;
        pv_player_start(&px, &sx, 0); pv_player_tick(&px);
        int l0 = px.llen, ok34 = px.llen == pv_prog_steps(PV_M34, &sx.prog[p0]) && px.llen % 12 == 0;
        while (px.part == 0 && px.playing) pv_player_tick(&px);
        CHECK(ok34 && p1 > 0 && px.llen == pv_prog_steps(PV_M44, &sx.prog[sx.part[px.part].prog]),
              "métrica por sección: 3/4 (vuelta %d) y la siguiente en 4/4 (vuelta %d)", l0, px.llen);
        int na = pv_prog_add(&sx, PV_R_CORO);
        CHECK(na >= 0 && sx.prog[na].meter == sx.meter && sx.prog[na].arp == 0, "sección nueva: la métrica de la canción, manera A");
        sx.meter = PV_M68; na = pv_prog_variant(&sx, p0);
        CHECK(na >= 0 && sx.prog[na].meter == PV_M34, "copiar una sección copia su métrica");
        /* (0.52) tiempos exactos: en 3/4 un acorde puede empezar en el «y» (6 semicorcheas), sin ajustarse al tiempo */
        { pv_prog ex = sx.prog[p0]; ex.base = 2; ex.n = 2; ex.ch[0].mul = 12; ex.ch[1].mul = 12;
          int a = pv_chord_steps(PV_M34, &ex, 0), b = pv_prog_steps(PV_M34, &ex);
          ex.flags = PV_PG_EXACT;
          int c = pv_chord_steps(PV_M34, &ex, 0), d = pv_prog_steps(PV_M34, &ex);
          CHECK(a != 6 && c == 6 && d == 12, "tiempos exactos en 3/4: %d (ajustado %d), vuelta %d (%d)", c, a, d, b); }
    }

    /* teclas de color */
    {
        pv_key Cm = {0, PV_MAJOR}; pv_chord ch; char nm[24]; uint8_t nn[8]; pv_voice_state vs = {{0}, 0}; int k2;
        pv_palette_chord(3, PV_MOD_SIX, 0, PV_MAJOR, &ch); pv_chord_name(Cm, &ch, nm); CHECK(strcmp(nm, "F6/9") == 0, "6/9: %s", nm);
        pv_palette_chord(0, PV_MOD_ELEV, 0, PV_MAJOR, &ch); pv_chord_name(Cm, &ch, nm); CHECK(strcmp(nm, "C(#11)") == 0, "#11: %s", nm);
        pv_palette_chord(1, PV_MOD_ELEV, 0, PV_MAJOR, &ch); pv_chord_name(Cm, &ch, nm); CHECK(strcmp(nm, "Dm(11)") == 0, "11: %s", nm);
        pv_palette_chord(0, PV_MOD_SUS2, 0, PV_MAJOR, &ch); pv_chord_name(Cm, &ch, nm); CHECK(strcmp(nm, "Csus2") == 0, "sus2: %s", nm);
        pv_palette_chord(3, PV_MOD_PAR, 0, PV_MAJOR, &ch); pv_chord_name(Cm, &ch, nm); CHECK(strcmp(nm, "Fm") == 0, "prestado: %s", nm);
        pv_palette_chord(3, PV_MOD_PED, 0, PV_MAJOR, &ch); pv_chord_name(Cm, &ch, nm); k2 = pv_voice(Cm, &ch, &vs, nn);
        CHECK(strcmp(nm, "F/C") == 0 && nn[0] % 12 == 0, "pedal: %s bajo %d", nm, nn[0]);
        vs.nup = 0; pv_palette_chord(0, PV_MOD_OPEN, 0, PV_MAJOR, &ch); k2 = pv_voice(Cm, &ch, &vs, nn);
        CHECK(k2 == 4 && nn[3] - nn[1] > 12, "abierto: %d..%d", nn[1], nn[3]);
    }

    /* (0.74) en menor, las blancas 15 y 16 dan IV mayor (dórico) y V7 (menor armónico); la 5 sigue dando v menor */
    {
        pv_key Cmin = {0, PV_MINOR}, Clid = {0, PV_LYDIAN}; pv_chord ch;
        pv_palette_chord(14, 0, 0, PV_MINOR, &ch); name(Cmin, ch, "F"); roman(Cmin, ch, "IV");
        pv_palette_chord(15, 0, 0, PV_MINOR, &ch); name(Cmin, ch, "G7"); roman(Cmin, ch, "V7");
        pv_palette_chord(4, 0, 0, PV_MINOR, &ch); name(Cmin, ch, "Gm");
        pv_palette_chord(14, PV_MOD_SEV, 0, PV_MINOR, &ch); name(Cmin, ch, "F7");
        pv_palette_chord(14, PV_MOD_SEV | PV_MOD_SUS, 0, PV_MINOR, &ch); name(Cmin, ch, "F7sus4");
        pv_palette_chord(15, PV_MOD_SUS, 0, PV_MINOR, &ch); name(Cmin, ch, "G7sus4");
        pv_palette_chord(15, PV_MOD_NINE, 0, PV_MINOR, &ch); name(Cmin, ch, "G7(9)");
        pv_palette_chord(15, PV_MOD_PAR, 0, PV_MINOR, &ch); name(Cmin, ch, "G7");
        pv_palette_chord(14, 0, 0, PV_LYDIAN, &ch); name(Clid, ch, "Fm");      /* mayor y lidio: como antes */
        pv_palette_chord(15, 0, 0, PV_LYDIAN, &ch); name(Clid, ch, "G#");   /* (lidio de C: se deletrea con sostenidos) */
        pv_palette_chord(14, 0, 0, PV_MAJOR, &ch); name(C, ch, "Fm");
        pv_palette_chord(15, 0, 0, PV_MAJOR, &ch); name(C, ch, "Ab");
        pv_palette_chord(14, PV_MOD_SEV, 0, PV_MAJOR, &ch); name(C, ch, "Fm7");
        /* tabla aprobada: dórico bVI · V7; frigio I mayor · V7; mixolidio iv · V7 */
        pv_key Cdor = {0, PV_DORIAN}, Cphr = {0, PV_PHRYGIAN}, Cmix = {0, PV_MIXOLYDIAN};
        pv_palette_chord(14, 0, 0, PV_DORIAN, &ch); name(Cdor, ch, "Ab"); roman(Cdor, ch, "bVI");
        pv_palette_chord(14, PV_MOD_SEV, 0, PV_DORIAN, &ch); name(Cdor, ch, "Abmaj7");
        pv_palette_chord(15, 0, 0, PV_DORIAN, &ch); name(Cdor, ch, "G7"); roman(Cdor, ch, "V7");
        pv_palette_chord(4, 0, 0, PV_DORIAN, &ch); name(Cdor, ch, "Gm");
        pv_palette_chord(14, 0, 0, PV_PHRYGIAN, &ch); name(Cphr, ch, "C"); roman(Cphr, ch, "I");
        pv_palette_chord(14, PV_MOD_SEV, 0, PV_PHRYGIAN, &ch); name(Cphr, ch, "C7");
        pv_palette_chord(15, 0, 0, PV_PHRYGIAN, &ch); name(Cphr, ch, "G7"); roman(Cphr, ch, "V7");
        pv_palette_chord(14, 0, 0, PV_MIXOLYDIAN, &ch); name(Cmix, ch, "Fm"); roman(Cmix, ch, "iv");
        pv_palette_chord(15, 0, 0, PV_MIXOLYDIAN, &ch); name(Cmix, ch, "G7"); roman(Cmix, ch, "V7");
        pv_palette_chord(15, PV_MOD_NINE, 0, PV_MIXOLYDIAN, &ch); name(Cmix, ch, "G7(9)");
        pv_palette_chord(15, PV_MOD_SUS, 0, PV_MIXOLYDIAN, &ch); name(Cmix, ch, "G7sus4");
        pv_palette_chord(4, 0, 0, PV_MIXOLYDIAN, &ch); name(Cmix, ch, "Gm");
    }
    /* (0.74) la negra «11/#11»: 11 sobre menores y semidisminuidos, #11 sobre mayores y dominantes */
    {
        pv_key Cmin = {0, PV_MINOR}; pv_chord ch;
        pv_palette_chord(8, PV_MOD_ELEV, 0, PV_MAJOR, &ch); name(C, ch, "Dm7(11)");
        pv_palette_chord(13, PV_MOD_ELEV, 0, PV_MAJOR, &ch); name(C, ch, "Bm7b5(11)");
        pv_palette_chord(11, PV_MOD_ELEV, 0, PV_MAJOR, &ch); name(C, ch, "G7(#11)");
        pv_palette_chord(7, PV_MOD_ELEV, 0, PV_MAJOR, &ch); name(C, ch, "Cmaj7(#11)");
        pv_palette_chord(0, PV_MOD_ELEV, 0, PV_MINOR, &ch); name(Cmin, ch, "Cm(11)");
        { pv_resolved r; pv_palette_chord(1, PV_MOD_ELEV, 0, PV_MAJOR, &ch); pv_resolve(C, &ch, &r);
          CHECK(r.iv[r.n - 1] == 17, "11 natural sobre Dm: %d", r.iv[r.n - 1]); }
    }
    /* (0.81) los sus con 6 o invertidos: los números no se pegan */
    {
        pv_chord ch;
        pv_palette_chord(0, PV_MOD_SUS | PV_MOD_SIX, 0, PV_MAJOR, &ch); name(C, ch, "C6/9sus4"); roman(C, ch, "I6/9sus4");
        pv_palette_chord(0, PV_MOD_SUS2 | PV_MOD_SIX, 0, PV_MAJOR, &ch); name(C, ch, "C6/9sus2"); roman(C, ch, "I6/9sus2");
        pv_palette_chord(0, PV_MOD_SUS, 0, PV_MAJOR, &ch); name(C, ch, "Csus4"); roman(C, ch, "Isus4");
        ch.inv = 1; roman(C, ch, "Isus4(6)"); ch.inv = 2; roman(C, ch, "Isus4(64)");
        pv_palette_chord(3, PV_MOD_SIX, 0, PV_MAJOR, &ch); name(C, ch, "F6/9"); roman(C, ch, "IV6/9");
        pv_palette_chord(0, 0, 0, PV_MAJOR, &ch); ch.inv = 1; roman(C, ch, "I6");
        pv_palette_chord(4, PV_MOD_SUS | PV_MOD_SUS2 | PV_MOD_SIX, 0, PV_MAJOR, &ch); name(C, ch, "G5");
    }
    /* (0.74) sus2 + sus4: power chord, fundamental + quinta + octava, sin tercera */
    {
        pv_chord ch; uint8_t nn[8]; pv_voice_state vs = {{0}, 0}; int k;
        pv_palette_chord(4, PV_MOD_SUS | PV_MOD_SUS2, 0, PV_MAJOR, &ch); name(C, ch, "G5");
        k = pv_voice(C, &ch, &vs, nn);
        CHECK(k == 4 && nn[0] % 12 == 7 && nn[1] % 12 == 7 && nn[2] - nn[1] == 7 && nn[3] - nn[1] == 12,
              "G5: %d notas, %d %d %d %d", k, nn[0], nn[1], nn[2], nn[3]);
        vs.nup = 0; pv_palette_chord(1, PV_MOD_SUS | PV_MOD_SUS2 | PV_MOD_SEV, 0, PV_MAJOR, &ch); k = pv_voice(C, &ch, &vs, nn);
        CHECK(k == 4 && nn[2] - nn[1] == 7, "D5 con 7: sigue siendo power chord (%d notas)", k);
    }

    /* estilo de nombres: sólo decide la lista para secciones nuevas */
    {
        static pv_song ns;
        pv_factory_load(0, &ns);
        CHECK(ns.naming == PV_NAME_POP, "naming inicial pop");
        int a = pv_prog_add(&ns, PV_R_VERSO);
        CHECK(strcmp(ns.prog[a].name, "Verse 2") == 0, "segundo verso numerado: %s", ns.prog[a].name);
        pv_song_set_naming(&ns, PV_NAME_CLASSIC);
        CHECK(strcmp(ns.prog[a].name, "Verse 2") == 0, "cambiar estilo no renombra: %s", ns.prog[a].name);
        int c = pv_prog_add(&ns, PV_R_CORO);
        CHECK(strcmp(ns.prog[c].name, "B 2") == 0, "coro nuevo en clásico: %s", ns.prog[c].name);
        CHECK(strcmp(pv_role_label(PV_NAME_CLASSIC, PV_R_OUTRO), "Coda") == 0, "outro -> Coda");
        pv_prog_set_role(&ns, c, PV_R_OUTRO);
        CHECK(strcmp(ns.prog[c].name, "Coda") == 0, "cambiar rol renombra: %s", ns.prog[c].name);
        static pv_song f;
        pv_factory_load(3, &f);
        CHECK(f.part[0].flags == 0, "partes nuevas sin opciones");
        CHECK(strcmp(f.prog[0].name, "Verse") == 0 && strcmp(f.prog[1].name, "Bridge") == 0, "fábrica con nombres de la lista: %s %s", f.prog[0].name, f.prog[1].name);
    }

    /* (port 37) el comienzo limpio: una sección vacía en C mayor, sin batería; tocarla no da acordes ni se cuelga */
    {
        static pv_song cs;
        static pv_player cq;
        int t3, ch3 = 0;
        pv_song_clean(&cs);
        CHECK(cs.nprog == 1 && cs.npart == 1 && cs.prog[0].n == 0 && cs.prog[0].role == PV_R_VERSO, "limpia: 1 sección vacía");
        CHECK(cs.part[0].key.tonic == 0 && cs.part[0].key.mode == PV_MAJOR && cs.part[0].drum == 0 && cs.bpm == 90, "limpia: C mayor, sin batería, 90");
        CHECK(strcmp(cs.prog[0].name, "Verse") == 0 && strcmp(cs.name, "New") == 0, "limpia: %s · %s", cs.prog[0].name, cs.name);
        pv_player_start(&cq, &cs, 0);
        for (t3 = 0; t3 < 400; t3++)
            if (pv_player_tick(&cq) & PV_EV_CHORD)
                ch3++;
        CHECK(ch3 == 0, "limpia: sin acordes al tocarla (%d)", ch3);
    }

    /* (port 40) N.C.: un acorde calla la armonía (sólo bajo) o todo; la sección N.C.; la modulación es directa */
    {
        static pv_song ns2;
        static pv_player nq;
        pv_key C = {0, PV_MAJOR}, G = {7, PV_MAJOR};
        pv_chord a = {4, 0, PV_Q_AUTO, PV_X_SEV, 0, 4}, b = a;
        uint8_t nt[PV_MAX_NOTES + 1];
        pv_voice_state vs = {0};
        pv_resolved r1, r2;
        CHECK(pv_chord_nc(&a) == PV_NC_ON, "nc: de partida suena");
        pv_chord_set_nc(&b, PV_NC_BASS);
        CHECK(pv_chord_nc(&b) == PV_NC_BASS && pv_chord_deg(&b) == 4, "nc: sólo bajo guarda el grado");
        pv_resolve(C, &a, &r1); pv_resolve(C, &b, &r2);
        CHECK(r1.root_pc == r2.root_pc && r1.n == r2.n, "nc: el estado no cambia el acorde que resuelve");
        CHECK(pv_voice(C, &b, &vs, nt) == 1 && nt[0] % 12 == 7 && vs.nup == 0, "nc: sólo bajo da una nota, G, sin tocar las voces");
        b.inv = 1;
        CHECK(pv_voice(C, &b, &vs, nt) == 1 && nt[0] % 12 == 11, "nc: sólo bajo con inversión: B");
        pv_chord_set_nc(&b, PV_NC_SIL);
        CHECK(pv_voice(C, &b, &vs, nt) == 0, "nc: silencio, ninguna nota");
        pv_chord_set_nc(&b, PV_NC_ON);
        CHECK(b.deg == 4, "nc: volver a «suena» deja el grado como estaba");
        {   /* la conducción de voces sigue desde el último que sonó */
            pv_voice_state v1 = {0}, v2 = {0};
            pv_chord one = {0, 0, PV_Q_AUTO, 0, 0, 4}, four = {3, 0, PV_Q_AUTO, 0, 0, 4}, sil = one;
            uint8_t x1[8], x2[8];
            pv_chord_set_nc(&sil, PV_NC_SIL);
            pv_voice(C, &one, &v1, x1); pv_voice(C, &four, &v1, x1);
            pv_voice(C, &one, &v2, x2); pv_voice(C, &sil, &v2, x2); pv_voice(C, &four, &v2, x2);
            CHECK(memcmp(x1, x2, 4) == 0, "nc: tras un silencio, IV se enlaza con I como sin él");
        }
        /* una canción: Verso (I V N.C.) en C, después la sección N.C., después Coro en G */
        pv_song_clean(&ns2);
        ns2.prog[0].n = 3;
        ns2.prog[0].ch[0] = (pv_chord){0, 0, PV_Q_AUTO, 0, 0, 4};
        ns2.prog[0].ch[1] = (pv_chord){4, 0, PV_Q_AUTO, 0, 0, 4};
        ns2.prog[0].ch[2] = (pv_chord){4, 0, PV_Q_AUTO, 0, 0, 4};
        pv_chord_set_nc(&ns2.prog[0].ch[2], PV_NC_BASS);
        int ncp = pv_prog_add_nc(&ns2);
        CHECK(ncp == 1 && strcmp(ns2.prog[ncp].name, "N.C.") == 0 && ns2.prog[ncp].n == 1 && pv_prog_is_nc(&ns2.prog[ncp]), "nc: la sección N.C.");
        CHECK(!pv_prog_is_nc(&ns2.prog[0]), "nc: el verso no es una sección N.C.");
        int ncp2 = pv_prog_add_nc(&ns2);
        CHECK(strcmp(ns2.prog[ncp2].name, "N.C. 2") == 0, "nc: la segunda se llama %s", ns2.prog[ncp2].name);
        int pu2 = pv_prog_add(&ns2, PV_R_PUENTE);
        CHECK(strcmp(ns2.prog[pu2].name, "Bridge") == 0, "nc: un puente nuevo no se numera por las N.C. (%s)", ns2.prog[pu2].name);
        ns2.prog[pu2].n = 1; ns2.prog[pu2].ch[0] = (pv_chord){0, 0, PV_Q_AUTO, 0, 0, 4};
        ns2.part[0].loops = 1;
        pv_part_add(&ns2, ncp, C, -1);
        pv_part_add(&ns2, pu2, G, -1);
        ns2.part[1].loops = 1; ns2.part[2].loops = 1;
        ns2.part[0].trans = PV_TR_PIVOT; ns2.part[1].trans = PV_TR_DOMINANT;
        CHECK(pv_mod_spec(&ns2, 0).trans == PV_TR_DIRECT, "nc: el verso termina en N.C.: directo");
        CHECK(pv_mod_spec(&ns2, 1).trans == PV_TR_DIRECT, "nc: desde la sección N.C.: directo");
        {
            pv_chord mc[3]; pv_key mk[3];
            CHECK(pv_modulation(&ns2, 1, mc, mk) == 0, "nc: sin acordes de modulación");
        }
        pv_player_start(&nq, &ns2, 0);
        int got[8], gn[8], k2 = 0;
        for (int t4 = 0; t4 < 200 && k2 < 5; t4++)
            if (pv_player_tick(&nq) & PV_EV_CHORD) { got[k2] = pv_chord_nc(&nq.cur); gn[k2] = nq.nnotes; k2++; }
        CHECK(k2 == 5 && got[0] == PV_NC_ON && got[2] == PV_NC_BASS && gn[2] == 1 && got[3] == PV_NC_SIL && gn[3] == 0 && got[4] == PV_NC_ON && gn[4] > 1,
              "nc: suena I, V, sólo bajo, silencio, el coro (%d %d %d %d · notas %d %d)", got[2], got[3], got[4], k2, gn[2], gn[3]);
    }

    printf("%d/%d pruebas OK\n", total - fails, total);
    printf("Demo: %s\n", seq);
    return fails ? 1 : 0;
}
