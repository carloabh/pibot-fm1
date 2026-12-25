/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * The design (the device clock driven by the audio the worklet asks for, the exports below, the saved
 * flash handed back before boot) follows X0X's browser build, web/emu/x0x_web.c of charlesvestal/fm1-x0x
 * (GPL-3.0), a Felucca fork. */
/* Felucca in the browser: the firmware's sources, as the host tests build them (tests/hostsim.c: libc,
 * engines, voices, FX, sequencer; then the UI, main.c, storage and projects, in src/felucca.c's order),
 * compiled to WebAssembly and run in an AudioWorklet against a simulated FM-1:
 *   - the device clock: TIMER4 ticks (24 MHz) and fm1_ms advance with the audio the worklet asks for; the
 *     audio ISR (audio.c fm1_alnk0_irq, the real one) renders each I2S half (HALF_FRAMES) as the DMA would
 *     ask for it, and the main loop (main.c's, below in web_frame) runs every 15 ms, with ui_input on every
 *     millisecond in between as main.c's wait loop calls it;
 *   - the panel: buttons and encoders by their printed labels (panel.c's table maps them to the matrix),
 *     the keys as fm1_in.notes, the LEDs read back from fm1_led / fm1_led_dim through the key matrix;
 *   - the screen: lcd_fill / lcd_blit into a 240 x 240 RGB565 frame (the panel's byte order);
 *   - the flash: a 1 MiB NOR image behind storage.c's hooks (settings, projects, user presets, the user
 *     sample slots read through it as XIP); the page keeps its storage sectors and gives them back at boot.
 * Not here: USB (MIDI, audio, the editor, updates), TRS MIDI, the serial console, the battery (full), the
 * crash / UBOOT paths. Nothing of the firmware changes for this file.
 *   web/emu/build.sh  ->  build/emu/{felucca.wasm, worklet.js, index.html} */
#include <stdint.h>

#define FELUCCA_WEB 1
#ifndef FELUCCA_CDC
#define FELUCCA_CDC 0                    /* (Skiff 2.0) as a release (build.py --release): no console, no USB SERIAL row */
#endif
#define FELUCCA_FLASH 1
#define FELUCCA_OTA 0
#define FELUCCA_UAC 0
#define FELUCCA_UART 0
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "WEB"
#endif

static uint8_t nor[0x100000];            /* the SPI NOR (erased: 0xFF) */
#define SMP_USER_XIP(k) ((const uint8_t *)nor + SMP_USER_BASE + (k) * SMP_USER_SIZE)   /* eng_sample.c */
#if BOARD_SMK37
/* ((Skiff Studio) -DBOARD_SMK37=1: the SMK-37 Pro, for the cast's copy of one (felucca_cast_smk.wasm): its input as
 * smk_ui.c reads it (hal/smk_pads.h as it is; the faders, the wheels, the pedal the cast's A sets), its 18 buttons and
 * 8 knobs (K1 the MASTER: fm1_adc_read), no TRS jack, no pad LEDs) */
#include "../../firmware/hal/smk_pads.h"
#define HOST_FM1_IN 1
static struct {
    volatile uint32_t notes, buttons, virt, vtap, vack;
    uint8_t key_vel[37];
    uint8_t fader[4];
    uint16_t wheel[2], pedal, batt;
    uint32_t frames;
} fm1_in;
static void smk_uart_tx_put(uint32_t b) { (void)b; }
static void smk_uart_tx_rt(uint32_t b) { (void)b; }
static void smk_uart_tx_init(void) {}
static void smk_uart_tx_tick(void) {}
#define SMK_UT_TX_RING 128u
static uint8_t smk_ut_w, smk_ut_r;
#define FM1_NBTN 18u
#define FM1_NENC 8u
#endif
#ifndef FM1_NENC
#define FM1_NENC 7u
#endif
#define main hostsim_main
#include "../../tests/hostsim.c"
#undef main
#if PIBOT
#include "../../pibot/app/pibot_app.c"   /* (πbot) las teclas y la canción de πbot (pibot/tools/build_emu.sh) */
#include "../../pibot/app/pibot_loop.c"  /* (πbot, Port 30) el LOOP: la melodía grabada encima */
#endif

/* ------------------------------------------------------------ the clock --- */
#define FM1_TICKS_PER_US 24u             /* TIMER4: 24 MHz */
static uint32_t web_ticks;
static uint32_t fm1_ticks(void) { return web_ticks; }

/* ------------------------------------------------------ audio (ALNK0) --- */
static uint32_t web_half;                /* the half the next render fills */
#define FM1_AUDIO_HALF 1u
static uint8_t fm1_audio_pending(void) { return FM1_AUDIO_HALF; }
static void fm1_audio_ack_aux(uint8_t p) { (void)p; }
static uint32_t fm1_audio_free_half(void) { return web_half; }
static void fm1_audio_ack_half(void) {}
static void fm1_audio_init(int32_t *buf, uint32_t words, void (*isr)(void), uint32_t prio)
{ (void)buf; (void)words; (void)isr; (void)prio; }
static void fm1_audio_stop(void) {}
void isr_alnk0(void) {}
#include "../../firmware/src/audio.c"

/* ------------------------------------------------------------ the panel --- */
#define FM1_NCOL 11u
static const int8_t FM1_KEYMAP[6][FM1_NCOL] = {      /* as hal/fm1_input.h: key id at (column, row bit) */
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    { 5, 11,  4, 10,  3,  9,  2,  8, -1, -1, -1},
    {34, 35, 36, 37, 38, 40, 39, 13,  7,  6, 12},
    {23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33},
    { 0,  1, 15, 14, 17, 16, 19, 18, 20, 21, 22},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
};
static uint8_t fm1_led[FM1_NCOL], fm1_led_dim[FM1_NCOL], fm1_led_breath[FM1_NCOL], fm1_led_mid[FM1_NCOL];
static uint32_t web_dim_lo;
static void fm1_led_dim_level(uint32_t lo) { web_dim_lo = lo; }
/* the power-on LED sweep (hal/fm1_input.h fm1_led_anim_start, the picture hal/fm1_led_anim.h): its frame from the
 * clock (a scan frame 1.1 ms), the page draws each LED's level (web_anim_levels); at its end, or on a key or a button
 * down, the last picture (the glow everywhere, or dark) and the UI's LEDs from the next frame, as the scan does */
#include "../../firmware/hal/fm1_led_anim.h"
static uint32_t web_anim_t0, web_anim_glow, web_anim_run;
static uint32_t web_anim_frame(void) { return (web_ticks - web_anim_t0) / (1100u * FM1_TICKS_PER_US); }
static void fm1_led_anim_start(uint32_t glow)
{
    memset(fm1_led, 0, sizeof fm1_led);
    memset(fm1_led_dim, 0, sizeof fm1_led_dim);
    memset(fm1_led_breath, 0, sizeof fm1_led_breath);
    memset(fm1_led_mid, 0, sizeof fm1_led_mid);
    web_anim_t0 = web_ticks;
    web_anim_glow = glow != 0u;
    web_anim_run = 1;
}
static int fm1_led_anim_on(void)
{
    if (web_anim_run && (web_anim_frame() >= FM1_ANIM_FRAMES || fm1_in.notes || fm1_in.buttons)) {
        uint32_t c, r;
        web_anim_run = 0;
        for (c = 0; c < FM1_NCOL; c++)
            for (r = 1; r < 5u; r++)
                if (web_anim_glow && FM1_KEYMAP[r][c] >= 0)
                    fm1_led_dim[c] |= (uint8_t)(1u << r);
    }
    return (int)web_anim_run;
}
static uint32_t web_pressed, web_released, web_notes_pressed;
static int32_t web_enc_steps[FM1_NENC];
static uint32_t fm1_input_edges(uint32_t *released)
{
    uint32_t p = web_pressed;
    if (released)
        *released = web_released;
    web_pressed = web_released = 0;
    return p;
}
static uint32_t fm1_input_note_edges(void) { uint32_t n = web_notes_pressed; web_notes_pressed = 0; return n; }
static int32_t fm1_enc_take(uint32_t e)
{
    int32_t s = web_enc_steps[e % FM1_NENC];
    web_enc_steps[e % FM1_NENC] = 0;
    return s;
}
static void fm1_input_init(void) {}
static void fm1_input_tick(void) {}
static void fm1_wdt_feed(void) {}
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}

/* ----------------------------------------------------------- the screen --- */
#ifndef WEB_LCD_HOOK
#define WEB_LCD_HOOK(npx) ((void)0)      /* ((Skiff Studio) the cast's copy: a piece's pixels, as the unit's LCD sends them */
#endif
static uint16_t web_fb[240 * 240];       /* RGB565 as the panel gets it (high byte first) */
static uint32_t web_draws;
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    uint16_t sw = (uint16_t)((c >> 8) | (c << 8));
    CAST(cast_px(x | y << 8 | w << 16 | h << 24, c, 0, 0u));   /* ((Skiff Studio) as the unit's lcd.c) */
    WEB_LCD_HOOK(w * h);
    for (j = 0; j < h && y + j < 240u; j++)
        for (i = 0; i < w && x + i < 240u; i++)
            web_fb[(y + j) * 240u + x + i] = sw;
    web_draws++;
}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    uint32_t i, j;
    for (j = 0; j < h && y + j < 240u; j++)
        for (i = 0; i < w && x + i < 240u; i++)
            web_fb[(y + j) * 240u + x + i] = p[j * w + i];
    CAST(cast_px(x | y << 8 | w << 16 | h << 24, 0u, p, w * h));
    WEB_LCD_HOOK(w * h);
    web_draws++;
}
static void lcd_sync(void) {}
static void lcd_power(uint32_t s)              /* MENU > SCREEN OFF (lcd.c): off, the page dark; on: redrawn before */
{
    if (!s) {
        memset(web_fb, 0, sizeof web_fb);
        web_draws++;
    }
}
static void lcd_wake_now(void) {}
static void lcd_init(void) {}
#if BOARD_SMK37
static void fm1_led_key(uint32_t id, int on) { (void)id; (void)on; }   /* (the SMK's button LEDs, pads: not shown) */
static void padled_set(uint32_t pad, uint8_t r, uint8_t g, uint8_t b) { (void)pad; (void)r; (void)g; (void)b; }
static void padled_flush(void) {}
#define SMK_TRIM_FLASH 0xC1000u                     /* (main.c: the velocity curves; the copy gets the velocities) */
static int smk_trim_load(const uint8_t *rec) { (void)rec; return 0; }
#endif

