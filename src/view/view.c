/* The map on Layer 2, and the units and the cursor as sprites.
 *
 * Layer 2 is a ring: the place at row r and column c of the map is always at
 * r % 12 and c % 16, and the scroll registers put the window on it. So a scroll
 * draws only the places that come in. */
#include <string.h>
#include <intrinsic.h>
#include "view.h"

#define VISIBLE 11                  /* places in the window */
#define EDGE    8                   /* the window starts here, in pixels */
#define LAST    183                 /* and ends here: 11 places */

uint16_t scroll_row, scroll_col;    /* the first pixel of the map in the window */

static uint8_t ring[12][16][2];     /* the pictures of each place: ground, and what is on it */
static uint8_t ring_plan;           /* 1: they are of the plan */
static uint8_t open;                /* the window shows the map */

static uint8_t unit_picture[UNITS]; /* in the pattern RAM */

/* --- sprites ------------------------------------------------------------------- */

void sprite_off(uint8_t n)
{
    sprites[n * 5 + 3] = 0x40;
}

/* scale: 0 for 16 x 16, 1 for twice as large. */
void sprite_set(uint8_t n, int16_t x, int16_t y, uint8_t pattern, uint8_t scale)
{
    uint8_t *p = sprites + n * 5;

    if (x <= -32 || y <= -32 || x >= 256 || y >= 192) {
        sprite_off(n);
        return;
    }
    x += 32;
    y += 32;
    p[0] = (uint8_t)x;
    p[1] = (uint8_t)y;
    p[2] = x >> 8 & 1;
    p[4] = (scale ? 0x0A : 0) | (y >> 8 & 1);
    p[3] = 0xC0 | pattern;
}

void map_sprite(uint8_t n, int16_t row, int16_t col, uint8_t pattern, uint8_t scale)
{
    sprite_set(n, col - (int16_t)scroll_col + EDGE, row - (int16_t)scroll_row + EDGE, pattern, scale);
}

void pattern_picture(uint8_t pattern, uint8_t picture)
{
    intrinsic_di();                 /* the interrupt sets the slot too */
    ZXN_NEXTREGA(REG_MMU2, PICTURE_PAGE(picture));
    IO_SPRITE_SLOT = pattern;
    sprite_out(PICTURE(picture));
    page_core();
    intrinsic_ei();
}

/* The units in the window that the map has. */
void units_draw(void)
{
    uint8_t i, n, row, col, last_row, last_col;
    place_t *p = places;

    row = (uint8_t)(scroll_row >> 4);
    col = (uint8_t)(scroll_col >> 4);
    last_row = row + VISIBLE;
    last_col = col + VISIBLE;
    for (i = 0; i != UNITS; ++i, ++p) {
        if (planned || !open || p->whose == 3 || p->at.row < row || p->at.col < col || p->at.row > last_row
            || p->at.col > last_col || *MAP(p->at) != UNIT_ID + i) {
            sprite_off(i);
            continue;
        }
        n = picture_of(UNIT_ID + i);
        if (n == PICTURE_NONE) {
            sprite_off(i);
            continue;
        }
        if (n != unit_picture[i]) {
            unit_picture[i] = n;
            pattern_picture(SPRITE_UNITS + i, n);
        }
        map_sprite(SPRITE_UNITS + i, (uint16_t)p->at.row << 4, (uint16_t)p->at.col << 4, SPRITE_UNITS + i, 0);
    }
}

/* --- places ----------------------------------------------------------------------- */

void picture_blit(uint8_t *to, uint8_t picture, uint8_t over)
{
    if (picture == PICTURE_NONE)
        return;
    ZXN_NEXTREGA(REG_MMU2, PICTURE_PAGE(picture));
    if (over)
        blit16_over(to, PICTURE(picture));
    else
        blit16(to, PICTURE(picture));
    page_core();
}

