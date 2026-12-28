/* Shots, blasts and deaths: sprites over the map. */
#include "view.h"

static uint8_t used;                /* sprites of the effects */

void fx_off(void)
{
    uint8_t i;

    for (i = 0; i != FX_N; ++i)
        sprite_off(SPRITE_FX + i);
    used = 0;
}

/* The middle of a sprite at a pixel of the map. */
static void at_pixel(uint8_t n, int16_t row, int16_t col, uint8_t effect, uint8_t scale)
{
    uint8_t half = scale ? 16 : 8;

    map_sprite(SPRITE_FX + n, row - half, col - half, PATTERN_FX + effect, scale);
}

void *fx_cross(void)
{
    if (arg[0])
        at_pixel(0, cross_row, cross_col, FX_CROSS, 0);
    else
        sprite_off(SPRITE_FX);
    return 0;
}

/* --- a shot ---------------------------------------------------------------------- */

#define TAIL 6

static int16_t tail_row[TAIL], tail_col[TAIL];
static uint8_t tail_n;

/* Brings a pixel of the map into the window. */
static void follow(int16_t row, int16_t col)
{
    uint8_t r = row >> 4, c = col >> 4;

    if (row < 0 || col < 0 || r >= ROWS || c >= COLUMNS)
        return;
    if (r >= view_at.row && r < view_at.row + 11 && c >= view_at.col && c < view_at.col + 11)
        return;
    glide_to = view_at;
    if (r < glide_to.row)
        glide_to.row = r < 10 ? 0 : r - 10;
    else if (r >= glide_to.row + 11)
        glide_to.row = r > ROWS - 11 ? ROWS - 11 : r;
    if (c < glide_to.col)
        glide_to.col = c < 10 ? 0 : c - 10;
    else if (c >= glide_to.col + 11)
        glide_to.col = c > COLUMNS - 11 ? COLUMNS - 11 : c;
    glide_time = 8;
    view_glide();
}

static void tail_draw(void)
{
    uint8_t i;

    for (i = 0; i != TAIL; ++i)
        if (i < tail_n)
            at_pixel(i, tail_row[i], tail_col[i], i ? FX_BOLT : FX_SPARK, 0);
        else
            sprite_off(SPRITE_FX + i);
}

void *fx_shot(void)
{
    fx_off();
    if (!planned) {
        planned = 1;
        view_draw();
    }
    follow(shot_row, shot_col);
    tail_n = 0;
    sound(SOUND_SHOT);
    return 0;
}

void *fx_shot_at(void)
{
    uint8_t i;

    for (i = TAIL - 1; i; --i) {
        tail_row[i] = tail_row[i - 1];
        tail_col[i] = tail_col[i - 1];
    }
    tail_row[0] = line_row;
    tail_col[0] = line_col;
    if (tail_n != TAIL)
        ++tail_n;
    follow(line_row, line_col);
    tail_draw();
    if (line_long & 16)             /* two of these for each frame */
        frame();
    return 0;
}

void *fx_shot_end(void)
{
    frame();
    fx_off();
    planned = 0;
    return 0;
}

/* --- a hit -------------------------------------------------------------------------- */

static int16_t mid_row, mid_col;

static void middle_of(pos_t p)
{
    mid_row = ((int16_t)p.row << 4) + 8;
    mid_col = ((int16_t)p.col << 4) + 8;
}

static const int8_t out_row[8] = { -4, -3, 0, 3, 4, 3, 0, -3 };
static const int8_t out_col[8] = { 0, 3, 4, 3, 0, -3, -4, -3 };

void *fx_impact(void)
{
    int8_t t;
    uint8_t i, n;

    middle_of(dest);
    for (t = 1; t != 13; ++t) {
        n = (uint8_t)t >> 2;
        if (n > 2)
            n = 2;
        for (i = 0; i != 8; ++i)
            at_pixel(i, mid_row + out_row[i] * t / 2, mid_col + out_col[i] * t / 2, FX_SPARK + n, 0);
        frame();
    }
    fx_off();
    return 0;
}

/* A ball of fire that grows with its power, then sinks in. */
void *fx_blast(void)
{
    static const int8_t row[16] = { 0, -14, 12, -8, 10, -26, 24, 0, 2, -24, 26, -36, 38, 20, -20, 8 };
    static const int8_t col[16] = { 0, 8, -10, -18, 18, -6, 6, 30, -30, 24, -24, 12, -8, 34, -36, 40 };
    uint8_t t, i, age, n = 4 + (blast >> 4);

    if (n > 16)
        n = 16;
    middle_of(blast_at);
    planned = 0;
    sound(SOUND_BANG_1);
    for (t = 0; t != 44; ++t) {
        if (t == 14)
            sound(SOUND_HIT);
        for (i = 0; i != n; ++i) {
            age = t - i;
            if (t < i || age >= 24)
                sprite_off(SPRITE_FX + i);
            else
                at_pixel(i, mid_row + row[i], mid_col + col[i], FX_FIRE + (age >> 2), 1);
        }
        frame();
    }
    fx_off();
    return 0;
}

/* A picture of the scenario at a place, for n frames. */
static void flash(uint8_t number, uint8_t colours, uint8_t n)
{
    uint8_t p = picture_find(number, colours);

    if (p != PICTURE_NONE) {
        pattern_picture(PATTERN_FREE, p);
        map_sprite(SPRITE_FX + FX_N - 1, mid_row - 8, mid_col - 8, PATTERN_FREE, 0);
    }
    while (n--)
        frame();
}

void *fx_smash(void)
{
    uint8_t *p = ORIG(0xB64E);

    middle_of(dest);
    for (; *p != 255; ++p)
        flash(*p, 0x47, 4);
    fx_off();
    return 0;
}

void *fx_wound(void)
{
    uint8_t n = damage >> 2;

    if (n > 6)
        n = 6;
    middle_of(dest);
    for (; n; --n) {
        flash(*ORIG(0xB653), 0x46, 3);
        flash(*ORIG(0xB654), 0x46, 3);
    }
    fx_off();
    return 0;
}

/* It turns twice, then falls. */
void *fx_death(void)
{
    uint8_t i, id = (uint8_t)(victim - units), keep = cur;
    unit_t *who = me;
    uint8_t *p;

    middle_of(dest);
    take(id + UNIT_ID);
    sprite_off(SPRITE_UNITS + id);
    for (i = 0; i != 16; ++i) {
        me->facing = (me->facing + 1) & 7;
        body_set(cur);
        flash(tiles[(uint16_t)cur * 2 + 1], tiles[(uint16_t)cur * 2] & 0x7F, 2);
    }
    me->facing = 4;
    p = deaths + (uint16_t)victim->type * 4;
    for (i = 1; i != 4; ++i)
        flash(p[i], p[0] & 0x7F, 9);
    fx_off();
    cur = keep;
    me = who;
    return 0;
}

void *fx_animation(void)
{
    uint8_t i;

    middle_of(dest);
    for (i = 0; i != anim_n; ++i)
        flash(anim_tile + i, anim_colour, 7);
    fx_off();
    return 0;
}