#include "../../firmware/src/gfx.c"
#include "../../firmware/src/panel.c"
#include "../../firmware/src/ui.c"
#include "../../firmware/src/menu_items.c"
#include "../../firmware/src/icons.c"
#include "../../firmware/src/ui_graph.c"
#include "../../firmware/src/ui_draw.c"
#include "../../firmware/src/ui_menu.c"
#include "../../firmware/src/ui_input.c"
#include "../../firmware/src/ui_layer.c"
#if PIBOT
#include "../../pibot/app/pibot_ui.c"     /* (πbot) la pantalla y los controles de πbot */
#include "../../pibot/app/pibot_loop_ui.c"   /* (πbot, Port 30) HOME P4: el LOOP */
#define ui_input pibot_input              /* (πbot) en vez de la interfaz de Skiff (web_frame, web_ms) */
#define ui_draw pibot_draw
#endif

/* ------------------------------------------------------------ the flash --- */
static uint32_t web_flash_writes;
static uint8_t flash_ok;
static int st_read(uint32_t off, void *dst, uint32_t n)
{
    if (off >= sizeof nor || n > sizeof nor - off)
        return -1;
    memcpy(dst, nor + off, n);
    return 0;
}
static int st_erase(uint32_t off)
{
    if (off >= sizeof nor || 4096u > sizeof nor - off)
        return -8;
    memset(nor + (off & ~4095u), 0xFF, 4096);
    web_flash_writes++;
    return 0;
}
static int st_prog(uint32_t off, const void *src, uint32_t n)       /* NOR: a write only clears bits */
{
    const uint8_t *s = src;
    uint32_t i;
    if (off >= sizeof nor || n > sizeof nor - off)
        return -8;
    for (i = 0; i < n; i++)
        nor[off + i] &= s[i];
    web_flash_writes++;
    return 0;
}
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec_ram(void) { return 0x856014u; }             /* the FM-1's part (project.c) */
static void fl_plain_window_init(void) {}
#define FL_FAR(fn) (fn)
#include "../../firmware/src/storage.c"
#include "../../firmware/src/upreset.c"
#include "../../firmware/src/project.c"
#include "../../firmware/src/bank.c"           /* (Skiff: the patterns; phase 5: a project names them) */
#if PIBOT
#include "../../pibot/app/pibot_store.c"  /* (πbot) la canción en la flash (después de storage.c y project.c) */
#endif

/* ------------------------------------------------- main.c and its HAL --- */
#if FELUCCA_CPU2
typedef struct { uint32_t magic, count, vec, pc, emu, dbg, rets, core; } fm1_crash_t;
#else
typedef struct { uint32_t magic, count, vec, pc, emu, dbg, rets; } fm1_crash_t;
#endif
#define FM1_CRASH_MAGIC 0x43525348u
static fm1_crash_t fm1_crash;                     /* (none: main.c boot_leds runs the sweep) */
static struct { uint8_t p3_rst, wdt_con; uint32_t rst_src; } fm1_boot;
uint32_t _data_start[1], _data_end[1], _data_load[1], _bss_start[1], _bss_end[1];
uint32_t _pool_start[1], _pool_end[1], _rt_start[1], _rt_end[1], _rt_load[1], _ramx_start[1], _ramx_end[1];
static uint32_t web_master_adc = 700;   /* MASTER, 0..1023 as the ADC reads it */
static int32_t web_batt_adc = 620;      /* the battery's reading ((Skiff Studio) the cast's copy: the unit's) */
enum { FM1_ADC_BATT = 3, FM1_ADC_MASTER = 4 };
#if BOARD_SMK37
static int32_t fm1_adc_read(uint32_t ch)            /* (K1's virtual pot: the cast's F tells its level) */
{
    if (ch == FM1_ADC_MASTER)
        return smk_master = (int32_t)web_master_adc;
    return web_batt_adc;
}
#include "../../firmware/src/smk_ui.c"
#else
static int32_t fm1_adc_read(uint32_t ch) { return ch == FM1_ADC_MASTER ? (int32_t)web_master_adc : web_batt_adc; }
#endif
static void fm1_adc_init(void) {}
static void fm1_timer5_ack(void) {}
static void fm1_timer5_start(void (*isr)(void), uint32_t prio) { (void)isr; (void)prio; }
void isr_timer5(void) {}
static void fm1_reboot(void) {}
static void fm1_enter_uboot(void) {}
static void fm1_guard_lock_top(void) {}
static void fm1_irq_enable_all(void) {}
static void fm1_irq_init(void) {}
static void fm1_time_init(void) {}
static void fm1_reset_reason(void) {}
static void fm1_wdt_arm(uint32_t v) { (void)v; }
static void fm1_mailbox_clear(void) {}
static void fm1_guard_enable(uint32_t m) { (void)m; }
enum { FM1_GUARD_STACK = 1, FM1_GUARD_WRITE = 2, FM1_GUARD_BUS = 4, FM1_GUARD_PC = 8 };
#if FELUCCA_CPU2
/* (Skiff 1.3) the second core (hal/fm1_cpu1.h): none here, one core whatever MENU > CPU says (fx.c mix_block's C1_ON()
 * is 0 without felucca.c's macros) */
static uint8_t fm1_c1_on, fm1_c1_gave_up;
static void fm1_cpu1_halt(void) {}
static int fm1_cpu1_start(void) { return -1; }
static void fm1_guard_pc_open(void) {}
#endif
/* (Skiff) MENU > CPU CLOCK 320 MHZ (hal/fm1_clk.h): no PLL here; refused, as on a unit whose clock is not as expected */
enum { FM1_CLK320_EALREADY = 1, FM1_CLK320_EMODE };
static int fm1_clk320_go(uint32_t *t) { t[0] = t[1] = 0; return FM1_CLK320_EMODE; }
#if FELUCCA_CDC
static void cdc_task(void) {}
#endif
/* main.c's calls into the USB driver (registers): nothing here (usb.c's own functions stay as they are) */
#define usb_poll() ((void)0)
#define usb_start() ((void)0)
#define usb_retry(ms) ((void)(ms))
#define usb_detach() ((void)0)
#define ep1_tx() ((void)0)                       /* ((2.2) MIDI OUT's sender, nested in the render) */
#include "../../firmware/src/master.c"
#include "../../firmware/src/main.c"
#undef ep1_tx
#undef usb_poll
#undef usb_start
#undef usb_retry
#undef usb_detach

/* --------------------------------------------------------- the device --- */
static uint32_t web_booted, web_boot_ms, web_last_frame;

#ifdef FOLLOW_DEMO
/* (2.1, a demo build only: EMU_CFLAGS=-DFOLLOW_DEMO) a song for the chord follow, PLAY to hear it: T1 SOFT PAD holds C Am
 * F G a bar each; T2 SQR BASS's one-bar line and T3 SYNTH PLUCK's arp, both written in C, follow T1 (SCL > FOLLOW: KEY
 * and SCALE, by its ROOT); T6 a beat */
static void follow_demo(void)
{
    static const uint8_t CH[4][3] = {{60, 64, 67}, {57, 60, 64}, {53, 57, 60}, {55, 59, 62}};
    static const uint8_t BASS[16] = {36, 0, 48, 0, 36, 0, 43, 0, 36, 0, 48, 0, 46, 0, 43, 0};
    static const uint8_t ARP[16] = {60, 64, 67, 72, 67, 64, 60, 64, 60, 64, 67, 72, 76, 72, 67, 64};
    static const uint8_t BEAT[16] = {1, 0, 8, 0, 2, 0, 8, 0, 1, 0, 8, 1, 2, 0, 8, 8};   /* KICK 1, SNARE 2, CL HAT 8 */
    uint32_t k, i;
    for (k = 0; k < NTRK; k++) {
        track_defaults_steps(&trk[k]);
        trk[k].p[P_SLEN] = 16;
    }
    for (k = 0; k < 3u; k++) {
        track_t *t = &trk[k];
        set_engine_of(t, 0);
        apply_preset_to(t, k == 0u ? 1u : k == 1u ? 2u : 8u);   /* SOFT PAD, SQR BASS, SYNTH PLUCK */
        t->p[P_SCALE] = 1;
        t->p[P_ROOT] = 0;
        t->p[P_SDIV] = 2;
    }
    set_engine_of(&trk[NTRK - 1u], ENGI_DRUM);
    apply_preset_to(&trk[NTRK - 1u], 0);
    trk[0].p[P_SLEN] = 64;
    for (i = 0; i < 64u; i++)
        trk[0].step[i] = i % 16u ? (step_t){{0}, 0, ST_TIE, 0, 0}
                                 : (step_t){{CH[i / 16u][0], CH[i / 16u][1], CH[i / 16u][2]}, 3, ST_NOTE, 0, 90};
    for (i = 0; i < 16u; i++) {
        if (BASS[i])
            trk[1].step[i] = (step_t){{BASS[i]}, 1, ST_NOTE, 0, 110};
        trk[2].step[i] = (step_t){{ARP[i]}, 1, ST_NOTE, 0, (uint8_t)(i % 4u ? 70 : 100)};
        if (BEAT[i])
            trk[NTRK - 1u].step[i] = (step_t){{0}, 0, ST_NOTE, 0, 100, BEAT[i]};
    }
    trk[1].p[P_SGATE] = 80;
    trk[2].p[P_SGATE] = 50;
    trk[1].p[P_FOLLOW] = trk[2].p[P_FOLLOW] = 1;        /* (T1) */
    trk[1].p[P_FMODE] = FM_KEY;
    trk[2].p[P_FMODE] = FM_SCALE;
    song.g[G_BPM] = 108;
}
#endif

