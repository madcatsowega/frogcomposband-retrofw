/*
 * FrogComposband+ Native Graphical Handheld Character Creation Wizard
 * Vivante GC200 / 320x480 IPS (2:1 wide pixels)
 * Included directly by src/main-sdl.c.
 */
#ifndef INCLUDED_MAIN_SDL_BIRTH_H
#define INCLUDED_MAIN_SDL_BIRTH_H

#include "rf_birth.h"

static const char *rf_birth_stat_names[MAX_STATS] = {
    "STR", "INT", "WIS", "DEX", "CON", "CHR"
};

static const char *rf_birth_speed_names[GAME_SPEED_MAX] = {
    "Normal", "Coffee", "Instant"
};

/* Strip <color:X> / <indent> tags and normalize whitespace into plain prose */
static void rf_birth_clean_text(const char *src, char *dst, int max_len)
{
    int i = 0, o = 0;
    int in_tag = 0;
    int last_space = 1;

    if (!dst || max_len <= 0) return;
    dst[0] = '\0';
    if (!src) return;

    while (src[i] && o < max_len - 1)
    {
        char ch = src[i++];
        if (ch == '<') { in_tag = 1; continue; }
        if (ch == '>') { in_tag = 0; continue; }
        if (in_tag) continue;
        if (ch == '\r' || ch == '\n' || ch == '\t') ch = ' ';
        if ((unsigned char)ch < 32 || (unsigned char)ch > 126) continue;
        if (ch == ' ')
        {
            if (last_space) continue;
            last_space = 1;
        }
        else
        {
            last_space = 0;
        }
        dst[o++] = ch;
    }
    while (o > 0 && dst[o - 1] == ' ') o--;
    dst[o] = '\0';
}

/* Word-wrap clean prose into up to max_lines lines of max_cols chars each */
static void rf_birth_draw_wrapped(int x, int y, int line_h, int max_cols, int max_lines,
                                  Uint8 r, Uint8 g, Uint8 b, const char *raw)
{
    char clean[384];
    const char *p;
    int line;

    rf_birth_clean_text(raw, clean, sizeof(clean));
    p = clean;
    for (line = 0; line < max_lines && *p; line++)
    {
        char buf[64];
        int len = (int)strlen(p);
        int take = len;
        if (take > max_cols)
        {
            int k = max_cols;
            while (k > 10 && p[k] != ' ') k--;
            if (p[k] == ' ') take = k;
            else take = max_cols;
        }
        if (take >= (int)sizeof(buf)) take = (int)sizeof(buf) - 1;
        memcpy(buf, p, take);
        buf[take] = '\0';
        if (line == max_lines - 1 && (int)strlen(p) > take && take > 3)
        {
            buf[take - 3] = '.';
            buf[take - 2] = '.';
            buf[take - 1] = '.';
        }
        hud_text_sm(x, y + line * line_h, r, g, b, buf, max_cols);
        p += take;
        while (*p == ' ') p++;
    }
}

/* Resolve DCSS tile for any playable race or monster race during birth */
static int rf_birth_race_dcss_tile(int race_id)
{
    if (race_id >= 0 && race_id < MAX_DCSS_RACE && dcss_race_tile[race_id] > 0)
        return dcss_race_tile[race_id];
    if (p_ptr->prace < MAX_DCSS_RACE && dcss_race_tile[p_ptr->prace] > 0)
        return dcss_race_tile[p_ptr->prace];
    return dcss_ui_hero ? dcss_ui_hero : dcss_ui_frog;
}

static void rf_birth_format_stat_val(int stat, char *buf)
{
    if (stat < 3) stat = 3;
    if (stat > 40) stat = 40;
    if (stat < 19 || decimal_stats)
        sprintf(buf, "%2d", stat);
    else
        sprintf(buf, "18/%d", 10 * (stat - 18));
}

