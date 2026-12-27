/* Render authentic SLOOP 3.4.5 screens for the BEAT LAB manual by calling SLOOP 3's
 * own UI renderer (app/ui.c, app/gfx.c, app/vis.c, app/fonts.c, engine/common.c).
 *
 * Compiled and invoked by tools/fetch_assets.py against the pinned sloop3-fm1 checkout:
 *   cc -O2 -std=c11 -I<sloop3> tools/render_screens.c <sloop3>/app/ui.c \
 *      <sloop3>/app/gfx.c <sloop3>/app/vis.c <sloop3>/app/fonts.c \
 *      <sloop3>/engine/common.c -lm -o <out_bin>
 */
#include "app/ui.h"
#include "app/gfx.h"
#include "app/vis.h"
#include "engine/engine.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static uint16_t fb[GFX_W * GFX_H];
static const char *out_dir = ".";

static void write_ppm(const char *name)
{
    char fn[512];
    snprintf(fn, sizeof fn, "%s/%s.ppm", out_dir, name);
    FILE *f = fopen(fn, "wb");
    if (!f) { fprintf(stderr, "cannot open %s\n", fn); return; }
    fprintf(f, "P6 %d %d 255\n", GFX_W, GFX_H);
    for (int i = 0; i < GFX_W * GFX_H; i++) {
        uint16_t c = fb[i];
        unsigned char rgb[3] = {
            (unsigned char)((c >> 11) * 255 / 31),
            (unsigned char)(((c >> 5) & 63) * 255 / 63),
            (unsigned char)((c & 31) * 255 / 31),
        };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

static void shoot(const ui_view *v, const char *name)
{
    gfx_target(fb, 0, 0, GFX_W, GFX_H);
    ui_draw(v);
    write_ppm(name);
}

static void knob(ui_view *v, int i, const char *l, const char *val, int bar, int hot)
{
    v->knob[i].label = l;
    snprintf(v->knob[i].value, sizeof v->knob[i].value, "%s", val);
    v->knob[i].bar = (int8_t)bar;
    v->knob[i].hot = (uint8_t)hot;
    v->knob[i].dial = 1;
}

static void tile(ui_view *v, int i, const char *text, int style, int flags, uint16_t col)
{
    snprintf(v->tile[i].text, sizeof v->tile[i].text, "%s", text);
    v->tile[i].style = (uint8_t)style;
    v->tile[i].flags = (uint8_t)flags;
    v->tile[i].col = col;
}

/* SLOOP 3.4.5 track colours in display order (POS): Blue, Green, Yellow, Pink, Orange (Drums) */
static const uint16_t C[5] = {
    RGB(40, 124, 255),
    RGB(30, 204, 112),
    RGB(255, 198, 24),
    RGB(240, 110, 200),
    RGB(255, 98, 26),
};

static const char *const PADS[16] = {
    "KICK", "KICK2", "SNARE", "CLAP", "HAT", "OPEN", "PEDAL", "RIM",
    "SNR 2", "TOM L", "TOM H", "CRASH", "RIDE", "SHAKE", "CONGA", "BELL",
};

static void base_tracks(ui_view *v)
{
    static const char *const SND[5] = { "ACID 303", "RHODES", "FM PLUCK", "BREAK 16", "TECHNO" };
    static const char *const KND[5] = { "ANALOG", "DIGITAL", "DIGITAL", "SLICE", "DRUMS" };
    static const char *const PAT[5] = {
        "x.xx..x.x.xx..xx",
        "x...x...x...x...",
        "x.xx..x.x.xx..x.",
        "x.x.x.x.x.x.x.x.",
        "x...x...x...x...",
    };
    memset(v, 0, sizeof *v);
    v->ntrk = 5; v->trk = 0; v->bpm = 130; v->playing = 1; v->bar = 1; v->beat = 1; v->blink = 1;
    v->batt = 82; v->pat_badge = 0; v->pat_next = 255; v->hot_k = 255;
    v->pad_names = PADS; v->pad_hit = -1;
    for (int t = 0; t < 5; t++) {
        v->sound[t] = SND[t];
        v->kind[t] = KND[t];
        v->col[t] = C[t];
        v->level[t] = (uint8_t)(82 - t * 4);
        for (int i = 0; i < 16; i++)
            v->cells[t][i] = (uint8_t)((PAT[t][i] == 'x' ? UC_NOTE : 0) | (i == 4 ? UC_PLAY : 0));
    }
    knob(v, 0, "SWING", "0", 0, 0);
    knob(v, 1, "LEVEL", "82", 82, 0);
    knob(v, 2, "STEPS", "16", 12, 0);
    knob(v, 3, "PAN", "0", 50, 0);
}

static int8_t vring[2 * VIS_RING];
static uint8_t vmem[VIS_MEM];

static double vsig(double t, int ch)
{
    double b = t * 2.0, ph = b - floor(b);
    double k = ph < 0.3 ? sin(2 * M_PI * (50 + 90 * exp(-ph * 30)) * ph) * exp(-ph * 9) : 0;
    double bass = 0.25 * (2 * fmod(t * 55.0, 1.0) - 1) * (0.6 + 0.4 * exp(-ph * 4));
    double ch3 = 0.12 * (sin(2 * M_PI * 220 * t) + sin(2 * M_PI * 277.2 * t + ch) + sin(2 * M_PI * 329.6 * t + 2 * ch));
    double hh = fmod(b * 2, 1.0) < 0.08 ? 0.15 * sin(t * 91234.5 + ch * 7) * sin(t * 71234.1) : 0;
    return 0.5 * k + bass + ch3 * (ch ? 0.8 : 1.1) + hh;
}

static void render_vis(int style, const char *name)
{
    vis_in in;
    memset(&in, 0, sizeof in);
    in.ring = vring;
    for (int t = 0; t < 5; t++) in.col[t] = C[t];
    in.bpm10 = 1300; in.playing = 1;
    memset(vmem, 0xAB, sizeof vmem);
    for (int f = 0; f < 60; f++) {
        double t0 = f * 0.04 + style * 0.013;
        for (int i = 0; i < VIS_RING; i++) {
            double t = t0 + i / 22050.0;
            for (int c = 0; c < 2; c++) {
                double val = vsig(t, c) * 127;
                vring[c * VIS_RING + i] = (int8_t)(val > 127 ? 127 : val < -127 ? -127 : val);
            }
        }
        in.w = 0; in.style = (uint8_t)style; in.name = f > 55 ? 10 : 0;
        double beats = t0 * 2.0;
        in.beats256 = (uint32_t)(beats * 256);
        in.bar = (uint16_t)(beats / 4);
        in.beat = (uint8_t)((int)beats & 3);
        for (int t = 0; t < 5; t++) {
            in.lvl[t] = (float)(0.20 + 0.55 * fabs(sin(t0 * (1 + t) + t)));
            if ((f + t * 3) % (4 + t) == 0) {
                in.hit[t]++; in.vel[t] = (uint8_t)(75 + 10 * t); in.note[t] = (uint8_t)(48 + 5 * t);
            }
        }
        if (f % 12 == 0) in.kick++;
        vis_frame(vmem, &in);
    }
    ui_view v;
    memset(&v, 0, sizeof v);
    v.page = UI_VIS;
    shoot(&v, name);
}

int main(int argc, char **argv)
{
    if (argc > 1) out_dir = argv[1];
    gb_tables_init();
    ui_view v;

    /* 1. Startup splash logo (5 coloured sails, no old version string) */
    vis_splash(2500, 0, C);
    gfx_target(fb, 0, 0, GFX_W, GFX_H);
    vis_splash_draw();
    write_ppm("logo-3");

    /* 2. TRACKS (5 tracks: Blue, Green, Yellow, Pink, Orange Drums) */
    base_tracks(&v);
    v.page = UI_TRACKS;
    shoot(&v, "tracks-3");

    /* 3. TRACKS while recording Track 1 */
    base_tracks(&v);
    v.page = UI_TRACKS;
    v.recording = 1; v.rec[0] = 1;
    shoot(&v, "tracks-rec-3");

    /* 4. REC READY (Track 5 drums armed with count-in) */
    base_tracks(&v);
    v.page = UI_REC; v.trk = 4; v.playing = 0; v.armed = 1; v.bpm = 100;
    v.rec_kind = 2; /* PRESS PLAY / 4 CLICKS, THEN REC */
    knob(&v, 0, "MODE", "TEMPO", 100, 0);
    knob(&v, 1, "LENGTH", "1 BAR", 12, 0);
    knob(&v, 2, "START", "COUNT", 100, 0);
    knob(&v, 3, "QUANT", "ON", 100, 0);
    shoot(&v, "rec-ready-3");

    /* 5. MIX layer (HOLD GLO): 5 tracks in exact order, track 5 drums muted as in tutorial */
    base_tracks(&v);
    v.page = UI_LAYER; v.trk = 4; v.cols = 5;
    snprintf(v.title, sizeof v.title, "MIX");
    snprintf(v.sub, sizeof v.sub, "1-5 MUTE · 6-10 SOLO · ALGO: TRACK");
    for (int i = 0; i < 16; i++) tile(&v, i, "", T_NONE, 0, 0);
    for (int t = 0; t < 5; t++) {
        char a[4] = { (char)('1' + t), 0, 0, 0 };
        char s2[4] = { 'S', (char)('1' + t), 0, 0 };
        tile(&v, t, a, t == 4 ? T_EMPTY : T_ON, TF_LEVEL, C[t]);
        v.tile[t].lvl = (uint8_t)(82 - t * 4);
        tile(&v, 5 + t, s2, T_EMPTY, TF_BAR, C[t]);
    }
    tile(&v, 10, "FILL", T_EMPTY, 0, 0);
    tile(&v, 11, "BAR", T_EMPTY, 0, 0);
    tile(&v, 13, "TAP 16", T_EMPTY, 0, 0);
    tile(&v, 14, "130", T_DIM, 0, 0);
    v.tile[4].flags |= TF_PLAY;
    v.tile[9].flags |= TF_PLAY;
    knob(&v, 0, "LVL 5", "78", 78, 0);
    knob(&v, 1, "PAN 5", "0", 50, 0);
    knob(&v, 2, "DLY 5", "10", 10, 0);
    knob(&v, 3, "REV 5", "20", 20, 0);
    shoot(&v, "mix-3");

    /* 6. SOUNDS browser (BASS 1/2, ACID 303 selected, FAV dots) */
    base_tracks(&v);
    v.page = UI_LAYER; v.trk = 0; v.title_col = C[0];
    snprintf(v.title, sizeof v.title, "BASS");
    snprintf(v.sub, sizeof v.sub, "1/2 · ACID 303");
    static const char *const BASSES[16] = {
        "808 BOOM", "808 DIRTY", "SUB BASS", "808 SLIDE",
        "ACID 303", "PLUGG BASS", "REESE", "WOBBLE",
        "FUNK BASS", "MONO BASS", "SAW BASS", "FM BASS",
        "BASS GTR", "CZ BASS", "GB BASS", "NES BASS",
    };
    for (int i = 0; i < 16; i++) {
        int fav = (i == 4 || i == 6 || i == 7);
        tile(&v, i, BASSES[i], i == 4 ? T_WHITE : T_DIM, TF_WRAP | (fav ? TF_DOT : 0), C[0]);
    }
    knob(&v, 0, "CAT", "BASS", -1, 0);
    knob(&v, 1, "PAGE", "1/2", -1, 0);
    v.knob[2].label = 0;
    knob(&v, 3, "FAV", "REMOVE", -1, 0);
    for (int i = 0; i < 4; i++) v.knob[i].dial = 0;
    shoot(&v, "sounds-3");

    /* 7. DRUMS grid (Techno pattern, KICK selected, exact 3.4.5 SOUND/STEP/HIT/LEVEL dials) */
    base_tracks(&v);
    v.page = UI_DRUMS; v.trk = 4; v.drum_sel = 0; v.drum_at = 4; v.drum_cur = 0;
    static const char *const TECHNO[16] = {
        "x...x...x...x...", "", "", "....x.......x...",
        "", "..x...x...x...x.", "", "...x......x..x..",
        "", "", "", "", "", "", "", "",
    };
    for (int r = 0; r < 16; r++) {
        v.drum_row[r] = 0;
        for (int i = 0; TECHNO[r][i]; i++) if (TECHNO[r][i] == 'x') v.drum_row[r] |= (uint16_t)(1u << i);
    }
    v.drum_lvl = 0;
    for (int i = 0; i < 16; i++) if ((v.drum_row[0] >> i) & 1u) v.drum_lvl |= 2u << (2 * i);
    knob(&v, 0, "SOUND", "KICK", 0, 0);
    knob(&v, 1, "STEP", "1", 0, 0);
    knob(&v, 2, "HIT", "ON", 100, 0);
    knob(&v, 3, "LEVEL", "NORM", 66, 0);
    shoot(&v, "drums-3");

    /* 8. DRUMS grid for Amen Break (SNARE selected, step 8 SOFT) */
    base_tracks(&v);
    v.page = UI_DRUMS; v.trk = 4; v.bpm = 170; v.drum_sel = 2; v.drum_at = 4; v.drum_cur = 7;
    static const char *const AMEN[16] = {
        "x.x.......xx....", "", "....x..x.x..x..x", "",
        "", "", "", "", "", "", "", "x...............",
        "x.x.x.x.x.x.x.x.", "", "", "",
    };
    for (int r = 0; r < 16; r++) {
        v.drum_row[r] = 0;
        for (int i = 0; AMEN[r][i]; i++) if (AMEN[r][i] == 'x') v.drum_row[r] |= (uint16_t)(1u << i);
    }
    /* Snare hits: 5 (4) NORM, 8 (7) SOFT, 10 (9) SOFT, 13 (12) NORM, 16 (15) SOFT */
    v.drum_lvl = (2u << (2 * 4)) | (1u << (2 * 7)) | (1u << (2 * 9)) | (2u << (2 * 12)) | (1u << (2 * 15));
    knob(&v, 0, "SOUND", "SNARE", 13, 0);
    knob(&v, 1, "STEP", "8", 46, 0);
    knob(&v, 2, "HIT", "ON", 100, 0);
    knob(&v, 3, "LEVEL", "SOFT", 33, 1);
    shoot(&v, "drums-amen-3");

    /* 9. STEP HELD (SEQ held + step 9 held on drums: RATCH X3, FILL, LOCK) */
    base_tracks(&v);
    v.page = UI_LAYER; v.trk = 4; v.title_col = C[4];
    snprintf(v.title, sizeof v.title, "STEP 9");
    snprintf(v.sub, sizeof v.sub, "LOCK REV 75 · FILL");
    for (int i = 0; i < 16; i++) {
        char b[4]; snprintf(b, sizeof b, "%d", i + 1);
        int on = (i == 4 || i == 8 || i == 12);
        int st = i == 8 ? T_WHITE : on ? T_ON : T_EMPTY;
        int fl = (i == 4 ? TF_PLAY : 0) | (i == 8 ? (TF_FILL | TF_BAR | TF_DOT) : 0);
        tile(&v, i, b, st, fl, C[4]);
    }
    knob(&v, 0, "SOUND", "SNARE", 13, 0);
    knob(&v, 1, "LEVEL", "HARD", 100, 0);
    knob(&v, 2, "RATCH", "X3", 66, 1);
    knob(&v, 3, "NUDGE", "0", 50, 0);
    shoot(&v, "step-hold-3");

    /* 10. PUNCH layer (HOLD FX): 27 effects, STOP highlighted */
    base_tracks(&v);
    v.page = UI_PUNCH; v.title_col = RGB(255, 150, 40);
    snprintf(v.title, sizeof v.title, "PUNCH");
    snprintf(v.head_r, sizeof v.head_r, "FADE 0");
    snprintf(v.sub, sizeof v.sub, "HOLD + KEY");
    static const char *const PKW[16] = { "1/4", "1/8", "1/16", "1/32", "STUT", "REV", "STOP", "HALF",
                                         "LP", "HP", "PHONE", "CRUSH", "ALIAS", "GATE", "ECHO", "WOBBL" };
    static const char *const PKB[11] = { "-LOW", "-MID", "-HIGH", "RWND", "OCT+", "FLANG", "PAN", "FREEZ", "8T", "MONO", "FADE" };
    for (int i = 0; i < 16; i++) tile(&v, i, PKW[i], i == 6 ? T_WHITE : T_DIM, 0, 0);
    for (int j = 0; j < 11; j++) { snprintf(v.btile[j].text, sizeof v.btile[j].text, "%s", PKB[j]); v.btile[j].style = T_DIM; }
    knob(&v, 0, "FILTER", "OFF", 50, 0);
    knob(&v, 1, "DUST", "0", 0, 0);
    knob(&v, 2, "DUCK", "0", 0, 0);
    knob(&v, 3, "TRK FLT", "OFF", 50, 0);
    shoot(&v, "punch-3");

    /* 11. FX page (FX 1/7: DST CHO DLY REV) */
    base_tracks(&v);
    v.page = UI_FX; v.trk = 2;
    snprintf(v.page_name, sizeof v.page_name, "FX 1/7");
    knob(&v, 0, "DST", "10", 10, 0);
    knob(&v, 1, "CHO", "25", 25, 0);
    knob(&v, 2, "DLY", "45", 45, 0);
    knob(&v, 3, "REV", "40", 40, 0);
    shoot(&v, "fx-3");

    /* 12. KEY layer (HOLD SEL): KEY C MIN, white keys 5 & 12 lit green */
    base_tracks(&v);
    v.page = UI_LAYER; v.trk = 1; v.title_col = RGB(80, 230, 120);
    snprintf(v.title, sizeof v.title, "KEY");
    snprintf(v.sub, sizeof v.sub, "KEY C MIN");
    static const char *const CMIN[16] = {
        "Fm", "Gm", "G#", "A#", "Cm", "Ddim", "D#", "Fm",
        "Gm", "G#", "A#", "Cm", "Ddim", "D#", "Fm", "Gm",
    };
    for (int i = 0; i < 16; i++) tile(&v, i, CMIN[i], (i == 4 || i == 11) ? T_ON : T_DIM, 0, RGB(80, 230, 120));
    knob(&v, 0, "CHORD", "TRIAD", 20, 0);
    knob(&v, 1, "SCALE", "MIN", 13, 0);
    knob(&v, 2, "KEYS", "WHITE", 100, 0);
    knob(&v, 3, "TRANSP", "0", 50, 0);
    shoot(&v, "sel-3");

    /* 13. STEPS layer (HOLD SEQ on Track 2 Green: chord pulse DIV 1/4) */
    base_tracks(&v);
    v.page = UI_LAYER; v.trk = 1; v.title_col = C[1];
    snprintf(v.title, sizeof v.title, "STEPS");
    snprintf(v.sub, sizeof v.sub, "TRACK 2 · 1/1");
    static const char *const CHN[16] = {
        "C4", "C4", "C4", "C4", "G#3", "G#3", "G#3", "G#3",
        "F3", "F3", "F3", "F3", "G3", "G3", "G3", "G3",
    };
    for (int i = 0; i < 16; i++) tile(&v, i, CHN[i], T_ON, i == 4 ? TF_PLAY : 0, C[1]);
    knob(&v, 0, "NOTE", "C4", 47, 0);
    knob(&v, 1, "DIV", "1/4", 66, 0);
    knob(&v, 2, "SWING", "0", 0, 0);
    knob(&v, 3, "STEPS", "16", 12, 0);
    shoot(&v, "seq-3");

    /* 14. LFO 2 page (SYNC 1/8 on Track 1 Blue WOBBLE) */
    base_tracks(&v);
    v.page = UI_GENERIC; v.trk = 0; v.sound[0] = "WOBBLE"; v.bpm = 140;
    snprintf(v.page_name, sizeof v.page_name, "LFO 2 2/3");
    knob(&v, 0, "SYNC", "1/8", 60, 1);
    knob(&v, 1, "TRIG", "NOTE", 0, 0);
    knob(&v, 2, "POL", "BI", 0, 0);
    v.knob[3].label = 0;
    shoot(&v, "lfo2-3");

    /* 15. NOTES piano roll (Track 3 Yellow starter hook) */
    base_tracks(&v);
    v.page = UI_NOTES; v.trk = 2; v.sound[2] = "GLASS BELL";
    snprintf(v.page_name, sizeof v.page_name, "NOTES 1-16");
    /* Starter hook on C minor white keys: steps 1,3,4,7,9,11,12,15 */
    static const uint8_t NX[] = { 0, 8, 12, 24, 32, 40, 44, 56 };
    static const uint8_t NL[] = { 4, 4, 8, 4, 4, 4, 8, 4 };
    static const uint8_t NP[] = { 72, 70, 72, 67, 68, 67, 63, 65 };
    static const uint8_t NF[] = { NR_SEL, 0, NR_ACC, 0, 0, NR_SLIDE, 0, NR_SOFT };
    v.nr_n = (uint8_t)(sizeof NX);
    for (int i = 0; i < v.nr_n; i++) {
        v.nr[i].x = NX[i]; v.nr[i].len = NL[i]; v.nr[i].pitch = NP[i]; v.nr[i].flags = NF[i];
    }
    v.nr_lo = 60; v.nr_hi = 75; v.nr_cur = 0; v.nr_play = 24; v.nr_cols = 16; v.nr_bar = 16;
    knob(&v, 0, "STEP", "1", 0, 0);
    knob(&v, 1, "NOTE", "C5", 56, 0);
    knob(&v, 2, "LEN", "1", 6, 0);
    knob(&v, 3, "FORCE", "NORM", 50, 0);
    shoot(&v, "notes-3");

    /* 16. SLICE engine CUT page (Track 4 Pink: BREAK 16) */
    base_tracks(&v);
    v.page = UI_GENERIC; v.trk = 3; v.bpm = 120;
    snprintf(v.page_name, sizeof v.page_name, "CUT 1/5");
    knob(&v, 0, "SRC", "BREAK", 0, 0);
    knob(&v, 1, "DIV", "16", 50, 0);
    knob(&v, 2, "STRT", "0", 0, 0);
    knob(&v, 3, "PTCH", "0", 50, 0);
    shoot(&v, "slice-3");

    /* 17. SAVE held layer (8 patterns 1-8, row 4: LOOP / SONG REC / ALL / SONG) */
    base_tracks(&v);
    v.page = UI_LAYER; v.trk = 4; v.title_col = 0;
    snprintf(v.title, sizeof v.title, "SONG");
    snprintf(v.sub, sizeof v.sub, "PLAY · HOLD: SAVE");
    for (int i = 0; i < 16; i++) tile(&v, i, "", T_NONE, 0, 0);
    for (int i = 0; i < 8; i++) {
        char b[4]; snprintf(b, sizeof b, "%d", i + 1);
        int st = (i == 2) ? T_ON : (i < 4 ? T_DIM : T_EMPTY);
        tile(&v, i, b, st, 0, C[4]);
    }
    tile(&v, 12, "LOOP", T_DIM, 0, RGB(80, 220, 255));
    tile(&v, 13, "SONG REC", T_FRAME, 0, RGB(255, 80, 80));
    tile(&v, 14, "ALL", T_DIM, 0, 0);
    tile(&v, 15, "SONG", T_FRAME, 0, RGB(80, 220, 255));
    for (int i = 0; i < 4; i++) v.knob[i].label = 0;
    shoot(&v, "save-3");

    /* 18. SONG 2/3 screen (writing the song line by line: patterns 1-4) */
    base_tracks(&v);
    v.page = UI_SONG; v.trk = 4; v.title_col = RGB(80, 220, 255);
    snprintf(v.title, sizeof v.title, "SONG");
    snprintf(v.sub, sizeof v.sub, "2/3 · SONG · ALL");
    static const uint8_t SP[] = { 0, 1, 2, 3, 1 };
    static const uint16_t SB[] = { 4, 4, 8, 4, 4 };
    v.sg_n = 5;
    for (int i = 0; i < 5; i++) {
        v.sg[i].num = (uint8_t)(i + 1);
        v.sg[i].pat = SP[i];
        v.sg[i].bars = SB[i];
        v.sg[i].flags = (uint8_t)((i == 2 ? SR_SEL | SR_PLAY : 0));
        v.sg[i].at = 1;
    }
    knob(&v, 0, "LINE", "3/6", 40, 0);
    knob(&v, 1, "PAT", "P3", 28, 0);
    knob(&v, 2, "BARS", "8", 12, 0);
    knob(&v, 3, "LINES", "6", 6, 0);
    shoot(&v, "song-3");

    /* 19-20. Visualisers (SLOOP boat + SPECTRUM) */
    render_vis(1, "vis-sloop-3");
    render_vis(4, "vis-spec-3");

    return 0;
}
