/* The rules that only one scenario has. */
#include "rules.h"

#define MESSAGE_KEY 0x85            /* the thing that wins scenario 5 and 6 */

/* A tile that changes when somebody steps on it, until the side has moved. */
static void step_changes(uint8_t from, uint8_t to, uint8_t picture, uint8_t colour, uint8_t n)
{
    if (dest_tile != from)
        return;
    dest_id = to;
    *MAP(dest) = to;
    if (!hidden)
        ask_animation(picture, colour, n);
}

static void changes_back(uint8_t from, uint8_t to)
{
    uint8_t *m = the_map;

    units_show();
    for (; m != tiles; ++m)
        if (*m == from)
            *m = to;
}

static void leaves_with_it(uint8_t col)
{
    if (dest.col != col)
        return;
    items_of(cur);
    if (item_of_type(MESSAGE_KEY)) {
        points[0] = 100;
        ends_check();
    }
}

/* Scenario 3: a prisoner walks out. */
#define PRISONER 24                 /* unit_t.score of one */

static uint8_t walks_out(void)
{
    uint8_t n = *MAP(dest);

    if (n < 0x1A || n >= 0x1E)
        return 0;
    if (me->score != PRISONER)
        return 1;                   /* the way out is for the others */
    *MAP(at) = me->ground;
    PLACE(cur)->whose = 3;
    points[0] += 34;
    show();
    ask_panel();
    ends_check();
    stop = 1;
    return 1;
}

/* Scenario 5: a lift goes to the other floor, 25 rows away. */
static uint8_t lift(void)
{
    uint8_t kind;
    pos_t to;

    if (computer || dest_tile < 0x3B)
        return 0;
    kind = terrains[dest_tile].kind;
    to = dest;
    if (kind == 10)
        to.row += 25;
    else if (kind == 11)
        to.row -= 25;
    else
        return 0;
    if (to.row >= ROWS || *MAP(to) >= UNIT_ID)
        return 0;
    step_on();
    if (over || !me->con)
        return 1;
    dest = to;
    step_check();
    step_ap = 0;
    step_on();
    return 1;
}

uint8_t special_step(void)
{
    switch (scenario) {
    case 2:
        step_changes(0x14, 0x4B, 0xB5, 0x44, 3);
        break;
    case 3:
        return walks_out();
    case 5:
        leaves_with_it(COLUMNS - 1);
        return over ? 1 : lift();
    case 6:
        leaves_with_it(0);
        if (side)
            step_changes(0x25, 0x26, 0x52, 0x45, 5);
    }
    return 0;
}

/* --- reinforcements ------------------------------------------------------------------- */

/* `me` comes back to life, and comes `turns` later. */
static void revive(uint8_t *kit, uint8_t ammo, uint8_t turns)
{
    uint8_t i, n;

    me->con = me->con_full;
    me->stamina = me->stamina_full;
    me->morale = me->morale_full;
    for (i = 0; i != 4; ++i)
        me->armour[i] = *kit++;
    me->weapon = *kit;
    me->ammo = ammo;
    if (*kit) {
        n = thing_add(*kit, cur);
        me->held = n;
        if (n)
            THING(n)->ammo = ammo;
    }
    me->arrives = turn + turns;
}

/* The units from `first` on, with things for each type at `kits`. */
static void revive_all(uint8_t first, uint16_t kits, uint8_t turns)
{
    for (; first != UNIT_ID + UNITS; ++first) {
        take(first);
        if (!me->con)
            revive(ORIG(kits) + (uint16_t)me->type * 5, 60, turns);
    }
}

/* Scenario 7: both sides get new people, by the number of turns. */
typedef struct {
    uint8_t due[2];
    uint8_t period[2];
    uint8_t count[2];
    uint8_t most, sent;
} draft_t;

#define draft ((draft_t *)ORIG(0xFEE0))

static void draft_start(void)
{
    static const uint8_t armour[4] = { 0x8C, 0x64, 0x3C, 0x64 };
    uint8_t i, *round = ORIG(0xC25D);

    draft->period[0] = draft->period[1] = 4;
    if (one_player)
        draft->period[1] -= persist >> 1;
    for (i = 0; i != 4; ++i)
        units[0].armour[i] = units[10].armour[i] = armour[i];
    for (i = 10; i != 20; ++i) {
        units[i].row = 0x26;
        units[i].rows = 3;
        units[i].col = 0x46;
        units[i].cols = 8;
    }
    for (i = 10; i; --i, round += 10)
        *round = chance(6) + 1;
}

static void draft_end(void)
{
    static uint8_t kit[5] = { 0x14, 0x10, 0x0C, 0x10, THING_ID };
    uint8_t i, id;

    if (turn == 1 && !side)
        draft_start();
    if ((uint8_t)(draft->due[0] + draft->due[1] + draft->sent) < draft->most
        && ++draft->count[side] == draft->period[side]) {
        ++draft->due[side];
        draft->count[side] = 0;
    }
    id = side ? UNIT_ID + 11 : UNIT_ID + 1;
    for (i = 9; i && draft->due[side]; --i, ++id) {
        take(id);
        if (me->con)
            continue;
        ++draft->sent;
        --draft->due[side];
        revive(kit, one_player && side ? 60 : 12, 1);
        if (!side)
            seen_turns[(uint8_t)(id - UNIT_ID)] = 0;
    }
}

/* Scenario 3: it ends when no prisoner is left inside, or no guard. */
static void prisoners_end(void)
{
    uint8_t i, n = 0;

    for (i = 5; i != 8; ++i)
        if (!places[i].whose)
            ++n;
    if (n) {
        for (i = 0; i != UNITS; ++i)
            if (places[i].whose == 1)
                return;
        points[0] += 34 * n;
    }
    over = 1;
}

void special_end(void)
{
    if (over)
        return;
    switch (scenario) {
    case 2:
        changes_back(0x4B, 0x14);
        break;
    case 3:
        prisoners_end();
        break;
    case 4:
        if (one_player)
            revive_all((uint8_t)(UNIT_ID + 8), 0xFFE1, 3);
        break;
    case 5:
        if (one_player)
            revive_all((uint8_t)(UNIT_ID + 12), 0xCB7D, 3);
        break;
    case 6:
        revive_all((uint8_t)(UNIT_ID + 16), 0xC328, one_player ? 5 : 10);
        changes_back(0x26, 0x25);
        break;
    case 7:
        draft_end();
    }
}

/* --- scenario 3: a key opens a cell ----------------------------------------------------- */

uint8_t special_menu(void)
{
    return scenario == 3 && me->weapon == 0x81 && *MAP(dest) == 0x28;
}

void special_action(void)
{
    if (!can_pay(part(me->ap_full, 4)))
        return;
    me->ap = ap_left;
    ask_message(0xFF);              /* the scenario's own word */
    ask_pause();
    units_show();
    seen_turns[(uint8_t)(cur - UNIT_ID)] = persist;
}
