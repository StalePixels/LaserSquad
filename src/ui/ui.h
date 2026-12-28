/* What the files of bank ui share. */
#ifndef UI_H
#define UI_H

#include "../game.h"

#define VIEW(f) FAR(f, BANK_VIEW)

/* --- text.c: the tilemap ----------------------------------------------------- *
 *
 * Rows 0 to 23 and columns 0 to 31 are those of the original. A colour has the
 * bits of a Spectrum attribute. Big letters are two rows high. */

void text_start(void);
void cls(void);
void box_clear(uint8_t row, uint8_t col, uint8_t rows, uint8_t cols);
void say(uint8_t n);                                /* a message of the core */
void say_big(uint8_t n);
void say_tight(uint8_t n);                          /* big, with no spaces between the words */
void say_letters(uint8_t n);
void text_colour(uint8_t c);
void text_at(uint8_t row, uint8_t col);             /* where the next message starts, when it does not say */
void say_own(uint8_t n);                            /* a word of the scenario, big */
void label(uint8_t row, uint8_t col, uint8_t id);    /* of a tile, two small lines */
void label_line(uint8_t row, uint8_t col, uint8_t id);
void label_big(uint8_t row, uint8_t col, uint8_t id);
void count_small(uint8_t row, uint8_t col, uint8_t n, uint8_t colour);
void count_big(uint8_t row, uint8_t col, uint8_t n, uint8_t colour);
void letter_big(uint8_t row, uint8_t col, uint8_t c, uint8_t colour);
void put(uint8_t row, uint8_t col, const char *s, uint8_t colour, uint8_t big);
void light(uint8_t row, uint8_t col, uint8_t on);   /* 8 x 2 cells change to dark on light */

/* --- menu.c ------------------------------------------------------------------- */

void menu_start(void);                              /* an empty list at the top of the panel */
void menu_add(uint8_t item);
uint8_t menu_choose(void);                          /* the item */
void panel_clear(void);
void points_show(void);
void unit_show(void);
void unit_points(void);
void percent(uint8_t row, uint8_t col, uint8_t n);
uint8_t number_choose(uint8_t row, uint8_t col, uint8_t from, uint8_t to);
void pause_key(void);                               /* until fire */

/* --- play.c, fire.c -------------------------------------------------------------- */

void cursor_move(uint8_t with_panel);
void info(uint8_t id);
void aim(void);
void scan(void);

#endif
