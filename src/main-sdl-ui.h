/*
 * FrogComposband+ Native Graphical UI Overlays (Vivante GC200 / 320x480 IPS)
 * Included directly by src/main-sdl.c.
 *
 * Provides 6 unified graphical overlays rendered over the live 2.5D dungeon/town:
 *   1. Unified Gear & Floor Loot (Pack / Equip / Quiver / Floor) + Item Action & Info Cards
 *   2. Live Town Shops / Home / Museum Storefront (synced with shop.c & home.c)
 *   3. 2-Tab Character Sheet (Overview + Resists, Abilities & Mutations)
 *   4. Graphical Spell & Power / Mutation Picker (with 1-tap Cast & Bind-to-Wheel)
 *   5. Graphical Monster Lore Card (visible monster cycler + target lock)
 *   6. Scrollable Color-Coded Message Log
 * Plus:
 *   - Live Monster-Race / Possessor / Mimic / Polymorph Hero Sprite Sync
 *   - Atmospheric Stairs / Dungeon Entry Transition Toast Banner
 */

#ifndef INCLUDED_MAIN_SDL_UI_H
#define INCLUDED_MAIN_SDL_UI_H

/* ========================================================================= */
/* Live Hero Sprite Sync (Monster Races, Possessor, Mimic, Polymorph)        */
/* ========================================================================= */
static int rf_find_dcss_mon_by_char(char ch, const char *hint)
{
    int r;
    for (r = 1; r < max_r_idx && r < MAX_DCSS_MON; r++)
    {
        if (!dcss_mon_tile[r]) continue;
        if (hint && hint[0])
        {
            const char *nm = r_name + r_info[r].name;
            if (nm && strstr(nm, hint)) return dcss_mon_tile[r];
        }
        else if (r_info[r].d_char == ch)
        {
            return dcss_mon_tile[r];
        }
    }
    return 0;
}

static int resolve_hero_dcss_tile(void)
{
    /* 1. Monster Race / Possessor / Mimicry body (exact monster r_idx!) */
    if (p_ptr->current_r_idx > 0 && p_ptr->current_r_idx < MAX_DCSS_MON &&
        dcss_mon_tile[p_ptr->current_r_idx] > 0)
    {
        return dcss_mon_tile[p_ptr->current_r_idx];
    }

    /* 2. Active Polymorph / Shapeshift mimic_form */
    if (p_ptr->mimic_form != MIMIC_NONE)
    {
        if (p_ptr->mimic_form >= 0 && p_ptr->mimic_form < MAX_DCSS_RACE &&
            dcss_race_tile[p_ptr->mimic_form] > 0)
            return dcss_race_tile[p_ptr->mimic_form];
        switch (p_ptr->mimic_form)
        {
            case MIMIC_DEMON:
            case MIMIC_DEMON_LORD:   return dcss_ui_balrog ? dcss_ui_balrog : dcss_ui_hero;
            case MIMIC_DRAGON:       return dcss_ui_dragon ? dcss_ui_dragon : dcss_ui_hero;
            case MIMIC_VAMPIRE:      { int t = rf_find_dcss_mon_by_char('V', "Vampire"); if (t) return t; break; }
            case MIMIC_BAT:          { int t = rf_find_dcss_mon_by_char('b', "bat"); if (t) return t; break; }
            case MIMIC_WOLF:         { int t = rf_find_dcss_mon_by_char('C', "Wolf"); if (t) return t; break; }
            case MIMIC_CLAY_GOLEM:
            case MIMIC_IRON_GOLEM:
            case MIMIC_MITHRIL_GOLEM:
            case MIMIC_COLOSSUS:     { int t = rf_find_dcss_mon_by_char('g', "golem"); if (t) return t; break; }
            case MIMIC_MIST:         { int t = rf_find_dcss_mon_by_char('G', "ghost"); if (t) return t; break; }
            case MIMIC_SMALL_KOBOLD: { int t = rf_find_dcss_mon_by_char('k', "kobold"); if (t) return t; break; }
            default: break;
        }
    }

    /* 3. Base Player Race */
    if (p_ptr->prace < MAX_DCSS_RACE && dcss_race_tile[p_ptr->prace] > 0)
        return dcss_race_tile[p_ptr->prace];
    return dcss_ui_hero;
}

static bool resolve_hero_abolt_rc(abolt_rc_t *out)
{
    if (p_ptr->current_r_idx > 0 && p_ptr->current_r_idx < MAX_DCSS_MON &&
        abolt_mon[p_ptr->current_r_idx].ok)
    {
        *out = abolt_mon[p_ptr->current_r_idx];
        return TRUE;
    }
    if (abolt_player.ok)
    {
        *out = abolt_player;
        return TRUE;
    }
    return FALSE;
}

/* ========================================================================= */
/* Shared UI Sprite Icon Blitters (1:1 Physical Aspect on 320x480 IPS!)      */
/* ========================================================================= */
static void blit_obj_icon(const object_type *o_ptr, int x, int y, int w, int h)
{
    int use_dcss = (rf_view == VIEW_DCSS && dcss_loaded);
    if (!o_ptr) return;
    if (use_dcss)
    {
        blit_dcss_tile(resolve_dcss_obj(o_ptr), x, y, w, h, 255, 255, 255);
        return;
    }
    if (rf_view == VIEW_ABOLT && abolt_loaded)
    {
        if (o_ptr->tval < 128 && o_ptr->sval < 64 && abolt_item[o_ptr->tval][o_ptr->sval].ok)
        {
            blit_abolt_tile(abolt_item[o_ptr->tval][o_ptr->sval].row,
                            abolt_item[o_ptr->tval][o_ptr->sval].col, x, y, w, h, 255, 255, 255);
            return;
        }
        if (o_ptr->tval < 128 && abolt_tval_def[o_ptr->tval].ok)
        {
            blit_abolt_tile(abolt_tval_def[o_ptr->tval].row,
                            abolt_tval_def[o_ptr->tval].col, x, y, w, h, 255, 255, 255);
            return;
        }
    }
    if (dcss_loaded)
        blit_dcss_tile(resolve_dcss_obj(o_ptr), x, y, w, h, 255, 255, 255);
}

static void blit_mon_icon(int ridx, int x, int y, int w, int h)
{
    int use_dcss = (rf_view == VIEW_DCSS && dcss_loaded);
    if (ridx <= 0 || ridx >= MAX_DCSS_MON) return;
    if (use_dcss)
    {
        int tid = (dcss_mon_tile[ridx] > 0) ? dcss_mon_tile[ridx] : dcss_ui_frog;
        blit_dcss_tile(tid, x, y, w, h, 255, 255, 255);
        return;
    }
    if (rf_view == VIEW_ABOLT && abolt_loaded && abolt_mon[ridx].ok)
    {
        blit_abolt_tile(abolt_mon[ridx].row, abolt_mon[ridx].col, x, y, w, h, 255, 255, 255);
        return;
    }
    if (dcss_loaded)
    {
        int tid = (dcss_mon_tile[ridx] > 0) ? dcss_mon_tile[ridx] : dcss_ui_frog;
        blit_dcss_tile(tid, x, y, w, h, 255, 255, 255);
    }
}

static void blit_hero_icon(int x, int y, int w, int h)
{
    int use_dcss = (rf_view == VIEW_DCSS && dcss_loaded);
    if (use_dcss)
    {
        blit_dcss_tile(resolve_hero_dcss_tile(), x, y, w, h, 255, 255, 255);
        return;
    }
    if (rf_view == VIEW_ABOLT && abolt_loaded)
    {
        abolt_rc_t rc;
        if (resolve_hero_abolt_rc(&rc))
        {
            blit_abolt_tile(rc.row, rc.col, x, y, w, h, 255, 255, 255);
            return;
        }
    }
    if (dcss_loaded)
        blit_dcss_tile(resolve_hero_dcss_tile(), x, y, w, h, 255, 255, 255);
}

static void obj_color_rgb(const object_type *o_ptr, Uint8 *r, Uint8 *g, Uint8 *b)
{
    SDL_Color c;
    if (!o_ptr) { *r = 220; *g = 225; *b = 235; return; }
    if (object_is_cursed((object_type *)o_ptr) && obj_is_known((object_type *)o_ptr))
    {
        *r = 250; *g = 95; *b = 95;
        return;
    }
    if (obj_is_art((object_type *)o_ptr) && obj_is_known((object_type *)o_ptr))
    {
        *r = 255; *g = 220; *b = 95;
        return;
    }
    if (obj_is_ego((object_type *)o_ptr) && obj_is_known((object_type *)o_ptr))
    {
        *r = 115; *g = 235; *b = 255;
        return;
    }
    c = rgb_from_attr(tval_to_attr[o_ptr->tval % 128]);
    if (c.r < 90 && c.g < 90 && c.b < 90) { *r = 215; *g = 220; *b = 230; }
    else { *r = c.r; *g = c.g; *b = c.b; }
}

/* ========================================================================= */
/* Atmospheric Stairs / Dungeon Entry Transition Toast Banner                */
/* ========================================================================= */
static char   rf_banner_title[64] = "";
static char   rf_banner_sub[64]   = "";
static Uint32 rf_banner_until     = 0;
static int    rf_banner_prev_dun  = -999;
static int    rf_banner_prev_type = -999;
static int    rf_banner_prev_town = -999;
static int    rf_banner_prev_wild = -1;

static const char *dcss_biome_name(int b)
{
    static const char *names[12] = {
        "Town & Surface", "Deep Dungeon", "Fortress Halls", "Caverns & Mines",
        "Volcanic Depths", "Shadow Crypts", "Enchanted Woods", "Frozen Peaks",
        "Sunken Ruins", "Celestial Spire", "Slime Warren", "Ancient Tomb"
    };
    if (b < 0 || b >= 12) return "Dungeon";
    return names[b];
}

static void check_location_banner(void)
{
    int wild = p_ptr->wild_mode ? 1 : 0;
    if (!character_dungeon || birth_hack) return;
    if (rf_banner_prev_dun == dun_level && rf_banner_prev_type == dungeon_type &&
        rf_banner_prev_town == p_ptr->town_num && rf_banner_prev_wild == wild)
        return;

    /* Suppress on very first frame after load unless changing levels */
    if (rf_banner_prev_wild == -1)
    {
        rf_banner_prev_dun  = dun_level;
        rf_banner_prev_type = dungeon_type;
        rf_banner_prev_town = p_ptr->town_num;
        rf_banner_prev_wild = wild;
        /* Still show a gentle welcome banner on entry! */
    }
    rf_banner_prev_dun  = dun_level;
    rf_banner_prev_type = dungeon_type;
    rf_banner_prev_town = p_ptr->town_num;
    rf_banner_prev_wild = wild;

    if (wild)
    {
        my_strcpy(rf_banner_title, "Wilderness Overworld", sizeof(rf_banner_title));
        my_strcpy(rf_banner_sub, is_daytime() ? "Daylight Travel" : "Moonlit Wilderness", sizeof(rf_banner_sub));
    }
    else if (dun_level <= 0)
    {
        const char *tn = map_name();
        my_strcpy(rf_banner_title, (tn && tn[0]) ? tn : "Town", sizeof(rf_banner_title));
        my_strcpy(rf_banner_sub, is_daytime() ? "Safe Haven (Day)" : "Town (Night)", sizeof(rf_banner_sub));
    }
    else
    {
        const char *dn = map_name();
        my_strcpy(rf_banner_title, (dn && dn[0]) ? dn : "Dungeon", sizeof(rf_banner_title));
        sprintf(rf_banner_sub, "Depth %d ft  -  %s", dun_level * 50, dcss_biome_name(current_dcss_biome()));
    }
    rf_banner_until = SDL_GetTicks() + 2400;
}