/* main.c fm1_main's boot, up to the main loop (no USB, no UART, no panel setup) */
static void web_power_on(void)
{
    persist_boot();
    bank_boot();                          /* main.c: the patterns (bank.c; phase 5: every project's steps) */
    settings_init();
    usb_serial_apply();
    lcd_init();
    draw_splash();                        /* main.c: the splash (ui_draw.c) */
    memset(&felucca_dbg, 0, sizeof felucca_dbg);
    felucca_dbg.magic = DBG_MAGIC;
    fm1_input_init();
    fm1_adc_init();
    panel_init();
    felucca_init();
#if BOARD_SMK37
    smk_ui_boot();                        /* main.c: MASTER where it was left, KEY VELOCITY */
#endif
    master_boot();                        /* main.c (#137): the pot's level from the first block */
    kb_boot_hold = 1;                     /* main.c (#137): the keys silent under the splash */
    audio_init();
    boot_leds();                          /* main.c: the power-on LED sweep, from the scan's start */
#if FELUCCA_LEGACY
    proj_migrate(boot_clean);             /* main.c: projects of before phase 5 become SKF2 (bank.c) */
#endif
    unit_g_adopt = ui_set_rev < 2u;       /* main.c: (Skiff U3, R8) the unit's CLOCK MIDI IN TUNE */
    autosave_boot(boot_clean);            /* main.c: the last session's music (1.2, project.c) */
    unit_g_boot();
#ifdef FOLLOW_DEMO
    follow_demo();
#endif
#if PIBOT
    pibot_boot();                         /* (πbot) la canción de fábrica, EP en la pista 1, batería en la 4 */
    pibot_store_boot();                   /* (πbot) y si hay, lo último que se tocó (el autoguardado) */
    ui.force = 1;
#endif
    web_boot_ms = fm1_ms + 430u;         /* main.c: 30 + 400 ms before the first frame */
    web_booted = 1;
}

/* one pass of main.c fm1_main's loop (what the browser has: no USB, editor, UBOOT, console) */
static void web_frame(void)
{
    int32_t b = fm1_adc_read(FM1_ADC_BATT);
    if (b > 0)
        song.batt_raw = song.batt_raw ? song.batt_raw + (b - song.batt_raw) / 32 : b;
#if PIBOT
    pb_bat_feed(b);
#endif
    master_poll();
    ui_cpu = (uint8_t)(song.cpu_q8 * 100u / 256u);   /* (main.c: the MENU's load, one value a frame) */
    felucca_dbg.ui_frames++;
    ui_input();
#if BOARD_SMK37
    smk_ui_frame();
#endif
    settings_poll();
    autosave_poll();
    ui_leds();
    ui_draw();
}

/* output ring, stereo float, filled by web_ms, drained by web_render */
#define RING 4096u
static float ring[RING * 2];
static uint32_t ring_w, ring_r, web_samples_due;

/* one millisecond of the device: the clock, the audio halves due by now, the main loop */
static void web_ms(void)
{
    fm1_ms++;
    web_ticks += 1000u * FM1_TICKS_PER_US;
    web_samples_due += FS;
    while (web_samples_due >= 1000u * HALF_FRAMES) {      /* an I2S half: the audio ISR renders it */
        uint32_t k;
        const int32_t *o = &abuf[web_half * HALF_WORDS];
        web_samples_due -= 1000u * HALF_FRAMES;
        fm1_alnk0_irq();
        for (k = 0; k < HALF_FRAMES; k++) {
            uint32_t i = (ring_w++ % RING) * 2u;
            ring[i] = (float)o[2u * k] / 8388608.0f;
            ring[i + 1] = (float)o[2u * k + 1u] / 8388608.0f;
        }
        web_half ^= 1u;
    }
    if (!web_booted || (int32_t)(fm1_ms - web_boot_ms) < 0)
        return;
    if (web_boot_ms) {                                    /* main.c: the splash goes, the loop starts */
        web_boot_ms = 0;
        kb_boot_hold = 0;
        lcd_fill(0, 0, 240, 240, T_BG);
        web_last_frame = fm1_ms - 15u;
    }
    if (fm1_ms - web_last_frame >= 15u) {                /* main.c: a frame, then ui_input until 15 ms are over */
        web_last_frame = fm1_ms;
        web_frame();
    } else {
        ui_input();                                       /* main.c's wait loop */
    }
}

#define EXPORT __attribute__((used, visibility("default")))
#undef __attribute__

static float out_l[1024], out_r[1024];
EXPORT float *web_out_l(void) { return out_l; }
EXPORT float *web_out_r(void) { return out_r; }
/* n frames (<= 1024) into out_l / out_r: the device runs until they exist */
EXPORT void web_render(uint32_t n)
{
    uint32_t k;
    if (n > 1024u)
        n = 1024u;
    while (ring_w - ring_r < n)
        web_ms();
    for (k = 0; k < n; k++) {
        uint32_t i = (ring_r++ % RING) * 2u;
        out_l[k] = ring[i];
        out_r[k] = ring[i + 1];
    }
}

/* the flash: erased, then the page's saved sectors (web_nor), then boot */
EXPORT uint8_t *web_nor(void) { return nor; }
EXPORT uint32_t web_nor_size(void) { return sizeof nor; }
EXPORT void web_nor_erase(void) { memset(nor, 0xFF, sizeof nor); }
EXPORT uint32_t web_flash_writes_count(void) { return web_flash_writes; }
EXPORT void web_boot(void)
{
    if (!web_booted)
        web_power_on();
}
/* (Skiff Studio) a unit's backup (the editor's, fm1backup.js: its objects) into this flash as the unit keeps it, so a
 * copy boots as the unit does after the cast's restart: on an empty unit (web_nor_erase, web_boot) each object into
 * web_obj_buf(), then web_restore_object(id, size); then this NOR (web_nor) into a fresh instance, which boots from
 * it. The current music (id 0) is the autosave: the cast's restart stores it first. 0 = written */
static uint8_t web_obj[96u * 1024u];
EXPORT uint8_t *web_obj_buf(void) { return web_obj; }
EXPORT int32_t web_restore_object(uint32_t id, uint32_t n)
{
    if (n > sizeof web_obj)
        return -1;
    if (!n || id == 8u)                            /* (empty; 8: the retired FM6 bank, always empty) */
        return 0;
    if (id == 0u)
        return st_save(OBJ_AUTOSAVE, web_obj, n);
    if (id == 1u)
        return st_save(OBJ_SETTINGS, web_obj, n);
    if (id >= 2u && id <= 5u)
        return st_save(OBJ_PROJECT0 + id - 2u, web_obj, n);
    if (id == 6u || id == 7u)
        return st_save(OBJ_UPRESET0 + id - 6u, web_obj, n);
    if (id == 9u) {
        memcpy(&upf, web_obj, n < sizeof upf ? n : sizeof upf);
        return upf_save() == 2;
    }
    if (id >= 16u && id < 32u)
        return bank_restore(id - 16u, web_obj, n);
    if (id >= 32u && id < 32u + SMP_USER_SLOTS && n <= SMP_USER_SIZE) {   /* (a slot's flash as the unit has it) */
        memcpy(nor + SMP_USER_BASE + (id - 32u) * SMP_USER_SIZE, web_obj, n);
        return 0;
    }
    return -1;
}

/* input, by the printed labels: buttons bit b = B_FX .. B_OCTUP (panel.c), keys bit k = key k (F3 .. G5),
 * encoders by role (EN_SELECT .. EN_K4), MASTER 0..1023 */
static uint32_t web_btn_labels, web_key_mask;
EXPORT void web_buttons(uint32_t labels)
{
    uint32_t m = 0, b, old = fm1_in.buttons;
    web_btn_labels = labels;
    for (b = 0; b < NB; b++)
        if ((labels >> b) & 1u)
            m |= 1u << panel.btn[b];
    web_pressed |= m & ~old;
    web_released |= old & ~m;
    fm1_in.buttons = m;
}
EXPORT void web_keys(uint32_t mask)
{
    uint32_t old = fm1_in.notes;
    mask &= (1u << 27) - 1u;
    web_key_mask = mask;
    web_notes_pressed |= mask & ~old;
    fm1_in.notes = mask;
}
EXPORT void web_enc(uint32_t role, int32_t n)
{
    if (role < NE)
        web_enc_steps[panel.enc[role] % 7u] += n * panel.dir[role];
}
EXPORT void web_master(uint32_t v) { web_master_adc = v > 1023u ? 1023u : v; }
/* a channel message from Web MIDI, as a USB-MIDI packet arrives (usb.c midi_enqueue): 0 = the ring was full */
EXPORT uint32_t web_midi(uint32_t status, uint32_t d1, uint32_t d2)
{
    if (status < 0x80u || status >= 0xF0u)
        return 1;
    return (uint32_t)midi_enqueue((status >> 4) | status << 8 | (d1 & 127u) << 16 | (d2 & 127u) << 24, 1);
}