/* Shared Hero Summary Card at top of birth screens (y = 6..126) */
static void rf_birth_draw_hero_card(const char *title, int preview_race_id,
                                    int cur_idx, int total_cnt)
{
    race_t *race_ptr = get_race();
    class_t *class_ptr = get_class();
    personality_ptr pers_ptr = get_personality();
    dragon_realm_ptr drealm = dragon_get_realm(p_ptr->dragon_realm);
    int sp_stat = get_spell_stat();
    int i;
    char line[64], race_str[44], cls_str[44];
    int tot_life, tot_exp;

    /* Card backdrop */
    fill_rect(6, 6, RF_W - 12, 120, 12, 26, 26, 255);
    draw_box(6, 6, RF_W - 12, 120, 215, 175, 70, 255);

    /* Left DCSS Hero Portrait Pedestal (square 38x76 sprite on 2:1 IPS!) */
    fill_rect(12, 14, 52, 102, 8, 16, 20, 255);
    draw_box(12, 14, 52, 102, 120, 175, 150, 230);
    if (dcss_loaded)
    {
        int tid = rf_birth_race_dcss_tile(preview_race_id);
        if (tid > 0)
            blit_dcss_tile(tid, 19, 26, 38, 76, 255, 255, 255);
    }

    /* Row 1: Step Title + Page Counter */
    hud_text_sm(70, 12, 245, 215, 100, title, 31);
    if (total_cnt > 0)
    {
        sprintf(line, "%d/%d", cur_idx + 1, total_cnt);
        hud_text_sm(RF_W - 12 - (int)strlen(line) * hud_cw, 12, 155, 195, 180, line, 8);
    }

    /* Row 2: Name + Sex + Game Speed */
    {
        int spd = (coffee_break < GAME_SPEED_MAX) ? (int)coffee_break : 0;
        sprintf(line, "%-14.14s %c  [%s]",
                player_name[0] ? player_name : "Hero",
                (p_ptr->psex == SEX_FEMALE) ? 'F' : 'M',
                rf_birth_speed_names[spd]);
        hud_text_sm(70, 32, 155, 235, 255, line, 39);
    }

    /* Row 3: Personality + Race */
    if (game_mode == GAME_MODE_MONSTER)
    {
        if (race_ptr->subname &&
            (p_ptr->prace == RACE_MON_DRAGON || p_ptr->prace == RACE_MON_GIANT ||
             p_ptr->prace == RACE_MON_ELEMENTAL || p_ptr->prace == RACE_MON_TROLL))
            my_strcpy(race_str, race_ptr->subname, sizeof(race_str));
        else if (race_ptr->subname)
            sprintf(race_str, "%s (%s)", race_ptr->name, race_ptr->subname);
        else
            my_strcpy(race_str, race_ptr->name, sizeof(race_str));
    }
    else
    {
        if (race_ptr->subname)
            sprintf(race_str, "%s %s", race_ptr->subname, race_ptr->name);
        else
            my_strcpy(race_str, race_ptr->name, sizeof(race_str));
    }
    if (game_mode != GAME_MODE_BEGINNER && pers_ptr && pers_ptr->name)
        sprintf(line, "%s %s", pers_ptr->name, race_str);
    else
        my_strcpy(line, race_str, sizeof(line));
    hud_text_sm(70, 52, 240, 242, 235, line, 39);

    /* Row 4: Class / Subclass + Magic Realm(s) */
    if (game_mode == GAME_MODE_MONSTER)
    {
        if (p_ptr->dragon_realm && drealm)
            sprintf(cls_str, "Monster | %s", drealm->name);
        else
            my_strcpy(cls_str, "Monster Mode", sizeof(cls_str));
    }
    else
    {
        if (class_ptr->subname)
            sprintf(cls_str, "%s (%s)", class_ptr->name, class_ptr->subname);
        else
            my_strcpy(cls_str, class_ptr->name, sizeof(cls_str));

        if (p_ptr->realm1)
        {
            char mag[36];
            if (p_ptr->realm2)
                sprintf(mag, " [%s/%s]", realm_names[p_ptr->realm1], realm_names[p_ptr->realm2]);
            else
                sprintf(mag, " [%s]", realm_names[p_ptr->realm1]);
            if (strlen(cls_str) + strlen(mag) < sizeof(cls_str))
                strcat(cls_str, mag);
        }
    }
    hud_text_sm(70, 72, 165, 225, 175, cls_str, 39);

    /* Row 5: Live Combined Stat Modifiers + Life%/Exp% */
    {
        int sx = 70;
        for (i = 0; i < MAX_STATS; i++)
        {
            int v = race_ptr->stats[i] + class_ptr->stats[i] + pers_ptr->stats[i];
            Uint8 cr, cg, cb;
            if (p_ptr->dragon_realm && drealm) v += drealm->stats[i];
            sprintf(line, "%c%+d", rf_birth_stat_names[i][0], v);
            if (i == sp_stat) { cr = 215; cg = 165; cb = 255; }
            else if (v > 0)   { cr = 120; cg = 240; cb = 140; }
            else if (v < 0)   { cr = 245; cg = 120; cb = 115; }
            else              { cr = 175; cg = 185; cb = 190; }
            hud_text_sm(sx, 96, cr, cg, cb, line, 4);
            sx += 26;
        }
        tot_life = race_ptr->life * class_ptr->life * pers_ptr->life *
                   (drealm ? drealm->life : 100) / 1000000;
        tot_exp  = race_ptr->exp * class_ptr->exp * pers_ptr->exp *
                   (drealm ? drealm->exp : 100) / 1000000;
        sprintf(line, "L%d%% X%d%%", tot_life, tot_exp);
        hud_text_sm(228, 96, 235, 205, 115, line, 14);
    }
}

/* Flush stale key-down events before entering a birth modal */
static void rf_birth_flush_events(void)
{
    SDL_Event ev;
    while (SDL_PollEvent(&ev))
    {
        if (ev.type == SDL_QUIT) quit(NULL);
    }
}