static void render_location_banner(void)
{
    Uint32 now = SDL_GetTicks();
    Uint32 rem;
    int alpha = 230;
    int bw = 250, bh = 54;
    int bx = (RF_W - bw) / 2, by = HUD_TOP_H + 14;

    check_location_banner();
    if (rf_banner_until == 0 || now >= rf_banner_until) return;
    if (rf_ui != RF_UI_NONE || rf_shop_state.active) return;

    rem = rf_banner_until - now;
    if (rem < 500) alpha = (int)((rem * 230) / 500);
    if (alpha < 15) return;

    fill_rect(bx, by, bw, bh, 12, 22, 24, (Uint8)alpha);
    draw_box(bx, by, bw, bh, 225, 185, 80, (Uint8)alpha);
    hud_text_sm(bx + 12, by + 8,  250, 225, 115, rf_banner_title, 36);
    hud_text_sm(bx + 12, by + 30, 180, 215, 200, rf_banner_sub,   38);
}

/* ========================================================================= */
/* Overlay 1: Unified Graphical Gear & Floor Loot + Item Action & Info Cards */
/* ========================================================================= */
#define GEAR_TAB_PACK   0
#define GEAR_TAB_EQUIP  1
#define GEAR_TAB_QUIVER 2
#define GEAR_TAB_FLOOR  3
#define GEAR_MAX_ROWS   32

typedef struct {
    obj_ptr obj;
    slot_t  slot;       /* 1-based slot (or 1-based floor index) */
    char    label_ch;   /* 'a'..'z' or '0'..'9' */
    char    prefix[18]; /* e.g. "a)" or "Weapon:" */
} ui_gear_row_t;

typedef struct {
    char label[28];
    int  act_id;
} ui_item_act_t;

enum {
    IACT_USE = 1,
    IACT_WIELD,
    IACT_TAKEOFF,
    IACT_ACTIVATE,
    IACT_CASTBOOK,
    IACT_BROWSEBOOK,
    IACT_STUDYBOOK,
    IACT_FIRE,
    IACT_DROP,
    IACT_THROW,
    IACT_DESTROY,
    IACT_PICKUP,
    IACT_PICKUP_ALL,
    IACT_INFO,
    IACT_WHEEL_BIND
};

static int           ui_gear_tab = GEAR_TAB_PACK;
static int           ui_gear_sel = 0;
static ui_gear_row_t ui_gear_rows[GEAR_MAX_ROWS];
static int           ui_gear_n = 0;

static ui_item_act_t ui_iacts[12];
static int           ui_iact_n = 0;
static int           ui_iact_sel = 0;

static obj_ptr       ui_info_obj = NULL;
static rf_ui_mode_t  ui_info_return = RF_UI_NONE;
static int           ui_info_is_shop = 0;

/* Quick-wheel bind from Gear or Spell overlay */
static wheel_slot_t  ui_pending_wheel;
static rf_ui_mode_t  ui_wheel_return = RF_UI_NONE;
static int           ui_wheel_pick_slot = 0;

static void ui_gear_rebuild(void)
{
    int s, n = 0;
    ui_gear_n = 0;

    if (ui_gear_tab == GEAR_TAB_PACK)
    {
        int mx = pack_max();
        for (s = 1; s <= mx && n < GEAR_MAX_ROWS; s++)
        {
            obj_ptr o = pack_obj(s);
            if (!o) continue;
            ui_gear_rows[n].obj = o;
            ui_gear_rows[n].slot = s;
            ui_gear_rows[n].label_ch = slot_label(s);
            sprintf(ui_gear_rows[n].prefix, "%c)", ui_gear_rows[n].label_ch);
            n++;
        }
    }
    else if (ui_gear_tab == GEAR_TAB_EQUIP)
    {
        int mx = equip_max();
        for (s = 1; s <= mx && n < GEAR_MAX_ROWS; s++)
        {
            obj_ptr o = equip_obj(s);
            const char *sn;
            if (!o) continue;
            sn = equip_describe_slot(s);
            ui_gear_rows[n].obj = o;
            ui_gear_rows[n].slot = s;
            ui_gear_rows[n].label_ch = slot_label(s);
            sprintf(ui_gear_rows[n].prefix, "%c)%.8s", ui_gear_rows[n].label_ch, sn ? sn : "Slot");
            n++;
        }
    }
    else if (ui_gear_tab == GEAR_TAB_QUIVER)
    {
        int mx = quiver_max();
        for (s = 1; s <= mx && n < GEAR_MAX_ROWS; s++)
        {
            obj_ptr o = quiver_obj(s);
            if (!o) continue;
            ui_gear_rows[n].obj = o;
            ui_gear_rows[n].slot = s;
            ui_gear_rows[n].label_ch = slot_label(s);
            sprintf(ui_gear_rows[n].prefix, "%c)", ui_gear_rows[n].label_ch);
            n++;
        }
    }
    else /* GEAR_TAB_FLOOR */
    {
        if (character_dungeon && in_bounds(py, px))
        {
            s16b oi = cave[py][px].o_idx;
            int idx = 1;
            while (oi > 0 && n < GEAR_MAX_ROWS)
            {
                obj_ptr o = &o_list[oi];
                if (o->k_idx)
                {
                    ui_gear_rows[n].obj = o;
                    ui_gear_rows[n].slot = idx;
                    ui_gear_rows[n].label_ch = slot_label(idx);
                    sprintf(ui_gear_rows[n].prefix, "%c)", ui_gear_rows[n].label_ch);
                    n++;
                    idx++;
                }
                oi = o->next_o_idx;
            }
        }
    }

    ui_gear_n = n;
    if (ui_gear_sel >= ui_gear_n) ui_gear_sel = (ui_gear_n > 0) ? (ui_gear_n - 1) : 0;
    if (ui_gear_sel < 0) ui_gear_sel = 0;
}

static void ui_open_gear(int tab)
{
    ui_gear_tab = tab;
    ui_gear_sel = 0;
    ui_gear_rebuild();
    rf_ui = RF_UI_GEAR;
    present_all();
}

static int ui_item_primary_cmd(const object_type *o)
{
    if (!o) return 0;
    switch (o->tval)
    {
        case TV_POTION: return 'q';
        case TV_SCROLL: return 'r';
        case TV_FOOD:   return 'E';
        case TV_STAFF:  return 'u';
        case TV_WAND:   return 'a';
        case TV_ROD:    return 'z';
        default: break;
    }
    if (obj_is_readable_book((obj_ptr)o)) return 'm';
    if (object_is_wearable((obj_ptr)o)) return 'w';
    if (obj_has_effect((obj_ptr)o)) return 'A';
    return 0;
}

static void ui_build_item_actions(void)
{
    obj_ptr o;
    ui_iact_n = 0;
    ui_iact_sel = 0;
    if (ui_gear_n <= 0 || ui_gear_sel < 0 || ui_gear_sel >= ui_gear_n) return;
    o = ui_gear_rows[ui_gear_sel].obj;
    if (!o) return;

    if (ui_gear_tab == GEAR_TAB_PACK)
    {
        switch (o->tval)
        {
            case TV_POTION: my_strcpy(ui_iacts[ui_iact_n].label, "Quaff Potion", 28); ui_iacts[ui_iact_n++].act_id = IACT_USE; break;
            case TV_SCROLL: my_strcpy(ui_iacts[ui_iact_n].label, "Read Scroll",  28); ui_iacts[ui_iact_n++].act_id = IACT_USE; break;
            case TV_FOOD:   my_strcpy(ui_iacts[ui_iact_n].label, "Eat Food",     28); ui_iacts[ui_iact_n++].act_id = IACT_USE; break;
            case TV_STAFF:  my_strcpy(ui_iacts[ui_iact_n].label, "Use Staff",    28); ui_iacts[ui_iact_n++].act_id = IACT_USE; break;
            case TV_WAND:   my_strcpy(ui_iacts[ui_iact_n].label, "Aim Wand",     28); ui_iacts[ui_iact_n++].act_id = IACT_USE; break;
            case TV_ROD:    my_strcpy(ui_iacts[ui_iact_n].label, "Zap Rod",      28); ui_iacts[ui_iact_n++].act_id = IACT_USE; break;
            default: break;
        }
        if (obj_is_readable_book(o))
        {
            my_strcpy(ui_iacts[ui_iact_n].label, "Cast from Book", 28); ui_iacts[ui_iact_n++].act_id = IACT_CASTBOOK;
            my_strcpy(ui_iacts[ui_iact_n].label, "Study New Spell", 28); ui_iacts[ui_iact_n++].act_id = IACT_STUDYBOOK;
            my_strcpy(ui_iacts[ui_iact_n].label, "Browse Book", 28); ui_iacts[ui_iact_n++].act_id = IACT_BROWSEBOOK;
        }
        if (object_is_wearable(o))
        {
            my_strcpy(ui_iacts[ui_iact_n].label, "Wield / Wear", 28); ui_iacts[ui_iact_n++].act_id = IACT_WIELD;
        }
        if (obj_has_effect(o))
        {
            my_strcpy(ui_iacts[ui_iact_n].label, "Activate Item", 28); ui_iacts[ui_iact_n++].act_id = IACT_ACTIVATE;
        }
        my_strcpy(ui_iacts[ui_iact_n].label, "Inspect Info", 28); ui_iacts[ui_iact_n++].act_id = IACT_INFO;
        if (ui_item_primary_cmd(o) > 0)
        {
            my_strcpy(ui_iacts[ui_iact_n].label, "Bind to Quick Wheel", 28); ui_iacts[ui_iact_n++].act_id = IACT_WHEEL_BIND;
        }
        my_strcpy(ui_iacts[ui_iact_n].label, "Drop Item", 28);    ui_iacts[ui_iact_n++].act_id = IACT_DROP;
        my_strcpy(ui_iacts[ui_iact_n].label, "Throw Item", 28);   ui_iacts[ui_iact_n++].act_id = IACT_THROW;
        my_strcpy(ui_iacts[ui_iact_n].label, "Destroy Item", 28); ui_iacts[ui_iact_n++].act_id = IACT_DESTROY;
    }
    else if (ui_gear_tab == GEAR_TAB_EQUIP)
    {
        if (obj_has_effect(o))
        {
            my_strcpy(ui_iacts[ui_iact_n].label, "Activate", 28); ui_iacts[ui_iact_n++].act_id = IACT_ACTIVATE;
        }
        my_strcpy(ui_iacts[ui_iact_n].label, "Take Off", 28);     ui_iacts[ui_iact_n++].act_id = IACT_TAKEOFF;
        my_strcpy(ui_iacts[ui_iact_n].label, "Inspect Info", 28); ui_iacts[ui_iact_n++].act_id = IACT_INFO;
        my_strcpy(ui_iacts[ui_iact_n].label, "Drop Item", 28);    ui_iacts[ui_iact_n++].act_id = IACT_DROP;
    }
    else if (ui_gear_tab == GEAR_TAB_QUIVER)
    {
        my_strcpy(ui_iacts[ui_iact_n].label, "Fire Ammo", 28);    ui_iacts[ui_iact_n++].act_id = IACT_FIRE;
        my_strcpy(ui_iacts[ui_iact_n].label, "Inspect Info", 28); ui_iacts[ui_iact_n++].act_id = IACT_INFO;
        my_strcpy(ui_iacts[ui_iact_n].label, "Drop Ammo", 28);    ui_iacts[ui_iact_n++].act_id = IACT_DROP;
        my_strcpy(ui_iacts[ui_iact_n].label, "Destroy Ammo", 28); ui_iacts[ui_iact_n++].act_id = IACT_DESTROY;
    }
    else /* FLOOR */
    {
        my_strcpy(ui_iacts[ui_iact_n].label, "Pick Up Item", 28); ui_iacts[ui_iact_n++].act_id = IACT_PICKUP;
        if (ui_gear_n > 1)
        {
            my_strcpy(ui_iacts[ui_iact_n].label, "Pick Up All", 28); ui_iacts[ui_iact_n++].act_id = IACT_PICKUP_ALL;
        }
        if (o->tval == TV_POTION || o->tval == TV_SCROLL || o->tval == TV_FOOD)
        {
            my_strcpy(ui_iacts[ui_iact_n].label, "Use from Floor", 28); ui_iacts[ui_iact_n++].act_id = IACT_USE;
        }
        my_strcpy(ui_iacts[ui_iact_n].label, "Inspect Info", 28); ui_iacts[ui_iact_n++].act_id = IACT_INFO;
        my_strcpy(ui_iacts[ui_iact_n].label, "Destroy Item", 28); ui_iacts[ui_iact_n++].act_id = IACT_DESTROY;
    }
}