/* the LEDs: bit b = the button labelled b lit (bit 14: PLAY's green), keys bit k; the dim glow and the breath alike */
static uint32_t led_on(const uint8_t *l, uint32_t id)
{
    uint32_t c, r;
    for (c = 0; c < FM1_NCOL; c++)
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][c] == (int8_t)id)
                return (l[c] >> r) & 1u;
    return 0;
}
static uint32_t led_buttons(const uint8_t *l)
{
    uint32_t b, m = 0;
    for (b = 0; b < NB; b++)
        m |= led_on(l, panel.btn[b]) << b;
    return m;
}
static uint32_t led_keys(const uint8_t *l)
{
    uint32_t k, m = 0;
    for (k = 0; k < 27u; k++)
        m |= led_on(l, 14u + k) << k;
    return m;
}
EXPORT uint32_t web_lit_buttons(void)
{
    return led_buttons(fm1_led) | ((fm1_led[LED_PLAY_GREEN >> 3] >> (LED_PLAY_GREEN & 7u)) & 1u) << 14;
}
EXPORT uint32_t web_lit_keys(void) { return led_keys(fm1_led); }
EXPORT uint32_t web_dim_buttons(void) { return led_buttons(fm1_led_dim); }
EXPORT uint32_t web_dim_keys(void) { return led_keys(fm1_led_dim); }
EXPORT uint32_t web_dim_level(void) { return web_dim_lo; }
EXPORT uint32_t web_breath_buttons(void) { return led_buttons(fm1_led_breath); }   /* #119: dark .. ~60 % of lit */
EXPORT uint32_t web_breath_keys(void) { return led_keys(fm1_led_breath); }
EXPORT uint32_t web_mid_keys(void) { return led_keys(fm1_led_mid); }   /* the DRUM grid's beats: a steady mid level */
/* the power-on sweep running: each LED's level now (hal/fm1_led_anim.h: 0..64 /64 of lit, | 0x80 the glow under
 * it), 0..13 the buttons by label, 14..40 the keys F3..G5; 0 when it is not */
EXPORT uint8_t *web_anim_levels(void)
{
    static uint8_t lv[FM1_ANIM_NBTN + FM1_ANIM_NKEY];
    uint32_t f = web_anim_frame(), i;
    if (!fm1_led_anim_on())
        return 0;
    for (i = 0; i < FM1_ANIM_NBTN + FM1_ANIM_NKEY; i++)
        lv[i] = (uint8_t)fm1_anim_level(f, i < FM1_ANIM_NBTN ? (i < NB ? panel.btn[i] : i) : i, web_anim_glow);
    return lv;
}

/* for the test and the bench (web/emu/emu_test.mjs), a heavy song straight into the tracks (as hostsim's
 * renders set them): T1 FM6 PAD, T2 PHYS DRONE STRING (SYMP), T3 GRAIN CLOUD PAD, 4-note chords on all 16
 * steps, held; T4 DRUM, kick snare and hats; (Skiff phase 6) T5 a second kit, T6 SLICE. PLAY is the page's (or the
 * test's) to press */
EXPORT void web_test_heavy(void)
{
    static const uint8_t ENG[3][2] = {{12, 4}, {ENGI_PHYS, 7}, {8, 0}};
    static const uint8_t CH[4][4] = {{48, 55, 60, 64}, {45, 52, 57, 60}, {41, 48, 53, 57}, {43, 50, 55, 59}};
    uint32_t p, i;
    for (p = 0; p < 3u; p++) {
        track_t *t = &trk[p];
        host_preset(t, ENG[p][0], ENG[p][1]);
        t->p[P_VOICE] = V_POLY;
        t->p[P_SUS] = 127;
        for (i = 0; i < 16u; i++) {
            uint8_t n[4], k;
            for (k = 0; k < 4u; k++)
                n[k] = (uint8_t)(CH[i / 4u][k] + 12u * p);
            put_step(t, i, 4, n, ST_NOTE, 0);
        }
    }
    host_drums(&trk[3]);
    for (i = 0; i < 16u; i++) {
        uint8_t n[4];
        uint32_t k = 0;
        if (i % 4u == 0u)
            n[k++] = 36;
        if (i == 4u || i == 12u)
            n[k++] = 38;
        n[k++] = i % 2u ? 42 : 46;
        put_step(&trk[3], i, k, n, ST_NOTE, 0);
    }
    host_drums(&trk[4]);                              /* ((Skiff phase 6) the light tracks: T5 a second kit, kick on */
    for (i = 0; i < 16u; i++) {                       /* the beats, hats on the 16ths; T6 SLICE, a slice every 8th) */
        uint8_t n[2] = {36, (uint8_t)(i % 2u ? 42 : 46)};
        put_step(&trk[4], i, i % 4u ? 1u : 2u, i % 4u ? n + 1 : n, ST_NOTE, 0);
    }
    host_preset(&trk[5], FELUCCA_SLICE ? 13u : ENGI_SAMPLE, 0);
    for (i = 0; i < 16u; i += 2u) {
        uint8_t n = (uint8_t)(48u + i / 2u);
        put_step(&trk[5], i, 1, &n, ST_NOTE, 0);
    }
    ui.force = 1;
}

EXPORT uint32_t web_test_user_preset(uint32_t i) { return (uint32_t)up_used(i); }

#if PIBOT
/* (πbot) para pibot/tests/emu_test.mjs: el último acorde [n, notas...], la tónica de la parte elegida, notas encendidas en
 * la pista 1, acordes y golpes de la canción */
EXPORT uint8_t *web_pb_last(void) { return pb.last; }
EXPORT uint32_t web_pb_tonic(void) { return pb_key().tonic; }
EXPORT uint32_t web_pb_ons(void) { return pb.ons; }
EXPORT uint32_t web_pb_chords(void) { return pb.chords; }
EXPORT uint32_t web_pb_hits(void) { return pb.hits; }
EXPORT uint32_t web_pb_play_part(void) { return pb.playing ? pb.pl.part : 255u; }
EXPORT uint32_t web_pb_row(void) { return pu.row; }
EXPORT uint32_t web_pb_loops(uint32_t i) { return pb.song.part[i].loops; }
EXPORT uint32_t web_pb_npart(void) { return pb.song.npart; }
EXPORT uint32_t web_pb_part_tonic(uint32_t i) { return pb.song.part[i].key.tonic; }
EXPORT uint32_t web_pb_part_mode(uint32_t i) { return pb.song.part[i].key.mode; }
EXPORT uint32_t web_pb_part_prog(uint32_t i) { return pb.song.part[i].prog; }
EXPORT uint32_t web_pb_part_locked(uint32_t i) { return (pb.song.part[i].flags & PV_PF_LOCK) != 0; }
EXPORT uint32_t web_pb_grp(void) { return pb_grp(); }
EXPORT uint32_t web_pb_scr(void) { return pu.scr; }
EXPORT uint32_t web_pb_part_drum(uint32_t i) { return pb.song.part[i].drum; }
EXPORT uint32_t web_pb_part_loops(uint32_t i) { return pb.song.part[i].loops; }   /* (πbot, Port 40) */
EXPORT const char *web_pb_prog_name(uint32_t p) { return pb.song.prog[p % PV_MAX_PROGS].name; }   /* (πbot, Port 40) */
EXPORT uint32_t web_pb_part_flags(uint32_t i) { return pb.song.part[i].flags; }
EXPORT uint32_t web_pb_mod_trans(uint32_t i) { return (uint32_t)pv_mod_spec(&pb.song, (int)i).trans; }
EXPORT uint32_t web_pb_sprog(void) { return pb.seqnew ? 255u : pb.sprog; }   /* (πbot) SEQ */
EXPORT int32_t web_pb_csel(void) { return pb.csel; }
EXPORT uint32_t web_pb_rec(void) { return pb.rec; }
EXPORT uint32_t web_pb_nprog(void) { return pb.song.nprog; }
EXPORT uint32_t web_pb_prog_n(uint32_t p) { return pb.song.prog[p].n; }
EXPORT uint32_t web_pb_pc_deg(uint32_t p, uint32_t i) { return pb.song.prog[p].ch[i].deg; }
EXPORT uint32_t web_pb_pc_mul(uint32_t p, uint32_t i) { return pb.song.prog[p].ch[i].mul; }
EXPORT uint32_t web_pb_pc_ntones(uint32_t p, uint32_t i) { return (uint32_t)pv_chord_ntones(&pb.song.prog[p].ch[i]); }
EXPORT uint32_t web_pb_pc_ext(uint32_t p, uint32_t i) { return pb.song.prog[p % PV_MAX_PROGS].ch[i % PV_MAX_CHORDS].ext; }   /* (πbot 0.75) */
EXPORT int32_t web_pb_solo(void) { return pb.playing ? pb.pl.solo : -2; }
EXPORT uint32_t web_pb_bpm(void) { return pb.song.bpm | (uint32_t)song.g[G_BPM] << 8; }   /* (πbot) GLO */
EXPORT uint32_t web_pb_meter(void) { return (uint32_t)pb_meter(); }   /* (πbot 0.49) la de la sección que corresponde */
EXPORT uint32_t web_pb_prog_meter(uint32_t p) { return (uint32_t)pb_pmeter(p); }   /* (πbot 0.49) */
/* (πbot 0.49) una canción guardada con el formato de antes (versión 7) se lee bien: arma ese registro con la canción de
 * ahora (en 3/4, con un ARP y un bajo en la mezcla), lo guarda como autoguardado y lo lee. 0 bien; si no, qué falló
 * (bits). Pisa el autoguardado: después se guarda otra vez lo de ahora */
