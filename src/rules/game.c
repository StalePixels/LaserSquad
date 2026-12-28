/* The course of a game: equipment, turns, and what a unit does with its things. */
#include <string.h>
#include "rules.h"

/* --- before the first turn --------------------------------------------------- */

/* One or two players, and the level, from 1. */
void game_level(void)
{
    uint8_t i;
    unit_t *p = units;

    one_player = level_players == 1;
    if (one_player) {
        persist = level_turns[(uint8_t)(level - 1)];
        credits[0] = level_credit[(uint8_t)(level - 1)];
        ++level;
    } else
        level = 1;
    for (i = 0; i != UNITS; ++i, ++p)
        if (!(unit_levels[i] & (uint8_t)(1 << (level - 1))))
            p->flags |= UNIT_AWAY;
}

/* The units of the side that the player equips go to list[]. They lose all. */
void equip_start(void)
{
    uint8_t i, id, n;
    thing_t *t;

    equip_n = 0;
    for (i = 0; i != UNITS; ++i) {
        if (!(unit_sides[i] & (side + 1)))
            continue;
        id = UNIT_ID + i;
        take(id);
        if (me->flags & UNIT_AWAY)
            continue;
        equip_list[equip_n++] = id;
        me->held = me->weapon = me->ammo = 0;
        for (t = things, n = things_count; n; --n, ++t)
            if (t->owner == id)
                t->owner = t->type = 0;
    }
}

uint8_t credit_take(uint8_t n)
{
    if (credits[side] < n)
        return 0;
    credits[side] -= n;
    return 1;
}

/* Armour n, 0 to 4, for `me`. */
void armour_buy(uint8_t n)
{
    uint8_t *p = armours + (uint8_t)(n * 7);

    me->armour[0] = p[0];
    me->armour[3] = p[1];
    me->armour[1] = p[2];
    me->armour[2] = p[3];
    me->armour_ap = p[4];
    me->carries = p[5];
    credit_take(p[6]);
}

uint8_t price_of(uint8_t type)
{
    return (side ? prices_1 : prices_0)[(uint8_t)(type - THING_ID)];
}

/* 0 bought, 1 too heavy, 2 too large, 3 nothing happens. */
uint8_t thing_buy(uint8_t type)
{
    weapon_t *w = WEAPON(type);
    uint8_t n, i;
    thing_t *t = things;

    items_of(cur);
    if (items_n == 10)
        return 3;
    burden_add();
    n = burden_weight + w->weight;
    if (n < w->weight || (n >> 1) + 10 >= me->strength)
        return 1;
    n = burden_bulk + w->bulk;
    if (n < w->bulk || n >= me->carries)
        return 2;
    for (i = things_count - 16; i; --i, ++t)
        if (!t->type) {
            if (!credit_take(price_of(type)))
                return 3;
            t->owner = cur;
            t->type = type;
            t->ammo = w->flags & WEAPON_FUSE ? 255 : 0;
            if (w->flags & WEAPON_COUNT)
                t->ammo = w->takes;
            if (w->flags & WEAPON_LOADS)
                t->ammo = WEAPON(w->takes)->takes;
            return 0;
        }
    return 3;
}

/* 0 when `me` has none. */
uint8_t thing_sell(uint8_t type)
{
    uint8_t n = things_count;
    thing_t *t = things;

    for (; n; --n, ++t)
        if (t->owner == cur && t->type == type) {
            t->owner = t->type = 0;
            credits[side] += price_of(type);
            return 1;
        }
    return 0;
}

/* Is id one that the player puts on the map? */
uint8_t deploys(uint8_t id)
{
    uint8_t i = id - UNIT_ID;

    return unit_sides[i] & 4 && (units[i].flags & UNIT_SIDE) == side && !(units[i].flags & UNIT_AWAY);
}

/* Puts `me` at `at`, on a tile for its side. Returns 0 on another one. */
uint8_t deploy(void)
{
    uint8_t i, *m = MAP(at), *p = deploy_tiles;

    for (i = 6; i; --i, p += 3)
        if (*m == p[0] && side == p[1]) {
            me->ground = p[2];
            me->arrives = 255;
            *m = cur;
            return 1;
        }
    return 0;
}

/* The tiles for the start of side 1 become ground. Fault: those of side 0 stay. */
void deploy_end(void)
{
    uint8_t *m = the_map, *p, i;

    for (; m != tiles; ++m)
        for (p = deploy_tiles, i = 6; i; --i, p += 3)
            if (*m == p[0] && side == p[1]) {
                *m = p[2];
                break;
            }
}

void game_begin(void)
{
    uint8_t i;

    for (i = 0; i != 2; ++i) {
        views[i].at.row = 0x13;
        views[i].at.col = 0x22;
        views[i].cursor.row = views[i].cursor.col = 5;
    }
    turn_arrivals();
    units_find();
}

/* --- turns ----------------------------------------------------------------------- */

/* Those that come in this turn. */
void turn_arrivals(void)
{
    uint8_t id;

    for (id = UNIT_ID; id != UNIT_ID + UNITS; ++id) {
        take(id);
        if (me->flags & UNIT_AWAY || me->arrives != turn)
            continue;
        do {
            at.row = me->row + chance(me->rows);
            at.col = me->col + chance(me->cols);
            me->ground = *MAP(at);
        } while (me->ground >= UNIT_ID || terrains[ground_at(at)].cost[me->gait] == 255);
        *MAP(at) = id;
        body_set(id);
        place_set();
    }
}

