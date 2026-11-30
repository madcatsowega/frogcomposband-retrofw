/* File: main-sdl.c
 *
 * FrogComposband+ — Native SDL 2.30.11 + Vivante GC200 Frontend for RS-97 Plus (RetroFW 2.3+).
 *
 * Highlights:
 * - Tear-free, zero-blip VBlank-paced GC200 double-buffering (PRESENTVSYNC + >=18 ms flip pacing)
 * - Headline DCSS 32x32 2.5D Tileset (CC0 Public Domain) with 12 automatic dungeon biomes,
 *   1.28x tall overlapping bosses/dragons/uniques, radial warm amber torchlight, drop shadows,
 *   Unique gold halos, monster status pips, HP bars, floating combat numbers & 3-layer spell VFX
 * - Switchable Native Adam Bolt 16x16 (GC200 hardware blits) & Crisp 8x12 Bold ASCII
 * - Preserves 100% of FrogComposband v2.0 gamepad-native menus (Unified Gear, Spells, Shops, etc.)
 * - Clean Fantasy Multi-Character Title Screen (Continue / + New Character / Delete Save)
 * - Hold L + D-pad 45-degree diagonal, Hold R + D-pad Auto-Run, Hold R + A BFS Auto-Explore,
 *   Overhead Dungeon Map Tap-to-Travel, Smart Context A + Live HUD Pill,
 *   Visual Hold Y 4-Slot Quick-Action Wheel (Tap Y = Unified Gear), Procedural SDL2 Retro SFX
 */
#include "angband.h"

#ifdef USE_SDL

#include <SDL.h>
#include <SDL_ttf.h>
#include <SDL_image.h>
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* ========================================================================= */
/* Constants & Layout (RS-97 Plus 320x480 native IPS, 2:1 wide pixels)       */
/* ========================================================================= */
#define RF_W       320
#define RF_H       480
#define TERM_W     480
#define TERM_H     320

#define HUD_TOP_H  56
#define HUD_BOT_H  54
#define MAP_Y0     HUD_TOP_H
#define MAP_H      (RF_H - HUD_TOP_H - HUD_BOT_H)

#define VIEW_DCSS   0
#define VIEW_ABOLT  1
#define VIEW_ASCII  2
#define VIEW_COUNT  3

#define ZOOM_CLOSE  0
#define ZOOM_MEDIUM 1
#define ZOOM_WIDE   2
#define ZOOM_COUNT  3

static const char *view_names[VIEW_COUNT] = {
    "DCSS 2.5D (32x32)",
    "Adam Bolt (16x16)",
    "Crisp 8x12 ASCII"
};
static const char *zoom_names[ZOOM_COUNT] = {
    "Close",
    "Medium",
    "Wide"
};

/* DCSS atlas geometry: 32x32 grid of 32x32 tiles = 1024x1024 per strip */
#define DCSS_TW         32
#define DCSS_GRID       32
#define DCSS_PER_STRIP  1024
#define DCSS_MAX_STRIPS 4
#define DCSS_MAX_BIOMES 12
#define MAX_DCSS_FEAT   512
#define MAX_DCSS_MON    2048
#define MAX_DCSS_KIND   1024
#define MAX_DCSS_TVAL   256
#define MAX_DCSS_RACE   128

/* Adam Bolt 16x16 atlas */
#define ABOLT_TW        16
#define ABOLT_TH        16

/* Special menu command codes */
#define ACT_HELP       0
#define ACT_VIEW      (-2)
#define ACT_ZOOM      (-3)
#define ACT_SFX       (-4)
#define ACT_AUTOEXP   (-5)
#define ACT_OVERMAP   (-6)
#define ACT_REST_FULL (-7)
#define ACT_MINIMAP   (-8)
#define ACT_GEAR      (-9)
#define ACT_CHARSHEET (-10)
#define ACT_SPELL     (-11)
#define ACT_POWER     (-12)
#define ACT_MON_LORE  (-13)
#define ACT_MSGLOG    (-14)
#define ACT_TEXTMODE  (-15)

/* Exported from src/obj_prompt.c so tiles yield cleanly to Unified Gear */
extern bool rf_obj_prompt_active;

/* ========================================================================= */
/* Overlay UI State                                                          */
/* ========================================================================= */
typedef enum {
    RF_UI_NONE = 0,
    RF_UI_OSK,
    RF_UI_CMD,
    RF_UI_ACTION,
    RF_UI_MAGIC,
    RF_UI_SYS,
    RF_UI_HELP,
    RF_UI_OVERMAP,
    RF_UI_WHEEL_BIND,
    RF_UI_GEAR,
    RF_UI_ITEM_ACT,
    RF_UI_ITEM_INFO,
    RF_UI_SHOP_ACT,
    RF_UI_CHARSHEET,
    RF_UI_SPELL,
    RF_UI_MON_INFO,
    RF_UI_MSGLOG,
    RF_UI_WHEEL_PICK
} rf_ui_mode_t;

static rf_ui_mode_t rf_ui = RF_UI_NONE;
static int rf_view = VIEW_DCSS;
static int rf_zoom = ZOOM_MEDIUM;
static int rf_sfx  = 1;
static int rf_minimap = 1;
static int rf_text_mode = 0; /* 0 = Auto 80-col (Birth/Help), 1 = 60-col Bold, 2 = 80-col Wide */
static int term_is_80col = 0;

/* ========================================================================= */
/* SDL2 / GC200 Video & Font State                                           */
/* ========================================================================= */
static SDL_Window   *sdl_win  = NULL;
static SDL_Renderer *sdl_ren  = NULL;
static SDL_Surface  *term_surf = NULL;
static SDL_Texture  *term_tex  = NULL;
static int term_dirty = 1;

static TTF_Font *term_ttf_8x12 = NULL;
static TTF_Font *term_ttf = NULL;
static TTF_Font *hud_ttf  = NULL;
static int term_cw = 8, term_ch = 12;
static int term_cols = 60, term_rows = 26;
static int hud_cw = 6, hud_ch = 12;

static term main_term;
static SDL_Color term_colors[256];

/* Glyph caches (color 0..15 x ASCII 32..126) */
static SDL_Surface *term_glyph_cache[16][96];
static SDL_Texture *hud_glyph_cache[16][96];

/* VBlank flip pacing (eliminates 100% of GC200 / LCDC full-display blips) */
static Uint32 last_present_ms = 0;
static int present_pending = 0;
static int map_writes_this_frame = 0;

/* Paths */
static char dir_xtra_font[1024];
static char dir_xtra_graf[1024];
static char dir_xtra_dcss[1024];

/* ========================================================================= */
/* DCSS 2.5D & Adam Bolt Tile Data                                           */
/* ========================================================================= */
typedef struct {
    int wall0, wall1, perm_wall, floor0, floor1;
} dcss_biome_t;

static SDL_Texture *dcss_strips[DCSS_MAX_STRIPS];
static int dcss_n_strips = 0;
static int dcss_loaded = 0;
static dcss_biome_t dcss_biomes[DCSS_MAX_BIOMES];
static int dcss_feat[MAX_DCSS_FEAT];     /* >0 tile id, -2 biome wall, -3 biome floor, -4 biome perm */
static int dcss_mon_tile[MAX_DCSS_MON];
static byte dcss_mon_tall[MAX_DCSS_MON];
static int dcss_kind_tile[MAX_DCSS_KIND];
static int dcss_tval_tile[MAX_DCSS_TVAL];
static int dcss_race_tile[MAX_DCSS_RACE];
static int dcss_ui_frog = 0, dcss_ui_hero = 0, dcss_ui_dragon = 0;
static int dcss_ui_balrog = 0, dcss_ui_potion = 0, dcss_ui_scroll = 0;
static int dcss_ui_sword = 0, dcss_ui_shield = 0, dcss_ui_book = 0, dcss_ui_stairs = 0;

/* Adam Bolt 16x16 hardware texture + graf-new.prf lookup */
static SDL_Texture *abolt_tex = NULL;
static int abolt_w = 0, abolt_h = 0;
static int abolt_loaded = 0;
typedef struct { byte row, col, ok; } abolt_rc_t;
static abolt_rc_t abolt_feat[MAX_DCSS_FEAT];
static abolt_rc_t abolt_mon[MAX_DCSS_MON];
static abolt_rc_t abolt_item[128][64];
static abolt_rc_t abolt_tval_def[128];
static abolt_rc_t abolt_player = { 1, 0, 0 };

/* ========================================================================= */
/* Combat VFX, Floating Numbers & Spell Projectiles                          */
/* ========================================================================= */
#define MAX_PROJ_FX  24
#define MAX_FLOAT_FX 16

typedef struct {
    int gx, gy;
    byte attr;
    char ch;
    Uint32 expire;
} proj_fx_t;

typedef struct {
    int gx, gy;
    char text[16];
    Uint8 r, g, b;
    Uint32 start, expire;
} float_fx_t;

static proj_fx_t  proj_fx[MAX_PROJ_FX];
static int        proj_fx_count = 0;
static float_fx_t float_fx[MAX_FLOAT_FX];
static int        float_fx_n = 0;

static int  prev_py_chp = -1;
static int  prev_mon_hp[1024];
static int  prev_mon_ridx[1024];
static int  prev_mon_fx[1024];
static int  prev_mon_fy[1024];
static int  prev_track_dun = -999;

/* ========================================================================= */
/* Hold-L / Hold-R / Hold-Y Wheel / Auto-Explore State                       */
/* ========================================================================= */
#define RF_WHEEL_HOLD_MS 200

static int rf_l_down = 0, rf_l_used = 0;
static int rf_r_down = 0, rf_r_used = 0;
static int rf_y_down = 0, rf_y_used = 0, rf_y_wheel_vis = 0;
static Uint32 rf_y_down_ms = 0;

static int rf_osk_r = 2, rf_osk_c = 5;
static bool rf_osk_shift = FALSE;
static int rf_cmd_sel = 0, rf_cmd_page = 0;
static int rf_list_sel = 0;

/* Overhead Map Tap-to-Travel cursor */
static int omap_cx = 0, omap_cy = 0;

/* Visual 4-slot Hold-Y Quick-Action Wheel (0=Up, 1=Right, 2=Down, 3=Left) */
#define WHEEL_CMD   0
#define WHEEL_ITEM  1
#define WHEEL_SPELL 2
typedef struct {
    int  kind;          /* WHEEL_CMD or WHEEL_ITEM */
    char label[20];
    int  cmd_ch;        /* command char (e.g. 'q','r','m','U','R') */
    int  tval;          /* for WHEEL_ITEM: TV_POTION, TV_SCROLL, etc. */
    char match[24];     /* substring match on item name (lowercase), empty = any of tval */
} wheel_slot_t;

static wheel_slot_t wheel_slots[4] = {
    { WHEEL_ITEM, "Heal Potion",  'q', TV_POTION, "heal"  }, /* Up */
    { WHEEL_CMD,  "Cast Spell",   'm', 0,         ""      }, /* Right */
    { WHEEL_ITEM, "Phase/Escape", 'r', TV_SCROLL, "phase" }, /* Down */
    { WHEEL_CMD,  "Rest Full",    'R', 0,         ""      }  /* Left */
};
static int wheel_bind_slot = 0;
static int wheel_bind_sel  = 0;

/* Zero-Oscillation BFS Auto-Explore & Auto-Travel */
#define AUTO_NONE    0
#define AUTO_EXPLORE 1
#define AUTO_TRAVEL  2
static int    auto_mode = AUTO_NONE;
static int    auto_tx = 0, auto_ty = 0;
static int    auto_last_px = -1, auto_last_py = -1;
static int    auto_prev_px = -1, auto_prev_py = -1;
static int    auto_stuck = 0;
static Uint32 auto_last_ms = 0;
static byte   auto_visited[MAX_HGT * MAX_WID];
static int    auto_vis_dun = -999, auto_vis_type = -999, auto_vis_town = -999;

/* Forward declarations */
static void present_all(void);
static void sfx_trigger(int v);
static void stop_auto_move(void);
static void start_auto_explore(void);
static void start_auto_travel(int tx, int ty);
static void auto_step_tick(void);
static int  resolve_hero_dcss_tile(void);
static bool resolve_hero_abolt_rc(abolt_rc_t *out);
static void render_location_banner(void);
static void rf_push_char(int ch);
static void rf_push_ctrl(int ch);

/* ========================================================================= */
/* Preferences Persistence (rfplus.cfg in ANGBAND_DIR_USER)                  */
/* ========================================================================= */
static void rf_prefs_path(char *buf, int n)
{
    path_build(buf, n, ANGBAND_DIR_USER, "rfplus.cfg");
}

static void rf_save_prefs(void)
{
    char path[1024];
    FILE *fp;
    int i;
    if (!ANGBAND_DIR_USER) return;
    rf_prefs_path(path, sizeof(path));
    fp = my_fopen(path, "w");
    if (!fp) return;
    fprintf(fp, "view=%d\n", rf_view);
    fprintf(fp, "zoom=%d\n", rf_zoom);
    fprintf(fp, "sfx=%d\n", rf_sfx);
    fprintf(fp, "minimap=%d\n", rf_minimap);
    fprintf(fp, "textmode=%d\n", rf_text_mode);
    for (i = 0; i < 4; i++)
    {
        fprintf(fp, "wheel%d=%d|%d|%d|%s|%s\n",
                i, wheel_slots[i].kind, wheel_slots[i].cmd_ch,
                wheel_slots[i].tval, wheel_slots[i].match, wheel_slots[i].label);
    }
    my_fclose(fp);
}

static void rf_load_prefs(void)
{
    char path[1024], line[256];
    FILE *fp;
    if (!ANGBAND_DIR_USER) return;
    rf_prefs_path(path, sizeof(path));
    fp = my_fopen(path, "r");
    if (!fp) return;
    while (0 == my_fgets(fp, line, sizeof(line)))
    {
        if (strncmp(line, "view=", 5) == 0)
        {
            int v = atoi(line + 5);
            if (v >= 0 && v < VIEW_COUNT) rf_view = v;
        }
        else if (strncmp(line, "zoom=", 5) == 0)
        {
            int z = atoi(line + 5);
            if (z >= 0 && z < ZOOM_COUNT) rf_zoom = z;
        }
        else if (strncmp(line, "sfx=", 4) == 0)
        {
            rf_sfx = atoi(line + 4) ? 1 : 0;
        }
        else if (strncmp(line, "minimap=", 8) == 0)
        {
            rf_minimap = atoi(line + 8) ? 1 : 0;
        }
        else if (strncmp(line, "textmode=", 9) == 0)
        {
            int tm = atoi(line + 9);
            if (tm >= 0 && tm <= 2) rf_text_mode = tm;
        }
        else if (strncmp(line, "wheel", 5) == 0 && line[5] >= '0' && line[5] <= '3' && line[6] == '=')
        {
            int idx = line[5] - '0';
            char *p = line + 7;
            char *q;
            int k = atoi(p);
            q = strchr(p, '|'); if (!q) continue; p = q + 1;
            wheel_slots[idx].kind = k;
            wheel_slots[idx].cmd_ch = atoi(p);
            q = strchr(p, '|'); if (!q) continue; p = q + 1;
            wheel_slots[idx].tval = atoi(p);
            q = strchr(p, '|'); if (!q) continue; p = q + 1;
            q = strchr(p, '|'); if (!q) continue;
            *q = '\0';
            my_strcpy(wheel_slots[idx].match, p, sizeof(wheel_slots[idx].match));
            my_strcpy(wheel_slots[idx].label, q + 1, sizeof(wheel_slots[idx].label));
        }
    }
    my_fclose(fp);
}

/* ========================================================================= */
/* Procedural SDL2 Retro SFX Engine (SDL_QueueAudio — zero thread issues)    */
/* ========================================================================= */
static SDL_AudioDeviceID sfx_dev = 0;
static Uint32 sfx_lfsr = 0xACE1u;

static void sfx_init(void)
{
    SDL_AudioSpec want, have;
    if (sfx_dev) return;
    if (!(SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO))
    {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) return;
    }
    memset(&want, 0, sizeof(want));
    want.freq = 22050;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 512;
    want.callback = NULL;
    sfx_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (sfx_dev) SDL_PauseAudioDevice(sfx_dev, 0);
}

static void sfx_shutdown(void)
{
    if (sfx_dev)
    {
        SDL_CloseAudioDevice(sfx_dev);
        sfx_dev = 0;
    }
}

static void sfx_queue_tone(int f0, int f1, int ms, int vol, int noise_pct)
{
    static Sint16 buf[4096];
    int n = (22050 * ms) / 1000;
    int i;
    Uint32 phase = 0;

    if (!rf_sfx || !sfx_dev || n <= 0) return;
    if (n > 4096) n = 4096;
    if (SDL_GetQueuedAudioSize(sfx_dev) > 12000)
        SDL_ClearQueuedAudio(sfx_dev);

    for (i = 0; i < n; i++)
    {
        int freq = f0 + ((f1 - f0) * i) / n;
        int env, tri, ns, samp;
        Uint32 step, p16;

        if (freq < 40) freq = 40;
        step = (Uint32)((Uint32)freq * 2971u);
        phase += (step << 6);

        p16 = (phase >> 16) & 0xFFFFu;
        tri = (p16 < 32768u) ? ((int)p16 - 16384) : (49151 - (int)p16);
        tri *= 2;

        if (i < 44) env = (i * 256) / 44;
        else        env = ((n - i) * 256) / n;
        env = (env * env) >> 8;

        if (noise_pct > 0)
        {
            sfx_lfsr = (sfx_lfsr >> 1) ^ (-(sfx_lfsr & 1u) & 0xB400u);
            ns = (int)(sfx_lfsr & 0xFFFFu) - 32768;
            samp = (tri * (100 - noise_pct) + ns * noise_pct) / 100;
        }
        else
        {
            samp = tri;
        }

        samp = (samp * vol * env) >> 16;
        if (samp > 26000) samp = 26000;
        if (samp < -26000) samp = -26000;
        buf[i] = (Sint16)samp;
    }
    SDL_QueueAudio(sfx_dev, buf, (Uint32)(n * (int)sizeof(Sint16)));
}

static void sfx_trigger(int v)
{
    if (!rf_sfx || !sfx_dev) return;
    switch (v)
    {
        case SOUND_HIT:
        case SOUND_BITE:
        case SOUND_CLAW:
        case SOUND_CRUSH:
        case SOUND_STING:
        case SOUND_TOUCH:
            sfx_queue_tone(210, 85, 55, 110, 45);
            break;
        case SOUND_MISS:
        case SOUND_HITWALL:
            sfx_queue_tone(320, 170, 35, 55, 60);
            break;
        case SOUND_KILL:
        case SOUND_N_KILL:
            sfx_queue_tone(440, 290, 60, 95, 15);
            sfx_queue_tone(587, 660, 70, 90, 0);
            break;
        case SOUND_U_KILL:
        case SOUND_LEVEL:
        case SOUND_QUEST:
        case SOUND_WINNER:
            sfx_queue_tone(523, 523, 65, 105, 0);
            sfx_queue_tone(659, 659, 65, 105, 0);
            sfx_queue_tone(784, 1046, 125, 110, 0);
            break;
        case SOUND_QUAFF:
        case SOUND_HEAL:
        case SOUND_X_HEAL:
        case SOUND_EAT:
            sfx_queue_tone(392, 587, 55, 85, 0);
            sfx_queue_tone(587, 784, 70, 80, 0);
            break;
        case SOUND_ZAP:
        case SOUND_SCROLL:
        case SOUND_TELEPORT:
        case SOUND_TPOTHER:
        case SOUND_M_SPELL:
        case SOUND_ATK_SPELL:
        case SOUND_SUMMON:
            sfx_queue_tone(780, 340, 95, 85, 10);
            break;
        case SOUND_BALL:
        case SOUND_BREATH:
        case SOUND_ROCKET:
        case SOUND_FIRE:
        case SOUND_ACID:
        case SOUND_ELEC:
        case SOUND_COLD:
            sfx_queue_tone(180, 55, 120, 115, 75);
            break;
        case SOUND_OPENDOOR:
        case SOUND_SHUTDOOR:
            sfx_queue_tone(260, 360, 45, 75, 25);
            break;
        case SOUND_SHOOT:
            sfx_queue_tone(620, 220, 45, 80, 35);
            break;
        case SOUND_BUY:
        case SOUND_SELL:
        case SOUND_STUDY:
            sfx_queue_tone(660, 880, 55, 80, 0);
            sfx_queue_tone(880, 1175, 75, 80, 0);
            break;
        case SOUND_DIG:
            sfx_queue_tone(160, 110, 50, 85, 65);
            break;
        case SOUND_TPLEVEL:
            sfx_queue_tone(330, 660, 70, 80, 0);
            sfx_queue_tone(495, 990, 90, 80, 0);
            break;
        case SOUND_DEATH:
        case SOUND_EVIL:
        case SOUND_WARN:
            sfx_queue_tone(330, 165, 110, 105, 15);
            sfx_queue_tone(165, 82, 160, 105, 20);
            break;
        case SOUND_FAIL:
        case SOUND_ILLEGAL:
            sfx_queue_tone(220, 140, 55, 75, 15);
            break;
        default:
            break;
    }
}

