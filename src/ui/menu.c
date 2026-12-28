/* The pages before and between turns, and the lists in the panel. */
#include <z80.h>
#include "ui.h"
#include "far.h"

/* --- lists ------------------------------------------------------------------------ */

static uint8_t items_of_menu[13], menu_n;

void panel_clear(void)
{
    box_clear(0, 24, 24, 8);
}

void menu_start(void)
{
    panel_clear();
    say(6);
    text_at(4, 24);
    menu_n = 0;
}

void menu_add(uint8_t item)
{
    items_of_menu[menu_n++] = item;
}

/* The lines of a list are two rows high, from row 4 on. */
static uint8_t list_choose(uint8_t col, uint8_t first, uint8_t n)
{
    uint8_t at_line = 0, k;

    keys_wait_off();
    light(first, col, 1);
    wait_lines = n;
    waits = WAITS_LIST;
    for (;;) {
        frame();
        k = keys_step();
        if (k & KEY_FIRE)
            break;
        if (!(k & (KEY_UP | KEY_DOWN)))
            continue;
        light(first + at_line * 2, col, 0);
        if (k & KEY_UP)
            at_line = at_line ? at_line - 1 : n - 1;
        else if (++at_line == n)
            at_line = 0;
        light(first + at_line * 2, col, 1);
    }
    light(first + at_line * 2, col, 0);
    sound(SOUND_SELECT);
    waits = WAITS_NOT;
    return at_line;
}

uint8_t menu_choose(void)
{
    return items_of_menu[list_choose(24, 4, menu_n)];
}

uint8_t number_choose(uint8_t row, uint8_t col, uint8_t from, uint8_t to)
{
    uint8_t n = from, k;

    keys_wait_off();
    waits = WAITS_VALUE;
    for (;;) {
        count_big(row, col, n, 0x46);
        do {
            frame();
            k = keys_step();
        } while (!k);
        if (k & KEY_FIRE)
            break;
        if (k & KEY_UP)
            n = n == to ? from : n + 1;
        else if (k & KEY_DOWN)
            n = n == from ? to : n - 1;
        else
            continue;
        sound(SOUND_KEY);
    }
    sound(SOUND_TAKE);
    waits = WAITS_NOT;
    return n;
}

void pause_key(void)
{
    keys_wait_off();
    waits = WAITS_FIRE;
    do {
        frame();
        keys_read();
    } while (!(keys & KEY_FIRE));
    waits = WAITS_NOT;
    sound(SOUND_KEY);
    keys_wait_off();
}

/* --- pages ---------------------------------------------------------------------------- */

static void page(void)
{
    VIEW(view_page);
    cls();
}

void *ui_start(void)
{
    uint8_t n = 250;

    /* the loading screen stays until a key is down, or for five seconds */
    do
        frame();
    while (--n && (z80_inp(0x00FE) & 31) == 31);
    text_start();
    page();
    ZXN_NEXTREG(0x4A, 0x00);         /* the border */
    ZXN_NEXTREG(REG_GLOBAL_TRANSPARENCY_COLOR, 0xE3);
    ZXN_NEXTREG(REG_SPRITE_TRANSPARENCY_INDEX, 0xE3);
    ZXN_NEXTREG(REG_PALETTE_CONTROL, 0x04);         /* Layer 2: its second palette */
    ZXN_NEXTREG(REG_SPRITE_LAYER_SYSTEM, 0x11);     /* text, sprites, the map; the effects over the units */
    ZXN_NEXTREG(REG_LAYER_2_CONTROL, 0x00);         /* 256 x 192 */
    ZXN_NEXTREG(REG_LAYER_2_RAM_BANK, SPO_L2_BANK);
    IO_LAYER_2_CONFIG = 0x02;
    return 0;
}

static uint8_t number_wait(uint8_t most)
{
    uint8_t n;

    while (number_key(8))
        frame();
    waits = WAITS_NUMBER;
    do {
        frame();
        n = number_key(most);
    } while (!n);
    waits = WAITS_NOT;
    sound(SOUND_KEY);
    return n;
}

void *ui_scenario(void)
{
    uint8_t n;

    page();
    say(0x53);
    say_big(0x6C);
    /* the two that came by themselves have no line in the core */
    put(21, 5, "7: THE STARDRIVE", 0x45, 1);
    put(23, 5, "8: LASER PLATOON", 0x45, 1);
    n = number_wait(8);
    chosen = n < 4 ? n : n == 4 ? 8 : n - 1;
    return 0;
}

void *ui_controls(void)
{
    page();
    say(0x53);
    say_big(0x69);
    controls = number_wait(4) - 1;
    return 0;
}

void *ui_players(void)
{
    uint8_t n;

    page();
    say_big(0x5E);
    n = number_wait(2);
    if (n == 1) {
        page();
        count_big(12, 19, levels, 0x46);
        say_big(0x5F);
        n = number_wait(levels);
        level_players = 1;
        level = n;
    } else
        level_players = 2;
    game_level();
    return 0;
}