EXPORT uint32_t web_pb_store_v7_test(void)
{
    static pb_strec7_t o;
    uint32_t p, c, i, bad = 0, h = 2166136261u;
    const uint8_t *b;
    memset(&o, 0, sizeof o);
    o.magic = PB_ST_MAGIC;
    o.ver = 7;
    o.size = sizeof(pb_song7);
    memcpy(o.song.name, pb.song.name, sizeof o.song.name);
    o.song.bpm = pb.song.bpm;
    o.song.naming = pb.song.naming;
    o.song.nprog = pb.song.nprog;
    o.song.npart = pb.song.npart;
    o.song.meter = PV_M34;
    for (p = 0; p < PV_MAX_PROGS; p++) {
        memcpy(o.song.prog[p].name, pb.song.prog[p].name, 10);
        o.song.prog[p].role = pb.song.prog[p].role;
        o.song.prog[p].base = pb.song.prog[p].base;
        o.song.prog[p].n = pb.song.prog[p].n;
        for (c = 0; c < PV_MAX_CHORDS; c++) {
            const pv_chord *C = &pb.song.prog[p].ch[c];
            pb_chord7 *D = &o.song.prog[p].ch[c];
            D->deg = C->deg; D->alt = C->alt; D->qual = C->qual; D->ext = C->ext; D->inv = C->inv; D->mul = C->mul;
        }
    }
    memcpy(o.song.part, pb.song.part, sizeof o.song.part);
    o.arp.mode = 2; o.arp.rate = 1; o.arp.rep = 0; o.arp.range = 2; o.arp.gate = 50;
    o.arp.x[2][0] = 3;
    memcpy(o.lfo, pb_lfo, sizeof o.lfo);
    o.bass[0] = 1;
    o.mxb = -3;
    for (b = (const uint8_t *)&o.song, i = 0; i < sizeof o.song; i++)
        h = (h ^ b[i]) * 16777619u;
    if (st_save(PB_ST_AUTO, &o, sizeof o))
        return 1u << 31;
    if (!pb_store_get(PB_ST_AUTO))
        return 1u << 30;
    if (pb_strec.ver != 7u || pb_st_lh != h)
        bad |= 1;
    for (p = 0; p < pb.song.nprog; p++) {
        const pv_prog *A = &pb_strec.song.prog[p], *B = &pb.song.prog[p];
        if (A->meter != PV_M34 || A->arp || A->n != B->n || A->base != B->base || memcmp(A->name, B->name, 10))
            bad |= 2;
        for (c = 0; c < A->n; c++)
            if (A->ch[c].deg != B->ch[c].deg || A->ch[c].qual != B->ch[c].qual || A->ch[c].ext != B->ch[c].ext ||
                A->ch[c].inv != B->ch[c].inv || A->ch[c].mul != B->ch[c].mul || A->ch[c].arp)
                bad |= 4;
    }
    if (memcmp(pb_strec.song.part, pb.song.part, sizeof pb.song.part) || pb_strec.song.meter != PV_M34)
        bad |= 8;
    for (i = 0; i < PV_NARP; i++)
        if (pb_strec.arp[i].mode != 2u || pb_strec.arp[i].range != 2u || pb_strec.arp[i].x[2][0] != 3u || pb_strec.arp[i].rhy)
            bad |= 16;
    if (pb_strec.mxb != -3 || pb_strec.bass[0] != 1u)
        bad |= 32;
    pb_store_put(PB_ST_AUTO);
    return bad;
}
EXPORT uint32_t web_pb_llen(void) { return pb.pl.llen; }   /* (πbot 0.49) el largo de la vuelta que suena */
EXPORT uint32_t web_pb_end_stop(void) { return pb.song.end_stop; }
EXPORT uint32_t web_pb_click(void) { return pb.metro | pb.countin << 1 | pb.cin_run << 3 | pb.playing << 4; }   /* (πbot) GLO */
/* (πbot, 0.82) la batería: la lectura del ADC y si hay USB; lo que muestra el encabezado (-1: nada); el estimado */
EXPORT void web_pb_bat_set(int32_t raw, uint32_t on_usb) { web_batt_adc = raw; usb.config = on_usb; usb.suspended = 0; }
EXPORT int32_t web_pb_bat(void) { return pb_bat.on ? pb_bat.pct : -1; }
EXPORT int32_t web_pb_bat_est(int32_t raw) { return pb_bat_pct(raw); }
EXPORT uint32_t web_pb_gpage(void) { return pu.gpage; }
EXPORT uint32_t web_pb_map(void) { return pu.map | (uint32_t)pu.mapc << 8; }   /* (πbot, 0.78) GLO mantenido: el mapa */
EXPORT uint32_t web_pb_spage(void) { return pu.spage; }   /* (πbot) SAVE */
EXPORT const char *web_pb_song_name(void) { return pb.song.name; }
EXPORT uint32_t web_pb_lat(void) { return pb.lat; }   /* (πbot, 0.83) puestos con un toque: 1 abierto, 2 sostén */
EXPORT uint32_t web_pb_mel(void) { return pb.mel; }   /* (πbot) SEL */
EXPORT uint32_t web_pb_melnote(uint32_t k) { return pb.melnote[k % 27u]; }   /* (πbot 0.59) la nota que suena por tecla */
EXPORT int32_t web_pb_oct(void) { return pb.oct; }
EXPORT void web_pb_oct_set(int32_t o) { pb.oct = (int8_t)o; }   /* (πbot, Port 30) las pruebas: octava del teclado */
EXPORT uint32_t web_pb_snd(uint32_t d) { return (uint32_t)pb_snd[d & 1u].fam << 8 | pb_snd[d & 1u].var; }   /* (πbot) EDIT */
EXPORT uint32_t web_pb_trk_sound(uint32_t t) { return trk[t].eng_req | (uint32_t)trk[t].preset << 8 | (uint32_t)trk[t].p[P_VOICE] << 16; }
EXPORT uint32_t web_pb_auto_ok(void) { return (uint32_t)pb_store_get(PB_ST_AUTO); }   /* (πbot) las pruebas */
EXPORT const char *web_pb_rec_name(void) { return pb_strec.song.name; }
EXPORT uint32_t web_pb_flash_ok(void) { return flash_ok; }
EXPORT uint32_t web_pb_scur(void) { return pu.scur; }
/* (πbot 0.73) los lugares: usado | lo que tiene << 1 | partes << 8 | BPM << 16; su nombre; el que suena; la acción */
EXPORT uint32_t web_pb_slot(uint32_t i) { const pb_slotinfo *S = &pb_slots[i % PB_NSLOT]; return S->used | (uint32_t)S->has << 1 | (uint32_t)S->npart << 8 | (uint32_t)S->bpm << 16; }
EXPORT const char *web_pb_slot_name(uint32_t i) { return pb_slots[i % PB_NSLOT].name; }
EXPORT uint32_t web_pb_slot_cur(void) { return pb_slot_cur; }
EXPORT uint32_t web_pb_sact(void) { return pu.sact | (uint32_t)pu.sarm << 8; }
EXPORT void web_pb_slots_scan(void) { pb_slots_scan(); }
EXPORT uint32_t web_pb_rolling(void) { return (uint32_t)pb_rolling(); }
EXPORT uint32_t web_pb_pp_nulls(void)   /* (πbot, hito 5) casillas de FX/ENV/LFO sin rótulo (puntero nulo): en el FM-1, error de bus */
{
    uint32_t f, pg, g, k, n = 0;
    for (f = 0; f < PB_NPF; f++)
        for (pg = 0; pg < PB_PF_N[f]; pg++)
            for (g = 0; g < PB_PF[f][pg].ng; g++)
                for (k = 0; k < 4u; k++)
                    n += !PB_PF[f][pg].s[g][k].l;
    return n;
}
EXPORT uint32_t web_pb_mix(void) { return pb.mix | (uint32_t)perf_cut << 4 | (uint32_t)pb_frz.on << 12 | (uint32_t)song.g[G_RSIZE] << 16; }   /* (πbot) SEL + SEQ */
EXPORT int32_t web_pb_edit(uint32_t f)   /* (πbot) EDIT: kit, filtro de los acordes, KIT de Skiff, macro K1, grupo */
{
    switch (f) {
    case 0: return pb_kit;
    case 1: return trk[0].p[P_ITYPE] == IT_FILTER;
    case 2: return trk[0].p[P_IA];
    case 3: return trk[3].p[P_E0];
    case 4: return trk[0].p[PB_MAC_ID[pb_mac_eng(0)][0]];
    default: return trk[3].p[P_E1];
    }
}
EXPORT int32_t web_pb_mx(uint32_t c) { return c < PB_NMX ? pb_mx_get(c) : pb_mxb; }   /* (πbot, Port 41) la mezcla */
EXPORT int32_t web_pb_fenv(uint32_t t) { return pb_fenv_amt(t); }   /* (πbot) ENV: cuánto abre el filtro */
EXPORT int32_t web_pb_lfo(uint32_t f)   /* (πbot) LFO 1: sus 6 ajustes, su fuente en acordes, fase, página */
{
    if (f < 6u)
        return ((const uint8_t *)&pb_lfo[0])[f];
    return f == 6u ? pb_msrc[0][0] : f == 7u ? (int32_t)(pb_lf.ph[0] >> 24) : pu.ppage;
}
EXPORT int32_t web_mslot(uint32_t t, uint32_t src)   /* (πbot) la matriz: DST * 256 + AMT del lugar con SRC src; -1 */
{
    uint32_t k;
    for (k = 0; k < 4u; k++)
        if (trk[t % NTRK].p[P_M1SRC + 3u * k] == (int16_t)src)
            return trk[t % NTRK].p[P_M1DST + 3u * k] * 256 + (trk[t % NTRK].p[P_M1AMT + 3u * k] & 255);
    return -1;
}
EXPORT int32_t web_pb_mst(uint32_t i) { return i < 4u ? pb_mst[i] : perf_k[0]; }   /* (πbot) FX master */
EXPORT int32_t web_pb_fxt(uint32_t i)   /* (πbot) los tipos de FX; 4: cinta | shimmer << 1 | ensamble << 2 | pre << 8 */
{
    if (i < 4u)
        return pb_fxs[i];
    if (i == 4u)
        return pb_fxx.tape | pb_fxx.shim << 1 | pb_fxx.ens << 2 | pb_fxx.pre << 8;
    if (i == 8u) {                               /* lo que vuelve del shimmer en este bloque: el mayor */
        int32_t m = 0;
        uint32_t k;
        for (k = 0; k < CTL; k++)
            m = pb_sh_fb[k] > m ? pb_sh_fb[k] : -pb_sh_fb[k] > m ? -pb_sh_fb[k] : m;
        return m;
    }
    return song.g[i == 5u ? G_DMODE : i == 6u ? G_RTYPE : G_CMODE];
}
EXPORT uint32_t web_pb_boot(void) { return (uint32_t)pb_boot_live(); }   /* (πbot) la pantalla de arranque */
EXPORT const char *web_pb_now_chord(void)   /* (πbot 0.48) el acorde del encabezado; "" si no suena ninguno */
{
    static char b[24];
    if (!pb_now_chord(b))
        b[0] = 0;
    return b;
}
EXPORT uint32_t web_pb_voices(uint32_t f)   /* (πbot) voces: 0 sonando (todas), 1 dadas por perdidas, 2 reiniciadas,
                                             * 3 el presupuesto, 4..7 las que suenan en la pista f-4 */
{
    uint32_t i, n = 0;
    if (f == 0u) return voices_busy();
    if (f == 1u) return voice_kills;
    if (f == 2u) return voice_steals;
    if (f == 3u) return VOICE_BUDGET;
    for (i = 0; i < NVOICE; i++)
        n += trk[(f - 4u) % NTRK].v[i].active && trk[(f - 4u) % NTRK].v[i].stage != 4u;
    return n;
}
EXPORT uint32_t web_pb_factory(uint32_t i)   /* (πbot) las pruebas: carga la canción de fábrica i (como SAVE) */
{
    if ((int)i >= pv_factory_count())
        return 0;
    pb_stop_now();
    pv_factory_load((int)i, &pb.song);
    pb_slot_cur = PB_SLOT_NONE;                  /* (0.73) de ningún lugar */
    pl_clear();                                  /* (Port 30) como SAVE: sin loop */
    song.g[G_BPM] = pb.song.bpm;
    pb.part = 0;
    return 1;
}
/* (πbot, 0.65) las pruebas: una parte nueva tras la elegida con I vi IV V, un compás cada uno (lo que hacía el
 * generador antes de quitarse); queda elegida. Devuelve la parte, o -1 */
