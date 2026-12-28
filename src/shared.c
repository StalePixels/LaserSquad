/* What the screens share. game.h describes it. */
#include "game.h"

uint8_t waits, wait_lines;
uint8_t planned, glide_time, chosen;
pos_t view_at, glide_to, cursor, walk_from;
int16_t cross_row, cross_col;
uint8_t anim_tile, anim_colour, anim_n;