static void ui_prepare_item_wheel_bind(obj_ptr o, rf_ui_mode_t ret_mode)
{
    char nm[96], clean[24];
    int i, j = 0, cmd;
    if (!o) return;
    cmd = ui_item_primary_cmd(o);
    if (!cmd) cmd = 'q';

    object_desc(nm, o, OD_OMIT_PREFIX | OD_NAME_ONLY);
    /* Build short label & lowercase match token */
    memset(&ui_pending_wheel, 0, sizeof(ui_pending_wheel));
    ui_pending_wheel.kind = WHEEL_ITEM;
    ui_pending_wheel.cmd_ch = cmd;
    ui_pending_wheel.tval = o->tval;
    my_strcpy(ui_pending_wheel.label, nm, sizeof(ui_pending_wheel.label));

    /* Pick a distinctive word (skip "potion of ", "scroll of ", "staff of ", etc.) */
    {
        const char *ofp = strstr(nm, " of ");
        const char *src = ofp ? (ofp + 4) : nm;
        for (i = 0; src[i] && j < 18; i++)
        {
            char c = (char)tolower((unsigned char)src[i]);
            if (c == '[' || c == '(' || c == '{') break;
            clean[j++] = c;
        }
        while (j > 0 && clean[j - 1] == ' ') j--;
        clean[j] = '\0';
        my_strcpy(ui_pending_wheel.match, clean, sizeof(ui_pending_wheel.match));
    }

    ui_wheel_return = ret_mode;
    ui_wheel_pick_slot = 0;
    rf_ui = RF_UI_WHEEL_PICK;
    present_all();
}

static void ui_exec_item_action(int act_id)
{
    ui_gear_row_t *row;
    char lab;
    if (ui_gear_n <= 0 || ui_gear_sel < 0 || ui_gear_sel >= ui_gear_n) return;
    row = &ui_gear_rows[ui_gear_sel];
    lab = row->label_ch;

    if (act_id == IACT_INFO)
    {
        ui_info_obj = row->obj;
        ui_info_is_shop = 0;
        ui_info_return = RF_UI_GEAR;
        rf_ui = RF_UI_ITEM_INFO;
        present_all();
        return;
    }
    if (act_id == IACT_WHEEL_BIND)
    {
        ui_prepare_item_wheel_bind(row->obj, RF_UI_GEAR);
        return;
    }

    rf_ui = RF_UI_NONE;
    present_all();

    if (ui_gear_tab == GEAR_TAB_PACK)
    {
        switch (act_id)
        {
            case IACT_USE:        rf_push_char(ui_item_primary_cmd(row->obj)); rf_push_char(lab); break;
            case IACT_WIELD:      rf_push_char('w'); rf_push_char(lab); break;
            case IACT_ACTIVATE:   rf_push_char('A'); rf_push_char(lab); break;
            case IACT_CASTBOOK:   rf_push_char('m'); rf_push_char(lab); break;
            case IACT_STUDYBOOK:  rf_push_char('G'); rf_push_char(lab); break;
            case IACT_BROWSEBOOK: rf_push_char('b'); rf_push_char(lab); break;
            case IACT_DROP:       rf_push_char('d'); rf_push_char(lab); break;
            case IACT_THROW:      rf_push_char('v'); rf_push_char(lab); break;
            case IACT_DESTROY:    rf_push_char('k'); rf_push_char(lab); break;
            default: break;
        }
    }
    else if (ui_gear_tab == GEAR_TAB_EQUIP)
    {
        switch (act_id)
        {
            case IACT_ACTIVATE: rf_push_char('A'); rf_push_char(lab); break;
            case IACT_TAKEOFF:  rf_push_char('t'); rf_push_char(lab); break;
            case IACT_DROP:     rf_push_char('d'); rf_push_char('/'); rf_push_char(lab); break;
            default: break;
        }
    }
    else if (ui_gear_tab == GEAR_TAB_QUIVER)
    {
        switch (act_id)
        {
            case IACT_FIRE:    rf_push_char('f'); rf_push_char(lab); break;
            case IACT_DROP:    rf_push_char('d'); rf_push_char('/'); rf_push_char('/'); rf_push_char(lab); break;
            case IACT_DESTROY: rf_push_char('k'); rf_push_char('/'); rf_push_char('/'); rf_push_char(lab); break;
            default: break;
        }
    }
    else /* FLOOR */
    {
        switch (act_id)
        {
            case IACT_PICKUP:
                rf_push_char('g');
                if (ui_gear_n > 1) rf_push_char(lab);
                break;
            case IACT_PICKUP_ALL:
                rf_push_char('g');
                rf_push_char('*');
                break;
            case IACT_USE:
                rf_push_char(ui_item_primary_cmd(row->obj));
                rf_push_char('-');
                if (ui_gear_n > 1) rf_push_char(lab);
                break;
            case IACT_DESTROY:
                rf_push_char('k');
                rf_push_char('-');
                if (ui_gear_n > 1) rf_push_char(lab);
                break;
            default: break;
        }
    }
}

static void render_gear_overlay(void)
{
    static const char *tnames[4] = { "Pack", "Equip", "Quiver", "Floor" };
    int i, vis = 9, start = 0;
    int px0 = 8, py0 = 14, pw = RF_W - 16, ph = RF_H - 28;
    int total_wt = pack_weight(NULL) + equip_weight(NULL) + quiver_weight(NULL);
    int max_wt = weight_limit();
    char hdr[64];

    ui_gear_rebuild();
    if (ui_gear_sel >= vis) start = ui_gear_sel - vis + 1;

    fill_rect(px0, py0, pw, ph, 10, 17, 24, 244);
    draw_box(px0, py0, pw, ph, 215, 178, 78, 245);

    /* Tab Strip */
    for (i = 0; i < 4; i++)
    {
        int tx = px0 + 6 + i * 73;
        int ty = py0 + 6;
        int act = (i == ui_gear_tab);
        fill_rect(tx, ty, 70, 22, act ? 42 : 20, act ? 96 : 30, act ? 78 : 42, 255);
        draw_box(tx, ty, 70, 22, act ? 235 : 80, act ? 200 : 100, act ? 90 : 120, 220);
        hud_text_sm(tx + 8, ty + 4, act ? 255 : 175, act ? 245 : 190, act ? 190 : 210, tnames[i], 10);
    }

    /* Weight & Gold Status Line */
    sprintf(hdr, "Wt: %d.%d/%d.%d lb   Gold: %ld",
            total_wt / 10, total_wt % 10, max_wt / 10, max_wt % 10, (long)p_ptr->au);
    hud_text_sm(px0 + 10, py0 + 34, 210, 225, 195, hdr, 46);
    fill_rect(px0 + 6, py0 + 54, pw - 12, 2, 70, 95, 110, 200);

    if (ui_gear_n == 0)
    {
        hud_text_sm(px0 + 24, py0 + 140, 175, 190, 205, "(No items here)", 32);
    }
    else
    {
        for (i = 0; i < vis && (start + i) < ui_gear_n; i++)
        {
            int idx = start + i;
            ui_gear_row_t *row = &ui_gear_rows[idx];
            int ry = py0 + 62 + i * 38;
            int sel = (idx == ui_gear_sel);
            char nm[96], wbuf[16];
            Uint8 cr, cg, cb;

            fill_rect(px0 + 6, ry, pw - 12, 34,
                      sel ? 34 : 16, sel ? 78 : 24, sel ? 92 : 34, 245);
            if (sel) draw_box(px0 + 6, ry, pw - 12, 34, 235, 200, 90, 235);

            /* 16x32 physically square item icon! */
            blit_obj_icon(row->obj, px0 + 10, ry + 1, 16, 32);

            object_desc(nm, row->obj, 0);
            obj_color_rgb(row->obj, &cr, &cg, &cb);
            hud_text_sm(px0 + 30, ry + 2, 240, 210, 115, row->prefix, 11);
            hud_text_sm(px0 + 30, ry + 17, cr, cg, cb, nm, 34);

            sprintf(wbuf, "%d.%d", (row->obj->weight * row->obj->number) / 10,
                    (row->obj->weight * row->obj->number) % 10);
            hud_text_sm(px0 + pw - 42, ry + 2, 165, 185, 205, wbuf, 6);
        }
    }

    fill_rect(px0 + 6, py0 + ph - 32, pw - 12, 2, 70, 95, 110, 200);
    hud_text_sm(px0 + 10, py0 + ph - 24, 185, 210, 225, "L/R:Tab A:Act X:Info Y:Wheel B:Back", 46);
}

static void render_item_act_overlay(void)
{
    int i, bx = 34, by = 66, bw = RF_W - 68, bh;
    obj_ptr o = (ui_gear_n > 0 && ui_gear_sel < ui_gear_n) ? ui_gear_rows[ui_gear_sel].obj : NULL;
    char nm[96];

    /* Draw Gear behind the floating action card */
    render_gear_overlay();
    if (!o || ui_iact_n <= 0) return;

    bh = 82 + ui_iact_n * 28;
    if (bh > RF_H - 80) bh = RF_H - 80;
    by = (RF_H - bh) / 2;

    fill_rect(bx, by, bw, bh, 12, 20, 30, 252);
    draw_box(bx, by, bw, bh, 235, 195, 85, 255);

    blit_obj_icon(o, bx + 10, by + 10, 18, 36);
    object_desc(nm, o, 0);
    hud_text_sm(bx + 34, by + 10, 250, 230, 140, nm, 32);
    hud_text_sm(bx + 34, by + 28, 175, 205, 220, format("Val:%ldgp Wt:%d.%dlb",
                (long)obj_value(o), o->weight / 10, o->weight % 10), 30);

    for (i = 0; i < ui_iact_n; i++)
    {
        int ry = by + 54 + i * 28;
        int sel = (i == ui_iact_sel);
        fill_rect(bx + 10, ry, bw - 20, 24, sel ? 48 : 22, sel ? 105 : 32, sel ? 140 : 46, 255);
        hud_text_sm(bx + 18, ry + 4, 255, 255, 255, ui_iacts[i].label, 28);
    }
}

