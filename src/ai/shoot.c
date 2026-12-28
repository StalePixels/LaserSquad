/* How the computer fires, and the creatures of scenario 4. */
#include "../rules/rules.h"
#include "ai.h"
#include "far.h"

uint8_t cover_ap;                   /* action points for the step out of sight; 0: there is none */

/* nearby[]: the places around p that no enemy sees, by the price of the step. */
void around(pos_t p)
{
    static const int8_t rows[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };
    static const int8_t cols[8] = { 1, 1, 0, -1, -1, -1, 0, 1 };
    uint8_t i;
    sight_t *n = nearby;

    for (i = 0; i != 8; ++i, ++n) {
        dest.row = p.row + rows[i];
        dest.col = p.col + cols[i];
        n->id = NOWHERE;
        at = n->at = dest;
        if (dest.row >= ROWS || dest.col >= COLUMNS)
            continue;
        sights_find(2 - side, 1);
        if (!sights_n && *MAP(dest) < UNIT_ID)
            n->id = terrains[ground_at(dest)].cost[me->gait];
    }
    at = p;
    near_sort();
}

/* The aim is near the middle of the place at p. */
static void aim_at(pos_t p)
{
    aim_row = ((uint16_t)p.row << 4) + chance(6) + 5;
    aim_col = ((uint16_t)p.col << 4) + chance(6) + 5;
    shot_row = ((uint16_t)at.row << 4) + 8;
    shot_col = ((uint16_t)at.col << 4) + 8;
}

/* Before it fires: what the player sees now. */
static void in_view(void)
{
    side = 0;
    side_look();
    side = 1;
    *MAP(at) = cur;
    look();
}

void ai_fire(void)
{
    uint8_t away, *ranges = ORIG(ai->ranges);
    pos_t p;

    do {
        blasts_clear();
        units_show();
        if (!me->ammo) {
            stop = 1;
            return;
        }
        p = PLACE_OF(spotted[chance(spotted_n)]);
        line_a = at;
        line_b = p;
        if (blocked(STOPS_THROW))
            return;
        in_view();
        if (!spotted_n)
            return;
        aim_set();
        aim_at(p);
        if (me->ap < cover_ap) {
            show();
            return;
        }
        line_a = at;
        from_col = at.col;
        line_b = p;
        away = distance();
        if (away >= ranges[0] && me->ap >= aim_cost) {
            shot_ap = aim_cost;
            shot_skill = aim_skill;
        } else if (away >= ranges[1] && me->ap >= snap_cost) {
            shot_ap = snap_cost;
            shot_skill = snap_skill;
        } else if ((auto_cost || away < ranges[1]) && me->ap >= auto_cost) {
            shot_ap = auto_cost;
            shot_skill = auto_skill;
        } else {
            stop = 1;
            show();
            return;
        }
        fire();
        show();
    } while (me->con && spotted_n && !over);
}

/* Fault: it keeps back what the last unit needed for its step out of sight. */
void ai_react(void)
{
    ai = ai_places + scenario - 1;
    ai_fire();
}

/* --- scenario 4: creatures that go for the plants ------------------------------------- */

typedef struct {
    pos_t at;
    uint8_t node;                   /* 0: the plant is gone */
} plant_t;

#define PLANTS     7
#define PLANT_TILE 0x24
#define plants     ((plant_t *)ORIG(0xCB48))

/* A plant that is still there. */
static void plant_pick(void)
{
    uint8_t i;
    plant_t *p = plants;

    for (i = PLANTS; i && !p->node; --i, ++p)
        ;
    if (!i) {
        stop = 1;
        return;
    }
    do {
        do {
            me->route = chance(PLANTS);
            p = plants + me->route;
        } while (!p->node);
        goal = p->node;
        if (*MAP(p->at) == PLANT_TILE)
            return;
        p->node = 0;
        for (i = PLANTS, p = plants; i && !p->node; --i, ++p)
            ;
    } while (i);
    stop = 1;
}

void s4_bite(void)
{
    uint8_t i;
    plant_t *p;
    pos_t to;

    while (cur >= UNIT_ID + 16 && !shares() && !over) {
        for (i = PLANTS, p = plants; i; --i, ++p) {
            if (!p->node)
                continue;
            line_a = at;
            line_b = p->at;
            if (!blocked(STOPS_THROW))
                break;
        }
        if (!i)
            return;
        to = p->at;
        neighbours(at, to);
        dest = nearby[0].at;
        if (!face())
            return;
        blasts_clear();
        units_show();
        if (!me->ammo) {
            stop = 1;
            return;
        }
        in_view();
        aim_set();
        aim_at(to);
        if (me->ap < snap_cost) {
            stop = 1;
            show();
            return;
        }
        hidden = 0;
        shot_ap = snap_cost;
        shot_skill = snap_skill;
        fire();
        hidden = 1;
        show();
        for (i = PLANTS, p = plants; i; --i, ++p)
            if (*MAP(p->at) != PLANT_TILE)
                p->node = 0;
        if (!plants[me->route].node) {
            me->route = 255;
            stop = 1;
        }
        if (!me->con || stop)
            return;
    }
}

void s4_turn(void)
{
    s4_bite();
    if (me->route == 255)
        plant_pick();
    else {
        goal = plants[me->route].node;
        if (!goal)
            plant_pick();
    }
    if (spotted_n) {
        sees();
        return;
    }
    go();
    if (over)
        return;
    if (knows() || fired_at)
        turns_round();
    else if (spotted_n)
        sees();
    else if (arrived)
        me->route = 255;
}
