#ifdef C1_HOST
#include "c1_host.h"
#endif
/* Prueba: el reproductor de πbot tocando con los motores de Skiff (host, mismo código que el firmware).
 *   pista 1: acordes (sin el bajo) · pista 2: bajo · pista 4: batería (DRUM, mapa GM)
   Compilar (desde la raíz de Skiff, con build/gen): gcc -O2 -w -Ibuild/gen -Ifirmware/src -Itests -Ipibot/core -o pibot_skiff pibot/port/pibot_skiff.c pibot/core/*.c -lm
 * Uso: pibot_skiff OUT.wav CANCION ENG_ACORDES PRESET ENG_BAJO PRESET ESTILO_BATERIA */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include "pivot_core.h"

static const uint8_t GM[PV_NDV] = {36, 38, 42, 46, 51, 39, 41, 45, 49};   /* bombo caja hh abierto ride aro tom tom platillo */

int main(int argc, char **argv)
{
    if (argc < 8) { fprintf(stderr, "uso: %s out.wav canción engA presA engB presB batería\n", argv[0]); return 1; }
    static pv_song S; static pv_player P;
    pv_factory_load(atoi(argv[2]), &S);
    for (int i = 0; i < S.npart; i++) { S.part[i].drum = (uint8_t)atoi(argv[7]); S.part[i].dseed = (uint8_t)(i & 3); }
    host_tracks_init();
    song.g[G_BPM] = S.bpm;
    host_preset(&trk[0], (uint32_t)atoi(argv[3]), (uint32_t)atoi(argv[4]));
    host_preset(&trk[1], (uint32_t)atoi(argv[5]), (uint32_t)atoi(argv[6]));
    host_drums(&trk[3]);
    pv_player_start(&P, &S, 0);

    FILE *w = fopen(argv[1], "wb");
    const uint32_t secs = getenv("SECS") ? (uint32_t)atoi(getenv("SECS")) : 40u, frames = secs * FS;
    const double s16 = 60.0 / S.bpm / 4.0 * FS;           /* muestras por semicorchea */
    double next = 0;
    uint8_t up[PV_MAX_NOTES], nup = 0, bass = 0, dr[PV_NDV] = {0};
    uint32_t chords = 0, hits = 0, bmax = 0, clips = 0, f;
    int32_t peak = 0;
    wav_hdr(w, frames);
    for (f = 0; f < frames; f += CTL) {
        while (f >= next) {
            int ev = pv_player_tick(&P);
            if (ev & PV_EV_STOP) { pv_player_start(&P, &S, 0); ev = pv_player_tick(&P); }
            if (ev & PV_EV_CHORD) {                        /* acorde nuevo: suelta el anterior, toca el nuevo */
                for (int i = 0; i < nup; i++) trk_note_off(&trk[0], up[i]);
                if (bass) trk_note_off(&trk[1], bass);
                nup = 0;
                for (int i = 1; i < P.nnotes; i++) { up[nup++] = P.notes[i]; trk_note_on(&trk[0], P.notes[i], 92); }
                bass = P.notes[0]; trk_note_on(&trk[1], bass, 100);
                chords++;
            }
            uint8_t vel[PV_NDV];
            for (int v = 0; v < PV_NDV; v++) if (dr[v]) { trk_note_off(&trk[3], GM[v]); dr[v] = 0; }
            int m = pv_player_drum(&P, vel);
            for (int v = 0; v < PV_NDV; v++) if (m & (1 << v)) { trk_note_on(&trk[3], GM[v], vel[v]); dr[v] = 1; hits++; }
            next += s16;
        }
        int32_t o[2 * CTL];
        mix_block(o, CTL);
        if (busy_now() > bmax) bmax = busy_now();
        for (uint32_t i = 0; i < CTL; i++) {
            int32_t l = o[2 * i];
            if (l >= 32700 || l <= -32700) clips++;
            if (l > peak) peak = l; else if (-l > peak) peak = -l;
            wav_put(w, o[2 * i], o[2 * i + 1]);
        }
    }
    fclose(w);
    printf("%u s · %u acordes · %u golpes · voces a la vez (máx) %u de %u · pico %d · recortes %u\n",
           secs, chords, hits, bmax, VOICE_BUDGET, peak, clips);
    return 0;
}