static void render_item_info_overlay(void)
{
    obj_ptr o = ui_info_obj;
    int bx = 12, by = 22, bw = RF_W - 24, bh = RF_H - 44;
    char nm[128], buf[128];
    u32b flgs[OF_ARRAY_SIZE];
    int y;
    Uint8 cr, cg, cb;

    if (!o) return;
    fill_rect(bx, by, bw, bh, 10, 18, 26, 250);
    draw_box(bx, by, bw, bh, 230, 190, 82, 250);

    /* Large square portrait (26x52) + full name */
    fill_rect(bx + 10, by + 12, 34, 62, 18, 30, 38, 255);
    draw_box(bx + 10, by + 12, 34, 62, 160, 145, 95, 230);
    blit_obj_icon(o, bx + 14, by + 17, 26, 52);

    object_desc(nm, o, 0);
    obj_color_rgb(o, &cr, &cg, &cb);
    hud_text_sm(bx + 52, by + 12, cr, cg, cb, nm, 36);
    if ((int)strlen(nm) > 36)
        hud_text_sm(bx + 52, by + 30, cr, cg, cb, nm + 36, 36);

    sprintf(buf, "Qty:%d  Wt:%d.%dlb  Val:%ldgp",
            o->number, (o->weight * o->number) / 10, (o->weight * o->number) % 10,
            (long)(ui_info_is_shop ? rf_shop_item_price(o) : obj_value(o)));
    hud_text_sm(bx + 52, by + 54, 225, 215, 130, buf, 36);

    fill_rect(bx + 10, by + 82, bw - 20, 2, 85, 110, 125, 200);
    y = by + 92;

    /* Combat / Armor Stats */
    if (o->dd > 0 && o->ds > 0)
    {
        if (obj_is_known(o))
            sprintf(buf, "Damage: %dd%d  (%+d, %+d)", o->dd, o->ds, o->to_h, o->to_d);
        else
            sprintf(buf, "Damage: %dd%d  (unidentified)", o->dd, o->ds);
        hud_text_sm(bx + 14, y, 255, 205, 140, buf, 44);
        y += 22;
    }
    if (o->ac > 0 || (obj_is_known(o) && o->to_a != 0))
    {
        if (obj_is_known(o))
            sprintf(buf, "Armor: [%d, %+d]", o->ac, o->to_a);
        else
            sprintf(buf, "Armor: [%d]", o->ac);
        hud_text_sm(bx + 14, y, 165, 225, 250, buf, 44);
        y += 22;
    }
    if (obj_is_known(o) && o->pval != 0)
    {
        sprintf(buf, "Bonus (pval): %+d", o->pval);
        hud_text_sm(bx + 14, y, 155, 245, 165, buf, 44);
        y += 22;
    }

    /* Known Flags Summary */
    obj_flags_known(o, flgs);
    {
        static const struct { int flag; const char *tag; } ft[] = {
            { OF_SPEED, "Speed" }, { OF_FREE_ACT, "FreeAct" }, { OF_SEE_INVIS, "SeeInv" },
            { OF_HOLD_LIFE, "HoldLife" }, { OF_TELEPATHY, "ESP" }, { OF_REGEN, "Regen" },
            { OF_LEVITATION, "Lev" }, { OF_REFLECT, "Reflect" }, { OF_LITE, "Light" },
            { OF_IM_ACID, "ImAcid" }, { OF_IM_ELEC, "ImElec" }, { OF_IM_FIRE, "ImFire" }, { OF_IM_COLD, "ImCold" },
            { OF_RES_ACID, "rAcid" }, { OF_RES_ELEC, "rElec" }, { OF_RES_FIRE, "rFire" }, { OF_RES_COLD, "rCold" },
            { OF_RES_POIS, "rPois" }, { OF_RES_LITE, "rLite" }, { OF_RES_DARK, "rDark" }, { OF_RES_CONF, "rConf" },
            { OF_RES_NETHER, "rNeth" }, { OF_RES_NEXUS, "rNex" }, { OF_RES_SOUND, "rSnd" }, { OF_RES_SHARDS, "rShrd" },
            { OF_RES_CHAOS, "rChao" }, { OF_RES_DISEN, "rDis" }, { OF_RES_TIME, "rTime" }, { OF_RES_BLIND, "rBlnd" },
            { OF_RES_FEAR, "rFear" }, { OF_SLAY_EVIL, "SlayEvil" }, { OF_SLAY_DRAGON, "SlayDrag" },
            { OF_SLAY_DEMON, "SlayDem" }, { OF_SLAY_UNDEAD, "SlayUnd" }, { OF_BRAND_FIRE, "FireBr" },
            { OF_BRAND_COLD, "ColdBr" }, { OF_BRAND_ELEC, "ElecBr" }, { OF_BRAND_ACID, "AcidBr" },
            { OF_BRAND_POIS, "PoisBr" }, { OF_BRAND_VAMP, "Vamp" }, { OF_VORPAL, "Vorpal" },
            { OF_SUST_STR, "sSTR" }, { OF_SUST_INT, "sINT" }, { OF_SUST_WIS, "sWIS" },
            { OF_SUST_DEX, "sDEX" }, { OF_SUST_CON, "sCON" }, { OF_SUST_CHR, "sCHR" },
        };
        int i, n = (int)(sizeof(ft) / sizeof(ft[0])), col = 0;
        char line[64];
        line[0] = '\0';
        for (i = 0; i < n && y < by + bh - 56; i++)
        {
            if (have_flag(flgs, ft[i].flag))
            {
                if (col > 0) my_strcat(line, " ", sizeof(line));
                my_strcat(line, ft[i].tag, sizeof(line));
                col++;
                if ((int)strlen(line) >= 34)
                {
                    hud_text_sm(bx + 14, y, 165, 240, 215, line, 44);
                    y += 20;
                    line[0] = '\0';
                    col = 0;
                }
            }
        }
        if (line[0] && y < by + bh - 56)
        {
            hud_text_sm(bx + 14, y, 165, 240, 215, line, 44);
            y += 22;
        }
    }

    if (object_is_cursed(o) && obj_is_known(o))
    {
        hud_text_sm(bx + 14, y, 255, 95, 95, "WARNING: This item is CURSED!", 42);
        y += 22;
    }
    if (obj_has_effect(o))
    {
        hud_text_sm(bx + 14, y, 255, 225, 110, "Can be Activated ('A')", 42);
        y += 22;
    }
    if (!obj_is_known(o))
    {
        hud_text_sm(bx + 14, y, 180, 195, 215, "Identify this item to reveal all properties.", 44);
    }

    fill_rect(bx + 10, by + bh - 34, bw - 20, 2, 85, 110, 125, 200);
    hud_text_sm(bx + 14, by + bh - 25, 190, 215, 235, "Press A or B to return", 42);
}

/* ========================================================================= */
/* Overlay 2: Native Graphical Town Shops / Home / Museum                    */
/* ========================================================================= */
static int ui_shop_act_sel = 0;

static void render_shop_overlay(void)
{
    int px0 = 8, py0 = 12, pw = RF_W - 16, ph = RF_H - 24;
    int vis = 9, i, max_s, top_s;
    char hdr[80], sub[80];

    if (!rf_shop_state.active || rf_shop_state.subprompt || !rf_shop_state.inv) return;

    max_s = inv_last(rf_shop_state.inv, obj_exists);
    if (max_s < 0) max_s = 0;
    top_s = 1;
    if (rf_shop_state.cur > vis)
        top_s = rf_shop_state.cur - vis + 1;

    fill_rect(px0, py0, pw, ph, 10, 17, 24, 244);
    draw_box(px0, py0, pw, ph, 225, 185, 80, 248);

    /* Shop Header */
    hud_text_sm(px0 + 10, py0 + 8, 250, 225, 115, rf_shop_state.title, 34);
    if (!rf_shop_state.is_home && !rf_shop_state.is_museum)
        sprintf(sub, "%s  (Purse: %d)", rf_shop_state.owner, rf_shop_state.owner_purse);
    else
        my_strcpy(sub, rf_shop_state.owner, sizeof(sub));
    hud_text_sm(px0 + 10, py0 + 28, 175, 215, 200, sub, 44);

    sprintf(hdr, "Your Gold: %ld gp   Items: %d", (long)p_ptr->au, inv_count_slots(rf_shop_state.inv, obj_exists));
    hud_text_sm(px0 + 10, py0 + 48, 255, 220, 95, hdr, 44);
    fill_rect(px0 + 6, py0 + 68, pw - 12, 2, 80, 105, 115, 210);

    if (max_s == 0)
    {
        hud_text_sm(px0 + 24, py0 + 150, 175, 195, 210, "(Empty)", 24);
    }
    else
    {
        for (i = 0; i < vis && (top_s + i) <= max_s; i++)
        {
            slot_t sl = top_s + i;
            obj_ptr o = inv_obj(rf_shop_state.inv, sl);
            int ry = py0 + 74 + i * 37;
            int sel = (sl == rf_shop_state.cur);
            char nm[96], pbuf[20];
            Uint8 cr, cg, cb;
            int price;

            if (!o) continue;
            fill_rect(px0 + 6, ry, pw - 12, 33,
                      sel ? 36 : 16, sel ? 82 : 24, sel ? 94 : 34, 245);
            if (sel) draw_box(px0 + 6, ry, pw - 12, 33, 240, 205, 92, 240);

            blit_obj_icon(o, px0 + 10, ry + 1, 16, 31);
            object_desc(nm, o, 0);
            obj_color_rgb(o, &cr, &cg, &cb);
            hud_text_sm(px0 + 30, ry + 2, cr, cg, cb, nm, 33);

            price = rf_shop_item_price(o);
            if (!rf_shop_state.is_home && !rf_shop_state.is_museum)
            {
                sprintf(pbuf, "%dgp", price);
                hud_text_sm(px0 + 30, ry + 17,
                            (price <= p_ptr->au) ? 140 : 225,
                            (price <= p_ptr->au) ? 245 : 100,
                            (price <= p_ptr->au) ? 145 : 100, pbuf, 14);
            }
            else
            {
                sprintf(pbuf, "Val %d  %d.%dlb", price, o->weight / 10, o->weight % 10);
                hud_text_sm(px0 + 30, ry + 17, 175, 205, 220, pbuf, 26);
            }
        }
    }

    fill_rect(px0 + 6, py0 + ph - 32, pw - 12, 2, 80, 105, 115, 210);
    hud_text_sm(px0 + 10, py0 + ph - 24, 190, 215, 235,
                rf_shop_state.is_home ? "A:Take/Act  Y:Store  X:Info  B:Exit"
                : (rf_shop_state.is_museum ? "A:Info  Y:Donate  X:Info  B:Exit"
                   : "A:Buy/Act  Y:Sell  X:Info  B:Exit"), 46);
}

static void render_shop_act_overlay(void)
{
    static const char *shop_opts[5] = {
        "Buy Selected Item", "Sell Item from Pack", "Inspect Item Info", "Shuffle Stock (S)", "Leave Shop"
    };
    static const char *home_opts[4] = {
        "Take Selected Item", "Store Item from Pack", "Inspect Item Info", "Leave Home"
    };
    const char **opts = rf_shop_state.is_home ? home_opts : shop_opts;
    int n = rf_shop_state.is_home ? 4 : 5;
    int i, bx = 38, bw = RF_W - 76, bh = 54 + n * 30, by = (RF_H - bh) / 2;

    fill_rect(bx, by, bw, bh, 12, 20, 30, 252);
    draw_box(bx, by, bw, bh, 235, 195, 85, 255);
    hud_text_sm(bx + 14, by + 10, 245, 220, 115,
                rf_shop_state.is_home ? "HOME ACTIONS" : "SHOP ACTIONS", 28);
    for (i = 0; i < n; i++)
    {
        int ry = by + 38 + i * 30;
        int sel = (i == ui_shop_act_sel);
        fill_rect(bx + 10, ry, bw - 20, 26, sel ? 48 : 22, sel ? 105 : 32, sel ? 140 : 46, 255);
        hud_text_sm(bx + 18, ry + 5, 255, 255, 255, opts[i], 26);
    }
}