/* ========================================================================= */
/* 1) Generic Graphical Birth Wizard Menu                                    */
/* ========================================================================= */
int rf_birth_menu(const rf_birth_menu_t *m, int *sel_inout)
{
    int sel = 0;
    int i;

    if (!m || m->count <= 0 || !sdl_ren)
        return ESCAPE;

    if (sel_inout && *sel_inout >= 0 && *sel_inout < m->count)
    {
        sel = *sel_inout;
    }
    else
    {
        for (i = 0; i < m->count; i++)
        {
            if (m->items[i].is_current) { sel = i; break; }
        }
    }

    rf_birth_flush_events();

    for (;;)
    {
        SDL_Event ev;
        const rf_birth_item_t *cur = &m->items[sel];
        int list_y0, list_h, vis, start, row_h;

        if (sel < 0) sel = 0;
        if (sel >= m->count) sel = m->count - 1;
        cur = &m->items[sel];

        /* Midnight-emerald canvas */
        fill_rect(0, 0, RF_W, RF_H, 8, 16, 18, 255);

        if (m->is_welcome)
        {
            /* Iconic Welcome Banner matching Title Screen */
            fill_rect(8, 8, RF_W - 16, 122, 14, 28, 26, 255);
            draw_box(8, 8, RF_W - 16, 122, 220, 180, 75, 255);
            if (dcss_loaded)
            {
                if (dcss_ui_dragon) blit_dcss_tile(dcss_ui_dragon,  26, 22, 42, 84, 255, 255, 255);
                if (dcss_ui_frog)   blit_dcss_tile(dcss_ui_frog,   136, 18, 48, 96, 255, 255, 255);
                if (dcss_ui_hero)   blit_dcss_tile(dcss_ui_hero,   252, 22, 42, 84, 255, 255, 255);
            }
            hud_text(74, 136, TERM_YELLOW, "FROGCOMPOSBAND+", 20);
            hud_text_sm(60, 164, 165, 220, 195, m->subtitle[0] ? m->subtitle : "Choose Game Mode to Begin", 38);

            list_y0 = 188;
            vis     = 6;
            row_h   = 32;
            list_h  = vis * row_h + 12;
        }
        else
        {
            rf_birth_draw_hero_card(m->title, cur->preview_race_id, sel, m->count);
            list_y0 = 132;
            vis     = 7;
            row_h   = 30;
            list_h  = vis * row_h + 10;
        }

        /* Choice List Panel */
        fill_rect(6, list_y0, RF_W - 12, list_h, 10, 19, 24, 255);
        draw_box(6, list_y0, RF_W - 12, list_h, 115, 155, 140, 230);

        start = 0;
        if (sel >= vis) start = sel - vis + 1;
        if (start + vis > m->count) start = m->count - vis;
        if (start < 0) start = 0;

        for (i = 0; i < vis && (start + i) < m->count; i++)
        {
            int idx = start + i;
            const rf_birth_item_t *it = &m->items[idx];
            int is_sel = (idx == sel);
            int ry = list_y0 + 6 + i * row_h;
            int rw = (m->count > vis) ? (RF_W - 34) : (RF_W - 24);
            Uint8 bg_r, bg_g, bg_b, fg_r, fg_g, fg_b;
            char left_txt[52];

            if (is_sel)
            {
                bg_r = it->is_accent ? 42 : 32;
                bg_g = it->is_accent ? 112 : 92;
                bg_b = it->is_accent ? 68 : 72;
            }
            else if (it->is_accent)
            {
                bg_r = 22; bg_g = 56; bg_b = 42;
            }
            else
            {
                bg_r = 16; bg_g = 26; bg_b = 34;
            }
            fill_rect(12, ry, rw, row_h - 4, bg_r, bg_g, bg_b, 255);
            if (is_sel)
                draw_box(12, ry, rw, row_h - 4, 240, 205, 90, 245);
            else if (it->is_accent)
                draw_box(12, ry, rw, row_h - 4, 115, 205, 130, 200);

            if (it->is_toggle)
                sprintf(left_txt, "%s %s", it->toggled ? "[ON]" : "[  ]", it->label);
            else if (it->is_current && !it->is_accent)
                sprintf(left_txt, "* %s", it->label);
            else
                my_strcpy(left_txt, it->label, sizeof(left_txt));

            if (it->is_accent)          { fg_r = 250; fg_g = 230; fg_b = 115; }
            else if (it->is_toggle && it->toggled) { fg_r = 130; fg_g = 250; fg_b = 155; }
            else if (it->is_current)    { fg_r = 135; fg_g = 230; fg_b = 255; }
            else if (is_sel)            { fg_r = 255; fg_g = 255; fg_b = 240; }
            else                        { fg_r = 215; fg_g = 222; fg_b = 228; }

            hud_text_sm(20, ry + 4, fg_r, fg_g, fg_b, left_txt,
                        it->sublabel[0] ? 25 : 44);

            if (it->sublabel[0])
            {
                int slen = (int)strlen(it->sublabel);
                int max_s = 20;
                int sx;
                if (slen > max_s) slen = max_s;
                sx = 12 + rw - 8 - slen * hud_cw;
                hud_text_sm(sx, ry + 4,
                            is_sel ? 245 : 150,
                            is_sel ? 225 : 185,
                            is_sel ? 145 : 195,
                            it->sublabel, max_s);
            }
        }

        /* Scrollbar thumb when list exceeds visible rows */
        if (m->count > vis)
        {
            int track_y = list_y0 + 6;
            int track_h = list_h - 12;
            int thumb_h = (track_h * vis) / m->count;
            int thumb_y;
            if (thumb_h < 16) thumb_h = 16;
            thumb_y = track_y + ((track_h - thumb_h) * start) / (m->count - vis);
            fill_rect(RF_W - 18, track_y, 6, track_h, 20, 34, 40, 255);
            fill_rect(RF_W - 18, thumb_y, 6, thumb_h, 215, 180, 75, 255);
        }

        /* Bottom Live Inspector / Preview Footer Card */
        {
            int fy = list_y0 + list_h + 6;
            int fh = 452 - fy;
            if (fh >= 36)
            {
                fill_rect(6, fy, RF_W - 12, fh, 12, 22, 26, 255);
                draw_box(6, fy, RF_W - 12, fh, 125, 160, 145, 215);

                if (cur->has_stats)
                {
                    int sx = 14;
                    char sbuf[64];
                    for (i = 0; i < MAX_STATS; i++)
                    {
                        int v = cur->stats[i];
                        Uint8 cr, cg, cb;
                        sprintf(sbuf, "%s%+d", rf_birth_stat_names[i], v);
                        if (i == cur->spell_stat) { cr = 220; cg = 165; cb = 255; }
                        else if (v > 0)           { cr = 120; cg = 245; cb = 145; }
                        else if (v < 0)           { cr = 245; cg = 115; cb = 110; }
                        else                      { cr = 175; cg = 185; cb = 190; }
                        hud_text_sm(sx, fy + 4, cr, cg, cb, sbuf, 6);
                        sx += 49;
                    }
                    if (cur->base_hp != 9999)
                        sprintf(sbuf, "Life:%3d%%   Base HP:%+3d   Exp:%3d%%",
                                cur->life, cur->base_hp, cur->exp);
                    else
                        sprintf(sbuf, "Life:%3d%%   Exp:%3d%%",
                                cur->life, cur->exp);
                    if (cur->spell_stat >= 0 && cur->spell_stat < MAX_STATS)
                    {
                        char cast[20];
                        sprintf(cast, "  [%s Cast]", rf_birth_stat_names[cur->spell_stat]);
                        strcat(sbuf, cast);
                    }
                    hud_text_sm(14, fy + 24, 240, 210, 120, sbuf, 48);

                    if (cur->desc && cur->desc[0] && fh >= 64)
                    {
                        int lines = (fh >= 82) ? 2 : 1;
                        rf_birth_draw_wrapped(14, fy + 44, 18, 48, lines,
                                              205, 215, 212, cur->desc);
                    }
                }
                else
                {
                    const char *txt = (cur->desc && cur->desc[0]) ? cur->desc :
                                      (m->subtitle[0] ? m->subtitle : "");
                    int lines = (fh >= 70) ? 3 : ((fh >= 48) ? 2 : 1);
                    if (txt[0])
                        rf_birth_draw_wrapped(14, fy + 6, 18, 48, lines,
                                              210, 222, 218, txt);
                }
            }
        }

        /* Bottom Control Strip */
        hud_text_sm(10, 458, 170, 200, 195,
                    m->hint[0] ? m->hint : "A:Select  B:Back  X:Help  Y:Random", 50);

        SDL_RenderPresent(sdl_ren);
        last_present_ms = SDL_GetTicks();

        /* Wait for next event cleanly (zero CPU burn) */
        for (;;)
        {
            if (!SDL_WaitEventTimeout(&ev, 60)) continue;
            if (ev.type == SDL_QUIT) quit(NULL);
            if (ev.type == SDL_KEYDOWN) break;
        }

        switch (ev.key.keysym.sym)
        {
            case SDLK_UP:
                if (sel > 0) sel--; else sel = m->count - 1;
                break;
            case SDLK_DOWN:
                if (sel < m->count - 1) sel++; else sel = 0;
                break;
            case SDLK_LEFT:
            case SDLK_TAB: /* L: Page Up */
                sel -= vis;
                if (sel < 0) sel = 0;
                break;
            case SDLK_RIGHT:
            case SDLK_BACKSPACE: /* R: Page Down */
                sel += vis;
                if (sel >= m->count) sel = m->count - 1;
                break;
            case SDLK_LCTRL: /* A: Confirm highlighted choice */
                if (sel_inout) *sel_inout = sel;
                sfx_trigger(SOUND_OPENDOOR);
                return cur->cmd;
            case SDLK_RETURN: /* Start: Quick-advance or confirm */
                if (sel_inout) *sel_inout = sel;
                sfx_trigger(SOUND_OPENDOOR);
                return m->start_cmd ? m->start_cmd : cur->cmd;
            case SDLK_LALT: /* B: Back / Cancel */
                if (sel_inout) *sel_inout = sel;
                return ESCAPE;
            case SDLK_SPACE: /* X: Context Help */
                if (sel_inout) *sel_inout = sel;
                if (cur->help_cmd) return cur->help_cmd;
                if (m->help_cmd) return m->help_cmd;
                break;
            case SDLK_LSHIFT: /* Y: Random / Secondary Action */
                if (sel_inout) *sel_inout = sel;
                if (m->y_cmd)
                {
                    sfx_trigger(SOUND_STUDY);
                    return m->y_cmd;
                }
                break;
            case SDLK_ESCAPE: /* Select: Options if wired, else Back */
                if (sel_inout) *sel_inout = sel;
                if (m->select_cmd) return m->select_cmd;
                return ESCAPE;
            default:
                break;
        }
    }
}