EXPORT int32_t web_pb_test_part(void)
{
    static const uint8_t D[4] = {0, 5, 3, 4}, Q[4] = {PV_Q_MAJ, PV_Q_MIN, PV_Q_MAJ, PV_Q_MAJ};
    int p = pv_prog_add(&pb.song, 1), a;
    uint32_t i;
    if (p < 0)
        return -1;
    pb.song.prog[p].meter = (uint8_t)pb_meter();
    for (i = 0; i < 4u; i++) {
        pv_chord c = {0};
        c.deg = D[i];
        c.qual = Q[i];
        c.mul = 4;
        pb.song.prog[p].ch[i] = c;
    }
    pb.song.prog[p].n = 4;
    a = pv_part_add(&pb.song, p, pb.song.part[pb.part].key, pb.part + 1);
    if (a < 0)
        return -1;
    pl_part_ins((uint32_t)a);
    pb.part = (uint8_t)a;
    return a;
}
EXPORT void web_pb_snd_set(uint32_t dest, uint32_t fam, uint32_t var)   /* (πbot) las pruebas: el sonido */
{
    pb_snd[dest & 1u].fam = (uint8_t)(fam % PB_NFAM);
    pb_snd[dest & 1u].var = (uint8_t)(var % PB_FAMS[fam % PB_NFAM].n);
    pb_snd_apply(dest & 1u);
}
EXPORT uint32_t web_pb_bass(void) { return (uint32_t)pb_bas.fam << 8 | pb_bas.var | (uint32_t)pb_bsep << 16; }   /* (πbot) EDIT P4 */
EXPORT void web_pb_bass_set(uint32_t fam, uint32_t var)
{
    pb_bas.fam = (uint8_t)(fam % PB_NBFAM);
    pb_bas.var = (uint8_t)(var % PB_BFAMS[pb_bas.fam].n);
    pb_bass_apply();
}
EXPORT uint32_t web_pb_dyn(void) { return pb_dyn; }
/* (Port 24) la mascota: 0 x, 1 modo (0 quieta, 1 camina, 2 pelotita, 3 duerme), 2 la pelotita (-1 no hay), 3 ms desde
 * el salto, 4 y, 5 / 6 dónde se dibuja (x, y: con el salto y el baile) */
/* (Port 26) la voz de la melodía (la última que arrancó, sonando): 0 cuántas con la tecla apretada, 1 su tono ahora
 * (1/16 st, con el glide), 2 adónde va, 3 su edad (cambia si se redispara), 4 GLIDE, 5 VOICE, 6 la página de EDIT */
