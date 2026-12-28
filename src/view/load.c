/* The pictures of a scenario: their names, and the original's pixels under the
 * masks. */
#include <string.h>
#include "view.h"

static uint8_t numbers[256], colourings[256];   /* the names of the pictures, in order */
static uint8_t names_n;
static uint8_t first_of[185];       /* the first name with a tile number */
static uint8_t pictures[160], plans[160];

uint8_t picture_find(uint8_t number, uint8_t colours)
{
    uint8_t i;

    if (number >= 185)
        return PICTURE_NONE;
    for (i = first_of[number]; i < names_n && numbers[i] == number; ++i)
        if (colourings[i] == colours)
            return i;
    return PICTURE_NONE;
}

uint8_t picture_of(uint8_t id)
{
    if (id >= UNIT_ID)              /* its picture changes when it turns */
        return picture_find(tiles[(uint16_t)id * 2 + 1], tiles[(uint16_t)id * 2] & 0x7F);
    return pictures[id];
}

uint8_t plan_of(uint8_t id)
{
    return plans[id];
}

/* Puts the original's pixels under the mask of a picture in the window: a set
 * pixel turns all bits of the mask. */
static void unmask(uint8_t *to, const uint8_t *bits)
{
    uint8_t half, y, x, b;
    const uint8_t *p = bits;

    for (half = 2; half; --half, p += 8)
        for (y = 8; y; --y, ++p) {
            for (b = p[0], x = 8; x; --x, ++to, b <<= 1)
                if (b & 0x80)
                    *to = ~*to;
            for (b = p[8], x = 8; x; --x, ++to, b <<= 1)
                if (b & 0x80)
                    *to = ~*to;
        }
}

void *view_load(void)
{
    uint8_t i, n;

    window(PAGE_NAMES);
    names_n = *WINDOW;
    memcpy(numbers, WINDOW + 1, names_n);
    memcpy(colourings, WINDOW + 1 + names_n, names_n);
    memset(first_of, 255, sizeof(first_of));
    for (i = names_n; i; --i)
        first_of[numbers[i - 1]] = i - 1;
    for (i = 0; i != names_n; ++i) {
        window(PICTURE_PAGE(i));
        unmask(WINDOW + ((uint16_t)(i & 31) << 8), tile_bits + ((uint16_t)numbers[i] << 5));
    }
    for (n = 0; n != 160; ++n) {
        pictures[n] = picture_find(tiles[(uint16_t)n * 2 + 1], tiles[(uint16_t)n * 2] & 0x7F);
        plans[n] = picture_find(plan_tiles[(uint16_t)n * 2 + 1], plan_tiles[(uint16_t)n * 2] | 0x80);
    }
    return 0;
}