/* ========================================================================= */
/* 2) Dedicated Graphical Point-Buy Stats Screen                             */
/* ========================================================================= */
int rf_birth_stats_ui(const int stat_costs[18], int max_score, int *sel_inout)
{
    int sel = (sel_inout && *sel_inout >= 0 && *sel_inout < MAX_STATS) ? *sel_inout : 0;
    race_t *race_ptr = get_race();
    class_t *class_ptr = get_class();
    personality_ptr pers_ptr = get_personality();
    dragon_realm_ptr drealm = dragon_get_realm(p_ptr->dragon_realm);
    int sp_stat = get_spell_stat();

    if (!sdl_ren) return ESCAPE;
    rf_birth_flush_events();

    for (;;)
    {
        SDL_Event ev;
        int i, score = 0;
        char buf[64];
        int valid;

        for (i = 0; i < MAX_STATS; i++)
            score += stat_costs[p_ptr->stat_cur[i]];
        valid = (score <= max_score);

        fill_rect(0, 0, RF_W, RF_H, 8, 16, 18, 255);
        rf_birth_draw_hero_card("POINT-BUY STARTING STATS", p_ptr->prace, -1, 0);

        /* Point Budget Bar (y = 130..172) */
        fill_rect(6, 130, RF_W - 12, 40, 12, 22, 26, 255);
        draw_box(6, 130, RF_W - 12, 40,
                 valid ? 115 : 240, valid ? 190 : 85, valid ? 135 : 85, 235);
        {
            int rem = max_score - score;
            int bar_w = RF_W - 28;
            int fill_w = (score > 0) ? (bar_w * score) / max_score : 0;
            if (fill_w > bar_w) fill_w = bar_w;
            if (rem >= 0)
                sprintf(buf, "POINTS: %2d / %d   (%d remaining)", score, max_score, rem);
            else
                sprintf(buf, "POINTS: %2d / %d   (OVER BY %d!)", score, max_score, -rem);
            hud_text_sm(16, 134,
                        valid ? (rem == 0 ? 250 : 140) : 255,
                        valid ? (rem == 0 ? 225 : 245) : 110,
                        valid ? (rem == 0 ? 115 : 165) : 110,
                        buf, 48);
            fill_rect(14, 156, bar_w, 8, 22, 34, 40, 255);
            if (fill_w > 0)
                fill_rect(14, 156, fill_w, 8,
                          valid ? (rem == 0 ? 240 : 75) : 235,
                          valid ? (rem == 0 ? 200 : 210) : 65,
                          valid ? (rem == 0 ? 75 : 125) : 65, 255);
        }

        /* 6 Interactive Stat Rows (y = 176..398) */
        fill_rect(6, 176, RF_W - 12, 222, 10, 19, 24, 255);
        draw_box(6, 176, RF_W - 12, 222, 115, 155, 140, 230);
        hud_text_sm(16, 180, 165, 190, 195, "STAT   8...17       BASE  PTS  MOD  TOTAL", 48);

        for (i = 0; i < MAX_STATS; i++)
        {
            int ry = 200 + i * 32;
            int is_sel = (i == sel);
            int base = p_ptr->stat_cur[i];
            int cost = stat_costs[base];
            int mod  = pers_ptr->stats[i] + race_ptr->stats[i] + class_ptr->stats[i];
            int seg;
            char tot_s[12];
            if (p_ptr->dragon_realm && drealm) mod += drealm->stats[i];

            fill_rect(12, ry, RF_W - 24, 28,
                      is_sel ? 32 : 16, is_sel ? 92 : 26, is_sel ? 72 : 34, 255);
            if (is_sel)
                draw_box(12, ry, RF_W - 24, 28, 240, 205, 90, 245);

            /* Stat name (* if primary casting stat) */
            sprintf(buf, "%s%c", rf_birth_stat_names[i], (i == sp_stat) ? '*' : ' ');
            hud_text_sm(18, ry + 5,
                        (i == sp_stat) ? 225 : (is_sel ? 250 : 215),
                        (i == sp_stat) ? 170 : (is_sel ? 235 : 225),
                        (i == sp_stat) ? 255 : (is_sel ? 140 : 230),
                        buf, 5);

            /* 10-segment progress bar for 8..17 */
            for (seg = 0; seg < 10; seg++)
            {
                int filled = (seg < (base - 7));
                fill_rect(54 + seg * 7, ry + 8, 5, 12,
                          filled ? (is_sel ? 240 : 80) : 28,
                          filled ? (is_sel ? 205 : 200) : 40,
                          filled ? (is_sel ? 85 : 135) : 48, 255);
            }

            /* Base with < > arrows on active row */
            if (is_sel)
                sprintf(buf, "<%2d>", base);
            else
                sprintf(buf, " %2d ", base);
            hud_text_sm(130, ry + 5, is_sel ? 255 : 225, is_sel ? 245 : 230, is_sel ? 140 : 235, buf, 5);

            /* Cost */
            sprintf(buf, "%+3d", cost);
            hud_text_sm(166, ry + 5, 185, 195, 205, buf, 4);

            /* Race+Class+Pers Modifier */
            sprintf(buf, "%+3d", mod);
            hud_text_sm(200, ry + 5,
                        mod > 0 ? 120 : (mod < 0 ? 245 : 175),
                        mod > 0 ? 245 : (mod < 0 ? 115 : 185),
                        mod > 0 ? 145 : (mod < 0 ? 110 : 190),
                        buf, 4);

            /* Final Total */
            rf_birth_format_stat_val(base + mod, tot_s);
            hud_text_sm(236, ry + 5, 255, 255, 240, tot_s, 8);
        }

        /* Begin Adventure Banner (y = 404..448) */
        fill_rect(10, 404, RF_W - 20, 42,
                  valid ? 30 : 72, valid ? 96 : 22, valid ? 62 : 26, 255);
        draw_box(10, 404, RF_W - 20, 42,
                 valid ? 240 : 250, valid ? 205 : 105, valid ? 90 : 105, 255);
        if (valid)
            hud_text_sm(44, 415, 255, 240, 140, "A / START:  BEGIN ADVENTURE!", 40);
        else
        {
            sprintf(buf, "Lower stats by %d pt%s to begin",
                    score - max_score, (score - max_score == 1) ? "" : "s");
            hud_text_sm(46, 415, 255, 210, 210, buf, 40);
        }

        hud_text_sm(10, 456, 170, 200, 195, "Up/Dn:Stat  Lt/Rt:-/+  Y:Name  X:Help  B:Back", 50);

        SDL_RenderPresent(sdl_ren);
        last_present_ms = SDL_GetTicks();

        for (;;)
        {
            if (!SDL_WaitEventTimeout(&ev, 60)) continue;
            if (ev.type == SDL_QUIT) quit(NULL);
            if (ev.type == SDL_KEYDOWN) break;
        }

        switch (ev.key.keysym.sym)
        {
            case SDLK_UP:
                if (sel > 0) sel--; else sel = MAX_STATS - 1;
                break;
            case SDLK_DOWN:
                if (sel < MAX_STATS - 1) sel++; else sel = 0;
                break;
            case SDLK_LEFT:
                if (p_ptr->stat_cur[sel] > 8)
                {
                    if (sel_inout) *sel_inout = sel;
                    return 0x1000 | sel; /* decrement stat */
                }
                break;
            case SDLK_RIGHT:
                if (p_ptr->stat_cur[sel] < 17)
                {
                    if (sel_inout) *sel_inout = sel;
                    return 0x2000 | sel; /* increment stat */
                }
                break;
            case SDLK_LCTRL:  /* A */
            case SDLK_RETURN: /* Start */
                if (valid)
                {
                    if (sel_inout) *sel_inout = sel;
                    sfx_trigger(SOUND_LEVEL);
                    return '\r';
                }
                sfx_trigger(SOUND_FAIL);
                break;
            case SDLK_LALT: /* B: Back */
                if (sel_inout) *sel_inout = sel;
                return ESCAPE;
            case SDLK_LSHIFT: /* Y: Edit Name */
                if (sel_inout) *sel_inout = sel;
                return 'n';
            case SDLK_SPACE: /* X: Help */
                if (sel_inout) *sel_inout = sel;
                return '?';
            case SDLK_ESCAPE: /* Select: Options */
                if (sel_inout) *sel_inout = sel;
                return '=';
            default:
                break;
        }
    }
}

