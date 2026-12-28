/* A player's turn: the cursor on the map, and what a unit does. */
#include "ui.h"
#include "far.h"

/* --- the cursor -------------------------------------------------------------------- */

static void cursor_show(uint8_t on)
{
    arg[0] = on;
    VIEW(view_cursor);
}

/* What is under the cursor. */
static void place_show(void)
{
    pos_t p;
    uint8_t id;

    p.row = view_at.row + cursor.row;
    p.col = view_at.col + cursor.col;
    id = *MAP(p);
    panel_clear();
    say_big(3);
    say(4);
    if (id >= UNIT_ID) {
        unit_t *who = UNIT(id);

        label_big(14, 24, id);
        if (who->held)
            label_big(20, 24, who->weapon);
        if (who->ground >= THING_ID)
            label_big(9, 24, who->ground < UNIT_ID ? who->ground : UNIT(who->ground)->ground);
        label_big(4, 24, ground_at(p));
    } else {
        label_big(4, 24, ground_at(p));
        if (id >= THING_ID)
            label_big(9, 24, id);
    }
}

/* The cursor moves until fire is down. with_panel: it says what is there. */
void cursor_move(uint8_t with_panel)
{
    uint8_t k, wait = 1, blink = 0;
    pos_t to;

    keys_wait_off();
    waits = WAITS_CURSOR;
    for (;;) {
        cursor_show(!(blink & 16));
        ++blink;
        frame();
        k = keys_step();
        if (k & KEY_FIRE)
            break;
        if (!k) {
            if (with_panel && wait && !keys) {
                wait = 0;
                place_show();
            }
            continue;
        }
        if (with_panel && !wait) {
            wait = 1;
            panel_clear();
        }
        blink = 0;
        to = view_at;
        if (k & KEY_UP) {
            if (cursor.row)
                --cursor.row;
            else if (to.row)
                --to.row;
        }
        if (k & KEY_DOWN) {
            if (cursor.row != 10)
                ++cursor.row;
            else if (to.row != ROWS - 11)
                ++to.row;
        }
        if (k & KEY_RIGHT) {
            if (cursor.col != 10)
                ++cursor.col;
            else if (to.col != COLUMNS - 11)
                ++to.col;
        }
        if (k & KEY_LEFT) {
            if (cursor.col)
                --cursor.col;
            else if (to.col)
                --to.col;
        }
        if (!SAME(to, view_at)) {
            glide_to = to;
            glide_time = 4;
            VIEW(view_glide);
        }
    }
    waits = WAITS_NOT;
    sound(SOUND_KEY);
    cursor_show(0);
}

/* --- the things that a unit carries, or that lie here --------------------------------- */

/* The list of items[] with `title`. Returns the one chosen, or 0. */
static uint8_t things_page(uint8_t title)
{
    static item_t list[11];
    uint8_t i, n, at_line = 0, k, row, c;
    weapon_t *w;

    for (i = 0; i != 11; ++i)
        list[i] = items[i];
    n = items_n;
    VIEW(view_page);
    cls();
    say(title);
    for (i = 0; i != n; ++i) {
        row = 4 + i * 2;
        w = WEAPON(list[i].type);
        arg[0] = row;
        arg[1] = 1;
        arg[2] = list[i].type;
        VIEW(view_picture);
        label_line(row, 3, list[i].type);
        c = 0x45;
        if (w->flags & WEAPON_FUSE) {
            c = 0x47;
            if (list[i].ammo == 255)
                put(row, 21, "OFF", 0x46, 1);
            else
                count_big(row, 21, list[i].ammo, c);
        } else if (w->flags & (WEAPON_LOADS | WEAPON_COUNT))
            count_big(row, 21, list[i].ammo, c);
        count_big(row, 25, w->weight, 0x43);
        count_big(row, 29, w->bulk, 0x42);
    }
    for (i = 0; i != 11; ++i)
        if (title == 0x29 && list[i].index == me->held && me->held)
            at_line = i + 1;
    keys_wait_off();
    for (;;) {
        letter_big(2 + at_line * 2, 0, ':', 0x47);
        waits = WAITS_THINGS;
        do {
            frame();
            k = keys_step();
        } while (!(k & (KEY_FIRE | KEY_UP | KEY_DOWN)));
        if (k & KEY_FIRE)
            break;
        letter_big(2 + at_line * 2, 0, ' ', 0x47);
        if (k & KEY_UP)
            at_line = at_line ? at_line - 1 : n;
        else
            at_line = at_line == n ? 0 : at_line + 1;
        sound(SOUND_KEY);
    }
    waits = WAITS_NOT;
    sound(SOUND_TAKE);
    for (i = 0; i != 11; ++i)
        items[i] = list[i];
    items_n = n;
    return at_line;
}