void *ui_options(void)
{
    uint8_t n;

    page();
    say(0x53);
    say_big(0x6D);
    keys_wait_off();
    waits = WAITS_BETWEEN;
    for (;;) {
        frame();
        keys_read();
        if (keys & KEY_FIRE) {
            chosen = 0;
            break;
        }
        n = number_key(4);
        if (n) {
            chosen = n;
            break;
        }
    }
    waits = WAITS_NOT;
    sound(SOUND_KEY);
    keys_wait_off();
    return 0;
}

static void points_page(void)
{
    say_big(0x68);
    count_big(16, 5, points[0], 0x46);
    label_big(16, 10, SIDE_ID);
    count_big(19, 5, points[1], 0x46);
    label_big(19, 10, SIDE_ID_2);
}

void *ui_turn(void)
{
    page();
    say_big(0x54);
    label_big(6, 12, SIDE_ID + side);
    count_big(9, 10, turn, 0x47);
    count_big(9, 25, turns_most - turn, 0x47);
    points_page();
    say(0x53);
    pause_key();
    cls();
    return 0;
}

void *ui_end(void)
{
    uint8_t i, winner = 2;

    page();
    for (i = 2; i; --i)
        if (points[i - 1] >= 100) {
            winner = i - 1;
            points[i - 1] = 100;
        }
    if (winner == 2)
        say_big(0x64);
    else {
        say_big(0x62);
        label_big(9, 5, SIDE_ID + winner);
    }
    say(0x63);
    points_page();
    pause_key();
    return 0;
}

void *ui_notice(void)
{
    static const char *const lines[5] = { "LOADING", "SD CARD ERROR", "NO SAVED GAME", "GAME SAVED", "SAVED GAME IS GOOD" };

    page();
    put(11, 5, lines[arg[0]], arg[0] == NOTICE_CARD || arg[0] == NOTICE_NO_GAME ? 0x42 : 0x44, 1);
    if (arg[0] == NOTICE_LOADING)
        return 0;
    sound(arg[0] < NOTICE_SAVED ? SOUND_ERROR : SOUND_TAKE);
    frames(100);
    return 0;
}

void percent(uint8_t row, uint8_t col, uint8_t n)
{
    count_big(row, col, n, 0x46);
    letter_big(row, col + (n < 10 ? 1 : n < 100 ? 2 : 3), '%', 0x46);
}

/* --- around the map ----------------------------------------------------------------------- */

void points_show(void)
{
    count_small(23, 10, turn, 0x72);
    count_small(23, 16, points[side], 0x72);
}

void *ui_frame(void)
{
    cls();
    text_colour(side_colours[side]);
    say(1);
    say(2);
    points_show();
    return 0;
}

/* A unit in the panel. */
void unit_show(void)
{
    if (!me->con)
        return;
    panel_clear();
    label_big(0, 24, cur);
    say_big(0x0A);
    count_small(13, 29, part(me->con_full - me->con, me->wound_part), 0x46);
    count_small(14, 29, me->burden, 0x46);
    text_colour(0x46);
    text_at(10, 24);
    say(0x2E + (me->morale >> 5));
    text_colour(0x46);
    text_at(12, 24);
    say(0x36 + (me->stamina >> 5));
    count_small(8, 24, me->ap_full >> 1, 0x05);
    unit_points();
}

/* What changes with each step: points, direction, ground. */
void unit_points(void)
{
    say(0x0B);
    text_colour(0x46);
    say_letters(me->facing + 0x0C);
    count_big(6, 24, me->ap, 0x46);
    if (me->held)
        label(16, 24, me->weapon);
    label(19, 24, me->ground >= THING_ID ? (ground_at(at), under) : me->ground);
    count_small(21, 29, terrains[me->ground < THING_ID ? me->ground : under].cover, 0x46);
    say(0x16);
    if (spotted_n) {
        count_big(22, 24, spotted_n, 0x72);
        say_big(0x17);
    }
}

void *ui_panel(void)
{
    static uint8_t seen;

    points_show();
    unit_show();
    if (spotted_n > seen)
        sound(SOUND_SPOT);
    seen = spotted_n;
    return 0;
}

void *ui_message(void)
{
    uint8_t n = arg[0];

    if (n == 0x65) {                /* the computer moves */
        say_big(n);
        return 0;
    }
    panel_clear();
    text_at(0, 24);
    if (n == 0xFF)
        say_own(0xA3);
    else
        say_big(n);
    return 0;
}

void *ui_uncover(void)
{
    box_clear(1, 1, 22, 22);
    return 0;
}

void *ui_panic(void)
{
    panel_clear();
    label_big(0, 24, cur);
    say_big(0x61);
    sound(SOUND_ERROR);
    return 0;
}

void *ui_fight(void)
{
    uint8_t hit = arg[0];

    panel_clear();
    say(0x3E);
    if (me->held && WEAPON(me->weapon)->flags & WEAPON_BLOW)
        label_big(1, 24, me->weapon);
    else
        say_big(0x3F);
    percent(7, 24, fight_chance);
    count_big(11, 24, ap_spent, 0x46);
    text_at(20, 24);
    say_big(0x40 + fight_from);
    if (hit)
        count_big(15, 24, damage, 0x46);
    else {
        text_at(15, 24);
        say_big(0x44);
    }
    return 0;
}

void *ui_caught(void)
{
    panel_clear();
    say_big(arg[0]);
    label_big(4, 24, arg[1]);
    return 0;
}