/* ========================================================================= */
/* Low-Level Drawing Helpers (GC200 Renderer + Cached Glyphs)                */
/* ========================================================================= */
static SDL_Color rgb_from_attr(byte a)
{
    SDL_Color c;
    int idx = a & 0x0F;
    c.r = angband_color_table[idx][1];
    c.g = angband_color_table[idx][2];
    c.b = angband_color_table[idx][3];
    c.a = 255;
    return c;
}

static void refresh_palette(void)
{
    int i;
    for (i = 0; i < 256; i++)
    {
        term_colors[i].r = angband_color_table[i][1];
        term_colors[i].g = angband_color_table[i][2];
        term_colors[i].b = angband_color_table[i][3];
        term_colors[i].a = 255;
    }
}

static void clear_glyph_caches(void)
{
    int a, c;
    for (a = 0; a < 16; a++)
    {
        for (c = 0; c < 96; c++)
        {
            if (term_glyph_cache[a][c])
            {
                SDL_FreeSurface(term_glyph_cache[a][c]);
                term_glyph_cache[a][c] = NULL;
            }
            if (hud_glyph_cache[a][c])
            {
                SDL_DestroyTexture(hud_glyph_cache[a][c]);
                hud_glyph_cache[a][c] = NULL;
            }
        }
    }
}

static SDL_Surface *term_glyph_get(byte a, char ch)
{
    int ai = a & 0x0F;
    int ci = (unsigned char)ch - 32;
    char s[2];
    SDL_Surface *gs, *conv;
    if (ci < 0 || ci >= 95 || !term_ttf) return NULL;
    if (term_glyph_cache[ai][ci]) return term_glyph_cache[ai][ci];
    s[0] = ch; s[1] = '\0';
    gs = TTF_RenderText_Solid(term_ttf, s, rgb_from_attr((byte)ai));
    if (!gs) return NULL;
    if (term_surf)
    {
        conv = SDL_ConvertSurface(gs, term_surf->format, 0);
        SDL_FreeSurface(gs);
        gs = conv;
    }
    term_glyph_cache[ai][ci] = gs;
    return gs;
}

static SDL_Texture *hud_glyph_get(byte a, char ch)
{
    int ai = a & 0x0F;
    int ci = (unsigned char)ch - 32;
    char s[2];
    SDL_Surface *gs;
    SDL_Texture *tx;
    if (ci < 0 || ci >= 95 || !hud_ttf || !sdl_ren) return NULL;
    if (hud_glyph_cache[ai][ci]) return hud_glyph_cache[ai][ci];
    s[0] = ch; s[1] = '\0';
    /* Render white once? No, per-attr 16 colors is tiny and avoids extra mod calls */
    gs = TTF_RenderText_Solid(hud_ttf, s, rgb_from_attr((byte)ai));
    if (!gs) return NULL;
    tx = SDL_CreateTextureFromSurface(sdl_ren, gs);
    SDL_FreeSurface(gs);
    hud_glyph_cache[ai][ci] = tx;
    return tx;
}