/* ========================================================================= */
/* 3) Dedicated Graphical Name Editor (with 1-Tap Random Name + OSK)         */
/* ========================================================================= */
bool rf_birth_edit_name(char *buf, int max_len, rf_birth_randname_fn rand_fn)
{
    static const char *rows_upper[4] = {
        "ABCDEFGHIJ",
        "KLMNOPQRST",
        "UVWXYZ-'_0",
        "123456789 "
    };
    static const char *rows_lower[4] = {
        "abcdefghij",
        "klmnopqrst",
        "uvwxyz-'_0",
        "123456789 "
    };
    static const char *act_labels[5] = { "CASE", "SPC", "DEL", "RAND", "DONE" };
    char work[64];
    int gr = 0, gc = 0;
    int lower = 0;
    int lim;

    if (!buf || max_len <= 1 || !sdl_ren) return FALSE;
    lim = max_len;
    if (lim > 60) lim = 60;
    my_strcpy(work, buf, sizeof(work));
    if ((int)strlen(work) > lim) work[lim] = '\0';

    rf_birth_flush_events();

    for (;;)
    {
        SDL_Event ev;
        int r, c, len = (int)strlen(work);
        char hdr[64];

        fill_rect(0, 0, RF_W, RF_H, 8, 16, 18, 255);
        fill_rect(8, 10, RF_W - 16, 440, 12, 24, 26, 255);
        draw_box(8, 10, RF_W - 16, 440, 220, 180, 75, 255);

        /* Header with hero sprite */
        if (dcss_loaded)
            blit_dcss_tile(rf_birth_race_dcss_tile(p_ptr->prace), 20, 20, 32, 64, 255, 255, 255);
        hud_text(64, 26, TERM_YELLOW, "CHARACTER NAME", 18);
        hud_text_sm(64, 56, 160, 210, 195, "Press Y for Random Fantasy Name", 34);

        /* Text input field */
        fill_rect(18, 96, RF_W - 36, 42, 8, 16, 20, 255);
        draw_box(18, 96, RF_W - 36, 42, 130, 210, 175, 245);
        sprintf(hdr, "%s_", work);
        hud_text(28, 106, TERM_L_BLUE, hdr, 32);
        sprintf(hdr, "%d/%d", len, lim);
        hud_text_sm(RF_W - 24 - (int)strlen(hdr) * hud_cw, 110, 150, 185, 180, hdr, 8);

        /* 4x10 Character Grid (y = 152..344) */
        for (r = 0; r < 4; r++)
        {
            const char *row_s = lower ? rows_lower[r] : rows_upper[r];
            for (c = 0; c < 10; c++)
            {
                int bx = 16 + c * 29;
                int by = 154 + r * 46;
                int is_sel = (gr == r && gc == c);
                char ch_s[2];
                ch_s[0] = row_s[c];
                ch_s[1] = '\0';

                fill_rect(bx, by, 26, 40,
                          is_sel ? 36 : 18, is_sel ? 104 : 30, is_sel ? 78 : 38, 255);
                draw_box(bx, by, 26, 40,
                         is_sel ? 245 : 85, is_sel ? 210 : 120, is_sel ? 90 : 125, 240);
                hud_text_sm(bx + 10, by + 11,
                            is_sel ? 255 : 225, is_sel ? 245 : 230, is_sel ? 150 : 235,
                            (ch_s[0] == ' ') ? "_" : ch_s, 1);
            }
        }

        /* Row 4: 5 Action Pills (y = 346..398) */
        for (c = 0; c < 5; c++)
        {
            int bx = 16 + c * 58;
            int by = 348;
            int is_sel = (gr == 4 && gc == c);
            int is_done = (c == 4);
            fill_rect(bx, by, 54, 42,
                      is_sel ? (is_done ? 44 : 36) : (is_done ? 24 : 18),
                      is_sel ? (is_done ? 124 : 100) : (is_done ? 68 : 32),
                      is_sel ? (is_done ? 70 : 76) : (is_done ? 48 : 42), 255);
            draw_box(bx, by, 54, 42,
                     is_sel ? 245 : (is_done ? 120 : 95),
                     is_sel ? 210 : (is_done ? 215 : 130),
                     is_sel ? 90 : (is_done ? 140 : 135), 245);
            hud_text_sm(bx + 12, by + 12,
                        is_sel ? 255 : (is_done ? 150 : 215),
                        is_sel ? 240 : (is_done ? 250 : 225),
                        is_sel ? 140 : (is_done ? 170 : 230),
                        (c == 0) ? (lower ? "ABC" : "abc") : act_labels[c], 5);
        }

        hud_text_sm(18, 408, 180, 210, 200, "A:Type  B:Backspace  Y:Random Name", 46);
        hud_text_sm(18, 428, 150, 185, 180, "Start:Accept  L/Select:Cancel", 46);

        SDL_RenderPresent(sdl_ren);
        last_present_ms = SDL_GetTicks();

        for (;;)
        {
            if (!SDL_WaitEventTimeout(&ev, 60)) continue;
            if (ev.type == SDL_QUIT) quit(NULL);
            if (ev.type == SDL_KEYDOWN) break;
        }

        switch (ev.key.keysym.sym)
        {
            case SDLK_UP:
                if (gr > 0)
                {
                    if (gr == 4) gc = gc * 2;
                    gr--;
                }
                else
                {
                    gr = 4;
                    gc = gc / 2;
                }
                break;
            case SDLK_DOWN:
                if (gr < 4)
                {
                    gr++;
                    if (gr == 4) gc = gc / 2;
                }
                else
                {
                    gr = 0;
                    gc = gc * 2;
                }
                break;
            case SDLK_LEFT:
                if (gc > 0) gc--; else gc = (gr == 4) ? 4 : 9;
                break;
            case SDLK_RIGHT:
                if (gc < ((gr == 4) ? 4 : 9)) gc++; else gc = 0;
                break;
            case SDLK_LCTRL: /* A: Type / Trigger Pill */
                if (gr < 4)
                {
                    char ch = (lower ? rows_lower[gr] : rows_upper[gr])[gc];
                    if (len < lim)
                    {
                        work[len] = ch;
                        work[len + 1] = '\0';
                        if (len == 0 && !lower) lower = 1; /* Auto-switch to lowercase after 1st initial! */
                    }
                }
                else
                {
                    if (gc == 0) lower = !lower;
                    else if (gc == 1 && len < lim) { work[len] = ' '; work[len + 1] = '\0'; }
                    else if (gc == 2 && len > 0) { work[len - 1] = '\0'; }
                    else if (gc == 3 && rand_fn) { rand_fn(work, lim + 1); sfx_trigger(SOUND_STUDY); }
                    else if (gc == 4)
                    {
                        if (work[0]) my_strcpy(buf, work, lim + 1);
                        sfx_trigger(SOUND_OPENDOOR);
                        return TRUE;
                    }
                }
                break;
            case SDLK_LALT: /* B: Backspace */
                if (len > 0) work[len - 1] = '\0';
                break;
            case SDLK_LSHIFT: /* Y: 1-tap Random Name */
                if (rand_fn)
                {
                    rand_fn(work, lim + 1);
                    sfx_trigger(SOUND_STUDY);
                }
                break;
            case SDLK_RETURN: /* Start: Accept immediately */
                if (work[0]) my_strcpy(buf, work, lim + 1);
                sfx_trigger(SOUND_OPENDOOR);
                return TRUE;
            case SDLK_TAB:    /* L: Cancel */
            case SDLK_ESCAPE: /* Select: Cancel */
                return FALSE;
            default:
                break;
        }
    }
}