/* ========================================================================= */
/* Overlay 3: 2-Tab Graphical Character Sheet                                */
/* ========================================================================= */
static int ui_char_tab = 0; /* 0 = Overview, 1 = Resists & Mutations */

static void fmt_stat_val(int v, char *out)
{
    if (v <= 18) sprintf(out, "%d", v);
    else sprintf(out, "18/%02d", v - 18);
}

static void render_charsheet_overlay(void)
{
    static const char *snames[6] = { "STR", "INT", "WIS", "DEX", "CON", "CHR" };
    int px0 = 8, py0 = 12, pw = RF_W - 16, ph = RF_H - 24;
    char buf[96];
    int i;

    fill_rect(px0, py0, pw, ph, 10, 17, 25, 246);
    draw_box(px0, py0, pw, ph, 220, 182, 80, 248);

    /* Top 2-Tab Header */
    for (i = 0; i < 2; i++)
    {
        int tx = px0 + 8 + i * 146;
        int act = (i == ui_char_tab);
        fill_rect(tx, py0 + 6, 140, 22, act ? 42 : 20, act ? 96 : 30, act ? 78 : 42, 255);
        draw_box(tx, py0 + 6, 140, 22, act ? 235 : 85, act ? 200 : 105, act ? 90 : 125, 220);
        hud_text_sm(tx + 12, py0 + 10, act ? 255 : 175, act ? 245 : 190, act ? 185 : 210,
                    i == 0 ? "Hero Overview" : "Resists & Mut", 18);
    }

    if (ui_char_tab == 0)
    {
        race_t *rptr = get_race();
        class_t *cptr = get_class();
        personality_ptr pptr = get_personality();
        int spd = p_ptr->pspeed - 110;
        int blows = NUM_BLOWS(0) / 100;
        if (blows < 1) blows = 1;

        /* Hero Portrait + Identity */
        fill_rect(px0 + 10, py0 + 36, 36, 64, 16, 28, 36, 255);
        draw_box(px0 + 10, py0 + 36, 36, 64, 210, 175, 80, 230);
        blit_hero_icon(px0 + 15, py0 + 42, 26, 52);

        hud_text_sm(px0 + 54, py0 + 38, 250, 225, 115,
                    player_name[0] ? player_name : "Hero", 24);
        sprintf(buf, "%s %s", rptr ? rptr->name : "", cptr ? cptr->name : "");
        hud_text_sm(px0 + 54, py0 + 56, 185, 235, 210, buf, 34);
        sprintf(buf, "%s  Lv %d  Gold %ld",
                pptr ? pptr->name : "", p_ptr->lev, (long)p_ptr->au);
        hud_text_sm(px0 + 54, py0 + 74, 215, 210, 160, buf, 34);

        fill_rect(px0 + 8, py0 + 108, pw - 16, 2, 75, 100, 115, 200);

        /* 6 Primary Stats (2 columns x 3 rows) */
        for (i = 0; i < 6; i++)
        {
            int sx = px0 + 12 + (i / 3) * 144;
            int sy = py0 + 118 + (i % 3) * 26;
            char sv[16];
            int drained = (p_ptr->stat_cur[i] < p_ptr->stat_max[i]);
            fmt_stat_val(p_ptr->stat_use[i], sv);
            fill_rect(sx, sy, 134, 22, 18, 28, 38, 255);
            hud_text_sm(sx + 6,  sy + 3, 220, 205, 135, snames[i], 5);
            hud_text_sm(sx + 48, sy + 3,
                        drained ? 255 : 130, drained ? 145 : 245, drained ? 95 : 165, sv, 10);
        }

        fill_rect(px0 + 8, py0 + 202, pw - 16, 2, 75, 100, 115, 200);

        /* Combat & Vitals */
        sprintf(buf, "HP: %ld / %ld     SP: %ld / %ld",
                (long)p_ptr->chp, (long)p_ptr->mhp, (long)p_ptr->csp, (long)p_ptr->msp);
        hud_text_sm(px0 + 12, py0 + 212, 240, 245, 255, buf, 44);

        sprintf(buf, "AC: %d (%d%+d)   Speed: %+d",
                p_ptr->dis_ac + p_ptr->dis_to_a, p_ptr->dis_ac, p_ptr->dis_to_a, spd);
        hud_text_sm(px0 + 12, py0 + 236, 165, 225, 250, buf, 44);

        sprintf(buf, "Blows/rnd: %d.%02d   Shots/rnd: %d.%02d",
                NUM_BLOWS(0) / 100, NUM_BLOWS(0) % 100,
                NUM_SHOTS / 100, NUM_SHOTS % 100);
        hud_text_sm(px0 + 12, py0 + 260, 250, 200, 135, buf, 44);

        sprintf(buf, "XP: %ld / %ld", (long)p_ptr->exp, (long)p_ptr->max_exp);
        hud_text_sm(px0 + 12, py0 + 284, 180, 235, 170, buf, 44);

        sprintf(buf, "Location: %s (Max %dft)", map_name(), max_dlv[dungeon_type] * 50);
        hud_text_sm(px0 + 12, py0 + 308, 195, 205, 225, buf, 44);

        sprintf(buf, "Game Turn: %ld   Food: %s", (long)game_turn,
                (p_ptr->food < PY_FOOD_ALERT) ? "Hungry" : (p_ptr->food >= PY_FOOD_MAX ? "Gorged" : "Full"));
        hud_text_sm(px0 + 12, py0 + 332, 185, 200, 215, buf, 44);
    }
    else
    {
        /* Tab 1: 18 Resistances (3 columns x 6 rows) */
        hud_text_sm(px0 + 12, py0 + 36, 245, 220, 115, "RESISTANCES", 20);
        for (i = 0; i < RES_MAX && i < 18; i++)
        {
            int col = i / 6;
            int row = i % 6;
            int rx = px0 + 10 + col * 96;
            int ry = py0 + 58 + row * 24;
            int pct = res_pct_known(i);
            const char *rn = res_name(i);
            char vbuf[16];
            Uint8 vr = 115, vg = 125, vb = 140;

            if (pct >= 100)     { my_strcpy(vbuf, "IMM", 16); vr = 255; vg = 220; vb = 80; }
            else if (pct > 0)   { sprintf(vbuf, "%d%%", pct); vr = 110; vg = 245; vb = 155; }
            else if (pct < 0)   { sprintf(vbuf, "%d%%", pct); vr = 255; vg = 90;  vb = 90; }
            else                { my_strcpy(vbuf, "---", 16); }

            hud_text_sm(rx,      ry, 200, 210, 225, rn ? rn : "?", 6);
            hud_text_sm(rx + 46, ry, vr, vg, vb, vbuf, 6);
        }

        fill_rect(px0 + 8, py0 + 206, pw - 16, 2, 75, 100, 115, 200);

        /* Core Abilities */
        hud_text_sm(px0 + 12, py0 + 214, 245, 220, 115, "ABILITIES", 20);
        buf[0] = '\0';
        if (p_ptr->free_act)     my_strcat(buf, "FreeAct ", sizeof(buf));
        if (p_ptr->see_inv)      my_strcat(buf, "SeeInv ", sizeof(buf));
        if (p_ptr->hold_life)    my_strcat(buf, "HoldLife ", sizeof(buf));
        if (p_ptr->telepathy)    my_strcat(buf, "ESP ", sizeof(buf));
        if (p_ptr->levitation)   my_strcat(buf, "Lev ", sizeof(buf));
        if (p_ptr->regen > 100)  my_strcat(buf, "Regen ", sizeof(buf));
        if (p_ptr->reflect)      my_strcat(buf, "Reflect ", sizeof(buf));
        if (p_ptr->slow_digest)  my_strcat(buf, "SlowDig ", sizeof(buf));
        if (!buf[0]) my_strcpy(buf, "(None yet)", sizeof(buf));
        hud_text_sm(px0 + 12, py0 + 236, 130, 235, 245, buf, 44);
        if ((int)strlen(buf) > 44)
            hud_text_sm(px0 + 12, py0 + 256, 130, 235, 245, buf + 44, 44);

        fill_rect(px0 + 8, py0 + 282, pw - 16, 2, 75, 100, 115, 200);

        /* Active Mutations */
        hud_text_sm(px0 + 12, py0 + 290, 245, 220, 115, "MUTATIONS", 20);
        {
            int m, my = py0 + 312, found = 0;
            for (m = 0; m < MAX_MUTATIONS && my < py0 + ph - 44; m++)
            {
                if (mut_present(m))
                {
                    char mbuf[80];
                    mut_name(m, mbuf);
                    hud_text_sm(px0 + 12, my, 235, 175, 255, mbuf, 44);
                    my += 20;
                    found++;
                }
            }
            if (!found)
                hud_text_sm(px0 + 12, my, 155, 170, 185, "(No mutations)", 30);
        }
    }

    fill_rect(px0 + 8, py0 + ph - 32, pw - 16, 2, 75, 100, 115, 200);
    hud_text_sm(px0 + 10, py0 + ph - 24, 185, 210, 230, "L/R:Tab  X:Full ASCII Sheet  B:Close", 46);
}

/* ========================================================================= */
/* Overlay 4: Graphical Spell & Power / Mutation Picker                      */
/* ========================================================================= */
#define MAX_UI_SPELLS 64
typedef struct {
    char name[40];
    char desc[72];
    int  cost;
    int  fail;
    int  is_power;    /* 0 = Spell ('m'), 1 = Power ('U') */
    int  is_realm;    /* 1 = Realm spellbook (needs book_ch + spell_ch) */
    char book_ch;     /* pack slot letter of spellbook (for realm spells) */
    char spell_ch;    /* spell letter inside book or table */
} ui_spell_entry_t;

static int              ui_spell_tab = 0; /* 0 = Spells, 1 = Powers & Mutations */
static int              ui_spell_sel = 0;
static ui_spell_entry_t ui_spell_list[MAX_UI_SPELLS];
static int              ui_spell_n = 0;