EXPORT int32_t web_pb_mv(uint32_t f)
{
    const track_t *t = &trk[PB_MEL_TRK];
    const voice_t *b = 0;
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active) {
            n += t->v[i].gate != 0;
            if (!b || t->v[i].age > b->age)
                b = &t->v[i];
        }
    if (f == 0u)
        return (int32_t)n;
    if (f >= 4u)
        return f == 4u ? t->p[P_GLIDE] : f == 5u ? t->p[P_VOICE] : pu.epage;
    if (!b)
        return -1;
    return f == 1u ? b->pitch_cur : f == 2u ? b->pitch16 : (int32_t)b->age;
}
EXPORT int32_t web_pb_tp(uint32_t ti, uint32_t id) { return trk[ti % NTRK].p[id % P_COUNT]; }   /* (Port 27) un parámetro */
EXPORT int32_t web_pb_pid(uint32_t k)                     /* (Port 27) los números de los parámetros, para las pruebas */
{
    static const uint16_t ID[] = {P_E0, P_ATK, P_REL, P_LRATE, P_LFADE, P_LD_PIT, P_M1SRC, P_M1DST, P_M1AMT};
    return k < sizeof ID / sizeof ID[0] ? ID[k] : -1;
}
EXPORT const char *web_pb_ldest(uint32_t i) { return pb_ldest_name(&pb_lfo[i & 1u]); }
EXPORT void web_pb_lfo_set(uint32_t i, uint32_t depth, uint32_t dest, uint32_t tgt)
{
    pb_lfo[i & 1u].depth = (uint8_t)depth;
    pb_lfo[i & 1u].dest = (uint8_t)dest;
    pb_lfo[i & 1u].tgt = (uint8_t)(tgt < 4u ? (const uint8_t[]){PB_LT_CHORD, PB_LT_MEL, PB_LT_DRUM, PB_LT_ALL}[tgt] : tgt & PB_LT_ALL);   /* (0.70) 0..3 como antes */
}
/* (Port 29) lo que dice el pie para la perilla k (0..3): "rótulo=valor", como lo arma pb_footer */
EXPORT int32_t web_pb_mac(uint32_t ti, uint32_t k) { return pb_mac_get(ti % NTRK, PB_MAC_ID[pb_mac_eng(ti % NTRK)][k & 3u]); }   /* (Port 36) */
EXPORT const char *web_pb_foot(uint32_t k)
{
    static char b[48];
    pb_slot L[4];
    (void)pb_footer_legend(L);
    strcpy(b, L[k & 3u].l);
    strcat(b, "=");
    strcat(b, L[k & 3u].v);
    return b;
}
/* (πbot, Port 44) los textos que dibujó la pantalla entera ((0.77) en inglés: ya no hay traducción) */
EXPORT const char *web_pb_seen(uint32_t i) { return i < pb_seen_n ? pb_seen[i] : 0; }
EXPORT void web_pb_seen_redraw(void) { pb_seen_n = 0; pet.t = fm1_ms; pu.drawn = 0; pibot_draw(); }
EXPORT const char *web_pb_tag(void) { uint16_t c; const char *t = pb_head_tag(&c); return t ? t : pb_kb_tag(&c); }   /* (Port 29); (0.71) la de la toma o la del teclado */
EXPORT void web_pb_pet_off(uint32_t off) { pb_pet_off = (uint8_t)off; }   /* (Port 29) */
EXPORT uint32_t web_pb_ms(void) { return fm1_ms; }   /* (πbot, 0.70) el reloj: las pruebas ven el borde del parpadeo */
EXPORT void web_pb_redraw(void) { pet.t = fm1_ms; pu.drawn = 0; pibot_draw(); }   /* (Port 25, 28) la pantalla entera, ya (sin un paso más de la mascota) */
EXPORT int32_t web_pb_pet(uint32_t f)
{
    int32_t x, y;
    pet_pos(&x, &y);
    return f == 0u ? pet.x : f == 1u ? pet.mode : f == 2u ? (pet.mode == PET_CIRC || pet.mode == PET_DIG ? (int32_t)pet_e() : -1) : f == 3u ? (int32_t)(fm1_ms - pet.hop)
         : f == 4u ? PB_PET_Y : f == 5u ? x : y;
}
EXPORT int32_t web_lim(uint32_t f) { return f == 1u ? (int32_t)song.master_q12 : lim_env; }   /* (πbot) las pruebas: el limitador de Skiff (18000: quieto), MASTER */
EXPORT uint32_t web_pb_nfam(uint32_t f) { return f < PB_NFAM ? PB_FAMS[f].n : (uint32_t)PB_NFAM; }
EXPORT void web_pb_set_mel(uint32_t on) { pb_set_mel(on); }
EXPORT void web_pb_cut(uint32_t m) { perf_cut = (uint8_t)m; }   /* (πbot) las pruebas: las pistas mudas (bits) */
/* (πbot, Port 30) el LOOP, para las pruebas */
EXPORT int32_t web_pl(uint32_t f)
{
    switch (f) {
    case 0: return pl.used;                       /* notas guardadas */
    case 1: return (int32_t)pls.ons;              /* notas que sonaron */
    case 2: return (int32_t)pls.drops;            /* perdidas por falta de voces */
    case 3: return (int32_t)pls.peak;             /* máximo a la vez */
    case 4: return (int32_t)pls.nv;               /* sonando ahora */
    case 5: return pls.rec | pls.gajo << 1;
    case 6: return lu.view;
    case 7: return pl.follow;
    case 8: return pl.mx;                         /* (Port 41) el loop en la mezcla, pasos de 0,5 dB */
    case 9: return lu.cur;
    case 10: return lu.note;
    case 11: return lu.tgt.ty | lu.tgt.a << 8 | lu.tgt.b << 16;
    case 12: return (int32_t)lu.px;               /* píxeles de arcos del último cuadro */
    case 13: return pl.snd.fam << 8 | pl.snd.var;
    case 14: return (int32_t)pls.logi;
    case 15: return pu_u.n;                       /* pasos de deshacer */
    case 16: return pl.qs | pl.qg << 8;
    case 17: return (int32_t)sizeof pl;           /* la RAM del loop */
    case 18: return (int32_t)sizeof pls;
    case 19: return (int32_t)sizeof lu;
    case 20: return (int32_t)(sizeof pb_undo - PB_NUNDO * sizeof(pv_song));   /* lo que el loop suma al deshacer */
    case 21: return (int32_t)PL_ST_MAX;           /* el bloque en la flash, a lo más */
    case 22: return (int32_t)pl_pack(pl_st_buf, 0);   /* el bloque de lo que hay */
    case 23: return trk[PB_LOOP_TRK].eng_req | trk[PB_LOOP_TRK].preset << 8;
    case 24: return lu.rot;
    case 25: { pl_focus_t F; pl_focus(&F); return F.hit ? (int32_t)(F.hn | (uint32_t)F.hs << 8 | F.dist << 16) : -1; }
    case 26: { pl_focus_t F; pl_focus(&F); return (int32_t)F.tot; }
    case 27: return pls.lpos;
    case 30: { uint32_t pa_, pg_, ll_; pl_ctx(&pa_, &pg_, &ll_); return (int32_t)ll_; }   /* (πbot 0.76) el largo de la vuelta que se edita, en 1/24 */
    case 28: return pls.part | pls.loop << 8 | pls.have << 16;
    case 29: return (int32_t)pl_tot();
    }
    return 0;
}
EXPORT int32_t web_pl_log(uint32_t i) { return pls.log[(pls.logi - 1u - i) & 63u]; }   /* las últimas que sonaron (0 la última) */
EXPORT int32_t web_pl_slot(uint32_t ty, uint32_t a, uint32_t b) { int s = pl_find(ty, a, b); return s < 0 ? -1 : pl.n[s]; }
EXPORT int32_t web_pl_note(uint32_t ty, uint32_t a, uint32_t b, uint32_t i, uint32_t f)   /* t, d, altura, fuerza, km */
{
    int s = pl_find(ty, a, b);
    const pl_note *N;
    if (s < 0 || i >= pl.n[s]) return -1;
    N = &pl_notes((uint32_t)s)[i];
    return f == 0u ? N->t : f == 1u ? N->d : f == 2u ? N->n : f == 3u ? N->v : pl.km[s];
}
EXPORT int32_t web_pl_put(uint32_t ty, uint32_t a, uint32_t b, uint32_t km, uint32_t t, uint32_t d, uint32_t n)   /* una nota */
{
    int s = pl_slot(ty, a, b, 1);
    pl_note N = {(uint16_t)t, (uint16_t)d, (uint8_t)n, 100};
    if (s < 0 || !pl_resize((uint32_t)s, pl.n[s] + 1u)) return -1;
    pl_notes((uint32_t)s)[pl.n[s] - 1u] = N;
    pl_sort(pl_notes((uint32_t)s), pl.n[s]);
    pl.km[s] = (uint8_t)km;
    pl_keys_sync();
    pb_undo_prev = pb.song;
    return pl.n[s];
}
EXPORT uint32_t web_pl_gated(uint32_t t)   /* las voces apretadas de la pista t */
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += trk[t % NTRK].v[i].active && trk[t % NTRK].v[i].gate && trk[t % NTRK].v[i].stage != 4u;
    return n;
}
EXPORT void web_pl_bpm(uint32_t b) { pb.song.bpm = (uint8_t)b; song.g[G_BPM] = (int16_t)b; pb_undo_prev = pb.song; }
EXPORT void web_pl_clear(void) { pl_clear(); pl_keys_sync(); }
EXPORT void web_pl_set(uint32_t f, int32_t v) { if (f == 0u) pl.follow = (uint8_t)v; if (f == 1u) pl.mx = (int8_t)v; if (f == 2u) lu.cur = v; }
EXPORT uint32_t web_pl_save(void) { int nm; return (uint32_t)pb_slot_save(0, &nm); }   /* (0.73) en el lugar 1 */
EXPORT void web_pb_undo_clear(void) { pb_undo_clear(); }   /* (πbot 0.51) para las pruebas que cuentan pasos */
EXPORT uint32_t web_pb_undo_n(void) { return pu_u.n; }   /* (πbot 0.52) */
EXPORT uint32_t web_pb_unsaved(void) { return (uint32_t)pb_unsaved(); }   /* (πbot 0.54) */
EXPORT const char *web_pb_clipped(uint32_t i) { return i < pb_cut_n ? pb_cut[i] : 0; }   /* (πbot 0.54) lo que se corta */
EXPORT uint32_t web_pb_tk(void) { return pb_tk.on | (uint32_t)pb_tk.clk << 8; }   /* (πbot 0.52) REC TIEMPO */
EXPORT uint32_t web_pb_prog_base(uint32_t p) { return pb.song.prog[p % PV_MAX_PROGS].base; }
EXPORT uint32_t web_pb_prog_flags(uint32_t p) { return pb.song.prog[p % PV_MAX_PROGS].flags; }
EXPORT uint32_t web_pl_load(void) { uint32_t r = (uint32_t)pb_slot_load(0); pb_undo_clear(); return r; }
EXPORT const char *web_pl_prog_name(uint32_t p) { return pb.song.prog[p % PV_MAX_PROGS].name; }
EXPORT uint32_t web_pl_part_role(uint32_t i) { return pb.song.prog[pb.song.part[i].prog].role; }
EXPORT uint32_t web_pb_arpn(void) { return pa.lastnote; }   /* (πbot) ARP: la última nota que encendió */
EXPORT uint32_t web_pb_arp(uint32_t f) { const uint8_t *a = &PB_AE.mode; return f < 5u ? a[f] : pu.apage; }   /* (πbot) la manera que se edita */
EXPORT uint32_t web_pb_way(uint32_t w, uint32_t f) { const uint8_t *a = &pb_arps[w % (PV_NARP + 1u)].mode; return a[f % 5u]; }   /* (πbot 0.50) */
/* (πbot 0.60) las líneas de bajo: la toma (on, línea, la elegida en ARP P3, corcheas, clics), cada línea, la nota que
 * toca con la fundamental del acorde, la semicorchea del compás y el bajo sostenido; guardar y leer */
EXPORT uint32_t web_pb_bt(void) { return pb_bt.on | (uint32_t)pb_bt.fig << 4 | (uint32_t)pu.brow << 8 | (uint32_t)pb_bt.len << 12 | (uint32_t)pb_bt.clk << 18; }   /* (0.72) len: 6 bits */
/* (0.72) la línea f: k < 32 su semicorchea k; 32 su largo; 33 sus compases; 64 + k la fuerza de la k */
EXPORT uint32_t web_pb_fig(uint32_t f, uint32_t k)
{
    const pb_bfig *F = &pb_figs[f % PB_NFIG];
    return k < PB_FIG_MAX ? F->st[k] : k == 32u ? F->len : k == 33u ? (F->bars == 2u ? 2u : 1u) : k >= 64u && k < 96u ? F->vel[k - 64u] : 0u;
}
EXPORT void web_pb_fig_put(uint32_t f, uint32_t c)   /* (0.73) las pruebas: la línea f, una negra con el código c */
{
    pb_bfig *F = &pb_figs[f % PB_NFIG];
    memset(F, 0, sizeof *F);
    F->bars = 1;
    F->len = 16;
    F->st[0] = (uint8_t)c;
    F->st[1] = F->st[2] = F->st[3] = c > PB_BF_HOLD ? PB_BF_HOLD : PB_BF_REST;
    memset(F->vel, PB_BF_VEL, sizeof F->vel);
}
EXPORT uint32_t web_pb_hear(void) { return pb_hearing | (uint32_t)pb_hear_want << 4 | (uint32_t)pu.lhear << 8 | (uint32_t)pb_hwhite << 12; }   /* (0.72) */
EXPORT uint32_t web_pb_fnote(void) { return pa.fnote | (uint32_t)pa.cur[0] << 8 | (uint32_t)(pb.pl.lpos % (uint32_t)pv_meter_bar(pb_meter())) << 16 | (uint32_t)pa.bass << 24; }
EXPORT uint32_t web_pb_key(void) { pv_key K = pb_key(); return K.tonic | (uint32_t)K.mode << 8; }
EXPORT uint32_t web_pb_fig_store(uint32_t v8)   /* v8: escribe un registro de la versión 8 (sin figuras) */
{
    if (pb_store_put(PB_ST_AUTO))
        return 0xFFFFFFFFu;
    if (v8) {                                    /* (0.63) v8 == 9: uno de la 9 (sin la pista del bajo) */
        pb_strec.ver = (uint16_t)(v8 == 9u ? 9u : 8u);
        if (st_save(PB_ST_AUTO, &pb_strec, v8 == 9u ? PB_ST9_SIZE : PB_ST8_SIZE))
            return 0xFFFFFFFEu;
    }
    memset(&pb_strec, 0x55, sizeof pb_strec);
    if (!pb_store_get(PB_ST_AUTO))
        return 0xFFFFFFFDu;
    pb_auto.sig = 0;                             /* (el autoguardado lo vuelve a escribir) */
    if (pb_strec.ver < 13u)                      /* (0.72) en corcheas: el largo, en semicorcheas */
        return 2u * pb_strec.fig[0].len | (uint32_t)pb_strec.fig[0].st[0] << 8 | 2u * (uint32_t)pb_strec.fig[1].len << 16;
    {
        pb_bfig a, b;
        pb_figpk_io(0);
        pb_figpk_get(0, &a);
        pb_figpk_get(1, &b);
        return a.len | (uint32_t)a.st[0] << 8 | (uint32_t)b.len << 16;
    }
}
/* (πbot 0.66) las pruebas: guarda la canción como registro de la versión 10 con la sección 0 en la manera B (cambiada:
 * arriba) y sus acordes siguiéndola, la 1 en A (de fábrica), y la lee. Devuelve las maneras de los acordes de la
 * sección 0, 4 bits cada uno (hasta 8) */