/* ========================================================================= */
/* 4) Clean Graphical Yes/No Confirmation Modal                              */
/* ========================================================================= */
bool rf_birth_confirm(const char *title, const char *body)
{
    int sel = 0; /* 0 = No, 1 = Yes (safe default) */
    if (!sdl_ren) return FALSE;
    rf_birth_flush_events();

    for (;;)
    {
        SDL_Event ev;
        fill_rect(0, 0, RF_W, RF_H, 8, 16, 18, 255);
        fill_rect(14, 110, RF_W - 28, 250, 14, 26, 30, 255);
        draw_box(14, 110, RF_W - 28, 250, 235, 190, 80, 255);

        hud_text_sm(26, 124, 245, 215, 105, title ? title : "CONFIRM", 42);
        rf_birth_draw_wrapped(26, 156, 20, 44, 6, 225, 230, 230, body ? body : "");

        /* No / Yes buttons */
        fill_rect(36, 300, 112, 40, sel == 0 ? 36 : 18, sel == 0 ? 96 : 28, sel == 0 ? 74 : 36, 255);
        draw_box(36, 300, 112, 40, sel == 0 ? 245 : 100, sel == 0 ? 210 : 130, sel == 0 ? 90 : 135, 245);
        hud_text_sm(74, 311, 255, 245, 220, "NO", 6);

        fill_rect(172, 300, 112, 40, sel == 1 ? 36 : 18, sel == 1 ? 96 : 28, sel == 1 ? 74 : 36, 255);
        draw_box(172, 300, 112, 40, sel == 1 ? 245 : 100, sel == 1 ? 210 : 130, sel == 1 ? 90 : 135, 245);
        hud_text_sm(210, 311, 255, 245, 220, "YES", 6);

        hud_text_sm(58, 376, 175, 205, 195, "Left/Right:Pick  A:Confirm  B:No", 38);

        SDL_RenderPresent(sdl_ren);
        last_present_ms = SDL_GetTicks();

        for (;;)
        {
            if (!SDL_WaitEventTimeout(&ev, 60)) continue;
            if (ev.type == SDL_QUIT) quit(NULL);
            if (ev.type == SDL_KEYDOWN) break;
        }

        if (ev.key.keysym.sym == SDLK_LEFT || ev.key.keysym.sym == SDLK_RIGHT)
            sel = !sel;
        else if (ev.key.keysym.sym == SDLK_LCTRL || ev.key.keysym.sym == SDLK_RETURN)
            return sel ? TRUE : FALSE;
        else if (ev.key.keysym.sym == SDLK_LALT || ev.key.keysym.sym == SDLK_ESCAPE)
            return FALSE;
    }
}

#endif /* INCLUDED_MAIN_SDL_BIRTH_H */