static void map_again(void)
{
    VIEW(view_open);
    ui_frame();
    ui_panel();
}

static void change(void)
{
    uint8_t n;

    if (!can_pay(part(me->ap_full, 4)))
        return;
    items_of(cur);
    n = things_page(0x29);
    hold(n);
    map_again();
}

static void pick_up(void)
{
    uint8_t n, r, keep_left;

    if (!can_pay(part(me->ap_full, me->held ? 2 : 4)))
        return;
    keep_left = ap_left;
    for (;;) {
        ap_left = keep_left;
        items_at(at);
        n = things_page(0x2A);
        if (!n)
            break;
        ap_left = keep_left;
        ground_at(at);
        items_at(at);
        r = pick(n);
        keep_left = ap_left;
        if (r == 1 || r == 2) {
            map_again();
            arg[0] = 0x2A + r;
            ui_message();
            sound(SOUND_ERROR);
            ask_pause();
            ui_panel();
            return;
        }
        if (r)
            break;
    }
    map_again();
}

static void put_down(void)
{
    uint8_t hide = 0;

    if (hides()) {
        menu_start();
        say_big(0x57);
        menu_add(0);
        menu_add(1);
        hide = menu_choose();
    }
    drop(hide);
    VIEW(view_draw);
}

static void prime(void)
{
    uint8_t n;

    if (!can_pay(part(me->ap_full, 5)))
        return;
    me->ap = ap_left;
    panel_clear();
    say_big(0x55);
    n = number_choose(5, 27, 0, 40);
    fuse_set(n);
}

/* --- what a unit can do here ------------------------------------------------------------- */

#define DO_END    0
#define DO_FIRE   1
#define DO_CHANGE 2
#define DO_PICK   3
#define DO_DROP   4
#define DO_LOAD   5
#define DO_PRIME  6
#define DO_OPEN   7
#define DO_LOCK   8
#define DO_CLOSE  9
#define DO_UNLOCK 10
#define DO_SCAN   11
#define DO_BACK   12
#define DO_OWN    13

static void offer(uint8_t what)
{
    if (what == DO_OWN)
        say_own(0xA2);
    else
        say_tight(0x1C + what);
    menu_add(what);
}

/* Returns 0 when the unit has finished. */
static uint8_t actions(void)
{
    uint8_t here, tile;
    terrain_t *t;
    weapon_t *w = WEAPON(me->weapon);
    item_t *load = 0;

    items_at(at);
    here = items_n;
    items_of(cur);
    menu_start();
    offer(DO_END);
    if (me->ground < UNIT_ID) {
        if (me->held)
            offer(DO_FIRE);
        if (!(me->flags & UNIT_NO_HAND)) {
            if (items_n)
                offer(DO_CHANGE);
            if (!(me->flags & UNIT_NO_TAKE)) {
                if (here)
                    offer(DO_PICK);
                if (me->held)
                    offer(DO_DROP);
            }
        }
        if (me->weapon) {
            if (w->flags & WEAPON_LOADS) {
                load = item_of_type(w->takes);
                if (load)
                    offer(DO_LOAD);
            }
            if (w->flags & WEAPON_FUSE && me->ammo == 255)
                offer(DO_PRIME);
        }
        if (compass(me->facing)) {
            tile = *MAP(dest);
            if (tile < THING_ID) {
                t = terrains + tile;
                if (t->kind == KIND_CLOSED) {
                    offer(DO_OPEN);
                    if (me->weapon == t->key)
                        offer(DO_LOCK);
                } else if (t->kind == KIND_OPEN)
                    offer(DO_CLOSE);
                else if (t->kind == KIND_LOCKED && me->weapon == t->other)
                    offer(DO_UNLOCK);
            }
        }
        offer(DO_SCAN);
    }
    offer(DO_BACK);
    if (special_menu())
        offer(DO_OWN);
    switch (menu_choose()) {
    case DO_END:
        if (!shares())
            return 0;
        step_undo();
        return 1;
    case DO_FIRE:
        aim();
        break;
    case DO_CHANGE:
        change();
        break;
    case DO_PICK:
        pick_up();
        break;
    case DO_DROP:
        put_down();
        break;
    case DO_LOAD:
        items_of(cur);
        reload(item_of_type(w->takes));
        break;
    case DO_PRIME:
        prime();
        break;
    case DO_OPEN:
    case DO_CLOSE:
        door_use();
        break;
    case DO_LOCK:
    case DO_UNLOCK:
        door_lock();
        break;
    case DO_SCAN:
        scan();
        break;
    case DO_OWN:
        special_action();
    }
    if (over || !me->con)
        return 0;
    look();
    if (!me->ap)
        return 0;
    ui_panel();
    VIEW(view_draw);
    return 1;
}

