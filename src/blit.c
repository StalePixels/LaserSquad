/* Pixels to Layer 2 and to the sprites. In main memory: the interrupt sends the
 * sprites, and the copies use MMU2 and MMU3. */
#include <stdint.h>
#include <arch/zxn.h>
#include <z80.h>
#include "game.h"

uint8_t sprites[SPRITES * 5];
uint8_t scroll_x, scroll_y;

/* 16 x 16 pixels to Layer 2. */
void blit16(uint8_t *to, const uint8_t *from) __naked __z88dk_callee __preserves_regs(iyl,iyh)
{
    (void)to;
    (void)from;
__asm
    pop hl
    pop de
    ex (sp),hl
    ld a,16
blit_row:
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    ldi
    add de,240
    dec a
    jp nz,blit_row
    ret
__endasm;
}
/* The same in C:
void blit16(uint8_t *to, const uint8_t *from)
{
    uint8_t y;

    for (y = 16; y; --y, to += 256, from += 16)
        memcpy(to, from, 16);
}
 */

/* The same, without the pixels with the transparent index. */
void blit16_over(uint8_t *to, const uint8_t *from) __naked __z88dk_callee __preserves_regs(iyl,iyh)
{
    (void)to;
    (void)from;
__asm
    pop hl
    pop de
    ex (sp),hl
    ld a,16
over_row:
    push af
    ld a,0xE3
    ld bc,16
    ldirx
    pop af
    add de,240
    dec a
    jr nz,over_row
    ret
__endasm;
}
/* The same in C:
void blit16_over(uint8_t *to, const uint8_t *from)
{
    uint8_t y, x;

    for (y = 16; y; --y, to += 240)
        for (x = 16; x; --x, ++to, ++from)
            if (*from != 0xE3)
                *to = *from;
}
 */

/* A pattern of 16 x 16 pixels to the place that port 0x303B has. */
void sprite_out(const uint8_t *from) __z88dk_fastcall
{
    z80_otir((void *)from, 0x5B, 0);        /* 0 is 256 bytes */
}

void attributes_out(void)
{
    ZXN_NEXTREGA(REG_LAYER_2_OFFSET_X, scroll_x);
    ZXN_NEXTREGA(REG_LAYER_2_OFFSET_Y, scroll_y);
    IO_SPRITE_SLOT = 0;
    z80_otir(sprites, 0x57, SPRITES * 5);
}