static void ui_rebuild_spells(void)
{
    int i, n = 0;
    ui_spell_n = 0;

    if (ui_spell_tab == 0)
    {
        /* Mode A: Realm Spellbooks in Pack */
        if (p_ptr->realm1 || p_ptr->pclass == CLASS_SORCERER || p_ptr->pclass == CLASS_RED_MAGE)
        {
            int mx = pack_max();
            for (i = 1; i <= mx && n < MAX_UI_SPELLS; i++)
            {
                obj_ptr book = pack_obj(i);
                int realm, sp, idx_in_book = 0;
                if (!book || !obj_is_readable_book(book)) continue;
                realm = tval2realm(book->tval);
                for (sp = 0; sp < 8 && n < MAX_UI_SPELLS; sp++)
                {
                    int sidx = book->sval * 8 + sp;
                    magic_type *s_ptr;
                    int cost;
                    const char *sn, *sd;
                    if (sidx >= 32) break;
                    if (!spell_okay(sidx, TRUE, FALSE, realm, FALSE))
                    {
                        /* Still count slot letter in book (a..h) */
                        idx_in_book++;
                        continue;
                    }
                    if (!is_magic(realm))
                        s_ptr = &technic_info[realm - MIN_TECHNIC][sidx];
                    else
                        s_ptr = &mp_ptr->info[realm - 1][sidx];
                    cost = (realm == REALM_HISSATSU) ? s_ptr->smana : s_ptr->smana;
                    sn = do_spell(realm, sidx, SPELL_NAME);
                    sd = do_spell(realm, sidx, SPELL_DESC);

                    my_strcpy(ui_spell_list[n].name, sn ? sn : "Spell", sizeof(ui_spell_list[n].name));
                    my_strcpy(ui_spell_list[n].desc, sd ? sd : "", sizeof(ui_spell_list[n].desc));
                    ui_spell_list[n].cost = cost;
                    ui_spell_list[n].fail = spell_chance(sidx, realm);
                    ui_spell_list[n].is_power = 0;
                    ui_spell_list[n].is_realm = 1;
                    ui_spell_list[n].book_ch = slot_label(i);
                    ui_spell_list[n].spell_ch = (char)('a' + idx_in_book);
                    n++;
                    idx_in_book++;
                }
            }
        }
        /* Mode B: Class / Monster Spell Table (Mindcrafter, Warlock, Psion, Monster Races, etc.) */
        if (n == 0 && get_caster_info() != NULL)
        {
            power_info tbl[MAX_SPELLS];
            int ct = get_spell_table(tbl, MAX_SPELLS, TRUE);
            for (i = 0; i < ct && n < MAX_UI_SPELLS; i++)
            {
                const char *sn = get_spell_name(tbl[i].spell.fn);
                const char *sd = get_spell_desc(tbl[i].spell.fn);
                if (tbl[i].spell.level > p_ptr->lev) continue;
                my_strcpy(ui_spell_list[n].name, sn ? sn : "Spell", sizeof(ui_spell_list[n].name));
                my_strcpy(ui_spell_list[n].desc, sd ? sd : "", sizeof(ui_spell_list[n].desc));
                ui_spell_list[n].cost = calculate_cost(tbl[i].spell.cost);
                ui_spell_list[n].fail = calculate_fail_rate(tbl[i].spell.level, tbl[i].spell.fail, tbl[i].stat);
                ui_spell_list[n].is_power = 0;
                ui_spell_list[n].is_realm = 0;
                ui_spell_list[n].book_ch = 0;
                ui_spell_list[n].spell_ch = (i < 26) ? (char)('a' + i) : (char)('A' + (i - 26));
                n++;
            }
        }
    }
    else
    {
        /* Tab 1: Racial Powers, Class Powers & Active Mutations */
        power_info tbl[MAX_SPELLS];
        int ct = get_power_table(tbl);
        for (i = 0; i < ct && n < MAX_UI_SPELLS; i++)
        {
            const char *sn = get_spell_name(tbl[i].spell.fn);
            const char *sd = get_spell_desc(tbl[i].spell.fn);
            my_strcpy(ui_spell_list[n].name, sn ? sn : "Power", sizeof(ui_spell_list[n].name));
            my_strcpy(ui_spell_list[n].desc, sd ? sd : "", sizeof(ui_spell_list[n].desc));
            ui_spell_list[n].cost = tbl[i].spell.cost;
            ui_spell_list[n].fail = calculate_fail_rate(tbl[i].spell.level, tbl[i].spell.fail, tbl[i].stat);
            ui_spell_list[n].is_power = 1;
            ui_spell_list[n].is_realm = 0;
            ui_spell_list[n].book_ch = 0;
            ui_spell_list[n].spell_ch = (i < 26) ? (char)('a' + i) : (char)('A' + (i - 26));
            n++;
        }
    }

    ui_spell_n = n;
    if (ui_spell_sel >= ui_spell_n) ui_spell_sel = (ui_spell_n > 0) ? (ui_spell_n - 1) : 0;
    if (ui_spell_sel < 0) ui_spell_sel = 0;
}

static void ui_open_spell_picker(int tab)
{
    ui_spell_tab = tab;
    ui_spell_sel = 0;
    ui_rebuild_spells();
    /* Auto-fallback to Powers tab if Spells tab is empty (e.g. Warrior!) */
    if (ui_spell_tab == 0 && ui_spell_n == 0)
    {
        ui_spell_tab = 1;
        ui_rebuild_spells();
    }
    rf_ui = RF_UI_SPELL;
    present_all();
}

static void render_spell_overlay(void)
{
    int px0 = 8, py0 = 12, pw = RF_W - 16, ph = RF_H - 24;
    int vis = 10, start = 0, i;
    char hdr[64];

    if (ui_spell_sel >= vis) start = ui_spell_sel - vis + 1;

    fill_rect(px0, py0, pw, ph, 10, 16, 28, 246);
    draw_box(px0, py0, pw, ph, 130, 175, 240, 248);

    /* 2-Tab Header */
    for (i = 0; i < 2; i++)
    {
        int tx = px0 + 8 + i * 146;
        int act = (i == ui_spell_tab);
        fill_rect(tx, py0 + 6, 140, 22, act ? 42 : 20, act ? 78 : 28, act ? 148 : 44, 255);
        draw_box(tx, py0 + 6, 140, 22, act ? 150 : 75, act ? 210 : 95, act ? 255 : 120, 225);
        hud_text_sm(tx + 16, py0 + 10, act ? 255 : 170, act ? 245 : 185, act ? 255 : 210,
                    i == 0 ? "Spells (m)" : "Powers (U)", 16);
    }

    sprintf(hdr, "SP: %ld/%ld   HP: %ld/%ld   (%d available)",
            (long)p_ptr->csp, (long)p_ptr->msp, (long)p_ptr->chp, (long)p_ptr->mhp, ui_spell_n);
    hud_text_sm(px0 + 10, py0 + 34, 155, 210, 255, hdr, 46);
    fill_rect(px0 + 6, py0 + 54, pw - 12, 2, 75, 105, 140, 210);

    if (ui_spell_n == 0)
    {
        hud_text_sm(px0 + 20, py0 + 150, 175, 195, 215,
                    ui_spell_tab == 0 ? "(No spells known yet - try Powers tab)" : "(No racial/class powers)", 42);
    }
    else
    {
        for (i = 0; i < vis && (start + i) < ui_spell_n; i++)
        {
            int idx = start + i;
            ui_spell_entry_t *sp = &ui_spell_list[idx];
            int ry = py0 + 60 + i * 31;
            int sel = (idx == ui_spell_sel);
            char cbuf[12], fbuf[10];

            fill_rect(px0 + 6, ry, pw - 12, 27,
                      sel ? 38 : 16, sel ? 78 : 24, sel ? 138 : 38, 245);
            if (sel) draw_box(px0 + 6, ry, pw - 12, 27, 155, 215, 255, 240);

            hud_text_sm(px0 + 12, ry + 5, 245, 248, 255, sp->name, 26);

            sprintf(cbuf, "%dMP", sp->cost);
            hud_text_sm(px0 + pw - 92, ry + 5,
                        (sp->cost <= p_ptr->csp) ? 120 : 250,
                        (sp->cost <= p_ptr->csp) ? 220 : 105,
                        (sp->cost <= p_ptr->csp) ? 255 : 105, cbuf, 7);

            sprintf(fbuf, "%d%%", sp->fail);
            hud_text_sm(px0 + pw - 44, ry + 5,
                        (sp->fail <= 10) ? 120 : (sp->fail <= 35 ? 250 : 255),
                        (sp->fail <= 10) ? 245 : (sp->fail <= 35 ? 215 : 95),
                        (sp->fail <= 10) ? 145 : 90, fbuf, 5);
        }

        /* Selected spell description box */
        fill_rect(px0 + 8, py0 + ph - 74, pw - 16, 36, 16, 24, 38, 255);
        draw_box(px0 + 8, py0 + ph - 74, pw - 16, 36, 85, 115, 150, 200);
        hud_text_sm(px0 + 14, py0 + ph - 68, 215, 230, 245,
                    ui_spell_list[ui_spell_sel].desc[0] ? ui_spell_list[ui_spell_sel].desc : "Ready to cast.", 44);
    }

    hud_text_sm(px0 + 10, py0 + ph - 26, 185, 210, 235, "L/R:Tab  A:Cast  Y:Bind Wheel  B:Close", 46);
}

/* ========================================================================= */
/* Overlay 5: Graphical Monster Lore Card                                    */
/* ========================================================================= */
static int ui_mon_list[64];
static int ui_mon_n = 0;
static int ui_mon_idx = 0;

static void ui_open_mon_lore(void)
{
    int i, best = 0, best_d = 99999;
    ui_mon_n = 0;
    ui_mon_idx = 0;

    for (i = 1; i < m_max && ui_mon_n < 64; i++)
    {
        monster_type *m = &m_list[i];
        if (m->r_idx && m->ml)
        {
            int dx = m->fx - px, dy = m->fy - py;
            int d2 = dx * dx + dy * dy;
            if (target_who == i)
            {
                best = ui_mon_n;
                best_d = -1;
            }
            else if (d2 < best_d)
            {
                best = ui_mon_n;
                best_d = d2;
            }
            ui_mon_list[ui_mon_n++] = i;
        }
    }
    ui_mon_idx = best;
    rf_ui = RF_UI_MON_INFO;
    present_all();
}