static void blank(uint8_t *to)
{
    uint8_t y;

    for (y = 16; y; --y, to += 256)
        memset(to, PAGE_COLOUR, 16);
}

/* The ground of a place, and the thing that lies there. */
static void place_draw(uint8_t row, uint8_t col, uint8_t *in_ring)
{
    uint8_t id = 0, ground = PICTURE_NONE, thing = PICTURE_NONE, y = row % 12;
    pos_t p;
    uint8_t *to;

    p.row = row;
    p.col = col;
    if (row < ROWS && col < COLUMNS) {
        id = *MAP(p);
        if (planned)
            ground = plan_of(id);
        else {
            if (id >= UNIT_ID)
                id = UNIT(id)->ground;
            if (id >= UNIT_ID)      /* two in one place */
                id = UNIT(id)->ground;
            if (id >= THING_ID) {
                thing = picture_of(id);
                id = ground_at(p);
            }
            ground = picture_of(id);
        }
    }
    if (in_ring[0] == ground && in_ring[1] == thing)
        return;
    in_ring[0] = ground;
    in_ring[1] = thing;
    window(PAGE_L2 + (y >> 1));
    to = WINDOW + (y & 1 ? 0x1000 : 0) + (uint8_t)(col << 4);
    if (ground == PICTURE_NONE)
        blank(to);
    else
        picture_blit(to, ground, 0);
    if (thing != PICTURE_NONE)
        picture_blit(to, thing, 1);
}

static void ring_clear(void)
{
    memset(ring, 254, sizeof(ring));
}

/* All places from `first` on that the window can show. */
static void places_draw(uint8_t row, uint8_t col, uint8_t rows, uint8_t cols)
{
    uint8_t r, c, keep_n = items_n, keep_under = under;

    if (ring_plan != planned) {
        ring_plan = planned;
        ring_clear();
    }
    for (r = row; rows; --rows, ++r)
        for (c = col; c != (uint8_t)(col + cols); ++c)
            place_draw(r, c, ring[r % 12][c & 15]);
    items_n = keep_n;
    under = keep_under;
}

void scroll_to(uint16_t row, uint16_t col)
{
    scroll_row = row;
    scroll_col = col;
    intrinsic_di();
    scroll_x = (uint8_t)(col - EDGE);
    scroll_y = (uint8_t)((row + 192 - EDGE) % 192);
    intrinsic_ei();
}

/* --- the window ---------------------------------------------------------------------- */

static void clip(uint8_t first_x, uint8_t last_x, uint8_t first_y, uint8_t last_y)
{
    ZXN_NEXTREG(REG_CLIP_WINDOW_CONTROL, 0x01);         /* Layer 2 starts again */
    ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, first_x);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, last_x);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, first_y);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, last_y);
}

static void sprites_clip(uint8_t whole)
{
    ZXN_NEXTREG(REG_CLIP_WINDOW_CONTROL, 0x02);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_SPRITES, whole ? 0 : EDGE);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_SPRITES, whole ? 255 : LAST);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_SPRITES, whole ? 0 : EDGE);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_SPRITES, whole ? 191 : LAST);
}

static uint8_t open_before;

void *view_open(void)
{
    uint8_t i;

    planned = 0;
    ring_clear();
    for (i = 0; i != UNITS; ++i)
        unit_picture[i] = PICTURE_NONE;
    fx_off();
    clip(EDGE, LAST, EDGE, LAST);
    sprites_clip(0);
    open_before = 1;
    intrinsic_di();
    window(PAGE_EFFECTS);
    IO_SPRITE_SLOT = PATTERN_FX;
    for (i = 0; i != FX_COUNT; ++i)
        sprite_out(WINDOW + ((uint16_t)i << 8));
    intrinsic_ei();
    return view_draw();
}

static void layer2_clear(void)
{
    uint8_t i;

    for (i = 0; i != 6; ++i) {
        window(PAGE_L2 + i);
        memset(WINDOW, PAGE_COLOUR, 8192);
    }
}