/* (πbot, 0.72) una canción de la 12: la línea 1 en corcheas (C2, sigue, silencio, C2); devuelve su largo y sus
 * semicorcheas 1, 4 y 6 ya pasadas (sigue, silencio, sigue), un byte cada una. Las líneas quedan como estaban */
EXPORT uint32_t web_pb_v12_fig(void)
{
    static pb_bfig b[PB_NFIG];
    uint32_t r;
    memcpy(b, pb_figs, sizeof b);
    if (pb_store_put(PB_ST_AUTO))
        return 0xFFFFFFFFu;
    pb_strec.ver = 12;
    memset(pb_strec.fig, 0, sizeof pb_strec.fig);
    pb_strec.fig[0].len = 4;
    pb_strec.fig[0].st[0] = pb_strec.fig[0].st[3] = (uint8_t)pb_bf_code(0, 0);
    pb_strec.fig[0].st[1] = PB_BF_HOLD;
    if (st_save(PB_ST_AUTO, &pb_strec, PB_ST12_SIZE))
        return 0xFFFFFFFEu;
    if (!pb_store_get(PB_ST_AUTO))
        return 0xFFFFFFFDu;
    pb_store_use();
    r = pb_figs[0].len | (uint32_t)pb_figs[0].st[1] << 8 | (uint32_t)pb_figs[0].st[4] << 16 | (uint32_t)pb_figs[0].st[7] << 24;
    memcpy(pb_figs, b, sizeof b);
    pb_auto.sig = 0;
    return r;
}
EXPORT uint32_t web_pb_figpk_rt(uint32_t f, uint32_t k)   /* (πbot, 0.72) la fuerza de la línea f, paso k, empaquetada y vuelta */
{
    pb_bfig F;
    pb_figpk_io(1);
    pb_figpk_io(0);
    pb_figpk_get(f % PB_NFIG, &F);
    return F.vel[k % PB_FIG_MAX] ? F.vel[k % PB_FIG_MAX] : PB_BF_VEL;
}
EXPORT uint32_t web_pb_v11_lfo(void)   /* (πbot, 0.70) una canción de la 11: el destino de la LFO era 0..3 */
{
    pb_lfoset b[2];
    uint32_t r;
    memcpy(b, pb_lfo, sizeof b);
    if (pb_store_put(PB_ST_AUTO))
        return 0xFFFFFFFFu;
    pb_strec.ver = 11;
    pb_strec.lfo[0].tgt = 3;
    pb_strec.lfo[1].tgt = 1;
    if (st_save(PB_ST_AUTO, &pb_strec, PB_ST12_SIZE))   /* (0.72) las de antes, sin la cola de las líneas */
        return 0xFFFFFFFEu;
    if (!pb_store_get(PB_ST_AUTO))
        return 0xFFFFFFFDu;
    pb_store_use();
    r = pb_lfo[0].tgt | (uint32_t)pb_lfo[1].tgt << 8;
    memcpy(pb_lfo, b, sizeof b);
    pb_auto.sig = 0;
    return r;
}
EXPORT uint32_t web_pb_v10_way(void)
{
    pb_arpset b = pb_arps[1];
    uint32_t i, r = 0;
    pb_arps[1].mode = 2;
    if (pb_store_put(PB_ST_AUTO))
        return 0xFFFFFFFFu;
    pb_strec.ver = 10;
    memset(pb_strec.fig, 0, sizeof pb_strec.fig);   /* (0.72) ahí iban las líneas en corcheas */
    pb_strec.song.prog[0].arp = (uint8_t)((pb_strec.song.prog[0].arp & 0xF0u) | 1u);
    pb_strec.song.prog[1].arp &= 0xF0u;
    for (i = 0; i < pb_strec.song.prog[0].n; i++)
        pb_strec.song.prog[0].ch[i].arp &= 0xF0u;
    for (i = 0; i < pb_strec.song.prog[1].n; i++)
        pb_strec.song.prog[1].ch[i].arp &= 0xF0u;
    if (st_save(PB_ST_AUTO, &pb_strec, PB_ST12_SIZE))
        return 0xFFFFFFFEu;
    if (!pb_store_get(PB_ST_AUTO))
        return 0xFFFFFFFDu;
    pb_store_use();
    pb_arps[1] = b;
    pb_auto.sig = 0;
    for (i = 0; i < pb.song.prog[0].n && i < 8u; i++)
        r |= PB_CW(&pb.song.prog[0].ch[i]) << (4u * i);
    return r;
}
EXPORT int32_t web_pb_tb(uint32_t id) { return pb_strec.tb[id % P_COUNT]; }   /* (πbot 0.63) lo leído de la pista del bajo */
EXPORT uint32_t web_pb_envi(void) { return pu.envi; }   /* (πbot 0.63) el instrumento de ENV */
EXPORT uint32_t web_pb_arow(void) { return pb_arow(); }   /* (πbot 0.50) la manera que se edita */
EXPORT uint32_t web_pb_rhy(void) { return PB_AE.rhy; }   /* (πbot 0.51) el ritmo de la manera que se edita */
EXPORT uint32_t web_pb_aw(void) { return pb_aw; }         /* (πbot 0.50) la que suena */
EXPORT uint32_t web_pb_al(void) { return pb_al; }         /* (πbot 0.60) la línea de bajo que suena */
EXPORT uint32_t web_pb_pl_idx(void) { return pb.playing ? pb.pl.idx : 255u; }   /* (πbot 0.50) el acorde que suena */
EXPORT uint32_t web_pb_pc_arp(uint32_t p, uint32_t i) { return PB_CW(&pb.song.prog[p % PV_MAX_PROGS].ch[i % PV_MAX_CHORDS]); }
EXPORT void web_pb_pc_arp_set(uint32_t p, uint32_t i, uint32_t w)   /* (πbot 0.66) las pruebas: la manera de un acorde */
{
    pv_chord *c = &pb.song.prog[p % PV_MAX_PROGS].ch[i % PV_MAX_CHORDS];
    c->arp = (uint8_t)((c->arp & 0xF0u) | (w % (PV_NARP + 1u)));
}
EXPORT uint32_t web_pb_prog_arp(uint32_t p) { return PB_PW(&pb.song.prog[p % PV_MAX_PROGS]); }
/* (πbot 0.60) la línea de bajo de un acorde (0 la de su sección, 1 ninguna, 2..9) y de una sección (0 ninguna, 1..8) */
EXPORT uint32_t web_pb_pc_line(uint32_t p, uint32_t i) { return PB_CL(&pb.song.prog[p % PV_MAX_PROGS].ch[i % PV_MAX_CHORDS]); }
EXPORT uint32_t web_pb_prog_line(uint32_t p) { return PB_PL(&pb.song.prog[p % PV_MAX_PROGS]); }
EXPORT void web_pb_prog_line_set(uint32_t p, uint32_t l) { pv_prog *P = &pb.song.prog[p % PV_MAX_PROGS]; P->arp = (uint8_t)(PB_PW(P) | (l % 9u) << 4); }
EXPORT int32_t web_tp(uint32_t t, uint32_t id) { return trk[t % NTRK].p[id % P_COUNT]; }   /* (πbot) FX ENV LFO */
EXPORT int32_t web_g(uint32_t id) { return song.g[id % G_COUNT]; }
EXPORT uint32_t web_pid(uint32_t k) { static const uint8_t I[8] = {P_ATK, P_LRATE, P_DLY, G_DCOLOR, P_EG2_ATK, P_EG2_REL, P_REL, P_M1SRC}; return I[k & 7u]; }
EXPORT const char *web_pb_toast(void) { return (int32_t)(pu.toast_until - fm1_ms) > 0 ? pu.toast : ""; }
EXPORT void web_pb_test_drums(uint32_t style)   /* (la demo no trae batería: un estilo en todas las partes) */
{
    uint32_t i;
    for (i = 0; i < pb.song.npart; i++)
        pb.song.part[i].drum = (uint8_t)style;
}
#endif
EXPORT uint16_t *web_screen(void) { return web_fb; }
EXPORT uint32_t web_screen_draws(void) { return web_draws; }
EXPORT uint32_t web_now_ms(void) { return fm1_ms; }
EXPORT uint32_t web_playing(void) { return song.playing; }
EXPORT uint32_t web_sample_rate(void) { return FS; }
/* (πbot, 0.80) las pruebas: las voces de la pista t con la tecla todavía apretada (gate), sin las que se apagan solas;
 * en los bits 8..15, la nota de la primera. Para buscar notas pegadas sin confundirlas con una cola larga */
EXPORT uint32_t web_pb_gated(uint32_t t)
{
    uint32_t i, n = 0, first = 0;
    for (i = 0; i < NVOICE; i++)
        if (trk[t % NTRK].v[i].active && trk[t % NTRK].v[i].gate) {
            if (!n++)
                first = trk[t % NTRK].v[i].note;
        }
    return n | first << 8;
}