static void render_mon_lore_overlay(void)
{
    int px0 = 10, py0 = 18, pw = RF_W - 20, ph = RF_H - 36;
    char buf[96];

    fill_rect(px0, py0, pw, ph, 12, 16, 26, 248);
    draw_box(px0, py0, pw, ph, 225, 160, 78, 250);

    if (ui_mon_n <= 0)
    {
        hud_text_sm(px0 + 16, py0 + 14, 245, 215, 110, "MONSTER LORE", 24);
        hud_text_sm(px0 + 16, py0 + 140, 185, 200, 220, "No visible monsters nearby.", 36);
        hud_text_sm(px0 + 16, py0 + ph - 28, 185, 210, 230, "Press A or B to close", 36);
        return;
    }

    {
        int mid = ui_mon_list[ui_mon_idx];
        monster_type *m = &m_list[mid];
        int ridx = (m->ap_r_idx > 0 && m->ap_r_idx < MAX_DCSS_MON) ? m->ap_r_idx : m->r_idx;
        monster_race *rp = &r_info[ridx];
        int is_uniq = (rp->flags1 & RF1_UNIQUE) ? 1 : 0;
        char mname[64], tags[96], st[80];
        int y, b;

        monster_desc(mname, m, MD_ASSUME_VISIBLE | MD_INDEF_HIDDEN);

        /* Header count */
        sprintf(buf, "MONSTER LORE (%d/%d)", ui_mon_idx + 1, ui_mon_n);
        hud_text_sm(px0 + 12, py0 + 10, 245, 215, 110, buf, 30);

        /* Monster Portrait Box (square 28x56) */
        fill_rect(px0 + 12, py0 + 36, 40, 68, 18, 24, 34, 255);
        draw_box(px0 + 12, py0 + 36, 40, 68, is_uniq ? 255 : 150, is_uniq ? 210 : 155, is_uniq ? 60 : 165, 255);
        blit_mon_icon(ridx, px0 + 18, py0 + 42, 28, 56);

        hud_text_sm(px0 + 60, py0 + 38, is_uniq ? 255 : 248, is_uniq ? 220 : 240, is_uniq ? 90 : 210, mname, 30);
        sprintf(buf, "Depth: Lv %d   XP: %ld", rp->level, (long)rp->mexp);
        hud_text_sm(px0 + 60, py0 + 58, 185, 225, 200, buf, 32);

        /* Live HP bar */
        sprintf(buf, "HP: %d / %d (%dd%d)", m->hp, m->maxhp, rp->hdice, rp->hside);
        hud_text_sm(px0 + 60, py0 + 78, 255, 175, 145, buf, 32);

        fill_rect(px0 + 10, py0 + 114, pw - 20, 2, 85, 105, 125, 200);

        sprintf(buf, "AC: %d    Speed: %+d", rp->ac, (int)rp->speed - 110);
        hud_text_sm(px0 + 14, py0 + 124, 170, 225, 250, buf, 42);

        /* Race / Alignment Tags */
        tags[0] = '\0';
        if (is_uniq)                my_strcat(tags, "Unique ", sizeof(tags));
        if (rp->flags3 & RF3_EVIL)  my_strcat(tags, "Evil ", sizeof(tags));
        if (rp->flags3 & RF3_DRAGON)my_strcat(tags, "Dragon ", sizeof(tags));
        if (rp->flags3 & RF3_DEMON) my_strcat(tags, "Demon ", sizeof(tags));
        if (rp->flags3 & RF3_UNDEAD)my_strcat(tags, "Undead ", sizeof(tags));
        if (rp->flags3 & RF3_ANIMAL)my_strcat(tags, "Animal ", sizeof(tags));
        if (rp->flags3 & RF3_GIANT) my_strcat(tags, "Giant ", sizeof(tags));
        if (rp->flags3 & RF3_ORC)   my_strcat(tags, "Orc ", sizeof(tags));
        if (rp->flags3 & RF3_TROLL) my_strcat(tags, "Troll ", sizeof(tags));
        if (!tags[0]) my_strcpy(tags, "Monster", sizeof(tags));
        hud_text_sm(px0 + 14, py0 + 148, 240, 210, 145, tags, 44);

        /* Live Status */
        st[0] = '\0';
        if (is_pet(m))          my_strcat(st, "PET ", sizeof(st));
        else if (is_friendly(m))my_strcat(st, "FRIENDLY ", sizeof(st));
        else                    my_strcat(st, "HOSTILE ", sizeof(st));
        if (MON_CSLEEP(m))      my_strcat(st, "[Asleep] ", sizeof(st));
        if (MON_MONFEAR(m))     my_strcat(st, "[Afraid] ", sizeof(st));
        if (MON_CONFUSED(m))    my_strcat(st, "[Conf] ", sizeof(st));
        if (MON_STUNNED(m))     my_strcat(st, "[Stun] ", sizeof(st));
        if (MON_FAST(m))        my_strcat(st, "[Haste] ", sizeof(st));
        if (MON_SLOW(m))        my_strcat(st, "[Slow] ", sizeof(st));
        hud_text_sm(px0 + 14, py0 + 172, 130, 235, 210, st, 44);

        /* Melee Blows */
        fill_rect(px0 + 10, py0 + 198, pw - 20, 2, 85, 105, 125, 200);
        hud_text_sm(px0 + 14, py0 + 206, 245, 215, 115, "MELEE ATTACKS", 24);
        y = py0 + 228;
        for (b = 0; b < MAX_MON_BLOWS && y < py0 + ph - 82; b++)
        {
            if (!rp->blows[b].method) continue;
            if (rp->blows[b].effects[0].dd > 0 && rp->blows[b].effects[0].ds > 0)
                sprintf(buf, "Attack %d: %dd%d damage", b + 1,
                        rp->blows[b].effects[0].dd, rp->blows[b].effects[0].ds);
            else
                sprintf(buf, "Attack %d: special strike", b + 1);
            hud_text_sm(px0 + 18, y, 245, 195, 175, buf, 42);
            y += 22;
        }
        if (y == py0 + 228)
            hud_text_sm(px0 + 18, y, 160, 175, 190, "(No physical blows)", 32);

        /* Kill / Death Record */
        sprintf(buf, "Seen: %d   Kills: %d (All: %d)   Deaths: %d",
                rp->r_sights, rp->r_pkills, rp->r_tkills, rp->r_deaths);
        hud_text_sm(px0 + 14, py0 + ph - 62, 185, 205, 225, buf, 44);
    }

    fill_rect(px0 + 10, py0 + ph - 36, pw - 20, 2, 85, 105, 125, 200);
    hud_text_sm(px0 + 12, py0 + ph - 26, 185, 210, 235, "L/R:Cycle Monster  A:Target  B:Close", 46);
}

/* ========================================================================= */
/* Overlay 6: Scrollable Graphical Message Log                               */
/* ========================================================================= */
static int ui_msg_scroll = 0;

static void render_msglog_overlay(void)
{
    int px0 = 8, py0 = 14, pw = RF_W - 16, ph = RF_H - 28;
    int total = msg_count();
    int vis = 14, i;
    char hdr[48], line[160];

    if (ui_msg_scroll < 0) ui_msg_scroll = 0;
    if (total > vis && ui_msg_scroll > total - vis) ui_msg_scroll = total - vis;
    if (total <= vis) ui_msg_scroll = 0;

    fill_rect(px0, py0, pw, ph, 10, 16, 24, 246);
    draw_box(px0, py0, pw, ph, 195, 168, 85, 245);

    sprintf(hdr, "MESSAGE LOG (%d entries)", total);
    hud_text_sm(px0 + 12, py0 + 8, 245, 220, 115, hdr, 36);
    fill_rect(px0 + 6, py0 + 30, pw - 12, 2, 75, 100, 115, 200);

    for (i = 0; i < vis && (ui_msg_scroll + i) < total; i++)
    {
        int age = ui_msg_scroll + i;
        msg_ptr mp = msg_get(age);
        SDL_Color c = rgb_from_attr(mp ? mp->color : TERM_WHITE);
        int ry = py0 + 38 + i * 26;
        if (c.r < 90 && c.g < 90 && c.b < 90) { c.r = 215; c.g = 225; c.b = 235; }
        msg_get_plain_text(age, line, sizeof(line));
        hud_text_sm(px0 + 10, ry, c.r, c.g, c.b, line, 48);
    }

    fill_rect(px0 + 6, py0 + ph - 32, pw - 12, 2, 75, 100, 115, 200);
    hud_text_sm(px0 + 10, py0 + ph - 24, 185, 210, 230, "Up/Down:Scroll  L/R:Page  B:Close", 46);
}

/* ========================================================================= */
/* Quick-Wheel Slot Picker (for 1-tap bind from Gear or Spell overlays!)     */
/* ========================================================================= */
static void render_wheel_pick_overlay(void)
{
    static const char *snames[4] = { "UP", "RIGHT", "DOWN", "LEFT" };
    int bx = 32, bw = RF_W - 64, bh = 212, by = (RF_H - bh) / 2;
    int i;
    char hdr[48];

    fill_rect(bx, by, bw, bh, 12, 18, 30, 252);
    draw_box(bx, by, bw, bh, 235, 195, 80, 255);
    sprintf(hdr, "BIND: %.22s", ui_pending_wheel.label);
    hud_text_sm(bx + 12, by + 10, 245, 220, 115, hdr, 36);
    hud_text_sm(bx + 12, by + 30, 180, 205, 225, "Choose Hold-Y Wheel Slot:", 34);

    for (i = 0; i < 4; i++)
    {
        int ry = by + 56 + i * 32;
        int sel = (i == ui_wheel_pick_slot);
        char row[48];
        fill_rect(bx + 10, ry, bw - 20, 28, sel ? 48 : 22, sel ? 105 : 32, sel ? 155 : 46, 255);
        sprintf(row, "%-5s : %s", snames[i], wheel_slots[i].label);
        hud_text_sm(bx + 16, ry + 6, 255, 255, 255, row, 32);
    }
    hud_text_sm(bx + 12, by + bh - 24, 185, 210, 230, "A:Assign  B:Cancel", 32);
}