/* A key moves the unit. Returns 0 when it cannot go on. */
static uint8_t unit_key(uint8_t k)
{
    if (k & KEY_FIRE)
        return actions();
    if (k & (KEY_RIGHT | KEY_LEFT)) {
        turn_by(k & KEY_RIGHT ? 1 : 0);
        ui_panel();
        return turned;
    }
    backwards = k & KEY_DOWN ? 1 : 0;
    if (!compass(backwards ? (me->facing + 4) & 7 : me->facing))
        return 1;
    step_check();
    if (backwards && step_result < 2 || step_result == STEP_BLOCKED)
        return 1;
    switch (step_result) {
    case STEP_FIGHT:
        fight();
        break;
    case STEP_WALL:
        smash();
        break;
    case STEP_FREE:
        unit_step();
        ui_panel();
        break;
    default:
        arg[0] = 0x14;
        ui_message();
        sound(SOUND_ERROR);
        ask_pause();
        ui_panel();
        return 1;
    }
    return me->con && me->ap && PLACE(cur)->whose != 3;
}

static void unit_play(void)
{
    uint8_t k, blink = 0;

    stop = was_shot_at = 0;
    act_start();
    keys_wait_off();
    while (!over) {
        cursor.row = at.row - view_at.row;
        cursor.col = at.col - view_at.col;
        cursor_show(blink++ & 32);
        waits = WAITS_UNIT;
        frame();
        k = keys_step();
        if (!k)
            continue;
        waits = WAITS_NOT;
        cursor_show(0);
        blink = 0;
        if (!unit_key(k))
            break;
    }
    cursor_show(0);
}

/* --- the turn ----------------------------------------------------------------------------- */

/* The next unit of the side comes into the middle. */
static void next_unit(void)
{
    static uint8_t last;
    uint8_t i;

    for (i = UNITS; i; --i) {
        if (++last >= UNITS)
            last = 0;
        if (places[last].whose == side) {
            ask_look_at(places[last].at);
            return;
        }
    }
}

#define TURN_SELECT 0
#define TURN_INFO   1
#define TURN_NEXT   2
#define TURN_SCAN   3
#define TURN_END    4
#define TURN_BACK   5

static uint8_t sure(void)
{
    panel_clear();
    say_big(3);
    menu_start();
    say_big(0x52);
    menu_add(0);
    menu_add(1);
    return menu_choose();
}

void *ui_play(void)
{
    uint8_t id;
    pos_t p;

    while (!over) {
        cursor_move(1);
        p.row = view_at.row + cursor.row;
        p.col = view_at.col + cursor.col;
        id = *MAP(p);
        menu_start();
        if (id >= UNIT_ID) {
            if ((UNIT(id)->flags & UNIT_SIDE) == side && UNIT(id)->ap) {
                say_big(7);
                menu_add(TURN_SELECT);
            }
            say_big(8);
            menu_add(TURN_INFO);
        }
        say_big(9);
        menu_add(TURN_NEXT);
        menu_add(TURN_SCAN);
        menu_add(TURN_END);
        menu_add(TURN_BACK);
        switch (menu_choose()) {
        case TURN_SELECT:
            take(id);
            at = p;
            unit_play();
            break;
        case TURN_INFO:
            info(id);
            break;
        case TURN_NEXT:
            next_unit();
            break;
        case TURN_SCAN:
            scan();
            break;
        case TURN_END:
            if (sure())
                return 0;
        }
        panel_clear();
    }
    return 0;
}
