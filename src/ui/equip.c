/* Before the first turn: armour, weapons, and the places of the units. */
#include "ui.h"
#include "far.h"

static uint8_t offered;             /* the thing that can be bought now */

static void credit_show(void)
{
    count_big(0, 29, credits[side], 0x47);
}

static void offer_show(void)
{
    arg[0] = 2;
    arg[1] = 10;
    arg[2] = offered;
    VIEW(view_picture);
    box_clear(2, 10, 2, 2);         /* the picture is behind the text */
    label(2, 13, offered);
    count_big(2, 29, price_of(offered), 0x47);
}

/* The next thing with a price, or the one before. */
static void offer_next(uint8_t back)
{
    do {
        if (back)
            offered = offered == THING_ID ? UNIT_ID - 1 : offered - 1;
        else
            offered = offered == UNIT_ID - 1 ? THING_ID : offered + 1;
    } while (price_of(offered) == 255);
    offer_show();
}

/* What unit n of the list has. */
static void things_show(uint8_t n)
{
    uint8_t i, col = 12, row = 4 + n * 2;

    items_of(equip_list[n]);
    for (i = 0; i != 10; ++i, col += 2) {
        arg[0] = row;
        arg[1] = col;
        arg[2] = i < items_n ? items[i].type : 0;
        VIEW(view_picture);
    }
}

static void units_list(void)
{
    uint8_t i;

    for (i = 0; i != equip_n; ++i) {
        take(equip_list[i]);
        body_set(cur);
        label(4 + i * 2, 0, cur);
        arg[0] = 4 + i * 2;
        arg[1] = 8;
        arg[2] = cur;
        VIEW(view_picture);
    }
}

/* Each unit gets one of the five armours. Fault: with too few credits it gets
 * the armour for nothing. */
static void armour_page(void)
{
    static const uint8_t rows[7] = { 9, 10, 11, 12, 14, 15, 17 };
    uint8_t i, k;
    const uint8_t *p = armours + 7;

    say_big(0x5A);
    for (i = 0; i != 4; ++i)
        for (k = 0; k != 7; ++k)
            count_small(rows[k], 20 + i * 3, *p++, 0x46);
    for (i = 0; i != equip_n; ++i) {
        take(equip_list[i]);
        light(4 + i * 2, 0, 1);
        armour_buy(number_choose(4 + i * 2, 10, 0, 4));
        light(4 + i * 2, 0, 0);
        credit_show();
    }
}

static void order_show(void)
{
    box_clear(2, 0, 2, 32);
    say_big(0x5B);
    offer_show();
}

static void deny(uint8_t text)
{
    say_big(text);
    sound(SOUND_ERROR);
    ask_pause();
    order_show();
}

/* Line 0 is the thing on offer, the others are the units. */
#define LINE(n) (2 + (n) * 2)

void *ui_equip(void)
{
    uint8_t line = 0, k, r;

    VIEW(view_page);
    cls();
    say_big(0x58);
    label_big(0, 5, SIDE_ID + side);
    credit_show();
    equip_start();
    if (!equip_n)
        return 0;
    units_list();
    armour_page();
    box_clear(4, 10, 20, 22);
    offered = THING_ID;
    if (price_of(offered) == 255)
        offer_next(0);
    order_show();
    keys_wait_off();
    light(LINE(0), 0, 1);
    for (;;) {
        waits = WAITS_ORDER;
        frame();
        k = keys_step();
        if (!k)
            continue;
        waits = WAITS_NOT;
        light(LINE(line), 0, 0);
        if (k & KEY_FIRE) {
            say_big(0x59);
            keys_wait_off();
            do {
                frame();
                keys_read();
            } while (!keys);
            if (keys & KEY_FIRE)
                break;
            order_show();
            keys_wait_off();
        } else if (k & KEY_UP)
            line = line ? line - 1 : equip_n;
        else if (k & KEY_DOWN)
            line = line == equip_n ? 0 : line + 1;
        else if (!line)
            offer_next(k & KEY_LEFT);
        else {
            take(equip_list[line - 1]);
            if (k & KEY_RIGHT) {
                r = thing_buy(offered);
                if (r == 1 || r == 2)
                    deny(0x5B + r);
                else if (!r)
                    sound(SOUND_TAKE);
            } else if (thing_sell(offered))
                sound(SOUND_KEY);
            credit_show();
            things_show(line - 1);
        }
        light(LINE(line), 0, 1);
    }
    keys_wait_off();
    return 0;
}

/* The player puts the units on the map, one after the other. */
void *ui_deploy(void)
{
    uint8_t id, i, row, col;

    view_at.row = 0x14;
    view_at.col = 0x23;
    cursor.row = cursor.col = 5;
    VIEW(view_open);
    ui_frame();
    for (id = UNIT_ID; id != UNIT_ID + UNITS; ++id) {
        if (!deploys(id))
            continue;
        take(id);
        body_set(id);
        panel_clear();
        say_big(0x60);
        letter_big(0, 31, '1' + side, 0x47);
        label_big(4, 24, id);
        items_of(id);
        for (i = 0, row = 11, col = 25; i != items_n; ++i) {
            arg[0] = row;
            arg[1] = col;
            arg[2] = items[i].type;
            arg[3] = i;
            VIEW(view_icon);
            col += 3;
            if (col == 31) {
                col = 25;
                row += 2;
            }
        }
        do {
            cursor_move(0);
            at.row = view_at.row + cursor.row;
            at.col = view_at.col + cursor.col;
        } while (!deploy());
        place_set();
        sound(SOUND_DEPLOY);
        VIEW(view_icons_off);
        VIEW(view_draw);
    }
    return 0;
}
