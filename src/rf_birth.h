/*
 * FrogComposband+ Native Graphical Handheld Character Creation API
 * Implemented in src/main-sdl-birth.h (compiled into src/main-sdl.c).
 */
#ifndef INCLUDED_RF_BIRTH_H
#define INCLUDED_RF_BIRTH_H

#define RF_BIRTH_MAX_ITEMS 48

typedef struct {
    char label[48];
    char sublabel[36];
    const char *desc;          /* Optional lore/summary (tags auto-stripped) */
    int  cmd;                  /* Command char returned on A press */
    int  help_cmd;             /* Command char returned on X press (0 = menu default) */
    int  preview_race_id;      /* >= 0 to live-preview this race's DCSS sprite */
    int  has_stats;            /* 1 if stats/life/base_hp/exp are populated */
    s16b stats[MAX_STATS];
    int  life;
    int  base_hp;              /* 9999 = N/A (e.g., Personality / Dragon Realm) */
    int  exp;
    int  spell_stat;           /* A_STR..A_CHR or -1 */
    byte is_current;           /* 1 = currently selected choice */
    byte is_toggle;            /* 1 = checkbox mode (Split Personality) */
    byte toggled;              /* 1 = checked ON */
    byte is_accent;            /* 1 = primary emerald-gold CTA row */
} rf_birth_item_t;

typedef struct {
    char title[48];
    char subtitle[64];
    char hint[64];             /* Bottom control hint bar */
    int  is_welcome;           /* 1 = Welcome banner layout (no hero card yet) */
    int  start_cmd;            /* Command returned on Start button (0 = confirm item) */
    int  y_cmd;                /* Command returned on Y button (0 = none) */
    int  help_cmd;             /* Default X button command if item->help_cmd == 0 */
    int  select_cmd;           /* Command returned on Select button (0 = none) */
    int  count;
    rf_birth_item_t items[RF_BIRTH_MAX_ITEMS];
} rf_birth_menu_t;

typedef void (*rf_birth_randname_fn)(char *buf, int max_len);

extern int  rf_birth_menu(const rf_birth_menu_t *m, int *sel_inout);
extern int  rf_birth_stats_ui(const int stat_costs[18], int max_score, int *sel_inout);
extern bool rf_birth_edit_name(char *buf, int max_len, rf_birth_randname_fn rand_fn);
extern bool rf_birth_confirm(const char *title, const char *body);

#endif /* INCLUDED_RF_BIRTH_H */