void turn_start(void)
{
    side = 0;
    ++turn;
    turn_arrivals();
}

/* The action points of the side, and what tires it. */
void side_start(void)
{
    uint8_t id, half, n;

    hidden = 0;
    for (id = UNIT_ID; id != UNIT_ID + UNITS; ++id) {
        if (!side && seen_turns[(uint8_t)(id - UNIT_ID)])
            --seen_turns[(uint8_t)(id - UNIT_ID)];
        take(id);
        if ((me->flags & UNIT_SIDE) != side)
            continue;
        me->flags &= ~UNIT_PANIC;
        burden_set();
        me->ap_full = me->ap_base - me->burden;
        me->ap = me->ap_full - part(me->con_full - me->con, me->wound_part) - me->armour_ap;
        half = me->ap_full >> 1;
        if (me->used < half) {
            n = me->stamina + (uint8_t)(half - me->used);
            me->stamina = n < me->stamina ? 255 : n;
            if (me->stamina_full < me->stamina)
                me->stamina = me->stamina_full;
        } else if (me->used != half) {
            n = me->used - half;
            me->stamina = me->stamina < n ? 0 : me->stamina - n;
        }
        me->used = 0;
        if (me->stamina < 32)
            me->ap >>= 1;
        n = part(me->ap_full, 10);
        if (me->ap < n)
            me->ap = n;
    }
    side_look();
    computer = one_player && side;
    if (computer)
        step_more = 255;            /* what the cursor of the original leaves there */
}

/* Things with a fuse go off. */
static void fuses(void)
{
    uint8_t n = things_count;
    thing_t *t = things;

    for (; n && !over; --n, ++t) {
        if (t->ammo >> 1 != turn || (t->ammo & 1) != side || !t->type || !(WEAPON(t->type)->flags & WEAPON_FUSE))
            continue;
        if (t->owner)
            t->at = PLACE(t->owner)->at;
        blast_at = t->at;
        blast = WEAPON(t->type)->damage;
        blasts_clear();
        explode();
        blasts_run();
        ask_pause();
    }
}

void side_end(void)
{
    special_end();
    fuses();
    ++side;
    if (side == 2) {
        ends_check();
        side = 0;
    }
}

/* --- things of a unit ------------------------------------------------------------- */

static void spend(void)
{
    me->ap = ap_left;
}

static void spend_all(void)
{
    me->ap = ap_left;
    me->used += ap_spent;
}

void hold(uint8_t n)
{
    item_t *t;

    if (!n) {
        if (me->held) {
            spend_all();
            me->held = me->weapon = me->ammo = 0;
        }
    } else {
        t = items + (uint8_t)(n - 1);
        if (t->index != me->held) {
            me->held = t->index;
            me->weapon = t->type;
            me->ammo = t->ammo;
            spend();
        }
    }
    body_set(cur);
}

uint8_t pick(uint8_t n)
{
    item_t *t = items + (uint8_t)(n - 1);
    weapon_t *w = WEAPON(t->type);
    uint8_t a;

    burden_add();
    a = burden_weight + w->weight;
    if (a < w->weight || (uint8_t)(a - 1) >> 1 >= me->strength)
        return 1;
    a = burden_bulk + w->bulk;
    if (a < w->bulk || (uint8_t)(a - 1) >= me->carries)
        return 2;
    me->held = t->index;
    THING(t->index)->owner = cur;
    me->weapon = t->type;
    me->ammo = t->ammo;
    spend_all();
    burden_set();
    me->ground = under;
    n = item_top(at);
    if (!n)
        return 3;
    me->ground = n;
    a = part(me->ap_full, 4);
    if (me->ap < a)
        return 3;
    ap_left = me->ap - a;
    return 0;
}

void drop(uint8_t hide)
{
    thing_t *t = THING(me->held);

    if (!can_pay(part(me->ap_full, 10)))
        return;
    t->ground = ground_at(at);
    t->at = at;
    t->owner = 0;
    me->held = me->weapon = me->ammo = 0;
    if (!hide) {
        hide = item_top(at);
        if (hide)
            me->ground = hide;
    }
    spend();
    burden_set();
    body_set(cur);
}

/* Can `me` drop what it holds out of sight here? */
uint8_t hides(void)
{
    terrain_t *t = terrains + ground_at(at);

    return t->kind == KIND_HOLDS && WEAPON(me->weapon)->bulk < t->other;
}

/* items[] has the ammunition that `me` carries. */
void reload(item_t *with)
{
    if (!can_pay(part(me->ap_full, 2)))
        return;
    spend_all();
    if (with->index) {
        THING(with->index)->type = 0;
        THING(with->index)->owner = 0;
    }
    me->ammo = WEAPON(with->type)->takes;
    THING(me->held)->ammo = me->ammo;
    ask_message(0x56);
    ask_pause();
}

/* n turns of a side from now. */
void fuse_set(uint8_t n)
{
    n += turn * 2 + side;
    THING(me->held)->ammo = n;
    me->ammo = n;
}

/* Somebody hears it. */
void noise(pos_t p)
{
    pos_t keep = at;

    at = p;
    sights_find(2 - side, 1);
    if (sights_n) {
        seen_turns[(uint8_t)(cur - UNIT_ID)] = persist;
        alarm = 1;
    }
    at = keep;
}
