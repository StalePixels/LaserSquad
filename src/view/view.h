/* What the files of bank view share. */
#ifndef VIEW_H
#define VIEW_H

#include "../game.h"

/* A picture of the scenario is at 0x4000 when page_of() is in MMU2. */
#define PICTURE_PAGE(n) (PAGE_PICTURES + ((n) >> 5))
#define PICTURE(n)      ((const uint8_t *)0x4000 + ((uint16_t)((n) & 31) << 8))
#define page_core()     ZXN_NEXTREG(REG_MMU2, PAGE_SCENARIO_2)

uint8_t picture_find(uint8_t number, uint8_t colours);      /* PICTURE_NONE: there is none */
uint8_t picture_of(uint8_t id);                             /* of a tile of the map */
uint8_t plan_of(uint8_t id);

/* Sprites, and the patterns with the same numbers. */
#define SPRITE_UNITS   0            /* 20 */
#define SPRITE_CURSOR  20
#define SPRITE_ICONS   21           /* 10 */
#define SPRITE_FX      31           /* 17: the last sprite is 47 */
#define FX_N           17
#define PATTERN_FX     32           /* the first pattern of the effects */
#define PATTERN_FREE   56           /* 8 patterns for pictures of the scenario */
#define PAGE_COLOUR    0            /* the ground of a page */

/* The effects, in PAGE_EFFECTS: tools/art/effects.py makes them in this order. */
#define FX_CURSOR 0
#define FX_CROSS  1
#define FX_BOLT   2
#define FX_SPARK  3                 /* 3 */
#define FX_FIRE   6                 /* 6 */
#define FX_RING   12
#define FX_COUNT  13

void sprite_set(uint8_t n, int16_t x, int16_t y, uint8_t pattern, uint8_t scale);   /* in the window */
void sprite_off(uint8_t n);
void fx_off(void);
void pattern_picture(uint8_t pattern, uint8_t picture);
void map_sprite(uint8_t n, int16_t row, int16_t col, uint8_t pattern, uint8_t scale);   /* pixels of the map */
void units_draw(void);
void scroll_to(uint16_t row, uint16_t col);
extern uint16_t scroll_row, scroll_col;
void picture_blit(uint8_t *to, uint8_t picture, uint8_t over);

#endif
