/* Text on the tilemap, and the language that the original's texts are in.
 *
 * A tile has 16 colours: 0 the ground, 1 to 8 the rows of a letter from top to
 * bottom, 9 its shadow, 10 a middle tone, 15 transparent. A palette of 16 is
 * made when a colour is first used on a page. */
#include <string.h>
#include <intrinsic.h>
#include "ui.h"

#define TILE_SMALL 0                /* the characters from 0x20 to 0x8F */
#define TILE_TOP   112              /* big ones from 0x20 to 0x5A: the upper half */
#define TILE_LOW   171
#define TILE_CLEAR 230
#define GLYPH(c)   (CORE(0xB139) + (uint16_t)(c) * 8)

static uint8_t text_row, text_col;

static uint8_t start_row, start_col;
static uint8_t colour, colour_low;  /* of the text; of the lower half of big text */
static uint8_t flags;
#define F_SPACE    1                /* a slash is a space */
#define F_NO_SPACE 2                /* nothing between words */
#define F_LETTERS  4                /* letters, not words */
#define F_BIG      8
#define F_DOWN     16

/* --- tiles ----------------------------------------------------------------------- */

static uint8_t bit_at(const uint8_t *g, uint8_t y, uint8_t x)
{
    if (y > 7 || x > 7)
        return 0;
    return g[y] & (uint8_t)(0x80 >> x);
}

/* Single dots that alternate are a middle tone. */
static uint8_t tone_at(const uint8_t *g, uint8_t y, uint8_t x)
{
    uint8_t n = 0, me = !bit_at(g, y, x);

    if (y && !bit_at(g, y - 1, x) != me)
        ++n;
    if (y < 7 && !bit_at(g, y + 1, x) != me)
        ++n;
    if (x && !bit_at(g, y, x - 1) != me)
        ++n;
    if (x < 7 && !bit_at(g, y, x + 1) != me)
        ++n;
    return n > 2 || (n == 2 && (!y || y == 7) && (!x || x == 7));
}

/* The tile of a character. half: 0 small, 1 the upper half of a big one, 2 the lower. */
static void tile_make(uint8_t tile, uint8_t c, uint8_t half)
{
    const uint8_t *g = GLYPH(c);
    uint8_t y, x, gy, level, v, pair = 0, *to = WINDOW + ((uint16_t)tile << 5);

    for (y = 0; y != 8; ++y) {
        gy = half ? (y >> 1) + (half == 2 ? 4 : 0) : y;
        level = gy + 1;
        for (x = 0; x != 8; ++x) {
            if (c >= 0x5B && tone_at(g, gy, x))
                v = 10;
            else if (bit_at(g, gy, x))
                v = level;
            else if (x && bit_at(g, (uint8_t)(gy - (half ? y & 1 ? 0 : 1 : 1)), x - 1))
                v = 9;
            else
                v = 0;
            pair = pair << 4 | v;
            if (x & 1)
                *to++ = pair;
        }
    }
}

/* --- palettes ----------------------------------------------------------------------- */

static uint8_t slot_top[16], slot_low[16], slots;

/* The parts of a Spectrum colour, 0 to 7, with `level` of 8 from light to deep. */
static uint8_t part_of(uint8_t c, uint8_t mask, uint8_t level)
{
    uint8_t most = c & 0x40 ? 7 : 5;

    if (c & mask)
        return level < 3 ? 7 : most - (level > 5);
    return level < 2 ? 4 - level : level < 4 ? 1 : 0;
}

static void entry(uint8_t r, uint8_t g, uint8_t b)
{
    ZXN_NEXTREGA(REG_PALETTE_VALUE_16, r << 5 | g << 2 | b >> 1);
    ZXN_NEXTREGA(REG_PALETTE_VALUE_16, b & 1);
}

static void paper_entry(uint8_t c)
{
    if (c & 0x38)
        entry(part_of(c, 0x10, 5), part_of(c, 0x20, 5), part_of(c, 0x08, 5));
    else
        entry(0, 0, 0);
}

static uint8_t slot_of(uint8_t top, uint8_t low)
{
    uint8_t i, c;

    for (i = 0; i != slots; ++i)
        if (slot_top[i] == top && slot_low[i] == low)
            return i << 4;
    if (slots == 16)
        return 15 << 4;
    slot_top[i] = top;
    slot_low[i] = low;
    ++slots;
    ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x34);         /* the first palette of the tilemap */
    ZXN_NEXTREGA(REG_PALETTE_INDEX, i << 4);
    paper_entry(top);
    for (c = 0; c != 8; ++c) {
        uint8_t from = c < 4 ? top : low;

        entry(part_of(from, 2, c), part_of(from, 4, c), part_of(from, 1, c));
    }
    if (top & 0x38)
        paper_entry(top);
    else
        entry(0, 0, 0);
    entry(low & 2 ? 3 : 0, low & 4 ? 3 : 0, low & 1 ? 3 : 1);
    return i << 4;
}