void *view_page(void)
{
    uint8_t i;

    open = open_before = 0;
    for (i = 0; i != SPRITES; ++i)
        sprite_off(i);
    frame();
    layer2_clear();
    scroll_x = scroll_y = 0;
    ring_clear();
    clip(0, 255, 0, 191);
    sprites_clip(1);
    return 0;
}

void *view_draw(void)
{
    open = 1;
    if (!open_before)
        return 0;
    if (planned != ring_plan) {     /* no units over the wrong picture */
        uint8_t i;

        for (i = 0; i != UNITS; ++i)
            sprite_off(i);
        frame();
    }
    places_draw(view_at.row, view_at.col, VISIBLE, VISIBLE);
    scroll_to((uint16_t)view_at.row << 4, (uint16_t)view_at.col << 4);
    units_draw();
    frame();
    return 0;
}

void *view_hide(void)
{
    uint8_t i;

    open = 0;
    for (i = 0; i != SPRITES; ++i)
        sprite_off(i);
    layer2_clear();
    ring_clear();
    return 0;
}

/* --- moves ------------------------------------------------------------------------------ */

static uint8_t apart(uint8_t a, uint8_t b)
{
    return a < b ? b - a : a - b;
}

/* A point on the way from a to b, both in places: `n` of `of`, in pixels. */
static uint16_t way(uint8_t a, uint8_t b, uint8_t n, uint8_t of)
{
    uint16_t d = (uint16_t)(apart(a, b)) << 4;

    d = (uint16_t)(((uint32_t)d * n) / of);
    return a < b ? ((uint16_t)a << 4) + d : ((uint16_t)a << 4) - d;
}

/* The view goes to glide_to in glide_time frames. walker: a unit that goes from
 * walk_from to `at` in the same time, or 255. */
static void glide(uint8_t walker)
{
    uint8_t i, n = glide_time, rows, cols, has_rows = 0, has_cols = 0;
    uint16_t row, col;
    pos_t from = view_at, has;

    if (apart(from.row, glide_to.row) > 12 || apart(from.col, glide_to.col) > 16 || !open) {
        view_at = glide_to;
        view_draw();
        return;
    }
    if (SAME(from, glide_to) && walker == 255)
        return;
    for (i = 1; i <= n; ++i) {
        row = way(from.row, glide_to.row, i, n);
        col = way(from.col, glide_to.col, i, n);
        view_at.row = row >> 4;
        view_at.col = col >> 4;
        /* 12 rows and 12 columns: a part of one more */
        rows = row & 15 ? 12 : 11;
        cols = col & 15 ? 12 : 11;
        if (!SAME(has, view_at) || rows > has_rows || cols > has_cols) {
            has = view_at;
            has_rows = rows;
            has_cols = cols;
            places_draw(has.row, has.col, rows, cols);
        }
        scroll_to(row, col);
        units_draw();
        if (walker != 255)
            map_sprite(SPRITE_UNITS + walker, way(walk_from.row, at.row, i, n), way(walk_from.col, at.col, i, n),
                       SPRITE_UNITS + walker, 0);
        frame();
    }
    view_at = glide_to;
}

void *view_glide(void)
{
    glide(255);
    return 0;
}

#define WALK_TIME 9

void *view_walk(void)
{
    glide_time = WALK_TIME;
    glide(cur - UNIT_ID);
    view_draw();
    return 0;
}

void *view_cursor(void)
{
    if (arg[0])
        map_sprite(SPRITE_CURSOR, (uint16_t)(view_at.row + cursor.row) << 4, (uint16_t)(view_at.col + cursor.col) << 4,
                   PATTERN_FX + FX_CURSOR, 0);
    else
        sprite_off(SPRITE_CURSOR);
    return 0;
}

/* --- pictures on a page and in the panel -------------------------------------------------- */