/* ========================================================================= */
/* Unified Input Handler for All 6 New Overlays + Live Shop                  */
/* Returns TRUE if the key was consumed.                                     */
/* ========================================================================= */
static bool ui_overlays_handle_keydown(SDL_Keycode key_sym, int is_repeat)
{
    /* ---- Quick-Wheel Slot Picker ---- */
    if (rf_ui == RF_UI_WHEEL_PICK)
    {
        if (key_sym == SDLK_UP || key_sym == SDLK_LEFT)
        {
            ui_wheel_pick_slot = (ui_wheel_pick_slot + 3) % 4;
            present_all(); return TRUE;
        }
        if (key_sym == SDLK_DOWN || key_sym == SDLK_RIGHT)
        {
            ui_wheel_pick_slot = (ui_wheel_pick_slot + 1) % 4;
            present_all(); return TRUE;
        }
        if (!is_repeat && (key_sym == SDLK_LCTRL || key_sym == SDLK_RETURN))
        {
            wheel_slots[ui_wheel_pick_slot] = ui_pending_wheel;
            rf_save_prefs();
            sfx_trigger(SOUND_BUY);
            rf_ui = ui_wheel_return;
            present_all(); return TRUE;
        }
        if (!is_repeat && (key_sym == SDLK_LALT || key_sym == SDLK_ESCAPE))
        {
            rf_ui = ui_wheel_return;
            present_all(); return TRUE;
        }
        return TRUE;
    }

    /* ---- Item Info Card ---- */
    if (rf_ui == RF_UI_ITEM_INFO)
    {
        if (!is_repeat && (key_sym == SDLK_LCTRL || key_sym == SDLK_LALT ||
            key_sym == SDLK_ESCAPE || key_sym == SDLK_RETURN || key_sym == SDLK_SPACE))
        {
            rf_ui = ui_info_return;
            present_all();
        }
        return TRUE;
    }

    /* ---- Item Action Card (inside Gear) ---- */
    if (rf_ui == RF_UI_ITEM_ACT)
    {
        if (key_sym == SDLK_UP)
        {
            ui_iact_sel = (ui_iact_sel > 0) ? (ui_iact_sel - 1) : (ui_iact_n - 1);
            present_all(); return TRUE;
        }
        if (key_sym == SDLK_DOWN)
        {
            ui_iact_sel = (ui_iact_sel + 1) % (ui_iact_n > 0 ? ui_iact_n : 1);
            present_all(); return TRUE;
        }
        if (!is_repeat && (key_sym == SDLK_LCTRL || key_sym == SDLK_RETURN))
        {
            if (ui_iact_n > 0) ui_exec_item_action(ui_iacts[ui_iact_sel].act_id);
            return TRUE;
        }
        if (!is_repeat && (key_sym == SDLK_LALT || key_sym == SDLK_ESCAPE))
        {
            rf_ui = RF_UI_GEAR;
            present_all(); return TRUE;
        }
        return TRUE;
    }

    /* ---- Unified Graphical Gear & Floor ---- */
    if (rf_ui == RF_UI_GEAR)
    {
        if (key_sym == SDLK_LEFT || key_sym == SDLK_TAB)
        {
            ui_gear_tab = (ui_gear_tab + 3) % 4;
            ui_gear_sel = 0;
            ui_gear_rebuild();
            present_all(); return TRUE;
        }
        if (key_sym == SDLK_RIGHT || key_sym == SDLK_BACKSPACE)
        {
            ui_gear_tab = (ui_gear_tab + 1) % 4;
            ui_gear_sel = 0;
            ui_gear_rebuild();
            present_all(); return TRUE;
        }
        if (key_sym == SDLK_UP && ui_gear_n > 0)
        {
            ui_gear_sel = (ui_gear_sel > 0) ? (ui_gear_sel - 1) : (ui_gear_n - 1);
            present_all(); return TRUE;
        }
        if (key_sym == SDLK_DOWN && ui_gear_n > 0)
        {
            ui_gear_sel = (ui_gear_sel + 1) % ui_gear_n;
            present_all(); return TRUE;
        }
        if (!is_repeat && (key_sym == SDLK_LCTRL || key_sym == SDLK_RETURN))
        {
            if (ui_gear_n > 0)
            {
                ui_build_item_actions();
                if (ui_iact_n > 0) rf_ui = RF_UI_ITEM_ACT;
                present_all();
            }
            return TRUE;
        }
        if (!is_repeat && key_sym == SDLK_SPACE) /* X = Graphical Item Info Card */
        {
            if (ui_gear_n > 0)
            {
                ui_info_obj = ui_gear_rows[ui_gear_sel].obj;
                ui_info_is_shop = 0;
                ui_info_return = RF_UI_GEAR;
                rf_ui = RF_UI_ITEM_INFO;
                present_all();
            }
            return TRUE;
        }
        if (!is_repeat && key_sym == SDLK_LSHIFT) /* Y = Quick-Bind to Hold-Y Wheel */
        {
            if (ui_gear_n > 0 && ui_gear_tab == GEAR_TAB_PACK)
            {
                ui_prepare_item_wheel_bind(ui_gear_rows[ui_gear_sel].obj, RF_UI_GEAR);
            }
            return TRUE;
        }
        if (!is_repeat && (key_sym == SDLK_LALT || key_sym == SDLK_ESCAPE))
        {
            rf_ui = RF_UI_NONE;
            present_all(); return TRUE;
        }
        return TRUE;
    }

    /* ---- 2-Tab Character Sheet ---- */
    if (rf_ui == RF_UI_CHARSHEET)
    {
        if (key_sym == SDLK_LEFT || key_sym == SDLK_RIGHT ||
            key_sym == SDLK_TAB || key_sym == SDLK_BACKSPACE)
        {
            ui_char_tab = !ui_char_tab;
            present_all(); return TRUE;
        }
        if (!is_repeat && key_sym == SDLK_SPACE) /* X = Vanilla full ASCII sheet */
        {
            rf_ui = RF_UI_NONE;
            present_all();
            rf_push_char('C');
            return TRUE;
        }
        if (!is_repeat && (key_sym == SDLK_LCTRL || key_sym == SDLK_LALT ||
            key_sym == SDLK_ESCAPE || key_sym == SDLK_RETURN))
        {
            rf_ui = RF_UI_NONE;
            present_all(); return TRUE;
        }
        return TRUE;
    }

    /* ---- Graphical Spell & Power Picker ---- */
    if (rf_ui == RF_UI_SPELL)
    {
        if (key_sym == SDLK_LEFT || key_sym == SDLK_RIGHT ||
            key_sym == SDLK_TAB || key_sym == SDLK_BACKSPACE)
        {
            ui_spell_tab = !ui_spell_tab;
            ui_spell_sel = 0;
            ui_rebuild_spells();
            present_all(); return TRUE;
        }
        if (key_sym == SDLK_UP && ui_spell_n > 0)
        {
            ui_spell_sel = (ui_spell_sel > 0) ? (ui_spell_sel - 1) : (ui_spell_n - 1);
            present_all(); return TRUE;
        }
        if (key_sym == SDLK_DOWN && ui_spell_n > 0)
        {
            ui_spell_sel = (ui_spell_sel + 1) % ui_spell_n;
            present_all(); return TRUE;
        }
        if (!is_repeat && (key_sym == SDLK_LCTRL || key_sym == SDLK_RETURN))
        {
            if (ui_spell_n > 0)
            {
                ui_spell_entry_t sp = ui_spell_list[ui_spell_sel];
                rf_ui = RF_UI_NONE;
                present_all();
                rf_push_char(sp.is_power ? 'U' : 'm');
                if (sp.is_realm && sp.book_ch) rf_push_char(sp.book_ch);
                rf_push_char(sp.spell_ch);
            }
            return TRUE;
        }
        if (!is_repeat && key_sym == SDLK_LSHIFT) /* Y = Bind Spell/Power directly to Quick Wheel! */
        {
            if (ui_spell_n > 0)
            {
                ui_spell_entry_t *sp = &ui_spell_list[ui_spell_sel];
                memset(&ui_pending_wheel, 0, sizeof(ui_pending_wheel));
                ui_pending_wheel.kind = WHEEL_SPELL;
                ui_pending_wheel.cmd_ch = sp->is_power ? 'U' : 'm';
                ui_pending_wheel.tval = (sp->is_realm && sp->book_ch) ? (int)(unsigned char)sp->book_ch : 0;
                ui_pending_wheel.match[0] = sp->spell_ch;
                ui_pending_wheel.match[1] = '\0';
                my_strcpy(ui_pending_wheel.label, sp->name, sizeof(ui_pending_wheel.label));
                ui_wheel_return = RF_UI_SPELL;
                ui_wheel_pick_slot = 0;
                rf_ui = RF_UI_WHEEL_PICK;
                present_all();
            }
            return TRUE;
        }
        if (!is_repeat && (key_sym == SDLK_LALT || key_sym == SDLK_ESCAPE))
        {
            rf_ui = RF_UI_NONE;
            present_all(); return TRUE;
        }
        return TRUE;
    }

    /* ---- Monster Lore Card ---- */
    if (rf_ui == RF_UI_MON_INFO)
    {
        if ((key_sym == SDLK_LEFT || key_sym == SDLK_TAB) && ui_mon_n > 1)
        {
            ui_mon_idx = (ui_mon_idx + ui_mon_n - 1) % ui_mon_n;
            present_all(); return TRUE;
        }
        if ((key_sym == SDLK_RIGHT || key_sym == SDLK_BACKSPACE) && ui_mon_n > 1)
        {
            ui_mon_idx = (ui_mon_idx + 1) % ui_mon_n;
            present_all(); return TRUE;
        }
        if (!is_repeat && (key_sym == SDLK_LCTRL || key_sym == SDLK_RETURN))
        {
            if (ui_mon_n > 0)
            {
                int mid = ui_mon_list[ui_mon_idx];
                target_who = mid;
                target_col = m_list[mid].fx;
                target_row = m_list[mid].fy;
                sfx_trigger(SOUND_BUY);
            }
            rf_ui = RF_UI_NONE;
            present_all(); return TRUE;
        }
        if (!is_repeat && (key_sym == SDLK_LALT || key_sym == SDLK_ESCAPE || key_sym == SDLK_SPACE))
        {
            rf_ui = RF_UI_NONE;
            present_all(); return TRUE;
        }
        return TRUE;
    }

    /* ---- Scrollable Message Log ---- */
    if (rf_ui == RF_UI_MSGLOG)
    {
        if (key_sym == SDLK_UP)        { ui_msg_scroll++; present_all(); return TRUE; }
        if (key_sym == SDLK_DOWN)      { if (ui_msg_scroll > 0) ui_msg_scroll--; present_all(); return TRUE; }
        if (key_sym == SDLK_TAB || key_sym == SDLK_LEFT)       { ui_msg_scroll += 10; present_all(); return TRUE; }
        if (key_sym == SDLK_BACKSPACE || key_sym == SDLK_RIGHT){ ui_msg_scroll -= 10; if (ui_msg_scroll < 0) ui_msg_scroll = 0; present_all(); return TRUE; }
        if (!is_repeat && (key_sym == SDLK_LCTRL || key_sym == SDLK_LALT ||
            key_sym == SDLK_ESCAPE || key_sym == SDLK_RETURN))
        {
            rf_ui = RF_UI_NONE;
            present_all(); return TRUE;
        }
        return TRUE;
    }

    /* ---- Shop Action Card ---- */
    if (rf_ui == RF_UI_SHOP_ACT)
    {
        int n = rf_shop_state.is_home ? 4 : 5;
        if (key_sym == SDLK_UP)   { ui_shop_act_sel = (ui_shop_act_sel > 0) ? (ui_shop_act_sel - 1) : (n - 1); present_all(); return TRUE; }
        if (key_sym == SDLK_DOWN) { ui_shop_act_sel = (ui_shop_act_sel + 1) % n; present_all(); return TRUE; }
        if (!is_repeat && (key_sym == SDLK_LCTRL || key_sym == SDLK_RETURN))
        {
            int sel = ui_shop_act_sel;
            rf_ui = RF_UI_NONE;
            if (rf_shop_state.is_home)
            {
                if (sel == 0) rf_push_ctrl('b'); /* Take selected directly! */
                else if (sel == 1) rf_push_char('d'); /* Store from pack */
                else if (sel == 2)
                {
                    obj_ptr o = rf_shop_state.inv ? inv_obj(rf_shop_state.inv, rf_shop_state.cur) : NULL;
                    if (o)
                    {
                        ui_info_obj = o; ui_info_is_shop = 1; ui_info_return = RF_UI_NONE;
                        rf_ui = RF_UI_ITEM_INFO;
                        present_all();
                        return TRUE;
                    }
                }
                else rf_push_char(ESCAPE);
            }
            else
            {
                if (sel == 0) rf_push_ctrl('b'); /* Buy selected directly! */
                else if (sel == 1) rf_push_char('s'); /* Sell from pack */
                else if (sel == 2)
                {
                    obj_ptr o = rf_shop_state.inv ? inv_obj(rf_shop_state.inv, rf_shop_state.cur) : NULL;
                    if (o)
                    {
                        obj_learn_store(o);
                        ui_info_obj = o; ui_info_is_shop = 1; ui_info_return = RF_UI_NONE;
                        rf_ui = RF_UI_ITEM_INFO;
                        present_all();
                        return TRUE;
                    }
                }
                else if (sel == 3) rf_push_char('S'); /* Shuffle stock */
                else rf_push_char(ESCAPE);
            }
            present_all();
            return TRUE;
        }
        if (!is_repeat && (key_sym == SDLK_LALT || key_sym == SDLK_ESCAPE))
        {
            rf_ui = RF_UI_NONE;
            present_all(); return TRUE;
        }
        return TRUE;
    }

    /* ---- Live Graphical Shop / Home / Museum Input ---- */
    if (rf_shop_state.active && !rf_shop_state.subprompt && rf_ui == RF_UI_NONE)
    {
        if (key_sym == SDLK_UP)    { rf_push_char('8'); return TRUE; }
        if (key_sym == SDLK_DOWN)  { rf_push_char('2'); return TRUE; }
        if (key_sym == SDLK_LEFT)  { rf_push_char('4'); return TRUE; }
        if (key_sym == SDLK_RIGHT) { rf_push_char('6'); return TRUE; }
        if (!is_repeat && (key_sym == SDLK_LCTRL || key_sym == SDLK_RETURN))
        {
            if (rf_shop_state.is_museum)
            {
                obj_ptr o = rf_shop_state.inv ? inv_obj(rf_shop_state.inv, rf_shop_state.cur) : NULL;
                if (o)
                {
                    ui_info_obj = o; ui_info_is_shop = 1; ui_info_return = RF_UI_NONE;
                    rf_ui = RF_UI_ITEM_INFO;
                    present_all();
                }
            }
            else
            {
                ui_shop_act_sel = 0;
                rf_ui = RF_UI_SHOP_ACT;
                present_all();
            }
            return TRUE;
        }
        if (!is_repeat && key_sym == SDLK_LSHIFT) /* Y = Sell / Store / Donate */
        {
            rf_push_char(rf_shop_state.is_home || rf_shop_state.is_museum ? 'd' : 's');
            return TRUE;
        }
        if (!is_repeat && key_sym == SDLK_SPACE) /* X = Graphical Item Info Card */
        {
            obj_ptr o = rf_shop_state.inv ? inv_obj(rf_shop_state.inv, rf_shop_state.cur) : NULL;
            if (o)
            {
                if (!rf_shop_state.is_home && !rf_shop_state.is_museum) obj_learn_store(o);
                ui_info_obj = o;
                ui_info_is_shop = 1;
                ui_info_return = RF_UI_NONE;
                rf_ui = RF_UI_ITEM_INFO;
                present_all();
            }
            return TRUE;
        }
        if (!is_repeat && (key_sym == SDLK_LALT || key_sym == SDLK_ESCAPE))
        {
            rf_push_char(ESCAPE);
            return TRUE;
        }
    }

    return FALSE;
}

#endif /* INCLUDED_MAIN_SDL_UI_H */