/* --- cells ---------------------------------------------------------------------------- */

#define CELL(row, col) (WINDOW + ((uint16_t)((row) + 4) * 40 + (col) + 4) * 2)

static void cell(uint8_t row, uint8_t col, uint8_t tile, uint8_t slot)
{
    uint8_t *p;

    if (row > 27 || col > 31)
        return;
    p = CELL(row, col);
    window(PAGE_TEXT);
    p[0] = tile;
    p[1] = slot;
}

void box_clear(uint8_t row, uint8_t col, uint8_t rows, uint8_t cols)
{
    uint8_t c;

    for (; rows; --rows, ++row)
        for (c = 0; c != cols; ++c)
            cell(row, col + c, TILE_CLEAR, 0);
}

void cls(void)
{
    uint8_t *p = WINDOW;
    uint16_t n;

    window(PAGE_TEXT);
    for (n = 40 * 32; n; --n) {
        *p++ = TILE_CLEAR;
        *p++ = 0;
    }
    slots = 0;
}

void text_start(void)
{
    uint8_t c;

    window(PAGE_TILES);
    for (c = 0; c != 112; ++c)
        tile_make(TILE_SMALL + c, c + 0x20, 0);
    for (c = 0; c != 59; ++c) {
        tile_make(TILE_TOP + c, c + 0x20, 1);
        tile_make(TILE_LOW + c, c + 0x20, 2);
    }
    memset(WINDOW + TILE_CLEAR * 32, 0xFF, 32);
    cls();
    ZXN_NEXTREG(0x4C, 15);                          /* the tilemap's transparent index */
    ZXN_NEXTREG(0x6E, 0x00);                        /* the map at 0x4000 in bank 5 */
    ZXN_NEXTREG(0x6F, 0x20);                        /* the tiles at 0x6000 */
    ZXN_NEXTREG(0x6C, 0x00);
    ZXN_NEXTREG(0x2F, 0);
    ZXN_NEXTREG(0x30, 0);
    ZXN_NEXTREG(0x31, 0);
    ZXN_NEXTREG(0x1C, 0x08);
    ZXN_NEXTREG(0x1B, 0);
    ZXN_NEXTREG(0x1B, 159);
    ZXN_NEXTREG(0x1B, 0);
    ZXN_NEXTREG(0x1B, 255);
    ZXN_NEXTREG(0x6B, 0x81);                        /* on, over everything */
}

static void letter(uint8_t c)
{
    uint8_t slot;

    if (c < 0x20 || c > 0x8F)
        return;
    if (flags & F_BIG && c <= 0x5A) {
        slot = slot_of(colour, colour_low);
        cell(text_row, text_col, TILE_TOP + c - 0x20, slot);
        cell(text_row + 1, text_col, TILE_LOW + c - 0x20, slot);
    } else
        cell(text_row, text_col, TILE_SMALL + c - 0x20, slot_of(colour, colour));
}

void light(uint8_t row, uint8_t col, uint8_t on)
{
    static uint8_t keep[16];
    uint8_t i, *p, slot = slot_of(0x70, 0x70);

    window(PAGE_TEXT);
    for (i = 0; i != 16; ++i) {
        p = CELL(row + (i >> 3), col + (i & 7));
        if (on) {
            keep[i] = p[1];
            p[1] = slot;
            if (*p == TILE_CLEAR)
                *p = TILE_SMALL;
        } else
            p[1] = keep[i];
    }
}

/* --- the language of the texts ------------------------------------------------------------ */

static const uint8_t *words;        /* the list of words */

#define END 0x7C                    /* of a text or a word */

/* Behind the n-th end mark. */
static const uint8_t *entry_of(const uint8_t *p, uint8_t n)
{
    for (;; ++p)
        if (*p == END && !--n)
            return p + 1;
}

static void onward(void)
{
    if (flags & F_DOWN)
        text_row += flags & F_BIG ? 2 : 1;
    else
        ++text_col;
}

static void slash(void)
{
    if (flags & F_SPACE) {
        onward();
        return;
    }
    if (flags & F_DOWN)
        ++start_col;
    else
        start_row += flags & F_BIG ? 2 : 1;
    text_row = start_row;
    text_col = start_col;
}