void *view_picture(void)
{
    uint8_t y = arg[0] << 3, n = arg[2] ? picture_of(arg[2]) : PICTURE_NONE;
    uint8_t line[16], i;

    if (y & 15) {
        /* half a page row lower: two parts can be in two pages */
        const uint8_t *from = PICTURE(n);

        for (i = 0; i != 16; ++i, ++y, from += 16) {
            window(PAGE_L2 + (y >> 5));
            ZXN_NEXTREGA(REG_MMU2, PICTURE_PAGE(n));
            memcpy(line, from, 16);
            page_core();
            {
                uint8_t x, *to = WINDOW + ((uint16_t)(y & 31) << 8) + (arg[1] << 3);

                for (x = 0; x != 16; ++x)
                    to[x] = n == PICTURE_NONE || line[x] == PIC_TRANSPARENT ? PAGE_COLOUR : line[x];
            }
        }
        return 0;
    }
    window(PAGE_L2 + (y >> 5));
    {
        uint8_t *to = WINDOW + ((uint16_t)(y & 31) << 8) + (arg[1] << 3);

        blank(to);
        picture_blit(to, n, 1);
    }
    return 0;
}

void *view_icon(void)
{
    uint8_t n = picture_of(arg[2]);

    if (n == PICTURE_NONE)
        return 0;
    sprites_clip(1);
    pattern_picture(SPRITE_ICONS + arg[3], n);
    sprite_set(SPRITE_ICONS + arg[3], arg[1] << 3, arg[0] << 3, SPRITE_ICONS + arg[3], 0);
    return 0;
}

void *view_icons_off(void)
{
    uint8_t i;

    for (i = 0; i != 10; ++i)
        sprite_off(SPRITE_ICONS + i);
    sprites_clip(0);
    return 0;
}

/* The whole map on a page, three pixels for each place. */
void *view_scanner(void)
{
    static const uint8_t from[9] = { 51, 56, 60, 131, 135, 140, 195, 200, 204 };    /* pixels of a picture */
    uint8_t row, col, n, i, x, y, id;
    uint8_t dots[9];
    uint8_t *m = the_map, *to;
    const uint8_t *p;

    for (row = 0; row != ROWS; ++row)
        for (col = 0; col != COLUMNS; ++col, ++m) {
            id = *m;
            if (id >= UNIT_ID)
                memset(dots, tiles[(uint16_t)id * 2] & 4 ? 8 * 4 + 6 : 8 * 8 + 7, 9);
            else {
                n = picture_of(id);
                if (n == PICTURE_NONE)
                    continue;
                ZXN_NEXTREGA(REG_MMU2, PICTURE_PAGE(n));
                p = PICTURE(n);
                for (i = 0; i != 9; ++i) {
                    dots[i] = p[from[i]];
                    if (dots[i] == PIC_TRANSPARENT)
                        dots[i] = 0;
                }
                page_core();
            }
            y = row * 3 + 17;
            for (i = 0; i != 9; ++y) {
                window(PAGE_L2 + (y >> 5));
                to = WINDOW + ((uint16_t)(y & 31) << 8) + col * 3 + 8;
                for (x = 3; x; --x)
                    *to++ = dots[i++];
            }
        }
    return 0;
}

/* A bar of the page of a unit: arg has the row, the value and the most. */
void *view_bar(void)
{
    uint8_t y, line, *to, n = arg[1] >> 1, most = arg[2] >> 1, colour;

    for (line = 2; line != 13; ++line) {
        y = (arg[0] << 3) + line;
        window(PAGE_L2 + (y >> 5));
        to = WINDOW + ((uint16_t)(y & 31) << 8) + 128;
        colour = 137;       /* dark metal */
        if (line == 2 || line == 12)
            colour += 5;
        memset(to, colour, most ? most : 1);
        if (line > 2 && line < 12)
            memset(to, (n < most >> 2 ? 8 * 11 : n < most >> 1 ? 8 * 8 : 8 * 7) + 7 - (line >> 1), n ? n : 1);
    }
    return 0;
}