static void fill_rect(int x, int y, int w, int h, Uint8 r, Uint8 g, Uint8 b, Uint8 a)
{
    SDL_Rect rc;
    if (!sdl_ren || w <= 0 || h <= 0) return;
    rc.x = x; rc.y = y; rc.w = w; rc.h = h;
    SDL_SetRenderDrawBlendMode(sdl_ren, (a < 255) ? SDL_BLENDMODE_BLEND : SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(sdl_ren, r, g, b, a);
    SDL_RenderFillRect(sdl_ren, &rc);
}

static void draw_box(int x, int y, int w, int h, Uint8 r, Uint8 g, Uint8 b, Uint8 a)
{
    fill_rect(x, y, w, 2, r, g, b, a);
    fill_rect(x, y + h - 2, w, 2, r, g, b, a);
    fill_rect(x, y, 2, h, r, g, b, a);
    fill_rect(x + w - 2, y, 2, h, r, g, b, a);
}

static void hud_text(int x, int y, byte attr, const char *s, int max_chars)
{
    int i, len;
    if (!s || !sdl_ren) return;
    len = (int)strlen(s);
    if (max_chars > 0 && len > max_chars) len = max_chars;
    for (i = 0; i < len; i++)
    {
        SDL_Texture *tx;
        SDL_Rect dst;
        if (s[i] == ' ') continue;
        tx = hud_glyph_get(attr, s[i]);
        if (!tx) continue;
        dst.x = x + i * hud_cw;
        dst.y = y;
        dst.w = hud_cw;
        dst.h = hud_ch * 2; /* 2:1 native IPS aspect ratio -> physically square glyphs */
        SDL_SetTextureColorMod(tx, 255, 255, 255);
        SDL_RenderCopy(sdl_ren, tx, NULL, &dst);
    }
}

/* Compact 1x-tall text (18px tall on 320x480) for dense HUD/overlay lists */
static void hud_text_sm(int x, int y, Uint8 r, Uint8 g, Uint8 b, const char *s, int max_chars)
{
    int i, len;
    if (!s || !sdl_ren) return;
    len = (int)strlen(s);
    if (max_chars > 0 && len > max_chars) len = max_chars;
    for (i = 0; i < len; i++)
    {
        SDL_Texture *tx;
        SDL_Rect dst;
        if (s[i] == ' ') continue;
        tx = hud_glyph_get(TERM_WHITE, s[i]);
        if (!tx) continue;
        dst.x = x + i * hud_cw;
        dst.y = y;
        dst.w = hud_cw;
        dst.h = hud_ch + 6; /* crisp readable proportion on 320x480 IPS */
        SDL_SetTextureColorMod(tx, r, g, b);
        SDL_RenderCopy(sdl_ren, tx, NULL, &dst);
        SDL_SetTextureColorMod(tx, 255, 255, 255);
    }
}

/* ========================================================================= */
/* DCSS 2.5D & Adam Bolt 16x16 Loaders & Blitters                            */
/* ========================================================================= */
static void free_dcss_atlas(void)
{
    int i;
    for (i = 0; i < DCSS_MAX_STRIPS; i++)
    {
        if (dcss_strips[i])
        {
            SDL_DestroyTexture(dcss_strips[i]);
            dcss_strips[i] = NULL;
        }
    }
    dcss_n_strips = 0;
    dcss_loaded = 0;
}

static int load_dcss_atlas(void)
{
    char path[1024], line[256];
    FILE *fp;
    int i;

    free_dcss_atlas();
    for (i = 0; i < MAX_DCSS_FEAT; i++) dcss_feat[i] = -3;
    memset(dcss_mon_tile, 0, sizeof(dcss_mon_tile));
    memset(dcss_mon_tall, 0, sizeof(dcss_mon_tall));
    memset(dcss_kind_tile, 0, sizeof(dcss_kind_tile));
    memset(dcss_tval_tile, 0, sizeof(dcss_tval_tile));
    memset(dcss_race_tile, 0, sizeof(dcss_race_tile));

    path_build(path, sizeof(path), dir_xtra_dcss, "dcss_map.txt");
    fp = my_fopen(path, "r");
    if (!fp) return 0;

    while (0 == my_fgets(fp, line, sizeof(line)))
    {
        if (line[0] == '#' || line[0] == '\0') continue;
        if (strncmp(line, "META:", 5) == 0)
        {
            int ns = 0, nt = 0;
            if (sscanf(line + 5, "%d:%d", &ns, &nt) >= 1)
            {
                if (ns > DCSS_MAX_STRIPS) ns = DCSS_MAX_STRIPS;
                dcss_n_strips = ns;
            }
        }
        else if (strncmp(line, "B:", 2) == 0)
        {
            int bid, w0, w1, wp, f0, f1;
            if (sscanf(line + 2, "%d:%d:%d:%d:%d:%d", &bid, &w0, &w1, &wp, &f0, &f1) == 6)
            {
                if (bid >= 0 && bid < DCSS_MAX_BIOMES)
                {
                    dcss_biomes[bid].wall0 = w0;
                    dcss_biomes[bid].wall1 = w1;
                    dcss_biomes[bid].perm_wall = wp;
                    dcss_biomes[bid].floor0 = f0;
                    dcss_biomes[bid].floor1 = f1;
                }
            }
        }
        else if (strncmp(line, "F:", 2) == 0)
        {
            int fi, ti;
            if (sscanf(line + 2, "%d:%d", &fi, &ti) == 2 && fi >= 0 && fi < MAX_DCSS_FEAT)
                dcss_feat[fi] = ti;
        }
        else if (strncmp(line, "R:", 2) == 0)
        {
            int ri, ti, tall = 0;
            if (sscanf(line + 2, "%d:%d:%d", &ri, &ti, &tall) >= 2 && ri >= 0 && ri < MAX_DCSS_MON)
            {
                dcss_mon_tile[ri] = ti;
                dcss_mon_tall[ri] = (byte)(tall ? 1 : 0);
            }
        }
        else if (strncmp(line, "K:", 2) == 0)
        {
            int ki, ti;
            if (sscanf(line + 2, "%d:%d", &ki, &ti) == 2 && ki >= 0 && ki < MAX_DCSS_KIND)
                dcss_kind_tile[ki] = ti;
        }
        else if (strncmp(line, "T:", 2) == 0)
        {
            int tv, ti;
            if (sscanf(line + 2, "%d:%d", &tv, &ti) == 2 && tv >= 0 && tv < MAX_DCSS_TVAL)
                dcss_tval_tile[tv] = ti;
        }
        else if (strncmp(line, "P:", 2) == 0)
        {
            int rid, ti;
            if (sscanf(line + 2, "%d:%d", &rid, &ti) == 2 && rid >= 0 && rid < MAX_DCSS_RACE)
                dcss_race_tile[rid] = ti;
        }
        else if (strncmp(line, "U:", 2) == 0)
        {
            char nm[32];
            int ti;
            char *colon = strchr(line + 2, ':');
            if (colon)
            {
                int l = (int)(colon - (line + 2));
                if (l > 31) l = 31;
                memcpy(nm, line + 2, l);
                nm[l] = '\0';
                ti = atoi(colon + 1);
                if (strcmp(nm, "frog") == 0) dcss_ui_frog = ti;
                else if (strcmp(nm, "hero") == 0) dcss_ui_hero = ti;
                else if (strcmp(nm, "dragon") == 0) dcss_ui_dragon = ti;
                else if (strcmp(nm, "balrog") == 0) dcss_ui_balrog = ti;
                else if (strcmp(nm, "potion") == 0) dcss_ui_potion = ti;
                else if (strcmp(nm, "scroll") == 0) dcss_ui_scroll = ti;
                else if (strcmp(nm, "sword") == 0) dcss_ui_sword = ti;
                else if (strcmp(nm, "shield") == 0) dcss_ui_shield = ti;
                else if (strcmp(nm, "book") == 0) dcss_ui_book = ti;
                else if (strcmp(nm, "stairs") == 0) dcss_ui_stairs = ti;
            }
        }
    }
    my_fclose(fp);

    if (dcss_n_strips <= 0) dcss_n_strips = 1;
    for (i = 0; i < dcss_n_strips; i++)
    {
        char fn[32];
        SDL_Surface *sf;
        sprintf(fn, "dcss_%d.png", i);
        path_build(path, sizeof(path), dir_xtra_dcss, fn);
        sf = IMG_Load(path);
        if (!sf)
        {
            free_dcss_atlas();
            return 0;
        }
        dcss_strips[i] = SDL_CreateTextureFromSurface(sdl_ren, sf);
        SDL_FreeSurface(sf);
        if (!dcss_strips[i])
        {
            free_dcss_atlas();
            return 0;
        }
        SDL_SetTextureBlendMode(dcss_strips[i], SDL_BLENDMODE_BLEND);
    }

    dcss_loaded = 1;
    return 1;
}

static void blit_dcss_tile(int tid, int dx, int dy, int dw, int dh, Uint8 mr, Uint8 mg, Uint8 mb)
{
    int s, loc;
    SDL_Rect src, dst;
    if (!dcss_loaded || tid <= 0 || !sdl_ren) return;
    s = tid / DCSS_PER_STRIP;
    loc = tid % DCSS_PER_STRIP;
    if (s < 0 || s >= dcss_n_strips || !dcss_strips[s]) return;
    src.x = (loc % DCSS_GRID) * DCSS_TW;
    src.y = (loc / DCSS_GRID) * DCSS_TW;
    src.w = DCSS_TW;
    src.h = DCSS_TW;
    dst.x = dx; dst.y = dy; dst.w = dw; dst.h = dh;
    SDL_SetTextureColorMod(dcss_strips[s], mr, mg, mb);
    SDL_RenderCopy(sdl_ren, dcss_strips[s], &src, &dst);
}

static int parse_hex_pair(const char *s, byte *row_out, byte *col_out)
{
    unsigned int a = 0, c = 0;
    if (sscanf(s, "%x/%x", &a, &c) == 2 || sscanf(s, "0x%x/0x%x", &a, &c) == 2)
    {
        if (a & 0x80)
        {
            *row_out = (byte)(a & 0x7F);
            *col_out = (byte)(c & 0x7F);
            return 1;
        }
    }
    return 0;
}

static void free_abolt_atlas(void)
{
    if (abolt_tex)
    {
        SDL_DestroyTexture(abolt_tex);
        abolt_tex = NULL;
    }
    abolt_loaded = 0;
}

static int load_abolt_atlas(void)
{
    char path[1024], line[256];
    SDL_Surface *sf;
    FILE *fp;

    free_abolt_atlas();
    memset(abolt_feat, 0, sizeof(abolt_feat));
    memset(abolt_mon, 0, sizeof(abolt_mon));
    memset(abolt_item, 0, sizeof(abolt_item));
    memset(abolt_tval_def, 0, sizeof(abolt_tval_def));

    path_build(path, sizeof(path), dir_xtra_graf, "16x16.png");
    sf = IMG_Load(path);
    if (!sf) return 0;

    /* Set transparent color key from Adam Bolt's black/background key pixel (0, 65) */
    {
        SDL_Surface *rgba = SDL_ConvertSurfaceFormat(sf, SDL_PIXELFORMAT_ABGR8888, 0);
        SDL_FreeSurface(sf);
        if (!rgba) return 0;
        {
            Uint32 *px = (Uint32 *)rgba->pixels;
            int total = rgba->w * rgba->h;
            int i;
            Uint32 key = (rgba->h > 65) ? px[65 * rgba->w] : px[0];
            Uint32 rgb_mask = 0x00FFFFFFu;
            Uint32 key_rgb = key & rgb_mask;
            for (i = 0; i < total; i++)
            {
                if ((px[i] & rgb_mask) == key_rgb)
                    px[i] &= rgb_mask; /* alpha = 0 */
            }
            abolt_w = rgba->w;
            abolt_h = rgba->h;
            abolt_tex = SDL_CreateTextureFromSurface(sdl_ren, rgba);
        }
        SDL_FreeSurface(rgba);
    }
    if (!abolt_tex) return 0;
    SDL_SetTextureBlendMode(abolt_tex, SDL_BLENDMODE_BLEND);

    /* Parse lib/pref/graf-new.prf for F:, R:, K: entries */
    path_build(path, sizeof(path), ANGBAND_DIR_PREF, "graf-new.prf");
    fp = my_fopen(path, "r");
    if (fp)
    {
        while (0 == my_fgets(fp, line, sizeof(line)))
        {
            byte r = 0, c = 0;
            if (line[0] == '#' || line[0] == '\0') continue;
            if ((line[0] == 'F' || line[0] == 'R') && line[1] == ':')
            {
                char *p = line + 2;
                int idx = atoi(p);
                char *col = strchr(p, ':');
                if (!col) continue;
                if (parse_hex_pair(col + 1, &r, &c))
                {
                    if (line[0] == 'F' && idx >= 0 && idx < MAX_DCSS_FEAT)
                    { abolt_feat[idx].row = r; abolt_feat[idx].col = c; abolt_feat[idx].ok = 1; }
                    else if (line[0] == 'R' && idx >= 0 && idx < MAX_DCSS_MON)
                    { abolt_mon[idx].row = r; abolt_mon[idx].col = c; abolt_mon[idx].ok = 1; }
                }
            }
            else if (line[0] == 'K' && line[1] == ':')
            {
                /* graf-new.prf item format is K:<tval>:<sval>:0xRR/0xCC */
                char *p = line + 2;
                int tv = atoi(p);
                char *c1 = strchr(p, ':');
                char *c2;
                int sv;
                if (!c1) continue;
                sv = atoi(c1 + 1);
                c2 = strchr(c1 + 1, ':');
                if (!c2) continue;
                if (parse_hex_pair(c2 + 1, &r, &c) && tv >= 0 && tv < 128)
                {
                    if (sv >= 0 && sv < 64)
                    {
                        abolt_item[tv][sv].row = r;
                        abolt_item[tv][sv].col = c;
                        abolt_item[tv][sv].ok = 1;
                    }
                    if (!abolt_tval_def[tv].ok)
                    {
                        abolt_tval_def[tv].row = r;
                        abolt_tval_def[tv].col = c;
                        abolt_tval_def[tv].ok = 1;
                    }
                }
            }
        }
        my_fclose(fp);
    }

    /* Default player sprite in Adam Bolt 16x16 (row 16, col 0 = adventurer) */
    abolt_player.row = 16;
    abolt_player.col = 0;
    abolt_player.ok = 1;

    abolt_loaded = 1;
    return 1;
}

static int abolt_gaps_filled = 0;
static void abolt_fill_mon_gaps_once(void)
{
    abolt_rc_t by_ca[128][16];
    abolt_rc_t by_c[128];
    int r;
    if (abolt_gaps_filled || !abolt_loaded || !r_info || max_r_idx <= 0) return;
    memset(by_ca, 0, sizeof(by_ca));
    memset(by_c, 0, sizeof(by_c));
    for (r = 1; r < max_r_idx && r < MAX_DCSS_MON; r++)
    {
        unsigned char dc = (unsigned char)r_info[r].d_char;
        byte da = (byte)(r_info[r].d_attr & 0x0F);
        if (abolt_mon[r].ok && dc < 128)
        {
            if (!by_ca[dc][da].ok) by_ca[dc][da] = abolt_mon[r];
            if (!by_c[dc].ok)      by_c[dc] = abolt_mon[r];
        }
    }
    for (r = 1; r < max_r_idx && r < MAX_DCSS_MON; r++)
    {
        unsigned char dc = (unsigned char)r_info[r].d_char;
        byte da = (byte)(r_info[r].d_attr & 0x0F);
        if (!abolt_mon[r].ok && dc < 128)
        {
            if (by_ca[dc][da].ok) abolt_mon[r] = by_ca[dc][da];
            else if (by_c[dc].ok) abolt_mon[r] = by_c[dc];
        }
    }
    abolt_gaps_filled = 1;
}

static void blit_abolt_tile(byte row, byte col, int dx, int dy, int dw, int dh, Uint8 mr, Uint8 mg, Uint8 mb)
{
    SDL_Rect src, dst;
    if (!abolt_loaded || !abolt_tex || !sdl_ren) return;
    src.x = (int)col * ABOLT_TW;
    src.y = (int)row * ABOLT_TH;
    if (src.x + ABOLT_TW > abolt_w || src.y + ABOLT_TH > abolt_h) return;
    src.w = ABOLT_TW;
    src.h = ABOLT_TH;
    dst.x = dx; dst.y = dy; dst.w = dw; dst.h = dh;
    SDL_SetTextureColorMod(abolt_tex, mr, mg, mb);
    SDL_RenderCopy(sdl_ren, abolt_tex, &src, &dst);
}

/* ========================================================================= */
/* Biome Selection & Context Checks                                          */
/* ========================================================================= */
static int current_dcss_biome(void)
{
    if (dun_level <= 0) return 0; /* Town / Stone */
    switch (dungeon_type)
    {
        case 1:  return 1; /* Angband */
        case 2:  case 12: case 25: return 2; /* Camelot / Castle / Arena */
        case 3:  case 15: case 30: case 31: case 36: case 40: return 3; /* Orc / Mine / Warrens / Troll */
        case 5:  case 8:  case 9:  case 27: case 37: return 4; /* Dragon Lair / Volcano / Hell */
        case 6:  case 19: case 32: return 5; /* Graveyard / Dark Cave / Battlefield */
        case 7:  case 26: case 35: return 6; /* Witch Wood / Forest / Oz */
        case 14: case 23: case 28: case 38: case 43: return 7; /* Snow Castle / Mountains */
        case 11: case 13: case 29: case 33: case 41: return 8; /* R'lyeh / Sea / Atlantis */
        case 10: case 20: case 22: case 39: return 9; /* Heaven / Crystal / Olympus / Asgard */
        case 18: case 21: return 10; /* Icky / Chameleon */
        case 34: return 11; /* Pyramidal Mound / Tomb */
        default: return 1;
    }
}

/* Dynamic 80-col (6x12) vs 60-col Bold (8x12) text mode for crisp Birth & Help screens */
static void sync_term_font_mode(void)
{
    int want_80 = 0;
    int a, c;
    if (!term_ttf_8x12 || !hud_ttf || !term_surf) return;
    if (rf_text_mode == 2) want_80 = 1;
    else if (rf_text_mode == 1) want_80 = 0;
    else want_80 = (birth_hack || screen_is_saved() || !character_generated) ? 1 : 0;

    if (want_80 == term_is_80col) return;
    term_is_80col = want_80;
    term_ttf = want_80 ? hud_ttf : term_ttf_8x12;
    term_cw  = want_80 ? 6 : 8;
    term_ch  = 12;
    term_cols = TERM_W / term_cw; /* 80 or 60 */
    term_rows = TERM_H / term_ch; /* 26 */

    for (a = 0; a < 16; a++)
        for (c = 0; c < 96; c++)
            if (term_glyph_cache[a][c])
            {
                SDL_FreeSurface(term_glyph_cache[a][c]);
                term_glyph_cache[a][c] = NULL;
            }

    SDL_FillRect(term_surf, NULL, SDL_MapRGBA(term_surf->format, 0, 0, 0, 255));
    term_dirty = 1;
    if (angband_term[0] == &main_term)
    {
        term *old = Term;
        Term_activate(&main_term);
        (void)Term_resize(term_cols, term_rows);
        if (old && old != &main_term) Term_activate(old);
    }
}

/* True when an in-core full-screen text menu / birth / shop / gear screen is open.
 * NOTE: Does NOT check !inkey_flag! inkey_flag is FALSE during every move/turn redraw. */
static bool rf_in_text_screen(void)
{
    if (birth_hack) return TRUE;
    if (!character_generated || !character_dungeon) return TRUE;
    if (rf_shop_state.active && !rf_shop_state.subprompt) return FALSE;
    if (character_icky) return TRUE;
    if (screen_is_saved()) return TRUE;
    if (rf_obj_prompt_active) return TRUE;
    return FALSE;
}

/* Extract ONLY FrogComposband's genuine message/prompt area — NEVER scrape map rows! */
static void extract_msg_area(char *out, int max_len)
{
    int pos = 0;
    out[0] = '\0';
    if (!Term || !Term->scr) return;

    if (!msg_line_is_empty())
    {
        rect_t mr = msg_line_rect();
        int r, x;
        int y0 = mr.y, y1 = mr.y + mr.cy;
        int x0 = mr.x, x1 = mr.x + mr.cx;
        if (y0 < 0) y0 = 0;
        if (y1 > Term->hgt) y1 = Term->hgt;
        if (y1 > y0 + 2) y1 = y0 + 2;
        if (x0 < 0) x0 = 0;
        if (x1 > Term->wid) x1 = Term->wid;
        for (r = y0; r < y1; r++)
        {
            char line[96];
            int n = 0;
            for (x = x0; x < x1 && n < (int)sizeof(line) - 1; x++)
            {
                char ch = Term->scr->c[r][x];
                line[n++] = (ch >= 32 && ch < 127) ? ch : ' ';
            }
            while (n > 0 && line[n - 1] == ' ') n--;
            line[n] = '\0';
            if (line[0])
            {
                if (pos > 0 && pos < max_len - 2) out[pos++] = ' ';
                my_strcpy(out + pos, line, max_len - pos);
                pos = (int)strlen(out);
                if (pos >= max_len - 1) break;
            }
        }
        return;
    }

    /* When waiting on a non-command sub-prompt (e.g. Direction?, You see..., [y/n]),
     * read ONLY row 0 within the message strip width (never touching the map below!). */
    if (!inkey_flag)
    {
        char line[96];
        int x, n = 0;
        int x1 = Term->wid - 13;
        if (x1 < 20) x1 = Term->wid;
        if (x1 > (int)sizeof(line) - 1) x1 = (int)sizeof(line) - 1;
        for (x = 0; x < x1; x++)
        {
            char ch = Term->scr->c[0][x];
            line[n++] = (ch >= 32 && ch < 127) ? ch : ' ';
        }
        while (n > 0 && line[n - 1] == ' ') n--;
        line[n] = '\0';
        /* Only accept genuine text prompts (require at least 2 letters so stray map symbols never show) */
        {
            int letters = 0;
            for (x = 0; line[x]; x++)
                if (isalpha((unsigned char)line[x])) letters++;
            if (letters >= 2)
                my_strcpy(out, line, max_len);
        }
    }
}

static int is_more_prompt(const char *s)
{
    return (s && (strstr(s, "-more-") != NULL || strstr(s, "-More-") != NULL));
}

static int is_yn_prompt(const char *s)
{
    return (s && (strstr(s, "[y/n]") != NULL || strstr(s, "[Y/n]") != NULL ||
                  strstr(s, "[y/N]") != NULL || strstr(s, "[y/n/k]") != NULL));
}

/* True when the live GC200 2.5D tile viewport should be shown.
 * Stays active across movement, combat, running, auto-explore, targeting, and -more-! */
static int is_map_graphical_active(void)
{
    if (rf_view == VIEW_ASCII) return 0;
    if (rf_view == VIEW_DCSS && !dcss_loaded) return 0;
    if (rf_view == VIEW_ABOLT && !abolt_loaded) return 0;
    if (rf_in_text_screen()) return 0;
    return 1;
}

/* ========================================================================= */
/* Smart Context 'A' Action Detector                                         */
/* ========================================================================= */
typedef struct {
    char label[28];
    int  cmd_ch;
    int  dir_ch; /* optional direction char to send right after cmd_ch */
} smart_act_t;

static void get_smart_action(smart_act_t *act)
{
    static const int ddx[8] = {  0,  0, -1,  1, -1,  1, -1,  1 };
    static const int ddy[8] = { -1,  1,  0,  0, -1, -1,  1,  1 };
    static const char dch[8] = { '8', '2', '4', '6', '7', '9', '1', '3' };
    char r0[96];
    cave_type *c_ptr;
    int i;

    memset(act, 0, sizeof(*act));
    extract_msg_area(r0, sizeof(r0));
    if (is_more_prompt(r0))
    {
        my_strcpy(act->label, "A:More", sizeof(act->label));
        act->cmd_ch = ' ';
        return;
    }
    if (is_yn_prompt(r0))
    {
        my_strcpy(act->label, "A:Yes", sizeof(act->label));
        act->cmd_ch = 'y';
        return;
    }
    if (!character_dungeon || !in_bounds(py, px))
    {
        my_strcpy(act->label, "A:Act", sizeof(act->label));
        act->cmd_ch = '\r';
        return;
    }

    c_ptr = &cave[py][px];
    /* 1. Standing on stairs / quest / entrance / shop */
    if (have_flag(f_info[c_ptr->feat].flags, FF_MORE) ||
        have_flag(f_info[c_ptr->feat].flags, FF_QUEST_ENTER) ||
        have_flag(f_info[c_ptr->feat].flags, FF_ENTRANCE) ||
        have_flag(f_info[c_ptr->feat].flags, FF_STORE) ||
        have_flag(f_info[c_ptr->feat].flags, FF_BLDG))
    {
        my_strcpy(act->label, have_flag(f_info[c_ptr->feat].flags, FF_STORE) ? "A:Enter Shop" : "A:Descend", sizeof(act->label));
        act->cmd_ch = '>';
        return;
    }
    if (have_flag(f_info[c_ptr->feat].flags, FF_LESS))
    {
        my_strcpy(act->label, "A:Ascend", sizeof(act->label));
        act->cmd_ch = '<';
        return;
    }
    /* 2. Standing on an item (or pile of items -> Graphical Floor Loot!) */
    if (c_ptr->o_idx)
    {
        int cnt = 0;
        s16b oi = c_ptr->o_idx;
        while (oi > 0 && cnt < 9) { cnt++; oi = o_list[oi].next_o_idx; }
        if (cnt > 1)
        {
            sprintf(act->label, "A:Loot (%d)", cnt);
            act->cmd_ch = ACT_GEAR;
        }
        else
        {
            my_strcpy(act->label, "A:Pick Up", sizeof(act->label));
            act->cmd_ch = 'g';
        }
        return;
    }
    /* 3. Adjacent visible hostile monster -> bump-attack */
    for (i = 0; i < 8; i++)
    {
        int nx = px + ddx[i], ny = py + ddy[i];
        if (!in_bounds(ny, nx)) continue;
        if (cave[ny][nx].m_idx > 0)
        {
            monster_type *m = &m_list[cave[ny][nx].m_idx];
            if (m->r_idx && m->ml && is_hostile(m))
            {
                my_strcpy(act->label, "A:Attack", sizeof(act->label));
                act->cmd_ch = dch[i];
                return;
            }
        }
    }
    /* 4. Adjacent closed door -> open */
    for (i = 0; i < 8; i++)
    {
        int nx = px + ddx[i], ny = py + ddy[i];
        if (!in_bounds(ny, nx)) continue;
        if (have_flag(f_info[cave[ny][nx].feat].flags, FF_OPEN) &&
            !have_flag(f_info[cave[ny][nx].feat].flags, FF_SECRET))
        {
            my_strcpy(act->label, "A:Open", sizeof(act->label));
            act->cmd_ch = 'o';
            act->dir_ch = dch[i];
            return;
        }
    }
    /* 5. Adjacent visible trap -> disarm */
    for (i = 0; i < 8; i++)
    {
        int nx = px + ddx[i], ny = py + ddy[i];
        if (!in_bounds(ny, nx)) continue;
        if (have_flag(f_info[cave[ny][nx].feat].flags, FF_DISARM) &&
            !have_flag(f_info[cave[ny][nx].feat].flags, FF_SECRET) &&
            (cave[ny][nx].info & CAVE_MARK))
        {
            my_strcpy(act->label, "A:Disarm", sizeof(act->label));
            act->cmd_ch = 'D';
            act->dir_ch = dch[i];
            return;
        }
    }
    /* Default: Search */
    my_strcpy(act->label, "A:Search", sizeof(act->label));
    act->cmd_ch = 's';
}

/* ========================================================================= */
/* Floating Combat Numbers & Projectile Tracking                             */
/* ========================================================================= */
static void spawn_float_fx(int gx, int gy, const char *txt, Uint8 r, Uint8 g, Uint8 b)
{
    int slot = float_fx_n;
    Uint32 now = SDL_GetTicks();
    if (slot >= MAX_FLOAT_FX)
    {
        memmove(&float_fx[0], &float_fx[1], sizeof(float_fx[0]) * (MAX_FLOAT_FX - 1));
        slot = MAX_FLOAT_FX - 1;
    }
    else float_fx_n++;
    float_fx[slot].gx = gx;
    float_fx[slot].gy = gy;
    my_strcpy(float_fx[slot].text, txt, sizeof(float_fx[slot].text));
    float_fx[slot].r = r; float_fx[slot].g = g; float_fx[slot].b = b;
    float_fx[slot].start = now;
    float_fx[slot].expire = now + 720;
}

static void track_combat_fx(void)
{
    int i;
    char buf[16];
    Uint32 now = SDL_GetTicks();

    /* Expire old effects */
    for (i = 0; i < float_fx_n; )
    {
        if (now >= float_fx[i].expire)
        {
            float_fx[i] = float_fx[--float_fx_n];
        }
        else i++;
    }
    for (i = 0; i < proj_fx_count; )
    {
        if (now >= proj_fx[i].expire)
        {
            proj_fx[i] = proj_fx[--proj_fx_count];
        }
        else i++;
    }

    if (!character_dungeon) return;

    if (prev_track_dun != (dun_level * 100 + dungeon_type))
    {
        prev_track_dun = dun_level * 100 + dungeon_type;
        prev_py_chp = p_ptr->chp;
        memset(prev_mon_ridx, 0, sizeof(prev_mon_ridx));
        for (i = 1; i < m_max && i < 1024; i++)
        {
            if (m_list[i].r_idx)
            {
                prev_mon_ridx[i] = m_list[i].r_idx;
                prev_mon_hp[i] = m_list[i].hp;
                prev_mon_fx[i] = m_list[i].fx;
                prev_mon_fy[i] = m_list[i].fy;
            }
        }
        return;
    }

    if (prev_py_chp >= 0 && p_ptr->chp != prev_py_chp)
    {
        int diff = p_ptr->chp - prev_py_chp;
        if (diff < 0)
        {
            sprintf(buf, "%d", diff);
            spawn_float_fx(px, py, buf, 255, 80, 80);
        }
        else if (diff >= 5)
        {
            sprintf(buf, "+%d", diff);
            spawn_float_fx(px, py, buf, 90, 255, 130);
        }
        prev_py_chp = p_ptr->chp;
    }

    for (i = 1; i < m_max && i < 1024; i++)
    {
        monster_type *m = &m_list[i];
        if (m->r_idx)
        {
            if (prev_mon_ridx[i] == m->r_idx && m->ml && m->hp < prev_mon_hp[i])
            {
                sprintf(buf, "-%d", prev_mon_hp[i] - m->hp);
                spawn_float_fx(m->fx, m->fy, buf, 255, 225, 80);
            }
            prev_mon_ridx[i] = m->r_idx;
            prev_mon_hp[i] = m->hp;
            prev_mon_fx[i] = m->fx;
            prev_mon_fy[i] = m->fy;
        }
        else if (prev_mon_ridx[i] != 0)
        {
            if (ABS(prev_mon_fx[i] - px) <= 12 && ABS(prev_mon_fy[i] - py) <= 12)
                spawn_float_fx(prev_mon_fx[i], prev_mon_fy[i], "KILL!", 255, 170, 50);
            prev_mon_ridx[i] = 0;
        }
    }
}

/* ========================================================================= */
/* Zero-Oscillation BFS Auto-Explore & Auto-Travel                           */
/* ========================================================================= */
static void stop_auto_move(void)
{
    auto_mode = AUTO_NONE;
    auto_stuck = 0;
    auto_last_px = -1;
    auto_last_py = -1;
    auto_prev_px = -1;
    auto_prev_py = -1;
}

static void auto_vis_sync_level(void)
{
    if (auto_vis_dun != dun_level || auto_vis_type != dungeon_type || auto_vis_town != p_ptr->town_num)
    {
        memset(auto_visited, 0, sizeof(auto_visited));
        auto_vis_dun = dun_level;
        auto_vis_type = dungeon_type;
        auto_vis_town = p_ptr->town_num;
    }
}

static void auto_mark_visited(int gx, int gy)
{
    if (gx >= 0 && gx < MAX_WID && gy >= 0 && gy < MAX_HGT)
        auto_visited[gy * MAX_WID + gx] = 1;
}

static int auto_is_visited(int gx, int gy)
{
    if (gx < 0 || gx >= MAX_WID || gy < 0 || gy >= MAX_HGT) return 1;
    return auto_visited[gy * MAX_WID + gx];
}

static int auto_grid_walkable(int gx, int gy, int allow_target, int tx, int ty)
{
    cave_type *c_ptr;
    feature_type *f_ptr;
    if (!in_bounds(gy, gx)) return 0;
    if (gx == px && gy == py) return 1;
    c_ptr = &cave[gy][gx];
    if (!(c_ptr->info & (CAVE_MARK | CAVE_VIEW))) return 0;
    f_ptr = &f_info[c_ptr->feat];
    if (allow_target && gx == tx && gy == ty)
    {
        if (have_flag(f_ptr->flags, FF_MOVE) || have_flag(f_ptr->flags, FF_OPEN) ||
            have_flag(f_ptr->flags, FF_STORE) || have_flag(f_ptr->flags, FF_STAIRS))
            return 1;
    }
    /* Avoid known traps, lava, deep water, waste */
    if (have_flag(f_ptr->flags, FF_TRAP) && !have_flag(f_ptr->flags, FF_SECRET)) return 0;
    if (have_flag(f_ptr->flags, FF_LAVA) || have_flag(f_ptr->flags, FF_ACID)) return 0;
    if (have_flag(f_ptr->flags, FF_WATER) && have_flag(f_ptr->flags, FF_DEEP)) return 0;
    /* Passable floor or closed door */
    if (have_flag(f_ptr->flags, FF_MOVE)) return 1;
    if (have_flag(f_ptr->flags, FF_OPEN) && !have_flag(f_ptr->flags, FF_SECRET)) return 1;
    return 0;
}

/* Cardinal-only frontier check (eliminates diagonal corner rock oscillation!) */
static int auto_grid_is_explore_goal(int gx, int gy)
{
    static const int cdx[4] = { 0, 0, -1, 1 };
    static const int cdy[4] = { -1, 1, 0, 0 };
    int i;
    cave_type *c_ptr;
    if (gx == px && gy == py) return 0;
    if (auto_is_visited(gx, gy)) return 0;
    c_ptr = &cave[gy][gx];
    /* Unvisited closed door or floor item is a direct goal */
    if (have_flag(f_info[c_ptr->feat].flags, FF_OPEN) &&
        !have_flag(f_info[c_ptr->feat].flags, FF_SECRET))
        return 1;
    if (c_ptr->o_idx && (c_ptr->info & (CAVE_MARK | CAVE_VIEW)))
        return 1;
    /* Cardinal neighbor is completely unexplored */
    for (i = 0; i < 4; i++)
    {
        int nx = gx + cdx[i], ny = gy + cdy[i];
        if (!in_bounds(ny, nx)) continue;
        if (!(cave[ny][nx].info & (CAVE_MARK | CAVE_VIEW))) return 1;
    }
    return 0;
}

static int auto_danger_present(void)
{
    int i;
    for (i = 1; i < m_max; i++)
    {
        monster_type *m = &m_list[i];
        if (m->r_idx && m->ml && is_hostile(m))
            return 1;
    }
    if (p_ptr->blind || p_ptr->confused || p_ptr->poisoned || p_ptr->cut || p_ptr->afraid)
        return 1;
    if (p_ptr->mhp > 0 && p_ptr->chp * 3 < p_ptr->mhp)
        return 1;
    return 0;
}

static char bfs_compute_next_dir(int mode, int tx, int ty, int *need_open_out)
{
    static short qx[MAX_HGT * MAX_WID];
    static short qy[MAX_HGT * MAX_WID];
    static char  first_dir[MAX_HGT * MAX_WID];
    static byte  seen[MAX_HGT * MAX_WID];
    static const int ddx[8]  = {  0,  0, -1,  1, -1,  1, -1,  1 };
    static const int ddy[8]  = { -1,  1,  0,  0, -1, -1,  1,  1 };
    static const char dch[8] = { '8', '2', '4', '6', '7', '9', '1', '3' };
    int head = 0, tail = 0;
    int start_idx;

    *need_open_out = 0;
    if (!in_bounds(py, px)) return 0;
    memset(seen, 0, sizeof(seen));

    start_idx = py * MAX_WID + px;
    seen[start_idx] = 1;
    first_dir[start_idx] = 0;
    qx[tail] = (short)px;
    qy[tail] = (short)py;
    tail++;

    while (head < tail)
    {
        int cx = qx[head], cy = qy[head];
        char fdir = first_dir[cy * MAX_WID + cx];
        int i;
        head++;

        if (head > 1)
        {
            if (mode == AUTO_TRAVEL && cx == tx && cy == ty)
                return fdir;
            if (mode == AUTO_EXPLORE && auto_grid_is_explore_goal(cx, cy))
                return fdir;
        }

        for (i = 0; i < 8; i++)
        {
            int nx = cx + ddx[i], ny = cy + ddy[i];
            int nidx;
            if (!auto_grid_walkable(nx, ny, (mode == AUTO_TRAVEL), tx, ty)) continue;
            nidx = ny * MAX_WID + nx;
            if (seen[nidx]) continue;
            seen[nidx] = 1;
            first_dir[nidx] = (fdir != 0) ? fdir : dch[i];
            qx[tail] = (short)nx;
            qy[tail] = (short)ny;
            tail++;
            if (tail >= MAX_HGT * MAX_WID) break;
        }
    }
    return 0;
}

static void start_auto_explore(void)
{
    if (!character_dungeon || p_ptr->wild_mode) return;
    if (auto_danger_present())
    {
        msg_print("Danger nearby! Auto-explore aborted.");
        sfx_trigger(SOUND_WARN);
        return;
    }
    auto_vis_sync_level();
    auto_mark_visited(px, py);
    auto_mode = AUTO_EXPLORE;
    auto_stuck = 0;
    auto_last_px = -1; auto_last_py = -1;
    auto_prev_px = -1; auto_prev_py = -1;
    auto_last_ms = 0;
}

static void start_auto_travel(int tx, int ty)
{
    if (!character_dungeon || p_ptr->wild_mode) return;
    if (auto_danger_present())
    {
        msg_print("Danger nearby! Travel aborted.");
        sfx_trigger(SOUND_WARN);
        return;
    }
    auto_vis_sync_level();
    auto_mode = AUTO_TRAVEL;
    auto_tx = tx;
    auto_ty = ty;
    auto_stuck = 0;
    auto_last_px = -1; auto_last_py = -1;
    auto_prev_px = -1; auto_prev_py = -1;
    auto_last_ms = 0;
}

static void auto_step_tick(void)
{
    Uint32 now = SDL_GetTicks();
    char dir;
    int need_open = 0;
    int dx = 0, dy = 0;

    if (auto_mode == AUTO_NONE) return;
    if (rf_ui != RF_UI_NONE || rf_in_text_screen() || !inkey_flag)
    {
        stop_auto_move();
        return;
    }
    if (now - auto_last_ms < 28) return;
    auto_last_ms = now;

    if (auto_danger_present())
    {
        stop_auto_move();
        return;
    }
    auto_vis_sync_level();
    auto_mark_visited(px, py);

    /* Stop if we reached travel goal */
    if (auto_mode == AUTO_TRAVEL && px == auto_tx && py == auto_ty)
    {
        stop_auto_move();
        return;
    }
    /* Stop if we stepped onto a floor item during explore */
    if (auto_mode == AUTO_EXPLORE && cave[py][px].o_idx && (px != auto_last_px || py != auto_last_py))
    {
        stop_auto_move();
        return;
    }
    /* 2-step oscillation guard */
    if (px == auto_prev_px && py == auto_prev_py && auto_last_px >= 0)
    {
        stop_auto_move();
        return;
    }
    if (px == auto_last_px && py == auto_last_py)
    {
        auto_stuck++;
        if (auto_stuck >= 3)
        {
            stop_auto_move();
            return;
        }
    }
    else
    {
        auto_prev_px = auto_last_px;
        auto_prev_py = auto_last_py;
        auto_last_px = px;
        auto_last_py = py;
        auto_stuck = 0;
    }

    dir = bfs_compute_next_dir(auto_mode, auto_tx, auto_ty, &need_open);
    if (!dir)
    {
        if (auto_mode == AUTO_EXPLORE)
            msg_print("Level fully explored!");
        stop_auto_move();
        return;
    }
    if (dir == '7' || dir == '4' || dir == '1') dx = -1;
    if (dir == '9' || dir == '6' || dir == '3') dx =  1;
    if (dir == '7' || dir == '8' || dir == '9') dy = -1;
    if (dir == '1' || dir == '2' || dir == '3') dy =  1;
    if (in_bounds(py + dy, px + dx) &&
        have_flag(f_info[cave[py + dy][px + dx].feat].flags, FF_OPEN) &&
        !have_flag(f_info[cave[py + dy][px + dx].feat].flags, FF_SECRET))
    {
        (void)Term_keypress('o');
        (void)Term_keypress(dir);
    }
    else
    {
        (void)Term_keypress(dir);
    }
}

/* ========================================================================= */
/* Quick-Action Wheel (Hold Y) Helpers                                       */
/* ========================================================================= */
static int wheel_find_pack_slot(const wheel_slot_t *ws, int *count_out)
{
    int s, total = 0, first_slot = 0;
    char o_name[80];
    if (count_out) *count_out = 0;
    if (ws->kind != WHEEL_ITEM) return 0;
    for (s = 1; s <= pack_max(); s++)
    {
        obj_ptr o = pack_obj(s);
        int ok = 0;
        if (!o) continue;
        if (ws->tval != 0 && o->tval != ws->tval) continue;
        if (ws->match[0] == '\0') ok = 1;
        else
        {
            char low[80];
            int k;
            object_desc(o_name, o, OD_NAME_ONLY | OD_OMIT_PREFIX);
            for (k = 0; o_name[k] && k < 79; k++)
                low[k] = (char)tolower((unsigned char)o_name[k]);
            low[k] = '\0';
            if (strstr(low, ws->match)) ok = 1;
        }
        if (ok)
        {
            total += o->number;
            if (!first_slot) first_slot = s;
        }
    }
    if (count_out) *count_out = total;
    return first_slot;
}

static void wheel_fire_slot(int idx)
{
    const wheel_slot_t *ws;
    if (idx < 0 || idx >= 4) return;
    ws = &wheel_slots[idx];
    if (ws->kind == WHEEL_CMD)
    {
        if (ws->cmd_ch == 'R')
        {
            (void)Term_keypress('R');
            (void)Term_keypress('*');
            (void)Term_keypress('\r');
        }
        else if (ws->cmd_ch > 0)
        {
            (void)Term_keypress(ws->cmd_ch);
        }
        return;
    }
    if (ws->kind == WHEEL_SPELL)
    {
        if (ws->cmd_ch > 0) (void)Term_keypress(ws->cmd_ch);
        if (ws->tval > 0)   (void)Term_keypress(ws->tval);
        if (ws->match[0])   (void)Term_keypress((unsigned char)ws->match[0]);
        return;
    }
    /* WHEEL_ITEM: locate in pack and trigger command + slot label */
    {
        int cnt = 0;
        int slot = wheel_find_pack_slot(ws, &cnt);
        if (slot > 0 && slot <= 26)
        {
            char lab = (char)('a' + slot - 1);
            (void)Term_keypress(ws->cmd_ch);
            (void)Term_keypress(lab);
        }
        else
        {
            msg_format("No %s in pack.", ws->label);
            sfx_trigger(SOUND_FAIL);
        }
    }
}

/* ========================================================================= */
/* 2.5D Dungeon & Entity Renderer (DCSS 32x32 & Adam Bolt 16x16)             */
/* ========================================================================= */
static void compute_tile_lighting(int gx, int gy, int seen, int glow, int lite,
                                  Uint8 *mr, Uint8 *mg, Uint8 *mb)
{
    int dx = gx - px, dy = gy - py;
    int d2 = dx * dx + dy * dy;
    int rad = (p_ptr->cur_lite > 0) ? p_ptr->cur_lite : 1;
    int r2 = (rad + 1) * (rad + 1);
    int r = 130, g = 140, b = 175; /* Cool moonlight/ambient for memorized fog */

    if (!seen)
    {
        *mr = 105; *mg = 115; *mb = 148;
        return;
    }

    /* Smooth radial warm amber torchlight near player */
    if (d2 <= r2)
    {
        int fall = (d2 * 100) / (r2 + 1);
        int warm = 100 - fall;
        r = 215 + (40 * warm) / 100;
        g = 200 + (45 * warm) / 100;
        b = 175 + (35 * warm) / 100;
    }
    else if (glow || lite)
    {
        r = 215; g = 218; b = 228;
    }
    else
    {
        r = 165; g = 172; b = 195;
    }

    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    *mr = (Uint8)r; *mg = (Uint8)g; *mb = (Uint8)b;
}

static int resolve_dcss_feat(int fidx, int gx, int gy, int biome)
{
    int tid = (fidx >= 0 && fidx < MAX_DCSS_FEAT) ? dcss_feat[fidx] : -3;
    int h = ((gx * 37) ^ (gy * 73)) & 1;
    const dcss_biome_t *bm = &dcss_biomes[biome];
    if (tid == -2) return h ? bm->wall1 : bm->wall0;
    if (tid == -3) return h ? bm->floor1 : bm->floor0;
    if (tid == -4) return bm->perm_wall;
    return tid;
}

static int resolve_dcss_obj(const object_type *o_ptr)
{
    if (!o_ptr) return 0;
    if (o_ptr->k_idx > 0 && o_ptr->k_idx < MAX_DCSS_KIND && dcss_kind_tile[o_ptr->k_idx] > 0)
        return dcss_kind_tile[o_ptr->k_idx];
    if (dcss_tval_tile[o_ptr->tval] > 0)
        return dcss_tval_tile[o_ptr->tval];
    return dcss_ui_sword;
}

static void render_25d_map(void)
{
    static const int tw_table[ZOOM_COUNT] = { 26, 20, 14 };
    int tw = tw_table[rf_zoom];
    int th = tw * 2; /* Physically square on 320x480 IPS! */
    int cols_vis = (RF_W / tw) + 3;
    int rows_vis = (MAP_H / th) + 3;
    int cx = px, cy = py;
    int biome = current_dcss_biome();
    int use_dcss = (rf_view == VIEW_DCSS && dcss_loaded);
    int x0, y0, gx, gy, i;
    int ox, oy;
    SDL_Rect clip;
    Uint32 now = SDL_GetTicks();

    abolt_fill_mon_gaps_once();
    track_combat_fx();

    /* Center on target/look cursor if targeting */
    if (!inkey_flag && target_who < 0 && in_bounds(target_row, target_col))
    {
        cx = target_col;
        cy = target_row;
    }

    clip.x = 0; clip.y = MAP_Y0; clip.w = RF_W; clip.h = MAP_H;
    SDL_RenderSetClipRect(sdl_ren, &clip);
    fill_rect(0, MAP_Y0, RF_W, MAP_H, 8, 10, 16, 255);

    x0 = cx - cols_vis / 2;
    y0 = cy - rows_vis / 2;
    ox = (RF_W - tw) / 2 - (cx - x0) * tw;
    oy = MAP_Y0 + (MAP_H - th) / 2 - (cy - y0) * th;

    /* Painter's order: draw row by row from top to bottom so 1.28x tall sprites overlap cleanly! */
    for (gy = y0; gy <= y0 + rows_vis; gy++)
    {
        int py_scr = oy + (gy - y0) * th;
        for (gx = x0; gx <= x0 + cols_vis; gx++)
        {
            int px_scr = ox + (gx - x0) * tw;
            cave_type *c_ptr;
            int fidx, seen, glow, lite;
            Uint8 mr, mg, mb;

            if (!in_bounds2(gy, gx)) continue;
            c_ptr = &cave[gy][gx];
            if (!p_ptr->wild_mode && !(c_ptr->info & (CAVE_MARK | CAVE_VIEW))) continue;
            if (p_ptr->wild_mode && !(c_ptr->info & (CAVE_MARK | CAVE_VIEW))) continue;

            fidx = get_feat_mimic(c_ptr);
            if (fidx < 0 || fidx >= max_f_idx) fidx = c_ptr->feat;
            seen = (c_ptr->info & CAVE_VIEW) ? 1 : 0;
            glow = (c_ptr->info & CAVE_GLOW) ? 1 : 0;
            lite = (c_ptr->info & (CAVE_LITE | CAVE_MNLT)) ? 1 : 0;
            if (p_ptr->wild_mode)
            {
                if (is_daytime()) { mr = 245; mg = 248; mb = 238; }
                else              { mr = 148; mg = 165; mb = 210; }
                if (!seen)        { mr = (Uint8)((mr * 72) / 100); mg = (Uint8)((mg * 74) / 100); mb = (Uint8)((mb * 82) / 100); }
            }
            else
            {
                compute_tile_lighting(gx, gy, seen, glow, lite, &mr, &mg, &mb);
            }

            /* 1. Terrain floor / wall */
            if (use_dcss)
            {
                int ftid = resolve_dcss_feat(fidx, gx, gy, biome);
                /* Draw floor beneath doors/stairs/traps/shops/trees for clean alpha compositing */
                if (ftid > 0 && !have_flag(f_info[fidx].flags, FF_WALL) &&
                    !have_flag(f_info[fidx].flags, FF_WATER) &&
                    !have_flag(f_info[fidx].flags, FF_LAVA))
                {
                    int floor_bg = resolve_dcss_feat(1, gx, gy, biome);
                    if (floor_bg > 0 && floor_bg != ftid)
                        blit_dcss_tile(floor_bg, px_scr, py_scr, tw, th, mr, mg, mb);
                }
                if (ftid > 0)
                    blit_dcss_tile(ftid, px_scr, py_scr, tw, th, mr, mg, mb);
            }
            else
            {
                /* Adam Bolt 16x16 terrain */
                if (fidx >= 0 && fidx < MAX_DCSS_FEAT && abolt_feat[fidx].ok)
                    blit_abolt_tile(abolt_feat[fidx].row, abolt_feat[fidx].col, px_scr, py_scr, tw, th, mr, mg, mb);
                else if (abolt_feat[1].ok)
                    blit_abolt_tile(abolt_feat[1].row, abolt_feat[1].col, px_scr, py_scr, tw, th, mr, mg, mb);
            }

            /* Subtle 2.5D south-edge drop shadow below walls onto floor */
            if (!have_flag(f_info[fidx].flags, FF_WALL) && in_bounds(gy - 1, gx) &&
                have_flag(f_info[cave[gy - 1][gx].feat].flags, FF_WALL))
            {
                fill_rect(px_scr, py_scr, tw, 5, 0, 0, 0, 72);
            }

            /* 2. Floor Object */
            if (c_ptr->o_idx > 0 && (seen || (c_ptr->info & CAVE_MARK)))
            {
                object_type *o_ptr = &o_list[c_ptr->o_idx];
                if (o_ptr->k_idx && (o_ptr->marked & OM_FOUND))
                {
                    int ow = (tw * 78) / 100;
                    int oh = (th * 78) / 100;
                    int odx = px_scr + (tw - ow) / 2;
                    int ody = py_scr + th - oh - 2;
                    fill_rect(px_scr + 3, py_scr + th - 6, tw - 6, 4, 0, 0, 0, 90);
                    if (use_dcss)
                        blit_dcss_tile(resolve_dcss_obj(o_ptr), odx, ody, ow, oh, mr, mg, mb);
                    else if (o_ptr->tval < 128 && o_ptr->sval < 64 && abolt_item[o_ptr->tval][o_ptr->sval].ok)
                        blit_abolt_tile(abolt_item[o_ptr->tval][o_ptr->sval].row,
                                        abolt_item[o_ptr->tval][o_ptr->sval].col, odx, ody, ow, oh, mr, mg, mb);
                    else if (o_ptr->tval < 128 && abolt_tval_def[o_ptr->tval].ok)
                        blit_abolt_tile(abolt_tval_def[o_ptr->tval].row,
                                        abolt_tval_def[o_ptr->tval].col, odx, ody, ow, oh, mr, mg, mb);
                    else if (dcss_loaded)
                        blit_dcss_tile(resolve_dcss_obj(o_ptr), odx, ody, ow, oh, mr, mg, mb);
                }
            }

            /* 3. Player Sprite (Live Monster-Race / Possessor / Mimic / Polymorph Sync!) */
            if (gx == px && gy == py)
            {
                int sp_h = (th * 116) / 100;
                int sp_y = py_scr + th - sp_h;
                int is_shifted = (p_ptr->current_r_idx > 0 || p_ptr->mimic_form != MIMIC_NONE);
                /* Soft ground shadow + golden/emerald hero ring so hero is always unmistakable */
                fill_rect(px_scr + 2, py_scr + th - 7, tw - 4, 6, 0, 0, 0, 130);
                draw_box(px_scr + 1, py_scr + th - 8, tw - 2, 7,
                         is_shifted ? 90 : 240, is_shifted ? 245 : 200, is_shifted ? 175 : 80, 170);
                if (use_dcss)
                {
                    blit_dcss_tile(resolve_hero_dcss_tile(), px_scr, sp_y, tw, sp_h, 255, 255, 255);
                }
                else
                {
                    abolt_rc_t hrc;
                    if (resolve_hero_abolt_rc(&hrc))
                        blit_abolt_tile(hrc.row, hrc.col, px_scr, sp_y, tw, sp_h, 255, 255, 255);
                    else if (dcss_loaded)
                        blit_dcss_tile(resolve_hero_dcss_tile(), px_scr, sp_y, tw, sp_h, 255, 255, 255);
                }
            }

            /* 4. Visible Monster Sprite */
            if (c_ptr->m_idx > 0)
            {
                monster_type *m = &m_list[c_ptr->m_idx];
                if (m->r_idx && m->ml)
                {
                    int ridx = (m->ap_r_idx > 0 && m->ap_r_idx < MAX_DCSS_MON) ? m->ap_r_idx : m->r_idx;
                    monster_race *r_ptr = &r_info[ridx];
                    int is_uniq = (r_ptr->flags1 & RF1_UNIQUE) ? 1 : 0;
                    int is_tall = (ridx < MAX_DCSS_MON && dcss_mon_tall[ridx]) ? 1 : 0;
                    int sp_w = is_tall ? ((tw * 112) / 100) : tw;
                    int sp_h = is_tall ? ((th * 128) / 100) : ((th * 108) / 100);
                    int sp_x = px_scr - (sp_w - tw) / 2;
                    int sp_y = py_scr + th - sp_h;
                    Uint8 mmr = seen ? 255 : 190, mmg = seen ? 255 : 205, mmb = seen ? 255 : 235;

                    /* Grounded shadow */
                    fill_rect(px_scr + 2, py_scr + th - 6, tw - 4, 5, 0, 0, 0, 125);
                    /* Unique gold halo / Pet cyan halo */
                    if (is_uniq)
                        draw_box(sp_x, sp_y, sp_w, sp_h, 255, 210, 60, 180);
                    else if (is_pet(m) || is_friendly(m))
                        draw_box(px_scr + 1, py_scr + th - 8, tw - 2, 7, 80, 230, 180, 180);

                    if (use_dcss)
                    {
                        int mtid = (ridx < MAX_DCSS_MON && dcss_mon_tile[ridx] > 0) ? dcss_mon_tile[ridx] : dcss_ui_frog;
                        blit_dcss_tile(mtid, sp_x, sp_y, sp_w, sp_h, mmr, mmg, mmb);
                    }
                    else if (ridx < MAX_DCSS_MON && abolt_mon[ridx].ok)
                    {
                        blit_abolt_tile(abolt_mon[ridx].row, abolt_mon[ridx].col, sp_x, sp_y, sp_w, sp_h, mmr, mmg, mmb);
                    }
                    else if (dcss_loaded)
                    {
                        int mtid = (ridx < MAX_DCSS_MON && dcss_mon_tile[ridx] > 0) ? dcss_mon_tile[ridx] : dcss_ui_frog;
                        blit_dcss_tile(mtid, sp_x, sp_y, sp_w, sp_h, mmr, mmg, mmb);
                    }

                    /* Status Pips (z = sleep, ! = fear, ? = confused, * = stunned) */
                    if (MON_CSLEEP(m) || MON_MONFEAR(m) || MON_CONFUSED(m) || MON_STUNNED(m))
                    {
                        const char *pip = "z";
                        Uint8 pr = 95, pg = 195, pb = 255;
                        if (MON_MONFEAR(m))       { pip = "!"; pr = 255; pg = 230; pb = 70;  }
                        else if (MON_STUNNED(m))  { pip = "*"; pr = 255; pg = 155; pb = 60;  }
                        else if (MON_CONFUSED(m)) { pip = "?"; pr = 240; pg = 110; pb = 255; }
                        fill_rect(sp_x + sp_w - 8, sp_y, 8, 16, 12, 16, 26, 215);
                        hud_text_sm(sp_x + sp_w - 7, sp_y, pr, pg, pb, pip, 1);
                    }

                    /* Monster HP Bar when injured */
                    if (m->maxhp > 0 && m->hp < m->maxhp)
                    {
                        int bw = tw - 2;
                        int fill = (bw * m->hp) / m->maxhp;
                        Uint8 hg = (m->hp * 3 < m->maxhp) ? 50 :
                                   (m->hp * 2 < m->maxhp) ? 185 : 225;
                        if (fill < 1 && m->hp > 0) fill = 1;
                        fill_rect(px_scr + 1, py_scr + th - 5, bw, 4, 18, 18, 22, 225);
                        fill_rect(px_scr + 1, py_scr + th - 5, fill, 4, 240, hg, 40, 255);
                    }
                }
            }

            /* 5. Target Reticle */
            if ((target_who > 0 && m_list[target_who].fx == gx && m_list[target_who].fy == gy) ||
                (!inkey_flag && target_who < 0 && target_col == gx && target_row == gy))
            {
                draw_box(px_scr, py_scr, tw, th, 255, 240, 80, 230);
            }

            /* 6. 3-Layer Glowing Spell Bolts / Elemental Orbs */
            for (i = 0; i < proj_fx_count; i++)
            {
                if (proj_fx[i].gx == gx && proj_fx[i].gy == gy && now < proj_fx[i].expire)
                {
                    SDL_Color sc = rgb_from_attr(proj_fx[i].attr);
                    int mx = px_scr + tw / 2;
                    int my = py_scr + th / 2;
                    char pch = proj_fx[i].ch;
                    if (pch == '-' || pch == '|' || pch == '/' || pch == '\\')
                    {
                        fill_rect(mx - 6, my - 10, 12, 20, sc.r, sc.g, sc.b, 85);
                        if (pch == '|')      fill_rect(mx - 2, my - 12, 4, 24, sc.r, sc.g, sc.b, 235);
                        else if (pch == '-') fill_rect(mx - 8, my - 3, 16, 6, sc.r, sc.g, sc.b, 235);
                        else                 fill_rect(mx - 5, my - 8, 10, 16, sc.r, sc.g, sc.b, 225);
                        fill_rect(mx - 2, my - 4, 4, 8, 255, 255, 255, 240);
                    }
                    else
                    {
                        fill_rect(mx - 9, my - 16, 18, 32, sc.r, sc.g, sc.b, 70);
                        fill_rect(mx - 5, my - 10, 10, 20, sc.r, sc.g, sc.b, 170);
                        fill_rect(mx - 3, my - 5,   6, 10, 255, 255, 255, 240);
                    }
                    break;
                }
            }

            /* 7. Floating Damage / Heal / Kill Numbers */
            for (i = 0; i < float_fx_n; i++)
            {
                if (float_fx[i].gx == gx && float_fx[i].gy == gy && now < float_fx[i].expire)
                {
                    int el = (int)(now - float_fx[i].start);
                    int rise = (el * 28) / 720;
                    int ftx = px_scr + tw / 2 - ((int)strlen(float_fx[i].text) * hud_cw) / 2;
                    int fty = py_scr - 8 - rise;
                    if (fty < MAP_Y0 + 2) fty = MAP_Y0 + 2;
                    hud_text_sm(ftx + 1, fty + 2, 8, 8, 12, float_fx[i].text, 10);
                    hud_text_sm(ftx, fty, float_fx[i].r, float_fx[i].g, float_fx[i].b, float_fx[i].text, 10);
                }
            }
        }
    }

    SDL_RenderSetClipRect(sdl_ren, NULL);
}

/* ========================================================================= */
/* Top-Right Live Tactical Minimap + Target Banner + Low-HP Vignette         */
/* ========================================================================= */
static void render_minimap(void)
{
    int mw = 74, mh = 112;
    int mx = RF_W - mw - 4;
    int my = MAP_Y0 + 4;
    int rad_x = 18, rad_y = 26;
    int gx, gy;

    if (!rf_minimap || !character_dungeon) return;

    fill_rect(mx, my, mw, mh, 8, 12, 22, 198);
    draw_box(mx, my, mw, mh, 165, 145, 85, 235);

    for (gy = py - rad_y; gy <= py + rad_y; gy++)
    {
        for (gx = px - rad_x; gx <= px + rad_x; gx++)
        {
            cave_type *c_ptr;
            feature_type *f_ptr;
            int px0, py0;

            if (!in_bounds2(gy, gx)) continue;
            c_ptr = &cave[gy][gx];
            if (!(c_ptr->info & (CAVE_MARK | CAVE_VIEW))) continue;

            px0 = mx + 2 + (gx - (px - rad_x)) * 2;
            py0 = my + 2 + (gy - (py - rad_y)) * 2;
            if (px0 >= mx + mw - 2 || py0 >= my + mh - 2) continue;

            f_ptr = &f_info[get_feat_mimic(c_ptr)];
            if (gx == px && gy == py)
                fill_rect(px0, py0, 2, 4, 80, 255, 110, 255);
            else if (c_ptr->m_idx > 0 && m_list[c_ptr->m_idx].ml)
                fill_rect(px0, py0, 2, 2, 255, 65, 65, 255);
            else if (have_flag(f_ptr->flags, FF_STAIRS) || have_flag(f_ptr->flags, FF_ENTRANCE) ||
                     have_flag(f_ptr->flags, FF_QUEST_ENTER))
                fill_rect(px0, py0, 2, 2, 70, 235, 255, 255);
            else if (have_flag(f_ptr->flags, FF_STORE) || have_flag(f_ptr->flags, FF_BLDG))
                fill_rect(px0, py0, 2, 2, 245, 195, 65, 255);
            else if (have_flag(f_ptr->flags, FF_DOOR))
                fill_rect(px0, py0, 2, 2, 210, 145, 65, 255);
            else if (have_flag(f_ptr->flags, FF_WALL))
                fill_rect(px0, py0, 2, 2, 145, 155, 175, 255);
            else if (c_ptr->o_idx > 0 && (o_list[c_ptr->o_idx].marked & OM_FOUND))
                fill_rect(px0, py0, 2, 2, 235, 170, 255, 255);
            else if (c_ptr->info & CAVE_VIEW)
                fill_rect(px0, py0, 2, 2, 62, 76, 98, 255);
            else
                fill_rect(px0, py0, 2, 2, 34, 42, 58, 255);
        }
    }
}

static void render_map_alerts_and_target(void)
{
    int m_idx = 0;

    /* 1. Low-HP Crimson Vignette Pulse (< 30% HP) */
    if (p_ptr->mhp > 0 && p_ptr->chp * 10 < p_ptr->mhp * 3)
    {
        Uint8 pulse = (Uint8)(110 + ((SDL_GetTicks() / 6) % 110));
        draw_box(0, MAP_Y0, RF_W, MAP_H, 235, 35, 45, pulse);
        draw_box(2, MAP_Y0 + 2, RF_W - 4, MAP_H - 4, 185, 20, 30, (Uint8)(pulse / 2));
    }

    /* 2. Target or Tracked / Adjacent Hostile Monster Banner */
    if (target_who > 0 && m_list[target_who].r_idx && m_list[target_who].ml)
        m_idx = target_who;
    else if (p_ptr->health_who > 0 && m_list[p_ptr->health_who].r_idx && m_list[p_ptr->health_who].ml)
        m_idx = p_ptr->health_who;
    else
    {
        static const int ddx[8] = { 0, 0, -1, 1, -1, 1, -1, 1 };
        static const int ddy[8] = { -1, 1, 0, 0, -1, -1, 1, 1 };
        int i;
        for (i = 0; i < 8; i++)
        {
            int nx = px + ddx[i], ny = py + ddy[i];
            if (!in_bounds(ny, nx)) continue;
            if (cave[ny][nx].m_idx > 0 && m_list[cave[ny][nx].m_idx].ml &&
                is_hostile(&m_list[cave[ny][nx].m_idx]))
            {
                m_idx = cave[ny][nx].m_idx;
                break;
            }
        }
    }

    if (m_idx > 0)
    {
        monster_type *m = &m_list[m_idx];
        char mname[48];
        int bx = 6, by = RF_H - HUD_BOT_H - 38, bw = 186, bh = 34;
        int fill = (m->maxhp > 0) ? ((bw - 12) * m->hp) / m->maxhp : (bw - 12);
        if (fill < 1 && m->hp > 0) fill = 1;
        if (fill > bw - 12) fill = bw - 12;

        monster_desc(mname, m, MD_ASSUME_VISIBLE | MD_INDEF_HIDDEN);
        fill_rect(bx, by, bw, bh, 12, 16, 26, 218);
        draw_box(bx, by, bw, bh, 210, 140, 75, 230);
        hud_text_sm(bx + 6, by + 3, 250, 235, 195, mname, 28);
        fill_rect(bx + 6, by + 23, bw - 12, 6, 40, 16, 18, 255);
        fill_rect(bx + 6, by + 23, fill, 6,
                  (m->hp * 3 < m->maxhp) ? 245 : 230,
                  (m->hp * 3 < m->maxhp) ? 55 : 145, 45, 255);
    }

    render_location_banner();
}

/* ========================================================================= */
/* Top & Bottom HUD Bars (Live Message + HP/SP/AC/DLvl + Smart 'A' Pill)     */
/* ========================================================================= */
static void render_hud(void)
{
    char r0[160], msg[160], buf[96];
    const char *loc;
    const char *st_txt = "OK";
    Uint8 st_r = 140, st_g = 225, st_b = 165;
    smart_act_t act;
    int hp_w, sp_w;

    /* ---- Top Bar (Clean Message + Location/AC/Gold/Status) ---- */
    fill_rect(0, 0, RF_W, HUD_TOP_H, 11, 17, 26, 248);
    fill_rect(0, HUD_TOP_H - 2, RF_W, 2, 190, 155, 70, 230);

    extract_msg_area(r0, sizeof(r0));
    if (r0[0])
    {
        my_strcpy(msg, r0, sizeof(msg));
    }
    else if (msg_count() > 0)
    {
        msg_get_plain_text(0, msg, sizeof(msg));
    }
    else
    {
        sprintf(msg, "%s  Lv%d", player_name[0] ? player_name : "Hero", p_ptr->lev);
    }

    /* Line 1: Clean message (never overlaps status bar) */
    hud_text_sm(6, 4, 248, 248, 230, msg, 51);

    /* Line 2: Active modifier hint OR Location / AC / Gold / Color-coded Status */
    if (auto_mode != AUTO_NONE)
    {
        hud_text_sm(6, 28, 120, 245, 160,
                    (auto_mode == AUTO_EXPLORE) ? "AUTO-EXPLORING... (any button to stop)" : "AUTO-TRAVELING... (any button to stop)", 51);
    }
    else if (rf_l_down)
    {
        hud_text_sm(6, 28, 130, 215, 255, "HOLD L + D-PAD: 45-deg Diagonal (Up=NW R=NE Dn=SE L=SW)", 51);
    }
    else if (rf_r_down)
    {
        hud_text_sm(6, 28, 255, 215, 110, "HOLD R + D-PAD: Auto-Run  |  HOLD R + A: Auto-Explore", 51);
    }
    else
    {
        loc = map_name();
        if (!loc || !loc[0]) loc = dun_level ? format("DLvl %d", dun_level) : "Town";
        if (p_ptr->poisoned)      { st_txt = "POIS";   st_r = 110; st_g = 245; st_b = 95;  }
        else if (p_ptr->confused) { st_txt = "CONF";   st_r = 240; st_g = 125; st_b = 255; }
        else if (p_ptr->blind)    { st_txt = "BLIND";  st_r = 255; st_g = 140; st_b = 85;  }
        else if (p_ptr->afraid)   { st_txt = "FEAR";   st_r = 255; st_g = 230; st_b = 75;  }
        else if (p_ptr->cut)      { st_txt = "BLEED";  st_r = 255; st_g = 80;  st_b = 80;  }
        else if (p_ptr->food < PY_FOOD_ALERT) { st_txt = "HUNGRY"; st_r = 255; st_g = 190; st_b = 70; }
        else if (p_ptr->fast)     { st_txt = "HASTE";  st_r = 95;  st_g = 235; st_b = 255; }
        else if (p_ptr->slow)     { st_txt = "SLOW";   st_r = 235; st_g = 155; st_b = 95;  }

        sprintf(buf, "%-16.16s AC:%-3d Au:%-6ld", loc, p_ptr->ac + p_ptr->to_a, (long)p_ptr->au);
        hud_text_sm(6, 28, 175, 200, 225, buf, 41);
        hud_text_sm(268, 28, st_r, st_g, st_b, st_txt, 8);
    }

    /* ---- Bottom Bar (HP / SP Bars + Smart 'A' Context Pill) ---- */
    fill_rect(0, RF_H - HUD_BOT_H, RF_W, HUD_BOT_H, 11, 17, 26, 248);
    fill_rect(0, RF_H - HUD_BOT_H, RF_W, 2, 190, 155, 70, 230);

    /* HP Bar */
    hp_w = (p_ptr->mhp > 0) ? (102 * p_ptr->chp) / p_ptr->mhp : 0;
    if (hp_w < 0) hp_w = 0;
    if (hp_w > 102) hp_w = 102;
    fill_rect(6, RF_H - HUD_BOT_H + 6, 102, 18, 45, 18, 22, 255);
    fill_rect(6, RF_H - HUD_BOT_H + 6, hp_w, 18,
              (p_ptr->chp * 3 < p_ptr->mhp) ? 235 : 50,
              (p_ptr->chp * 3 < p_ptr->mhp) ? 45 : 190, 65, 255);
    draw_box(6, RF_H - HUD_BOT_H + 6, 102, 18, 95, 110, 125, 150);
    sprintf(buf, "HP %ld/%ld", (long)p_ptr->chp, (long)p_ptr->mhp);
    hud_text_sm(10, RF_H - HUD_BOT_H + 6, 255, 255, 255, buf, 16);

    /* SP Bar */
    sp_w = (p_ptr->msp > 0) ? (102 * p_ptr->csp) / p_ptr->msp : 0;
    if (sp_w < 0) sp_w = 0;
    if (sp_w > 102) sp_w = 102;
    fill_rect(6, RF_H - HUD_BOT_H + 29, 102, 18, 18, 26, 52, 255);
    fill_rect(6, RF_H - HUD_BOT_H + 29, sp_w, 18, 55, 125, 235, 255);
    draw_box(6, RF_H - HUD_BOT_H + 29, 102, 18, 95, 110, 125, 150);
    sprintf(buf, "SP %ld/%ld", (long)p_ptr->csp, (long)p_ptr->msp);
    hud_text_sm(10, RF_H - HUD_BOT_H + 29, 255, 255, 255, buf, 16);

    /* Smart Context 'A' Pill (top-center) */
    get_smart_action(&act);
    fill_rect(114, RF_H - HUD_BOT_H + 6, 98, 20, 28, 72, 54, 255);
    draw_box(114, RF_H - HUD_BOT_H + 6, 98, 20, 120, 225, 155, 235);
    hud_text_sm(120, RF_H - HUD_BOT_H + 7, 240, 255, 235, act.label, 15);

    /* Center-Bottom Vital: Level + Speed (or Hungry/Weak warning) */
    {
        int spd = p_ptr->pspeed - 110;
        if (p_ptr->food < PY_FOOD_ALERT)
        {
            sprintf(buf, "Lv%-2d %s", p_ptr->lev,
                    (p_ptr->food < PY_FOOD_WEAK) ? "WEAK!" : "HUNGRY");
            hud_text_sm(116, RF_H - HUD_BOT_H + 30, 255, 175, 70, buf, 16);
        }
        else if (spd != 0)
        {
            sprintf(buf, "Lv%-2d Spd%+d", p_ptr->lev, spd);
            hud_text_sm(116, RF_H - HUD_BOT_H + 30,
                        (spd > 0) ? 120 : 245, (spd > 0) ? 235 : 150, (spd > 0) ? 255 : 95, buf, 16);
        }
        else
        {
            sprintf(buf, "Lv%-2d Spd 0", p_ptr->lev);
            hud_text_sm(116, RF_H - HUD_BOT_H + 30, 185, 205, 225, buf, 16);
        }
    }

    /* Right Column Vitals: AC & Depth (top) + XP Progress Bar (bottom) */
    {
        int ac_tot = p_ptr->dis_ac + p_ptr->dis_to_a;
        int xp_pct = 100;
        int xp_w;
        if (p_ptr->lev < PY_MAX_LEVEL)
        {
            s32b cur_base = (p_ptr->lev > 1) ? (s32b)exp_requirement(p_ptr->lev - 1) : 0;
            s32b nxt_req  = (s32b)exp_requirement(p_ptr->lev);
            if (nxt_req > cur_base)
            {
                s32b num = p_ptr->exp - cur_base;
                if (num < 0) num = 0;
                xp_pct = (int)((num * 100L) / (nxt_req - cur_base));
                if (xp_pct > 100) xp_pct = 100;
            }
        }
        if (p_ptr->wild_mode)
            sprintf(buf, "AC:%-3d Wild", ac_tot);
        else if (dun_level > 0)
            sprintf(buf, "AC:%-3d %dft", ac_tot, dun_level * 50);
        else
            sprintf(buf, "AC:%-3d Town", ac_tot);
        hud_text_sm(218, RF_H - HUD_BOT_H + 7, 175, 225, 250, buf, 16);

        xp_w = (94 * xp_pct) / 100;
        if (xp_w < 0) xp_w = 0;
        if (xp_w > 94) xp_w = 94;
        fill_rect(218, RF_H - HUD_BOT_H + 29, 94, 18, 18, 36, 26, 255);
        fill_rect(218, RF_H - HUD_BOT_H + 29, xp_w, 18, 52, 165, 115, 255);
        draw_box(218, RF_H - HUD_BOT_H + 29, 94, 18, 95, 125, 110, 160);
        sprintf(buf, "XP %d%%", xp_pct);
        hud_text_sm(224, RF_H - HUD_BOT_H + 29, 235, 255, 240, buf, 14);
    }
}

/* ========================================================================= */
/* Overlay Menus, OSK, Compass, Overhead Map, Hold-Y Wheel & Help            */
/* ========================================================================= */
typedef struct { const char *lab; int ch; } rf_key_t;
static const rf_key_t rf_osk_rows[4][11] = {
    { {"1",'1'},{"2",'2'},{"3",'3'},{"4",'4'},{"5",'5'},{"6",'6'},{"7",'7'},{"8",'8'},{"9",'9'},{"0",'0'},{"<",-1} },
    { {"q",'q'},{"w",'w'},{"e",'e'},{"r",'r'},{"t",'t'},{"y",'y'},{"u",'u'},{"i",'i'},{"o",'o'},{"p",'p'},{"Ent",-2} },
    { {"a",'a'},{"s",'s'},{"d",'d'},{"f",'f'},{"g",'g'},{"h",'h'},{"j",'j'},{"k",'k'},{"l",'l'},{"-",'-'},{"+",'+'} },
    { {"Sh",-4},{"z",'z'},{"x",'x'},{"c",'c'},{"v",'v'},{"b",'b'},{"n",'n'},{"m",'m'},{".",'.'},{"Sp",-3},{"Cl",-5} },
};

typedef struct { char name[44]; int ch; bool ctrl; } rf_cmd_t;
typedef struct { const char *title; const rf_cmd_t *cmds; int n; } rf_cmd_page_t;

/* Decluttered Select: Explore & Hero Hub (no 8-way compass) */
static const rf_cmd_t rf_cmds_action[] = {
    { "Auto-Explore Level    (R+A)", ACT_AUTOEXP,   FALSE },
    { "Dungeon Map / Travel    (M)", ACT_OVERMAP,   FALSE },
    { "Character Sheet         (C)", ACT_CHARSHEET, FALSE },
    { "Monster Lore Card          ", ACT_MON_LORE,  FALSE },
    { "Message Log          Ctrl-P", ACT_MSGLOG,    FALSE },
    { "Rest until Healed      (R*)", ACT_REST_FULL, FALSE },
    { "Unified Gear (Inv/Eq)   (Y)", ACT_GEAR,      FALSE },
    { "Search Area             (s)", 's',           FALSE },
    { "Quest Status         Ctrl-Q", 'q',           TRUE  },
    { "Knowledge Browser       (~)", '~',           FALSE },
    { "Wait 1 Turn             (,)", ',',           FALSE },
};
static const int rf_n_action = (int)(sizeof rf_cmds_action / sizeof rf_cmds_action[0]);

/* X: Magic, Powers & Tactical */
static const rf_cmd_t rf_cmds_qmagic[] = {
    { "Cast Spell / Pray       (m)", ACT_SPELL,     FALSE },
    { "Racial / Class Powers   (U)", ACT_POWER,     FALSE },
    { "Monster Lore Card          ", ACT_MON_LORE,  FALSE },
    { "Look Around             (l)", 'l',           FALSE },
    { "Target Monster          (*)", '*',           FALSE },
    { "Fire Bow / Ammo         (f)", 'f',           FALSE },
    { "Aim Wand                (a)", 'a',           FALSE },
    { "Zap Rod                 (z)", 'z',           FALSE },
    { "Use Staff               (u)", 'u',           FALSE },
    { "Activate Equipment      (A)", 'A',           FALSE },
    { "Study New Spell         (G)", 'G',           FALSE },
    { "Pet Commands            (p)", 'p',           FALSE },
};
static const int rf_n_qmagic = (int)(sizeof rf_cmds_qmagic / sizeof rf_cmds_qmagic[0]);

/* Start: System & Display Menu (dynamic labels rebuilt on draw) */
static rf_cmd_t rf_cmds_sys[11];
static int rf_n_sys = 11;
static void rebuild_sys_menu(void)
{
    static const char *tmodes[3] = { "Auto 80-col", "60-col Bold", "80-col Wide" };
    sprintf(rf_cmds_sys[0].name, "View: %s", view_names[rf_view]);
    rf_cmds_sys[0].ch = ACT_VIEW;    rf_cmds_sys[0].ctrl = FALSE;
    sprintf(rf_cmds_sys[1].name, "Zoom: %s", zoom_names[rf_zoom]);
    rf_cmds_sys[1].ch = ACT_ZOOM;    rf_cmds_sys[1].ctrl = FALSE;
    sprintf(rf_cmds_sys[2].name, "Minimap: %s", rf_minimap ? "On" : "Off");
    rf_cmds_sys[2].ch = ACT_MINIMAP; rf_cmds_sys[2].ctrl = FALSE;
    sprintf(rf_cmds_sys[3].name, "Text Mode: %s", tmodes[rf_text_mode % 3]);
    rf_cmds_sys[3].ch = ACT_TEXTMODE; rf_cmds_sys[3].ctrl = FALSE;
    sprintf(rf_cmds_sys[4].name, "Sound SFX: %s", rf_sfx ? "On" : "Off");
    rf_cmds_sys[4].ch = ACT_SFX;     rf_cmds_sys[4].ctrl = FALSE;
    my_strcpy(rf_cmds_sys[5].name, "Controls Help", 44);
    rf_cmds_sys[5].ch = ACT_HELP;    rf_cmds_sys[5].ctrl = FALSE;
    my_strcpy(rf_cmds_sys[6].name, "Game Options             (=)", 44);
    rf_cmds_sys[6].ch = '=';         rf_cmds_sys[6].ctrl = FALSE;
    my_strcpy(rf_cmds_sys[7].name, "Game Help                (?)", 44);
    rf_cmds_sys[7].ch = '?';         rf_cmds_sys[7].ctrl = FALSE;
    my_strcpy(rf_cmds_sys[8].name, "Save Game             Ctrl-S", 44);
    rf_cmds_sys[8].ch = 's';         rf_cmds_sys[8].ctrl = TRUE;
    my_strcpy(rf_cmds_sys[9].name, "Save and Quit         Ctrl-X", 44);
    rf_cmds_sys[9].ch = 'x';         rf_cmds_sys[9].ctrl = TRUE;
    my_strcpy(rf_cmds_sys[10].name, "Abandon / Quit           (Q)", 44);
    rf_cmds_sys[10].ch = 'Q';        rf_cmds_sys[10].ctrl = FALSE;
}

/* R: Full Command Browser (4 pages) */
static const rf_cmd_t rf_cmds_common[] = {
    { "Unified Gear (Inv/Eq)  (i)", 'i', FALSE },
    { "Equipment              (e)", 'e', FALSE },
    { "Get / Pickup           (g)", 'g', FALSE },
    { "Drop Item              (d)", 'd', FALSE },
    { "Open Door / Chest      (o)", 'o', FALSE },
    { "Close Door             (c)", 'c', FALSE },
    { "Disarm Trap            (D)", 'D', FALSE },
    { "Tunnel / Dig           (T)", 'T', FALSE },
    { "Go Up Stairs           (<)", '<', FALSE },
    { "Go Down Stairs         (>)", '>', FALSE },
    { "Rest                   (R)", 'R', FALSE },
    { "Search Mode Toggle     (S)", 'S', FALSE },
};
static const rf_cmd_t rf_cmds_items[] = {
    { "Wield / Wear           (w)", 'w', FALSE },
    { "Take Off               (t)", 't', FALSE },
    { "Examine Item           (I)", 'I', FALSE },
    { "Quaff Potion           (q)", 'q', FALSE },
    { "Read Scroll            (r)", 'r', FALSE },
    { "Eat Food               (E)", 'E', FALSE },
    { "Use Staff              (u)", 'u', FALSE },
    { "Aim Wand               (a)", 'a', FALSE },
    { "Zap Rod                (z)", 'z', FALSE },
    { "Activate Gear          (A)", 'A', FALSE },
    { "Fire / Throw           (f)", 'f', FALSE },
    { "Destroy Item           (k)", 'k', FALSE },
    { "Inscribe               ({)", '{', FALSE },
};
static const rf_cmd_t rf_cmds_magic[] = {
    { "Cast / Pray            (m)", ACT_SPELL,     FALSE },
    { "Racial / Class Power   (U)", ACT_POWER,     FALSE },
    { "Monster Lore Card         ", ACT_MON_LORE,  FALSE },
    { "Browse Spellbook       (b)", 'b',           FALSE },
    { "Study New Spell        (G)", 'G',           FALSE },
    { "Pet Commands           (p)", 'p',           FALSE },
};
static const rf_cmd_t rf_cmds_info[] = {
    { "Character Sheet        (C)", ACT_CHARSHEET, FALSE },
    { "Dungeon Map / Travel   (M)", ACT_OVERMAP,   FALSE },
    { "Messages            Ctrl-P", ACT_MSGLOG,    FALSE },
    { "Quest Status        Ctrl-Q", 'q',           TRUE  },
    { "Knowledge              (~)", '~',           FALSE },
    { "Options                (=)", '=',           FALSE },
    { "Redraw Screen       Ctrl-R", 'r',           TRUE  },
    { "Save Game           Ctrl-S", 's',           TRUE  },
    { "Save & Quit         Ctrl-X", 'x',           TRUE  },
};
static const rf_cmd_page_t rf_cmd_pages[] = {
    { "Common", rf_cmds_common, (int)(sizeof rf_cmds_common / sizeof rf_cmds_common[0]) },
    { "Items",  rf_cmds_items,  (int)(sizeof rf_cmds_items  / sizeof rf_cmds_items[0])  },
    { "Magic",  rf_cmds_magic,  (int)(sizeof rf_cmds_magic  / sizeof rf_cmds_magic[0])  },
    { "Info",   rf_cmds_info,   (int)(sizeof rf_cmds_info   / sizeof rf_cmds_info[0])   },
};
static const int rf_cmd_npages = (int)(sizeof rf_cmd_pages / sizeof rf_cmd_pages[0]);

/* Wheel quick-bind presets */
static const wheel_slot_t wheel_presets[] = {
    { WHEEL_ITEM, "Heal Potion",   'q', TV_POTION, "heal"      },
    { WHEEL_ITEM, "Cure Wounds",   'q', TV_POTION, "cure"      },
    { WHEEL_ITEM, "Speed Potion",  'q', TV_POTION, "speed"     },
    { WHEEL_ITEM, "Phase Door",    'r', TV_SCROLL, "phase"     },
    { WHEEL_ITEM, "Teleport",      'r', TV_SCROLL, "teleport"  },
    { WHEEL_ITEM, "Word Recall",   'r', TV_SCROLL, "recall"    },
    { WHEEL_ITEM, "Identify",      'r', TV_SCROLL, "identify"  },
    { WHEEL_ITEM, "Eat Food",      'E', TV_FOOD,   ""          },
    { WHEEL_CMD,  "Cast Spell",    'm', 0,         ""          },
    { WHEEL_CMD,  "Racial Power",  'U', 0,         ""          },
    { WHEEL_CMD,  "Fire Bow",      'f', 0,         ""          },
    { WHEEL_CMD,  "Rest Full",     'R', 0,         ""          },
    { WHEEL_CMD,  "Look Around",   'l', 0,         ""          },
};
static const int n_wheel_presets = (int)(sizeof wheel_presets / sizeof wheel_presets[0]);

static void render_wheel_overlay(void)
{
    /* 4-slot radial quick-action wheel centered over the dungeon */
    static const int sx[4] = {  86, 178,  86,   6 };
    static const int sy[4] = { 108, 204, 300, 204 };
    static const char *dtag[4] = { "UP", "RIGHT", "DOWN", "LEFT" };
    int i;
    char buf[40];

    fill_rect(0, 0, RF_W, RF_H, 6, 10, 18, 145);
    /* Center hub */
    fill_rect(112, 206, 96, 62, 16, 26, 40, 240);
    draw_box(112, 206, 96, 62, 235, 195, 80, 240);
    hud_text_sm(122, 214, 245, 225, 125, "QUICK WHEEL", 14);
    hud_text_sm(118, 236, 185, 205, 225, "D-pad:Use", 14);
    hud_text_sm(118, 250, 140, 210, 160, "Sel:Edit", 14);

    for (i = 0; i < 4; i++)
    {
        int cnt = 0;
        int avail = 1;
        if (wheel_slots[i].kind == WHEEL_ITEM)
        {
            (void)wheel_find_pack_slot(&wheel_slots[i], &cnt);
            avail = (cnt > 0);
        }
        fill_rect(sx[i], sy[i], 136, 66,
                  avail ? 20 : 28, avail ? 36 : 22, avail ? 52 : 28, 240);
        draw_box(sx[i], sy[i], 136, 66,
                 avail ? 120 : 120, avail ? 215 : 85, avail ? 165 : 85, 235);
        hud_text_sm(sx[i] + 8, sy[i] + 6, 240, 205, 95, dtag[i], 8);
        hud_text_sm(sx[i] + 8, sy[i] + 24, 255, 255, 255, wheel_slots[i].label, 19);
        if (wheel_slots[i].kind == WHEEL_ITEM)
        {
            sprintf(buf, "(%d in pack)", cnt);
            hud_text_sm(sx[i] + 8, sy[i] + 44, avail ? 130 : 230, avail ? 235 : 110, avail ? 150 : 110, buf, 19);
        }
        else
        {
            sprintf(buf, "Command (%c)", (char)wheel_slots[i].cmd_ch);
            hud_text_sm(sx[i] + 8, sy[i] + 44, 155, 190, 230, buf, 19);
        }
    }
}

static void render_overmap_overlay(void)
{
    int mw = RF_W - 24;
    int mh = RF_H - 120;
    int left = 12, top = 52;
    int cw = cur_wid > 0 ? cur_wid : 66;
    int ch = cur_hgt > 0 ? cur_hgt : 22;
    int gx, gy;
    char hdr[64];

    fill_rect(0, 0, RF_W, RF_H, 8, 12, 20, 235);
    draw_box(left - 2, top - 2, mw + 4, mh + 4, 190, 155, 70, 240);
    sprintf(hdr, "DUNGEON MAP (DLvl %d) — A:Travel  B:Close", dun_level);
    hud_text_sm(14, 14, 245, 220, 120, hdr, 50);

    for (gy = 0; gy < ch; gy++)
    {
        for (gx = 0; gx < cw; gx++)
        {
            cave_type *c_ptr = &cave[gy][gx];
            int px0, py0, pw, ph;
            Uint8 r = 0, g = 0, b = 0;
            if (!(c_ptr->info & (CAVE_MARK | CAVE_VIEW))) continue;
            px0 = left + (gx * mw) / cw;
            py0 = top  + (gy * mh) / ch;
            pw  = (mw / cw) + 1; if (pw < 2) pw = 2;
            ph  = (mh / ch) + 1; if (ph < 4) ph = 4;

            {
                feature_type *f_ptr = &f_info[get_feat_mimic(c_ptr)];
                if (gx == px && gy == py) { r = 80; g = 255; b = 120; }
                else if (c_ptr->m_idx > 0 && m_list[c_ptr->m_idx].ml) { r = 255; g = 65; b = 65; }
                else if (have_flag(f_ptr->flags, FF_STAIRS)) { r = 255; g = 230; b = 60; }
                else if (have_flag(f_ptr->flags, FF_STORE)) { r = 100; g = 220; b = 255; }
                else if (have_flag(f_ptr->flags, FF_WALL)) { r = 110; g = 120; b = 145; }
                else if (have_flag(f_ptr->flags, FF_DOOR)) { r = 200; g = 145; b = 70; }
                else if (c_ptr->o_idx) { r = 240; g = 175; b = 255; }
                else { r = 42; g = 52; b = 68; }
            }
            fill_rect(px0, py0, pw, ph, r, g, b, 255);
        }
    }

    /* Draw travel cursor */
    {
        int cx0 = left + (omap_cx * mw) / cw;
        int cy0 = top  + (omap_cy * mh) / ch;
        draw_box(cx0 - 4, cy0 - 6, 12, 16, 255, 240, 80, 255);
    }
    hud_text_sm(14, RF_H - 46, 185, 210, 235, "D-pad:Move Cursor  A:Auto-Travel Here  B:Close", 50);
}

#include "main-sdl-ui.h"
#include "main-sdl-birth.h"

static void render_ui_overlay(void)
{
    int i, j;

    /* Live Town Shop / Home / Museum Storefront over 2.5D town */
    if (rf_shop_state.active && !rf_shop_state.subprompt)
    {
        render_shop_overlay();
        if (rf_ui == RF_UI_SHOP_ACT)
            render_shop_act_overlay();
        else if (rf_ui == RF_UI_ITEM_INFO)
            render_item_info_overlay();
        return;
    }

    if (rf_y_wheel_vis && rf_ui == RF_UI_NONE)
    {
        render_wheel_overlay();
        return;
    }
    if (rf_ui == RF_UI_NONE) return;

    if (rf_ui == RF_UI_GEAR)       { render_gear_overlay(); return; }
    if (rf_ui == RF_UI_ITEM_ACT)   { render_item_act_overlay(); return; }
    if (rf_ui == RF_UI_ITEM_INFO)  { render_item_info_overlay(); return; }
    if (rf_ui == RF_UI_CHARSHEET)  { render_charsheet_overlay(); return; }
    if (rf_ui == RF_UI_SPELL)      { render_spell_overlay(); return; }
    if (rf_ui == RF_UI_MON_INFO)   { render_mon_lore_overlay(); return; }
    if (rf_ui == RF_UI_MSGLOG)     { render_msglog_overlay(); return; }
    if (rf_ui == RF_UI_WHEEL_PICK) { render_wheel_pick_overlay(); return; }

    if (rf_ui == RF_UI_OVERMAP)
    {
        render_overmap_overlay();
        return;
    }

    if (rf_ui == RF_UI_OSK)
    {
        int cell_w = RF_W / 11;
        int cell_h = 40;
        int top = RF_H - (34 + cell_h * 4 + 8);
        fill_rect(0, top, RF_W, RF_H - top, 14, 18, 30, 245);
        draw_box(0, top, RF_W, RF_H - top, 140, 175, 230, 240);
        hud_text_sm(6, top + 6, 230, 240, 255, "KEYBOARD  L:close A:type B:bksp Y:spc X:ent", 50);
        for (i = 0; i < 4; i++)
        {
            for (j = 0; j < 11; j++)
            {
                const rf_key_t *k = &rf_osk_rows[i][j];
                char lab[8];
                int rx = j * cell_w + 2;
                int ry = top + 30 + i * cell_h + 2;
                int sel = (i == rf_osk_r && j == rf_osk_c);
                fill_rect(rx, ry, cell_w - 3, cell_h - 4,
                          sel ? 55 : 32, sel ? 115 : 42, sel ? 195 : 60, 255);
                if (k->ch >= 'a' && k->ch <= 'z' && rf_osk_shift)
                    sprintf(lab, "%c", k->ch - 'a' + 'A');
                else
                    my_strcpy(lab, k->lab, sizeof(lab));
                hud_text_sm(rx + 4, ry + 10, 255, 255, 255, lab, 4);
            }
        }
        return;
    }

    if (rf_ui == RF_UI_HELP)
    {
        static const char *lines[] = {
            "FROGCOMPOSBAND+ CONTROLS",
            "------------------------------------",
            "D-pad        Move (instant 8-way)",
            "Hold L+Pad   45-deg Diagonal Move",
            "Hold R+Pad   Auto-Run / Sprint",
            "Hold R + A   Auto-Explore Level",
            "A (Smart)    Stairs/Loot/Open/Hit",
            "B            Cancel / Escape",
            "Tap Y        Unified Gear (Inv/Eq)",
            "Hold Y       4-Slot Quick Wheel",
            "X            Magic / Powers / Look",
            "Tap L        On-Screen Keyboard",
            "Tap R        All Commands (4 pages)",
            "Select       Explore & Hero Hub",
            "Start        View / Zoom / SFX / Save",
            "------------------------------------",
            "Press A or B to close",
            NULL
        };
        fill_rect(12, 24, RF_W - 24, RF_H - 48, 10, 16, 26, 245);
        draw_box(12, 24, RF_W - 24, RF_H - 48, 210, 175, 80, 240);
        for (i = 0; lines[i]; i++)
            hud_text_sm(22, 38 + i * 24, (i == 0) ? 245 : 225, (i == 0) ? 215 : 235, (i == 0) ? 105 : 250, lines[i], 44);
        return;
    }

    if (rf_ui == RF_UI_WHEEL_BIND)
    {
        static const char *snames[4] = { "UP", "RIGHT", "DOWN", "LEFT" };
        char hdr[64];
        int vis = 12, start = 0;
        if (wheel_bind_sel >= vis) start = wheel_bind_sel - vis + 1;
        fill_rect(14, 24, RF_W - 28, RF_H - 48, 12, 18, 30, 245);
        draw_box(14, 24, RF_W - 28, RF_H - 48, 225, 185, 80, 240);
        sprintf(hdr, "BIND WHEEL [%s]  L/R:Slot", snames[wheel_bind_slot]);
        hud_text_sm(24, 34, 245, 220, 110, hdr, 42);
        for (i = 0; i < vis && (start + i) < n_wheel_presets; i++)
        {
            int idx = start + i;
            int sel = (idx == wheel_bind_sel);
            fill_rect(22, 66 + i * 28, RF_W - 44, 24, sel ? 48 : 24, sel ? 105 : 34, sel ? 165 : 48, 255);
            hud_text_sm(30, 68 + i * 28, 255, 255, 255, wheel_presets[idx].label, 36);
        }
        hud_text_sm(24, RF_H - 50, 185, 205, 225, "A:Assign  L/R:Slot  B:Done", 42);
        return;
    }

    /* Shared List Panels: CMD / ACTION / MAGIC / SYS */
    {
        const rf_cmd_t *list = rf_cmds_action;
        int n = rf_n_action;
        int *psel = &rf_list_sel;
        char hdr[64];
        const char *ftr = "A:Run  D-pad:Move  B:Close";
        int vis = 11, start = 0;

        if (rf_ui == RF_UI_CMD)
        {
            list = rf_cmd_pages[rf_cmd_page].cmds;
            n = rf_cmd_pages[rf_cmd_page].n;
            psel = &rf_cmd_sel;
            sprintf(hdr, "COMMANDS %d/%d: %s", rf_cmd_page + 1, rf_cmd_npages, rf_cmd_pages[rf_cmd_page].title);
            ftr = "A:Run  Left/Right:Page  B:Close";
        }
        else if (rf_ui == RF_UI_ACTION)
        {
            my_strcpy(hdr, "EXPLORE & HERO HUB", sizeof(hdr));
        }
        else if (rf_ui == RF_UI_MAGIC)
        {
            list = rf_cmds_qmagic; n = rf_n_qmagic;
            my_strcpy(hdr, "MAGIC / POWERS / LOOK", sizeof(hdr));
        }
        else /* RF_UI_SYS */
        {
            rebuild_sys_menu();
            list = rf_cmds_sys; n = rf_n_sys;
            my_strcpy(hdr, "SYSTEM & DISPLAY", sizeof(hdr));
        }

        if (*psel < 0) *psel = 0;
        if (*psel >= n) *psel = n - 1;
        if (*psel >= vis) start = *psel - vis + 1;

        fill_rect(12, 24, RF_W - 24, RF_H - 48, 12, 18, 30, 245);
        draw_box(12, 24, RF_W - 24, RF_H - 48, 200, 165, 75, 240);
        hud_text_sm(22, 34, 245, 220, 115, hdr, 44);
        for (i = 0; i < vis && (start + i) < n; i++)
        {
            int idx = start + i;
            int sel = (idx == *psel);
            fill_rect(20, 68 + i * 30, RF_W - 40, 26, sel ? 42 : 24, sel ? 100 : 34, sel ? 158 : 48, 255);
            hud_text_sm(28, 71 + i * 30, 255, 255, 255, list[idx].name, 40);
        }
        hud_text_sm(22, RF_H - 50, 185, 205, 225, ftr, 44);
    }
}

/* ========================================================================= */
/* VBlank-Paced Composite Frame Presenter                                    */
/* ========================================================================= */
static void present_all(void)
{
    Uint32 now = SDL_GetTicks();
    if (!sdl_ren) return;

    sync_term_font_mode();

    /* Enforce >=18 ms between GC200 flips (prevents LCDC non-blocking scanout blip!) */
    if (last_present_ms != 0 && (now - last_present_ms) < 18)
    {
        SDL_Delay(18 - (now - last_present_ms));
    }

    SDL_SetRenderDrawColor(sdl_ren, 0, 0, 0, 255);
    SDL_RenderClear(sdl_ren);

    if (is_map_graphical_active())
    {
        render_25d_map();
        if (!(rf_shop_state.active && !rf_shop_state.subprompt))
        {
            render_minimap();
            render_map_alerts_and_target();
            render_hud();
        }
    }
    else
    {
        if (term_dirty && term_surf && term_tex)
        {
            SDL_UpdateTexture(term_tex, NULL, term_surf->pixels, term_surf->pitch);
            term_dirty = 0;
        }
        if (term_tex)
            SDL_RenderCopy(sdl_ren, term_tex, NULL, NULL);
    }

    render_ui_overlay();
    SDL_RenderPresent(sdl_ren);
    last_present_ms = SDL_GetTicks();
    present_pending = 0;
    map_writes_this_frame = 0;
}

/* ========================================================================= */
/* Clean Fantasy Multi-Character Title Screen                                */
/* ========================================================================= */
#define MAX_SAVES 16
typedef struct {
    char fname[64];
    char display[48];
} save_slot_t;

static int scan_save_slots(save_slot_t *out, int max_n)
{
    DIR *d;
    struct dirent *ent;
    int n = 0;
    if (!ANGBAND_DIR_SAVE) return 0;
    d = opendir(ANGBAND_DIR_SAVE);
    if (!d) return 0;
    while ((ent = readdir(d)) != NULL && n < max_n)
    {
        char full[1024];
        struct stat st;
        const char *nm = ent->d_name;
        if (nm[0] == '.') continue;
        if (strcmp(nm, "delete.me") == 0) continue;
        if (strstr(nm, ".raw") || strstr(nm, ".txt") || strstr(nm, ".log")) continue;
        path_build(full, sizeof(full), ANGBAND_DIR_SAVE, nm);
        if (stat(full, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 128) continue;
        my_strcpy(out[n].fname, nm, sizeof(out[n].fname));
        my_strcpy(out[n].display, nm, sizeof(out[n].display));
        n++;
    }
    closedir(d);
    return n;
}

/* Called from play_game() before load_player() */
bool rf_title_select_save(bool *new_game_out)
{
    save_slot_t saves[MAX_SAVES];
    int n_saves = scan_save_slots(saves, MAX_SAVES);
    int sel = 0;
    int confirm_del = 0;
    int total_items;

    /* Headless dummy video mode: skip interactive title immediately for fast smoke test */
    {
        const char *drv = SDL_GetCurrentVideoDriver();
        if (drv && strcmp(drv, "dummy") == 0)
            return TRUE;
    }

    for (;;)
    {
        SDL_Event ev;
        int i, vis = 6, start = 0;
        total_items = n_saves + 1; /* saved heroes + "+ New Character" */
        if (sel < 0) sel = 0;
        if (sel >= total_items) sel = total_items - 1;
        if (sel >= vis) start = sel - vis + 1;

        /* Render clean midnight-emerald & gold fantasy title screen (no technical jargon!) */
        fill_rect(0, 0, RF_W, RF_H, 8, 16, 18, 255);
        fill_rect(10, 14, RF_W - 20, 134, 14, 28, 26, 255);
        draw_box(10, 14, RF_W - 20, 134, 220, 180, 75, 255);

        /* Showcase 3 iconic DCSS sprites: Fire Dragon, Goliath Frog Hero, Adventurer */
        if (dcss_loaded)
        {
            if (dcss_ui_dragon) blit_dcss_tile(dcss_ui_dragon,  28, 30, 44, 88, 255, 255, 255);
            if (dcss_ui_frog)   blit_dcss_tile(dcss_ui_frog,   134, 26, 52, 104, 255, 255, 255);
            if (dcss_ui_hero)   blit_dcss_tile(dcss_ui_hero,   246, 30, 44, 88, 255, 255, 255);
        }

        hud_text(74, 158, TERM_YELLOW, "FROGCOMPOSBAND+", 20);
        hud_text_sm(66, 190, 165, 215, 190, "Choose a Hero or Begin Anew", 34);

        /* Hero List Box */
        fill_rect(14, 216, RF_W - 28, 198, 12, 20, 26, 255);
        draw_box(14, 216, RF_W - 28, 198, 130, 165, 145, 230);

        for (i = 0; i < vis && (start + i) < total_items; i++)
        {
            int idx = start + i;
            int is_sel = (idx == sel);
            int ry = 224 + i * 30;
            char row_txt[52];

            fill_rect(22, ry, RF_W - 44, 26,
                      is_sel ? 34 : 18, is_sel ? 92 : 28, is_sel ? 72 : 36, 255);
            if (is_sel)
                draw_box(22, ry, RF_W - 44, 26, 240, 205, 90, 240);

            if (idx < n_saves)
                sprintf(row_txt, "Continue: %s", saves[idx].display);
            else
                my_strcpy(row_txt, "+ New Character", sizeof(row_txt));

            hud_text_sm(32, ry + 3,
                        (idx == n_saves) ? 140 : 245,
                        (idx == n_saves) ? 250 : 245,
                        (idx == n_saves) ? 165 : 230, row_txt, 38);
        }

        if (confirm_del && sel < n_saves)
        {
            char dmsg[64];
            fill_rect(20, 422, RF_W - 40, 46, 70, 18, 22, 255);
            draw_box(20, 422, RF_W - 40, 46, 255, 110, 110, 255);
            sprintf(dmsg, "Delete '%s'?  A:Yes  B:No", saves[sel].display);
            hud_text_sm(30, 434, 255, 235, 235, dmsg, 42);
        }
        else
        {
            hud_text_sm(18, 426, 200, 215, 205, "A:Select   X:Delete Save   B:Quit", 44);
            hud_text_sm(18, 450, 140, 170, 165, "Press Start in-game to switch View/Zoom", 44);
        }

        SDL_RenderPresent(sdl_ren);
        last_present_ms = SDL_GetTicks();

        if (!SDL_WaitEvent(&ev)) continue;
        if (ev.type == SDL_QUIT) return FALSE;
        if (ev.type != SDL_KEYDOWN) continue;

        if (confirm_del)
        {
            if (ev.key.keysym.sym == SDLK_LCTRL || ev.key.keysym.sym == SDLK_RETURN)
            {
                char full[1024];
                path_build(full, sizeof(full), ANGBAND_DIR_SAVE, saves[sel].fname);
                fd_kill(full);
                n_saves = scan_save_slots(saves, MAX_SAVES);
                if (sel > n_saves) sel = n_saves;
                confirm_del = 0;
                sfx_trigger(SOUND_DIG);
            }
            else if (ev.key.keysym.sym == SDLK_LALT || ev.key.keysym.sym == SDLK_ESCAPE)
            {
                confirm_del = 0;
            }
            continue;
        }

        switch (ev.key.keysym.sym)
        {
            case SDLK_UP:
                if (sel > 0) sel--; else sel = total_items - 1;
                break;
            case SDLK_DOWN:
                if (sel < total_items - 1) sel++; else sel = 0;
                break;
            case SDLK_SPACE: /* X: delete selected save */
                if (sel < n_saves) confirm_del = 1;
                break;
            case SDLK_LALT: /* B: quit */
                return FALSE;
            case SDLK_LCTRL:  /* A */
            case SDLK_RETURN: /* Start */
                if (sel < n_saves)
                {
                    my_strcpy(player_name, saves[sel].fname, sizeof(player_name));
                    path_build(savefile, sizeof(savefile), ANGBAND_DIR_SAVE, saves[sel].fname);
                    *new_game_out = FALSE;
                }
                else
                {
                    /* Start a brand new hero without touching any existing savefile */
                    char fresh[64];
                    int k = 1;
                    /* Engage 80-col Birth font immediately if Auto/80-col */
                    if (rf_text_mode != 1)
                    {
                        birth_hack = TRUE;
                        sync_term_font_mode();
                        birth_hack = FALSE;
                    }
                    for (k = 1; k < 999; k++)
                    {
                        char probe[1024];
                        struct stat st;
                        sprintf(fresh, "Hero%d", k);
                        path_build(probe, sizeof(probe), ANGBAND_DIR_SAVE, fresh);
                        if (stat(probe, &st) != 0) break;
                    }
                    my_strcpy(player_name, fresh, sizeof(player_name));
                    path_build(savefile, sizeof(savefile), ANGBAND_DIR_SAVE, fresh);
                    *new_game_out = TRUE;
                }
                sfx_trigger(SOUND_OPENDOOR);
                return TRUE;
            default:
                break;
        }
    }
}

/* ========================================================================= */
/* Input Handling (Hold-L Diag, Hold-R Run/Explore, Hold-Y Wheel, Chords)    */
/* ========================================================================= */
static void rf_push_char(int ch)
{
    if (!Term) return;
    (void)Term_keypress(ch);
}

static void rf_push_ctrl(int ch)
{
    if (ch >= 'a' && ch <= 'z') rf_push_char(ch - 'a' + 1);
    else if (ch >= 'A' && ch <= 'Z') rf_push_char(ch - 'A' + 1);
    else rf_push_char(ch);
}

/* Exact ZAngband+-style instant 0-latency D-pad + Hold L 45-degree diagonals */
static char compute_dpad_dir(SDL_Keycode k)
{
    const Uint8 *st = SDL_GetKeyboardState(NULL);
    int up    = (k == SDLK_UP)    || (st && st[SDL_SCANCODE_UP]);
    int down  = (k == SDLK_DOWN)  || (st && st[SDL_SCANCODE_DOWN]);
    int left  = (k == SDLK_LEFT)  || (st && st[SDL_SCANCODE_LEFT]);
    int right = (k == SDLK_RIGHT) || (st && st[SDL_SCANCODE_RIGHT]);

    /* 1. Direct simultaneous D-pad diagonals (0 ms latency) */
    if (up && left)    return '7';
    if (up && right)   return '9';
    if (down && left)  return '1';
    if (down && right) return '3';

    /* 2. Hold L + D-pad = 45-degree diagonal movement (ZAngband+ style) */
    if (rf_l_down)
    {
        rf_l_used = 1;
        if (k == SDLK_UP)    return '7'; /* NW */
        if (k == SDLK_RIGHT) return '9'; /* NE */
        if (k == SDLK_DOWN)  return '3'; /* SE */
        if (k == SDLK_LEFT)  return '1'; /* SW */
    }

    /* 3. Instant cardinal movement */
    if (k == SDLK_UP)    return '8';
    if (k == SDLK_DOWN)  return '2';
    if (k == SDLK_LEFT)  return '4';
    if (k == SDLK_RIGHT) return '6';
    return 0;
}

static void rf_osk_activate(const rf_key_t *k)
{
    int ch = k->ch;
    if (ch == -1) { rf_push_char('\b'); return; }
    if (ch == -2) { rf_push_char('\r'); return; }
    if (ch == -3) { rf_push_char(' '); return; }
    if (ch == -4) { rf_osk_shift = !rf_osk_shift; present_all(); return; }
    if (ch == -5) { rf_push_char(ESCAPE); return; }
    if (rf_osk_shift && ch >= 'a' && ch <= 'z') ch = ch - 'a' + 'A';
    rf_push_char(ch);
    if (rf_osk_shift && ch >= 'A' && ch <= 'Z')
    {
        rf_osk_shift = FALSE;
        present_all();
    }
}

static void rf_cmd_run(const rf_cmd_t *c)
{
    if (!c) { rf_ui = RF_UI_NONE; present_all(); return; }

    /* Live in-menu toggles that stay open */
    if (c->ch == ACT_VIEW)
    {
        rf_view = (rf_view + 1) % VIEW_COUNT;
        if (rf_view == VIEW_DCSS && !dcss_loaded) rf_view = VIEW_ABOLT;
        if (rf_view == VIEW_ABOLT && !abolt_loaded) rf_view = VIEW_ASCII;
        rf_save_prefs();
        present_all();
        return;
    }
    if (c->ch == ACT_ZOOM)
    {
        rf_zoom = (rf_zoom + 1) % ZOOM_COUNT;
        rf_save_prefs();
        present_all();
        return;
    }
    if (c->ch == ACT_MINIMAP)
    {
        rf_minimap = !rf_minimap;
        rf_save_prefs();
        present_all();
        return;
    }
    if (c->ch == ACT_TEXTMODE)
    {
        rf_text_mode = (rf_text_mode + 1) % 3;
        sync_term_font_mode();
        rf_save_prefs();
        present_all();
        return;
    }
    if (c->ch == ACT_SFX)
    {
        rf_sfx = !rf_sfx;
        if (rf_sfx) { sfx_init(); sfx_trigger(SOUND_BUY); }
        rf_save_prefs();
        present_all();
        return;
    }

    rf_ui = RF_UI_NONE;
    if (c->ch == ACT_GEAR)      { ui_open_gear(GEAR_TAB_PACK); return; }
    if (c->ch == ACT_CHARSHEET) { ui_char_tab = 0; rf_ui = RF_UI_CHARSHEET; present_all(); return; }
    if (c->ch == ACT_SPELL)     { ui_open_spell_picker(0); return; }
    if (c->ch == ACT_POWER)     { ui_open_spell_picker(1); return; }
    if (c->ch == ACT_MON_LORE)  { ui_open_mon_lore(); return; }
    if (c->ch == ACT_MSGLOG)    { ui_msg_scroll = 0; rf_ui = RF_UI_MSGLOG; present_all(); return; }
    if (c->ch == ACT_HELP)
    {
        rf_ui = RF_UI_HELP;
        present_all();
        return;
    }
    if (c->ch == ACT_AUTOEXP)
    {
        present_all();
        start_auto_explore();
        return;
    }
    if (c->ch == ACT_OVERMAP)
    {
        omap_cx = px; omap_cy = py;
        rf_ui = RF_UI_OVERMAP;
        present_all();
        return;
    }
    if (c->ch == ACT_REST_FULL)
    {
        present_all();
        rf_push_char('R');
        rf_push_char('*');
        rf_push_char('\r');
        return;
    }

    present_all();
    if (c->ctrl) rf_push_ctrl(c->ch);
    else if (c->ch > 0) rf_push_char(c->ch);
}

static bool rf_handle_keyup(SDL_Keycode sym)
{
    if (sym == SDLK_TAB) /* L released */
    {
        int was_down = rf_l_down;
        int was_used = rf_l_used;
        rf_l_down = 0; rf_l_used = 0;
        if (was_down && !was_used)
        {
            rf_ui = (rf_ui == RF_UI_OSK) ? RF_UI_NONE : RF_UI_OSK;
        }
        present_all();
        return TRUE;
    }
    if (sym == SDLK_BACKSPACE) /* R released */
    {
        int was_down = rf_r_down;
        int was_used = rf_r_used;
        rf_r_down = 0; rf_r_used = 0;
        if (was_down && !was_used)
        {
            if (rf_ui == RF_UI_CMD) rf_ui = RF_UI_NONE;
            else { rf_ui = RF_UI_CMD; rf_cmd_sel = 0; }
        }
        present_all();
        return TRUE;
    }
    if (sym == SDLK_LSHIFT) /* Y released */
    {
        if (rf_y_down)
        {
            int was_used = rf_y_used;
            int was_wheel = rf_y_wheel_vis;
            rf_y_down = 0; rf_y_used = 0; rf_y_wheel_vis = 0;
            if (!was_used && !was_wheel)
            {
                if (!rf_in_text_screen() && !(rf_shop_state.active && !rf_shop_state.subprompt))
                    ui_open_gear(GEAR_TAB_PACK);
                else if (rf_shop_state.active && !rf_shop_state.subprompt)
                    rf_push_char(rf_shop_state.is_home || rf_shop_state.is_museum ? 'd' : 's');
                else
                    rf_push_char('*');
            }
            else present_all();
        }
        return TRUE;
    }
    return FALSE;
}

static bool rf_handle_keydown(SDL_Keycode key_sym, int is_repeat)
{
    bool in_text = rf_in_text_screen();
    Uint32 now = SDL_GetTicks();

    /* Any button cancels active Auto-Explore / Auto-Travel cleanly */
    if (auto_mode != AUTO_NONE && !is_repeat)
    {
        stop_auto_move();
        present_all();
        return TRUE;
    }

    /* Native Graphical Overlays (Gear, Shop, Char Sheet, Spells, Monster Lore, Msg Log) */
    if (ui_overlays_handle_keydown(key_sym, is_repeat))
        return TRUE;

    /* ---- Hold-Y Wheel Active ---- */
    if (rf_y_down && rf_ui == RF_UI_NONE && !in_text)
    {
        if (key_sym == SDLK_UP || key_sym == SDLK_RIGHT || key_sym == SDLK_DOWN || key_sym == SDLK_LEFT)
        {
            int slot = (key_sym == SDLK_UP) ? 0 : (key_sym == SDLK_RIGHT) ? 1 : (key_sym == SDLK_DOWN) ? 2 : 3;
            rf_y_used = 1;
            rf_y_wheel_vis = 0;
            present_all();
            wheel_fire_slot(slot);
            return TRUE;
        }
        if (key_sym == SDLK_ESCAPE) /* Select inside Hold-Y Wheel -> customize slots */
        {
            rf_y_used = 1;
            rf_y_wheel_vis = 0;
            rf_ui = RF_UI_WHEEL_BIND;
            wheel_bind_slot = 0;
            wheel_bind_sel = 0;
            present_all();
            return TRUE;
        }
    }

    /* ---- Modifier Shoulder & Y Tracking ---- */
    if (key_sym == SDLK_TAB) /* L: Hold+D-pad = Diagonal, Tap = OSK */
    {
        if (is_repeat) return TRUE;
        if (rf_ui == RF_UI_WHEEL_BIND)
        {
            wheel_bind_slot = (wheel_bind_slot + 3) % 4;
            present_all();
            return TRUE;
        }
        if (rf_ui == RF_UI_OSK)
        {
            rf_ui = RF_UI_NONE; rf_l_down = 0; rf_l_used = 1;
            present_all(); return TRUE;
        }
        rf_l_down = 1; rf_l_used = 0;
        if (!in_text) present_all();
        return TRUE;
    }
    if (key_sym == SDLK_BACKSPACE) /* R: Hold+D-pad = Auto-Run, Hold+A = Auto-Explore, Tap = Commands */
    {
        if (is_repeat) return TRUE;
        if (rf_ui == RF_UI_WHEEL_BIND)
        {
            wheel_bind_slot = (wheel_bind_slot + 1) % 4;
            present_all();
            return TRUE;
        }
        if (rf_ui == RF_UI_CMD)
        {
            rf_ui = RF_UI_NONE; rf_r_down = 0; rf_r_used = 1;
            present_all(); return TRUE;
        }
        rf_r_down = 1; rf_r_used = 0;
        if (!in_text) present_all();
        return TRUE;
    }
    if (key_sym == SDLK_LSHIFT) /* Y: Tap = Unified Gear, Hold = Quick Wheel */
    {
        if (rf_ui == RF_UI_NONE && !in_text && inkey_flag)
        {
            if (!is_repeat)
            {
                rf_y_down = 1; rf_y_used = 0; rf_y_wheel_vis = 0;
                rf_y_down_ms = now;
            }
            return TRUE;
        }
    }

    /* ---- Overlay: OSK ---- */
    if (rf_ui == RF_UI_OSK)
    {
        switch (key_sym)
        {
            case SDLK_UP:    if (rf_osk_r > 0) rf_osk_r--; present_all(); return TRUE;
            case SDLK_DOWN:  if (rf_osk_r < 3) rf_osk_r++; present_all(); return TRUE;
            case SDLK_LEFT:  if (rf_osk_c > 0) rf_osk_c--; present_all(); return TRUE;
            case SDLK_RIGHT: if (rf_osk_c < 10) rf_osk_c++; present_all(); return TRUE;
            case SDLK_LCTRL:
            case SDLK_RETURN:
                rf_osk_activate(&rf_osk_rows[rf_osk_r][rf_osk_c]);
                present_all(); return TRUE;
            case SDLK_LALT:   rf_push_char('\b'); return TRUE;
            case SDLK_LSHIFT: rf_push_char(' ');  return TRUE;
            case SDLK_SPACE:  rf_push_char('\r'); return TRUE;
            case SDLK_ESCAPE: rf_ui = RF_UI_NONE; present_all(); return TRUE;
            default: return TRUE;
        }
    }

    /* ---- Overlay: HELP ---- */
    if (rf_ui == RF_UI_HELP)
    {
        if (key_sym == SDLK_LCTRL || key_sym == SDLK_LALT ||
            key_sym == SDLK_ESCAPE || key_sym == SDLK_RETURN || key_sym == SDLK_SPACE)
        {
            rf_ui = RF_UI_NONE;
            present_all();
        }
        return TRUE;
    }

    /* ---- Overlay: OVERMAP Tap-to-Travel ---- */
    if (rf_ui == RF_UI_OVERMAP)
    {
        int step = rf_r_down ? 5 : 1;
        if (key_sym == SDLK_UP)    { omap_cy -= step; if (omap_cy < 1) omap_cy = 1; present_all(); return TRUE; }
        if (key_sym == SDLK_DOWN)  { omap_cy += step; if (omap_cy >= cur_hgt - 1) omap_cy = cur_hgt - 2; present_all(); return TRUE; }
        if (key_sym == SDLK_LEFT)  { omap_cx -= step; if (omap_cx < 1) omap_cx = 1; present_all(); return TRUE; }
        if (key_sym == SDLK_RIGHT) { omap_cx += step; if (omap_cx >= cur_wid - 1) omap_cx = cur_wid - 2; present_all(); return TRUE; }
        if (key_sym == SDLK_LCTRL || key_sym == SDLK_RETURN)
        {
            rf_ui = RF_UI_NONE;
            present_all();
            start_auto_travel(omap_cx, omap_cy);
            return TRUE;
        }
        if (key_sym == SDLK_LALT || key_sym == SDLK_ESCAPE)
        {
            rf_ui = RF_UI_NONE;
            present_all();
            return TRUE;
        }
        return TRUE;
    }

    /* ---- Overlay: WHEEL BIND ---- */
    if (rf_ui == RF_UI_WHEEL_BIND)
    {
        if (key_sym == SDLK_UP)    { if (wheel_bind_sel > 0) wheel_bind_sel--; present_all(); return TRUE; }
        if (key_sym == SDLK_DOWN)  { if (wheel_bind_sel < n_wheel_presets - 1) wheel_bind_sel++; present_all(); return TRUE; }
        if (key_sym == SDLK_LEFT)  { wheel_bind_slot = (wheel_bind_slot + 3) % 4; present_all(); return TRUE; }
        if (key_sym == SDLK_RIGHT) { wheel_bind_slot = (wheel_bind_slot + 1) % 4; present_all(); return TRUE; }
        if (key_sym == SDLK_LCTRL || key_sym == SDLK_RETURN)
        {
            wheel_slots[wheel_bind_slot] = wheel_presets[wheel_bind_sel];
            rf_save_prefs();
            sfx_trigger(SOUND_BUY);
            rf_ui = RF_UI_NONE;
            present_all();
            return TRUE;
        }
        if (key_sym == SDLK_LALT || key_sym == SDLK_ESCAPE)
        {
            rf_ui = RF_UI_NONE;
            present_all();
            return TRUE;
        }
        return TRUE;
    }

    /* ---- Overlay: CMD / ACTION / MAGIC / SYS ---- */
    if (rf_ui == RF_UI_CMD || rf_ui == RF_UI_ACTION || rf_ui == RF_UI_MAGIC || rf_ui == RF_UI_SYS)
    {
        const rf_cmd_t *list = rf_cmds_action;
        int n = rf_n_action;
        int *psel = &rf_list_sel;

        if (rf_ui == RF_UI_CMD) { list = rf_cmd_pages[rf_cmd_page].cmds; n = rf_cmd_pages[rf_cmd_page].n; psel = &rf_cmd_sel; }
        else if (rf_ui == RF_UI_MAGIC) { list = rf_cmds_qmagic; n = rf_n_qmagic; }
        else if (rf_ui == RF_UI_SYS) { rebuild_sys_menu(); list = rf_cmds_sys; n = rf_n_sys; }

        if (key_sym == SDLK_UP)   { if (*psel > 0) (*psel)--; else *psel = n - 1; present_all(); return TRUE; }
        if (key_sym == SDLK_DOWN) { if (*psel < n - 1) (*psel)++; else *psel = 0; present_all(); return TRUE; }
        if (rf_ui == RF_UI_SYS && (key_sym == SDLK_LEFT || key_sym == SDLK_RIGHT))
        {
            if (list[*psel].ch == ACT_VIEW || list[*psel].ch == ACT_ZOOM ||
                list[*psel].ch == ACT_MINIMAP || list[*psel].ch == ACT_TEXTMODE ||
                list[*psel].ch == ACT_SFX)
            {
                rf_cmd_run(&list[*psel]);
                return TRUE;
            }
        }
        if (rf_ui == RF_UI_CMD && key_sym == SDLK_LEFT)
        {
            rf_cmd_page = (rf_cmd_page + rf_cmd_npages - 1) % rf_cmd_npages;
            rf_cmd_sel = 0; present_all(); return TRUE;
        }
        if (rf_ui == RF_UI_CMD && key_sym == SDLK_RIGHT)
        {
            rf_cmd_page = (rf_cmd_page + 1) % rf_cmd_npages;
            rf_cmd_sel = 0; present_all(); return TRUE;
        }
        if (!is_repeat && (key_sym == SDLK_LCTRL || key_sym == SDLK_RETURN))
        {
            rf_cmd_run(&list[*psel]);
            return TRUE;
        }
        if (!is_repeat && (key_sym == SDLK_LALT || key_sym == SDLK_ESCAPE ||
            (rf_ui == RF_UI_MAGIC && key_sym == SDLK_SPACE)))
        {
            rf_ui = RF_UI_NONE; present_all(); return TRUE;
        }
        return TRUE;
    }

    /* ---- No Overlay Active ---- */

    /* Select: Explore & Hero Hub in dungeon; Escape in text menus */
    if (key_sym == SDLK_ESCAPE)
    {
        if (!in_text)
        {
            if (!is_repeat)
            {
                rf_ui = RF_UI_ACTION;
                rf_list_sel = 0;
                present_all();
            }
            return TRUE;
        }
        rf_push_char(ESCAPE);
        return TRUE;
    }

    /* Start: System & Display Menu in dungeon; Enter in text menus */
    if (key_sym == SDLK_RETURN)
    {
        if (!in_text)
        {
            if (!is_repeat)
            {
                rf_ui = RF_UI_SYS;
                rf_list_sel = 0;
                present_all();
            }
            return TRUE;
        }
        rf_push_char('\r');
        return TRUE;
    }

    /* Hold R + A = Zero-Oscillation BFS Auto-Explore! */
    if (key_sym == SDLK_LCTRL && rf_r_down && !in_text)
    {
        if (!is_repeat)
        {
            rf_r_used = 1;
            start_auto_explore();
            present_all();
        }
        return TRUE;
    }

    /* Instant 0-latency D-pad Movement (ZAngband+ style: Hold L = 45-deg Diag, Hold R = Auto-Run) */
    if (key_sym == SDLK_UP || key_sym == SDLK_DOWN || key_sym == SDLK_LEFT || key_sym == SDLK_RIGHT)
    {
        if (in_text)
        {
            char c = (key_sym == SDLK_UP) ? '8' : (key_sym == SDLK_DOWN) ? '2' :
                     (key_sym == SDLK_LEFT) ? '4' : '6';
            rf_push_char(c);
            return TRUE;
        }
        {
            char dir = compute_dpad_dir(key_sym);
            if (dir)
            {
                if (rf_r_down)
                {
                    rf_r_used = 1;
                    rf_push_char('.');
                    rf_push_char(dir);
                }
                else
                {
                    rf_push_char(dir);
                }
            }
        }
        return TRUE;
    }

    /* A: Smart Context Action in dungeon (incl. -more- and [y/n]); Confirm in sub-prompts/menus */
    if (key_sym == SDLK_LCTRL)
    {
        if (!in_text && inkey_flag)
        {
            smart_act_t act;
            get_smart_action(&act);
            if (act.cmd_ch == ACT_GEAR)
            {
                ui_open_gear(GEAR_TAB_FLOOR);
            }
            else
            {
                if (act.cmd_ch > 0) rf_push_char(act.cmd_ch);
                if (act.dir_ch > 0) rf_push_char(act.dir_ch);
            }
        }
        else
        {
            char r0[160];
            extract_msg_area(r0, sizeof(r0));
            if (is_more_prompt(r0)) rf_push_char(' ');
            else if (is_yn_prompt(r0)) rf_push_char('y');
            else rf_push_char('\r');
        }
        return TRUE;
    }

    /* B: Cancel / Escape */
    if (key_sym == SDLK_LALT)
    {
        rf_push_char(ESCAPE);
        return TRUE;
    }

    /* Y in text menu or look/target sub-prompt */
    if (key_sym == SDLK_LSHIFT)
    {
        rf_push_char('*');
        return TRUE;
    }

    /* X: Magic/Powers/Look in dungeon; next target / examine ('?') in sub-prompts/menus */
    if (key_sym == SDLK_SPACE)
    {
        if (!in_text && inkey_flag)
        {
            char r0[160];
            extract_msg_area(r0, sizeof(r0));
            if (is_more_prompt(r0))
            {
                rf_push_char(' ');
            }
            else if (!is_repeat)
            {
                rf_ui = RF_UI_MAGIC;
                rf_list_sel = 0;
                present_all();
            }
        }
        else
        {
            char r0[160];
            extract_msg_area(r0, sizeof(r0));
            if (is_more_prompt(r0)) rf_push_char(' ');
            else rf_push_char('?');
        }
        return TRUE;
    }

    /* Physical USB keyboard ASCII passthrough */
    if (key_sym >= 32 && key_sym < 127)
    {
        rf_push_char((int)key_sym);
        return TRUE;
    }
    return FALSE;
}

static void sdl_handle_event(SDL_Event *ev)
{
    switch (ev->type)
    {
        case SDL_KEYDOWN:
            (void)rf_handle_keydown(ev->key.keysym.sym, ev->key.repeat ? 1 : 0);
            break;
        case SDL_KEYUP:
            (void)rf_handle_keyup(ev->key.keysym.sym);
            break;
        case SDL_QUIT:
            if (character_generated && inkey_flag)
                do_cmd_save_game(FALSE);
            rf_save_prefs();
            quit(NULL);
            break;
        default:
            break;
    }
}

/* ========================================================================= */
/* Angband Term Hooks                                                        */
/* ========================================================================= */
static errr Term_xtra_sdl_clear(void)
{
    if (term_surf)
    {
        SDL_FillRect(term_surf, NULL, SDL_MapRGB(term_surf->format, 0, 0, 0));
        term_dirty = 1;
    }
    return 0;
}

static errr Term_wipe_sdl(int col, int row, int n)
{
    SDL_Rect rc;
    if (!term_surf) return 0;
    rc.x = col * term_cw;
    rc.y = row * term_ch;
    rc.w = n * term_cw;
    rc.h = term_ch;
    SDL_FillRect(term_surf, &rc, SDL_MapRGB(term_surf->format, 0, 0, 0));
    term_dirty = 1;
    return 0;
}

static errr Term_text_sdl(int col, int row, int n, byte a, cptr s)
{
    int i;
    if (!term_surf || !s) return 0;
    Term_wipe_sdl(col, row, n);

    /* Track single-cell map writes for glowing projectile VFX (with panel-scroll gating!) */
    if (character_dungeon && n == 1 && !rf_in_text_screen())
    {
        rect_t mr = ui_map_rect();
        if (col >= mr.x && col < mr.x + mr.cx && row >= mr.y && row < mr.y + mr.cy)
        {
            map_writes_this_frame++;
            if (map_writes_this_frame <= 8)
            {
                char ch = s[0];
                if (ch == '*' || ch == '-' || ch == '|' || ch == '/' || ch == '\\')
                {
                    int gx = viewport_origin.x + (col - mr.x);
                    int gy = viewport_origin.y + (row - mr.y);
                    if (in_bounds(gy, gx) && !(cave[gy][gx].o_idx) &&
                        !have_flag(f_info[cave[gy][gx].feat].flags, FF_HAS_GOLD))
                    {
                        int slot = (proj_fx_count < MAX_PROJ_FX) ? proj_fx_count++ : (MAX_PROJ_FX - 1);
                        proj_fx[slot].gx = gx;
                        proj_fx[slot].gy = gy;
                        proj_fx[slot].attr = a;
                        proj_fx[slot].ch = ch;
                        proj_fx[slot].expire = SDL_GetTicks() + 200;
                    }
                }
            }
        }
    }

    for (i = 0; i < n; i++)
    {
        SDL_Surface *gs;
        SDL_Rect dst;
        if (s[i] == ' ') continue;
        gs = term_glyph_get(a, s[i]);
        if (!gs) continue;
        dst.x = (col + i) * term_cw;
        dst.y = row * term_ch;
        SDL_BlitSurface(gs, NULL, term_surf, &dst);
    }
    term_dirty = 1;
    return 0;
}

static errr Term_curs_sdl(int col, int row)
{
    SDL_Rect rc;
    Uint32 ycol;
    if (!term_surf) return 0;
    ycol = SDL_MapRGB(term_surf->format, 240, 220, 80);
    rc.x = col * term_cw; rc.y = row * term_ch; rc.w = term_cw; rc.h = 1;
    SDL_FillRect(term_surf, &rc, ycol);
    rc.y = (row + 1) * term_ch - 1;
    SDL_FillRect(term_surf, &rc, ycol);
    term_dirty = 1;
    return 0;
}

static errr Term_xtra_sdl_event(int v)
{
    SDL_Event ev;

    if (v)
    {
        /* Flush any coalesced mid-turn screen update before waiting */
        if (present_pending) present_all();

        for (;;)
        {
            while (SDL_PollEvent(&ev))
            {
                sdl_handle_event(&ev);
                if (Term->key_head != Term->key_tail) return 0;
            }
            /* Check Hold-Y Quick-Wheel threshold */
            if (rf_y_down && !rf_y_wheel_vis && rf_ui == RF_UI_NONE && !rf_in_text_screen())
            {
                if (SDL_GetTicks() - rf_y_down_ms >= RF_WHEEL_HOLD_MS)
                {
                    rf_y_wheel_vis = 1;
                    present_all();
                }
            }
            /* Tick BFS Auto-Explore / Auto-Travel */
            if (auto_mode != AUTO_NONE && rf_ui == RF_UI_NONE)
            {
                auto_step_tick();
                if (Term->key_head != Term->key_tail) return 0;
            }
            /* Animate active floating damage numbers / spell VFX smoothly */
            if ((float_fx_n > 0 || proj_fx_count > 0) && is_map_graphical_active())
            {
                if (SDL_GetTicks() - last_present_ms >= 33)
                    present_all();
            }
            SDL_Delay(6);
        }
    }
    else
    {
        while (SDL_PollEvent(&ev))
            sdl_handle_event(&ev);
    }
    return 0;
}

static errr Term_xtra_sdl(int n, int v)
{
    switch (n)
    {
        case TERM_XTRA_EVENT:
            return Term_xtra_sdl_event(v);
        case TERM_XTRA_FLUSH:
        {
            SDL_Event ev;
            while (SDL_PollEvent(&ev))
            {
                if (ev.type == SDL_QUIT) quit(NULL);
                else if (ev.type == SDL_KEYUP)
                {
                    if (ev.key.keysym.sym == SDLK_TAB) { rf_l_down = 0; rf_l_used = 0; }
                    else if (ev.key.keysym.sym == SDLK_BACKSPACE) { rf_r_down = 0; rf_r_used = 0; }
                    else if (ev.key.keysym.sym == SDLK_LSHIFT) { rf_y_down = 0; rf_y_used = 0; rf_y_wheel_vis = 0; }
                }
            }
            return 0;
        }
        case TERM_XTRA_CLEAR:
            return Term_xtra_sdl_clear();
        case TERM_XTRA_SOUND:
            sfx_trigger(v);
            return 0;
        case TERM_XTRA_SHAPE:
        {
            int x, y;
            (void)Term_locate(&x, &y);
            return Term_curs_sdl(x, y);
        }
        case TERM_XTRA_FRESH:
        {
            Uint32 now = SDL_GetTicks();
            /* Coalesce sub-18 ms mid-turn flushes to eliminate GC200 page-flip blips! */
            if (last_present_ms != 0 && (now - last_present_ms) < 18 && proj_fx_count == 0)
            {
                present_pending = 1;
                return 0;
            }
            present_all();
            return 0;
        }
        case TERM_XTRA_DELAY:
            if (v > 0)
            {
                if (present_pending) present_all();
                Term_xtra_sdl_event(0);
                SDL_Delay((Uint32)v);
            }
            return 0;
        case TERM_XTRA_REACT:
            refresh_palette();
            clear_glyph_caches();
            return 0;
    }
    return 0;
}

/* ========================================================================= */
/* Initialization & Shutdown                                                 */
/* ========================================================================= */
static void hook_quit(cptr str)
{
    (void)str;
    rf_save_prefs();
    sfx_shutdown();
    free_dcss_atlas();
    free_abolt_atlas();
    clear_glyph_caches();
    if (term_tex)  { SDL_DestroyTexture(term_tex); term_tex = NULL; }
    if (term_surf) { SDL_FreeSurface(term_surf); term_surf = NULL; }
    if (hud_ttf && hud_ttf != term_ttf_8x12) { TTF_CloseFont(hud_ttf); hud_ttf = NULL; }
    if (term_ttf_8x12) { TTF_CloseFont(term_ttf_8x12); term_ttf_8x12 = NULL; }
    term_ttf = NULL;
    if (sdl_ren)   { SDL_DestroyRenderer(sdl_ren); sdl_ren = NULL; }
    if (sdl_win)   { SDL_DestroyWindow(sdl_win); sdl_win = NULL; }
    IMG_Quit();
    TTF_Quit();
    SDL_Quit();
}

const char help_sdl[] = "SDL2 Vivante GC200 2.5D frontend";

int init_sdl(int argc, char *argv[])
{
    char font_path[1024];
    (void)argc; (void)argv;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) < 0)
    {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 2;
    }
    if (TTF_Init() < 0)
    {
        fprintf(stderr, "TTF_Init failed: %s\n", TTF_GetError());
        SDL_Quit();
        return 2;
    }
    (void)IMG_Init(IMG_INIT_PNG);

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_ShowCursor(SDL_DISABLE);

    sdl_win = SDL_CreateWindow("FrogComposband+",
                               SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                               RF_W, RF_H, SDL_WINDOW_FULLSCREEN);
    if (!sdl_win)
    {
        sdl_win = SDL_CreateWindow("FrogComposband+",
                                   SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                                   RF_W, RF_H, 0);
    }
    if (!sdl_win)
    {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        TTF_Quit(); SDL_Quit();
        return 2;
    }

    sdl_ren = SDL_CreateRenderer(sdl_win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!sdl_ren)
        sdl_ren = SDL_CreateRenderer(sdl_win, -1, SDL_RENDERER_SOFTWARE);
    if (!sdl_ren)
    {
        fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(sdl_win); TTF_Quit(); SDL_Quit();
        return 2;
    }

    /* Asset paths */
    path_build(dir_xtra_font, sizeof(dir_xtra_font), ANGBAND_DIR_XTRA, "font");
    path_build(dir_xtra_graf, sizeof(dir_xtra_graf), ANGBAND_DIR_XTRA, "graf");
    path_build(dir_xtra_dcss, sizeof(dir_xtra_dcss), ANGBAND_DIR_XTRA, "tiles/dcss");

    /* Load Sean's beloved crisp 8x12 Bold font for terminal / menus / ASCII */
    path_build(font_path, sizeof(font_path), dir_xtra_font, "8x12xb.fon");
    term_ttf = TTF_OpenFont(font_path, 0);
    if (!term_ttf)
    {
        path_build(font_path, sizeof(font_path), dir_xtra_font, "8x8xb.fon");
        term_ttf = TTF_OpenFont(font_path, 0);
    }
    if (!term_ttf) quit("Cannot open 8x12xb.fon");
    term_ttf_8x12 = term_ttf;
    TTF_SizeText(term_ttf, "M", &term_cw, &term_ch);
    if (term_cw <= 0) term_cw = 8;
    if (term_ch <= 0) term_ch = 12;

    /* Load crisp 6x12 font for compact 320x480 HUD / overlays */
    path_build(font_path, sizeof(font_path), dir_xtra_font, "6x12x.fon");
    hud_ttf = TTF_OpenFont(font_path, 0);
    if (!hud_ttf) hud_ttf = term_ttf;
    TTF_SizeText(hud_ttf, "M", &hud_cw, &hud_ch);
    if (hud_cw <= 0) hud_cw = 6;
    if (hud_ch <= 0) hud_ch = 12;

    term_cols = TERM_W / term_cw; /* 60 cols */
    term_rows = TERM_H / term_ch; /* 26 rows */

    term_surf = SDL_CreateRGBSurface(0, TERM_W, TERM_H, 32,
                                     0x000000FFu, 0x0000FF00u, 0x00FF0000u, 0xFF000000u);
    term_tex  = SDL_CreateTexture(sdl_ren, SDL_PIXELFORMAT_ABGR8888,
                                  SDL_TEXTUREACCESS_STREAMING, TERM_W, TERM_H);

    refresh_palette();
    rf_load_prefs();

    /* Load DCSS 2.5D & Adam Bolt 16x16 hardware atlases */
    (void)load_dcss_atlas();
    (void)load_abolt_atlas();
    if (rf_view == VIEW_DCSS && !dcss_loaded)
        rf_view = abolt_loaded ? VIEW_ABOLT : VIEW_ASCII;

    if (rf_sfx) sfx_init();

    /* Wire up primary Angband Term (no desktop status bar!) */
    term_init(&main_term, term_cols, term_rows, 1024);
    main_term.soft_cursor = TRUE;
    main_term.attr_blank  = TERM_WHITE;
    main_term.char_blank  = ' ';
    main_term.never_frosh = TRUE;
    main_term.xtra_hook   = Term_xtra_sdl;
    main_term.curs_hook   = Term_curs_sdl;
    main_term.wipe_hook   = Term_wipe_sdl;
    main_term.text_hook   = Term_text_sdl;
    angband_term[0] = &main_term;
    Term_activate(&main_term);

    quit_aux = hook_quit;
    return 0;
}

#endif /* USE_SDL */