/* A command, at p. Returns the last byte of it. */
static const uint8_t *command(const uint8_t *p)
{
    switch (*p) {
    case 0xFF:
    case 0xFD:
        words = CORE(0xAC06);
        break;
    case 0xFE:
        words = ORIG(ORIG16(0xB724));
        break;
    case 0xFC:
        flags &= ~F_LETTERS;
        break;
    case 0xFB:
        flags |= F_LETTERS;
        break;
    case 0xFA:
        flags |= F_BIG;
        break;
    case 0xF9:
        flags &= ~F_BIG;
        break;
    case 0xF8:
        flags &= ~F_DOWN;
        break;
    case 0xF7:
        flags |= F_DOWN;
        break;
    case 0xF6:
        colour = *++p;
        if (flags & F_BIG)
            colour_low = *++p;
        break;
    case 0xF5:
        text_row = start_row = *++p;
        text_col = start_col = *++p;
        break;
    case 0xF4:
        flags &= ~F_NO_SPACE;
        break;
    case 0xF3:
        flags |= F_NO_SPACE;
        break;
    case 0xF2:
        flags &= ~F_SPACE;
        break;
    case 0xF1:
        flags |= F_SPACE;
    }
    return p;
}

static void word(uint8_t n)
{
    const uint8_t *p = entry_of(words, n);

    for (; *p != END; ++p)
        if (*p >= 0x80)
            p = command(p);
        else if (*p == '/')
            slash();
        else {
            letter(*p);
            onward();
        }
    if (!(flags & F_NO_SPACE))
        onward();
}

/* Text n of a list. */
static void speak(const uint8_t *list, uint8_t n)
{
    const uint8_t *p = entry_of(list, n);

    text_row = start_row;
    text_col = start_col;
    for (; *p != END; ++p)
        if (*p >= 0xF1)
            p = command(p);
        else if (*p == '/')
            slash();
        else if (flags & F_LETTERS) {
            letter(*p);
            onward();
        } else
            word(*p);
}

void say(uint8_t n)
{
    flags = 0;
    words = CORE(0xAC06);
    speak(CORE(0xA64E), n);
}

static uint8_t tight;               /* say_big() leaves out the spaces between words */

void say_tight(uint8_t n)
{
    tight = F_NO_SPACE;
    say_big(n);
    tight = 0;
}

void say_big(uint8_t n)
{
    flags = F_BIG | tight;
    colour = 0x06;
    colour_low = 0x46;
    words = CORE(0xAC06);
    speak(CORE(0xA64E), n);
}

void text_colour(uint8_t c)
{
    colour = colour_low = c;
}

void text_at(uint8_t row, uint8_t col)
{
    start_row = row;
    start_col = col;
}

/* A message that is only letters. */
void say_letters(uint8_t n)
{
    flags = F_LETTERS;
    speak(CORE(0xA64E), n);
}

static void name_with(uint8_t row, uint8_t col, uint8_t n)
{
    start_row = row;
    start_col = col;
    words = ORIG(ORIG16(0xB724));
    speak(ORIG(ORIG16(0xB722)), n + 1);
}

void label(uint8_t row, uint8_t col, uint8_t id)
{
    uint8_t i;

    flags = 0;
    colour = 0x46;
    text_row = row;
    for (i = 0; i != 16; ++i) {
        text_row = row + (i >> 3);
        text_col = col + (i & 7);
        letter(' ');
    }
    name_with(row, col, id);
}

void label_big(uint8_t row, uint8_t col, uint8_t id)
{
    flags = F_BIG;
    colour = 0x06;
    colour_low = 0x46;
    name_with(row, col, id);
}

void say_own(uint8_t n)
{
    flags = F_BIG;
    colour = 0x06;
    colour_low = 0x46;
    name_with(start_row, start_col, n);
}

/* The same in one line. */
void label_line(uint8_t row, uint8_t col, uint8_t id)
{
    flags = F_BIG | F_SPACE;
    colour = 0x06;
    colour_low = 0x46;
    name_with(row, col, id);
}

void put(uint8_t row, uint8_t col, const char *s, uint8_t c, uint8_t big)
{
    flags = big ? F_BIG : 0;
    colour = colour_low = c;
    if (big)
        colour &= ~0x40;
    text_row = row;
    text_col = col;
    for (; *s; ++s, ++text_col)
        letter(*s);
}

/* Up to three digits and a space for each that is not there. */
static void digits(uint8_t row, uint8_t col, uint8_t n)
{
    uint8_t started = 0, d;

    text_row = row;
    text_col = col;
    for (d = 100; d; d /= 10) {
        if (started || n >= d || d == 1) {
            letter('0' + n / d);
            ++text_col;
            started = 1;
        }
        n %= d;
    }
    for (; text_col < col + 3; ++text_col)
        if (text_col < 32)
            letter(' ');
}

void count_small(uint8_t row, uint8_t col, uint8_t n, uint8_t c)
{
    flags = 0;
    colour = c;
    digits(row, col, n);
}

void count_big(uint8_t row, uint8_t col, uint8_t n, uint8_t c)
{
    flags = F_BIG;
    colour_low = c;
    colour = c & ~0x40;
    digits(row, col, n);
}

void letter_big(uint8_t row, uint8_t col, uint8_t ch, uint8_t c)
{
    flags = F_BIG;
    colour_low = c;
    colour = c & ~0x40;
    text_row = row;
    text_col = col;
    letter(ch);
}
