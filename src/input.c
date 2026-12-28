/* The four controls of the original, and the number keys of its menus. */
#include <stdint.h>
#include <z80.h>
#include "game.h"

uint8_t controls = 3, keys;

/* The five keys of a half row, from the outer one: bit 0 is the last of `bits`. */
static uint8_t flipped(uint8_t bits)
{
    uint8_t i, r = 0;

    for (i = 5; i; --i) {
        r = r << 1 | (bits & 1);
        bits >>= 1;
    }
    return r;
}

#define ROW(high) (~z80_inp((uint16_t)(high) << 8 | 0xFE) & 31)

void keys_read(void)
{
    uint8_t a, k;

    switch (controls) {
    case 0:                                 /* 1 to 5, or 6 to 0 */
        a = ROW(0xEF);                      /* 0 fire, 9 up, 8 down, 7 right, 6 left */
        k = a | flipped(ROW(0xF7));          /* 5 fire, 4 up, 3 down, 2 right, 1 left */
        break;
    case 1:
        a = z80_inp(0x001F);                /* right, left, down, up, fire */
        k = (a & 16 ? KEY_FIRE : 0) | (a & 8 ? KEY_UP : 0) | (a & 4 ? KEY_DOWN : 0)
            | (a & 1 ? KEY_RIGHT : 0) | (a & 2 ? KEY_LEFT : 0);
        break;
    case 2:                                 /* the cursor keys and 0 */
        a = ROW(0xEF);
        k = (a & 1 ? KEY_FIRE : 0) | (a & 8 ? KEY_UP : 0) | (a & 16 ? KEY_DOWN : 0)
            | (a & 4 ? KEY_RIGHT : 0) | (ROW(0xF7) & 16 ? KEY_LEFT : 0);
        break;
    default:                                /* Q A O P and space */
        a = ROW(0xDF);
        k = (ROW(0x7F) & 1 ? KEY_FIRE : 0) | (ROW(0xFB) & 1 ? KEY_UP : 0) | (ROW(0xFD) & 1 ? KEY_DOWN : 0)
            | (a & 1 ? KEY_RIGHT : 0) | (a & 2 ? KEY_LEFT : 0);
    }
    keys = k;
}

static uint8_t held, wait;

#define FIRST_WAIT 14
#define NEXT_WAIT  5

uint8_t keys_step(void)
{
    keys_read();
    if (keys != held) {
        held = keys;
        wait = FIRST_WAIT;
        return keys;
    }
    if (!keys || --wait)
        return 0;
    wait = NEXT_WAIT;
    return keys & KEY_WAY;
}

void keys_wait_off(void)
{
    do {
        frame();
        keys_read();
    } while (keys);
    held = 0;
}

uint8_t number_key(uint8_t most)
{
    uint8_t i, bits = flipped(ROW(0xF7)), low = ROW(0xEF);

    for (i = 1; i <= most; ++i)
        if (i < 6 ? bits & (uint8_t)(1 << (5 - i)) : low & (uint8_t)(1 << (10 - i)))
            return i;
    return 0;
}
