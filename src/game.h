/* The program around the rules: the memory plan, and what the banks share. */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include <arch/zxn.h>
#include "mem/mem.h"
#include "spooge.h"
#include "rules/rules.h"

/* --- memory plan: 8K pages ------------------------------------------------- *
 *
 * 10, 11     the tilemap at 0x4000 and its 256 tiles at 0x6000, both in bank 5
 * 18 to 23   Layer 2: the map, as a ring of 16 x 12 places
 * 32 to 39   code: banks rules, ai, view and ui
 * 48 to 50   the scenario, in MMU0 to MMU2 during play. After it, at 0x4A00, the
 *            core's texts and characters
 * 51         the core's texts and characters as they are on the tape
 * 53         the list of the copper
 * 54         names of the pictures while a scenario loads
 * 56 to 63   the pictures of the scenario, 256 bytes each
 * 64         pictures of our own for effects, 256 bytes each
 *
 * MMU3 is a window. A function that maps it puts nothing back. */
#define BANK_RULES 16
#define BANK_AI    17
#define BANK_VIEW  18
#define BANK_UI    19
#define PAGE_TEXT     10
#define PAGE_TILES    11
#define PAGE_L2       18
#define PAGE_SCENARIO 48
#define PAGE_SCENARIO_1 49
#define PAGE_SCENARIO_2 50
#define PAGE_CORE     51
#define PAGE_COPPER   53
#define PAGE_NAMES    54
#define PAGE_PICTURES 56
#define PAGE_EFFECTS  64

#define WINDOW ((uint8_t *)0x6000)
#define window(page) ZXN_NEXTREGA(REG_MMU3, page)

#define CORE_FIRST 0xA64EU          /* the texts of the core start here */
#define CORE_SIZE  3952U
#define CORE_AT    0x4A00U
#define CORE(a) ((uint8_t *)((uint16_t)(a) - CORE_FIRST + CORE_AT))

#define FAR(f, bank) sp_far16((sp_far16_fn_t)(f), SP_BANK16(bank))

/* --- main memory: main.c ----------------------------------------------------- */

void frame(void);                   /* waits for the next picture */
void frames(uint8_t n);
extern volatile uint8_t ticks;      /* counts them */
extern uint8_t arg[6];              /* for calls into another bank */
extern uint16_t late;               /* pictures that took more than a frame. The tests read it */

/* --- files.c: the only code that reads the card -------------------------------- */

uint8_t scenario_load(uint8_t n);   /* 0 when it is there */
uint8_t game_save(void);
uint8_t game_load(void);
uint8_t game_check(void);           /* 0: there is a good one */
void files_start(void);             /* once, with the ROM in place */
extern volatile uint8_t quiet;

/* --- input.c -------------------------------------------------------------------- */

#define KEY_FIRE  1
#define KEY_UP    2
#define KEY_DOWN  4
#define KEY_RIGHT 8
#define KEY_LEFT  16
#define KEY_WAY   30

extern uint8_t controls;            /* 0 Sinclair, 1 Kempston, 2 Protek, 3 keyboard */
extern uint8_t keys;                /* what is down now */
void keys_read(void);
uint8_t keys_step(void);            /* what is down, slow at first and then repeated */
void keys_wait_off(void);           /* until nothing is down */
uint8_t number_key(uint8_t most);   /* 1 to most when that key is down, or 0 */

/* --- sound.c --------------------------------------------------------------------- */

void sound(uint8_t n);
uint8_t sounding(void);
void sound_start(void);
void sound_frame(void);

/* --- blit.c ------------------------------------------------------------------------ */

void blit16(uint8_t *to, const uint8_t *from) __z88dk_callee __preserves_regs(iyl,iyh);          /* rows of 256 bytes */
void blit16_over(uint8_t *to, const uint8_t *from) __z88dk_callee __preserves_regs(iyl,iyh);     /* 227 is transparent */
void sprite_out(const uint8_t *from) __z88dk_fastcall;                   /* 256 bytes to the pattern RAM */
void attributes_out(void);
#define SPRITES 48
extern uint8_t sprites[SPRITES * 5];
extern uint8_t scroll_x, scroll_y;

/* --- bank view ---------------------------------------------------------------------- */

#define PICTURE_NONE 255
extern uint8_t planned;             /* 1: the map from above, for a shot */
void *view_load(void);              /* after scenario_load() */
void *view_open(void);              /* the map comes to the screen */
void *view_page(void);              /* Layer 2 is an empty page */
void *view_draw(void);              /* the map as it is now, with its first place at view_at */
void *view_glide(void);             /* from there to glide_to, in glide_time frames */
void *view_hide(void);              /* nothing in the window */
void *view_walk(void);              /* `me` goes from walk_from to `at` */
void *view_cursor(void);            /* arg[0]: 0 off, 1 on */
void *view_picture(void);           /* arg: row, column in characters, id */
void *view_icon(void);              /* the same as a sprite, for the panel; arg[3]: its number, 0 to 9 */
void *view_icons_off(void);
void *view_scanner(void);
void *view_bar(void);               /* arg: row, value, most */
extern pos_t view_at, glide_to;
extern uint8_t glide_time;
extern pos_t cursor;                /* in the window */
extern pos_t walk_from;

/* fx.c */
void *fx_shot(void);
void *fx_shot_at(void);
void *fx_shot_end(void);
void *fx_impact(void);
void *fx_blast(void);
void *fx_smash(void);
void *fx_wound(void);
void *fx_death(void);
void *fx_animation(void);
void *fx_cross(void);               /* the cross at cross_row, cross_col; arg[0] 0: off */
extern int16_t cross_row, cross_col;    /* in pixels of the map */
extern uint8_t anim_tile, anim_colour, anim_n;

/* --- bank ui --------------------------------------------------------------------------- */

extern uint8_t chosen;

/* What the program waits for. The tests read it, with the number of lines. */
extern uint8_t waits, wait_lines;
#define WAITS_NOT    0
#define WAITS_NUMBER 1              /* a number key */
#define WAITS_LIST   2
#define WAITS_VALUE  3              /* up and down change a number */
#define WAITS_FIRE   4
#define WAITS_CURSOR 5
#define WAITS_UNIT   6
#define WAITS_CROSS  7
#define WAITS_BETWEEN 8             /* fire or a number key, between two turns */
#define WAITS_THINGS 9
#define WAITS_ORDER  10             /* the equipment page */
void *ui_start(void);               /* once */
void *ui_scenario(void);            /* chosen: 1 to 7, or 8 for the saved game */
void *ui_controls(void);
void *ui_players(void);
void *ui_equip(void);
void *ui_deploy(void);
void *ui_options(void);             /* chosen: 0 go on, 1 to 4 */
void *ui_turn(void);                /* whose turn it is */
void *ui_play(void);
void *ui_react(void);
void *ui_react_end(void);
void *ui_end(void);
void *ui_message(void);             /* arg[0]: a line of the core, in the panel */
void *ui_panel(void);
void *ui_frame(void);               /* the frame around the map, with turn and points */
void *ui_panic(void);
void *ui_uncover(void);             /* no text over the map */
void *ui_fight(void);               /* arg[0]: 1 it hits */
void *ui_caught(void);              /* arg[0]: a line, arg[1]: who */
void *ui_notice(void);              /* arg[0]: a line of the program's own */

#define NOTICE_LOADING 0
#define NOTICE_CARD    1
#define NOTICE_NO_GAME 2
#define NOTICE_SAVED   3
#define NOTICE_GOOD    4

#endif
