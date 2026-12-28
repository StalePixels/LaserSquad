/* The computer's player. Its orders are in the scenario: places with the ways
 * between them, areas, and a round for each unit. docs/map.md describes them. */
#include <string.h>
#include "../rules/rules.h"
#include "ai.h"
#include "far.h"

const ai_t ai_places[7] = {
    { 0xC21D, 0xC21E, 0xC23E, 0xC25C, 0xC25E, 0xC266, 0xC740, 0xC88C, 0xC914, 0xC978, 0xC978, 255, 25, 1 },
    { 0xC261, 0xC262, 0xC273, 0xC286, 0xC288, 0xC290, 0xC7B5, 0xC989, 0xCA39, 0xCAE5, 0xCAE5, 255, 25, 0 },
    { 0xC224, 0xC225, 0xC245, 0xC263, 0xC265, 0xC26D, 0xC816, 0xCA86, 0xCAFF, 0xFF1F, 0xFF1F, 9, 25, 1 },
    { 0xC24C, 0, 0xC24D, 0xC268, 0xC26A, 0xC272, 0xC6DF, 0xC91B, 0xC985, 0xFEDF, 0xFEDF, 15, 25, 0 },
    { 0xC2C6, 0xC2C7, 0, 0xC347, 0xC349, 0xC351, 0xC7F6, 0xC9FC, 0xCA7A, 0xFF76, 0xFF61, 20, 25, 0 },
    { 0xC337, 0xC338, 0xC378, 0xC396, 0xC398, 0xC3A0, 0xC86F, 0xC9BC, 0xCA30, 0xCAA6, 0xCAA6, 255, 30, 0 },
    { 0xC220, 0xC221, 0xC235, 0xC253, 0xC255, 0xC25D, 0xC64F, 0xC805, 0xC888, 0xC920, 0xC920, 15, 30, 1 }
};

const ai_t *ai;
round_t *order;                     /* of the unit */
uint8_t target, reserve, arrived;
pos_t heading;
uint8_t goal;                     /* a node */
static uint8_t chase;               /* scenario 5: a unit that it runs to */

#define COLD_ID 156                 /* scenario 4 and 5: from here on units are another kind */

/* --- nodes and areas ------------------------------------------------------------- */

#define NODE(n) (((pos_t *)ORIG(ai->nodes))[(uint8_t)((n) - 1)])

static uint8_t area_of(pos_t p)
{
    uint8_t *a = ORIG(ai->areas);

    for (; *a != 255; a += 5)
        if (p.row >= a[0] && p.row < a[1] && p.col >= a[2] && p.col < a[3])
            return a[4];
    return 0;
}

static uint8_t area_a, area_b;

/* Between area_a and area_b. Fault: scenario 5, with two parts, takes the
 * number of the second part from the areas each time. */
static uint8_t area_distance(void)
{
    uint16_t table = ai->lengths;
    uint8_t a, b;

    if (scenario == 5) {
        if ((area_a < 17) != (area_b < 17))
            return 255;
        if (area_a >= 17) {
            area_a -= 16;
            area_b -= 16;
            table = ai->lengths_2;
        }
    }
    a = area_a;
    b = area_b;
    if (a == b)
        return 0;
    if (a > b) {
        b = a;
        a = area_b;
    }
    --b;
    return *ORIG(table + ((uint16_t)b * (uint8_t)(b - 1) >> 1) + (uint8_t)(a - 1));
}

/* The node at p, or 0. */
static uint8_t node_at(pos_t p)
{
    uint8_t i, n = *ORIG(ai->nodes_n);
    pos_t *q = &NODE(1);

    for (i = 1; n; ++i, --n, ++q)
        if (SAME(*q, p))
            return i;
    return 0;
}

/* The nearest one that the unit can walk to in a line. */
static uint8_t node_near(void)
{
    static uint8_t last;            /* the answer when there is none */
    uint8_t i, n = node_at(at), least = 255;
    pos_t *q = &NODE(1);

    if (n)
        return n;
    from_col = at.col;
    for (i = 1, n = *ORIG(ai->nodes_n); n; ++i, --n, ++q) {
        line_a = at;
        line_b = *q;
        if (blocked(STOPS_WALK))
            continue;
        if (distance() < least) {
            least = distance();
            last = i;
        }
    }
    return last;
}

/* --- ways ------------------------------------------------------------------------- *
 *
 * All ways from one node to another are tried, each one less long than the
 * best so far. */

#define NODES 100                   /* the most is 94 */

typedef struct {
    uint8_t node, link, length;
} leg_t;

static leg_t legs[52];
static uint8_t on_way[256];         /* 1 for the nodes of the legs */
static const uint8_t *links_of[NODES];  /* the list of a node: pairs of node and length, then a byte over 127 */
static uint8_t way[10];             /* the nodes of the best way */
static uint8_t way_length, way_found;

/* Once for each turn: the lists come one after the other, each with its size. */
static void links_find(void)
{
    uint8_t i, n = *ORIG(ai->nodes_n);
    const uint8_t *p = ORIG(ai->links);

    for (i = 0; i <= n; ++i) {
        links_of[i] = p + 1;
        p += *p & 127;
    }
    memset(on_way, 0, sizeof(on_way));
}

static void way_find(uint8_t from, uint8_t to)
{
    /* static: this is the longest work of the computer, and a stack frame is slow */
    static uint8_t node, depth, link, length, before, i;
    static const uint8_t *p;
    static leg_t *leg;

    node = from;
    depth = 0;
    leg = legs + 1;
    way_found = 0;
    memset(legs, 255, sizeof(legs));
    area_a = area_of(NODE(from));
    area_b = area_of(NODE(to));
    way_length = area_a == area_b ? ai->within : area_distance();
    legs[0].length = 0;
    for (;;) {
        leg->node = node;
        before = leg[-1].length;
        if (node == to) {
            way_length = before;
            way_found = 1;
            for (i = 0; i != 10; ++i)
                way[i] = legs[i + 1].node;
            goto back;
        }
        on_way[node] = 1;
        link = ++leg->link;
        p = links_of[node] + (uint8_t)(link << 1);
        for (; ; ++link, p += 2) {
            if (*p & 128)
                goto back;
            if (on_way[*p])
                continue;
            length = before + p[1];
            if (length < way_length)
                break;
        }
        if (depth >= ai->deep)
            goto back;
        node = *p;
        leg->link = link;
        leg->length = length;
        ++leg;
        ++depth;
        continue;
back:
        on_way[node] = 0;
        if (!depth)
            return;
        leg->node = leg->link = 255;
        --leg;
        node = leg->node;
        --depth;
    }
}

/* --- what it sees ----------------------------------------------------------------- */

/* An enemy in sight that it knows about. */
uint8_t knows(void)
{
    uint8_t i;
    sight_t *s = sights;

    for (i = sights_n; i; --i, ++s)
        if (seen_turns[(uint8_t)(s->id - UNIT_ID)]) {
            last_seen = s->id;
            return 1;
        }
    return 0;
}

uint8_t goes_on(void)
{
    uint8_t i, least;
    sight_t *s;

    if (!me->ap || me->ap == reserve || !me->con) {
        stop = 1;
        return 0;
    }
    if (!spotted_n)
        return 1;
    alarm = 1;
    if (scenario == 5 && order->flags & ORDER_CHASE) {
        /* Fault: it measures from row 255 */
        least = 255;
        for (i = sights_n, s = sights; i; --i, ++s) {
            line_a.row = 255;
            line_a.col = from_col;
            line_b = s->at;
            if (distance() < least) {
                least = distance();
                chase = s->id;
                heading = s->at;
            }
        }
        reserve = 0;
    }
    return 0;
}

/* It looks for the place around it with the fewest enemies in sight, fires
 * from there, and hides again. */
void sees(void)
{
    uint8_t i;
    pos_t home = at, best;

    if (scenario == 5 && order->flags & ORDER_CHASE)
        return;
    units_show();
    alarm = 1;
    around(home);
    best = nearby[0].at;
    cover_ap = nearby[0].id + 1;
    at = home;
    ai_fire();
    if (!spotted_n || !cover_ap)
        return;
    *MAP(at) = me->ground;
    at = best;
    i = *MAP(at);
    *MAP(at) = cur;
    me->ground = i;
    me->ap = 0;
    place_set();
    stop = 1;
    cover();
}

/* --- walks ------------------------------------------------------------------------- */

/* Where it has been since the last node. Fault: the list of nodes that see the
 * target is in the same bytes, and stays there on the way to the target. */
#define BEEN 25

static union {
    pos_t at[BEEN];
    uint8_t nodes[128];
} been;
static uint8_t been_n;

static void been_clear(void)
{
    memset(been.at, 255, sizeof(been.at));
    been_n = 0;
}

static uint8_t was_at(pos_t p)
{
    uint8_t i;

    for (i = 0; i != BEEN && been.at[i].row != 255; ++i)
        if (SAME(been.at[i], p))
            return 1;
    return 0;
}

/* It turns to dest, the short way. Returns 0 when it stops. */
uint8_t face(void)
{
    uint8_t right, left;
    pos_t to = dest;

    if (to.row == NOWHERE)
        return 1;
    /* Fault: a direction out of the map leaves dest as it was. */
    for (right = 0; right != 8; ++right) {
        compass((me->facing + right) & 7);
        if (SAME(dest, to))
            break;
    }
    for (left = 0; left != 8; ++left) {
        compass((me->facing - left) & 7);
        if (SAME(dest, to))
            break;
    }
    if (!right)
        return 1;
    if (right < left) {
        do {
            turn_by(1);
            if (!goes_on())
                return 0;
        } while (--right);
    } else
        while (left--) {
            turn_by(0);
            if (!goes_on())
                return 0;
        }
    return 1;
}

/* Would it come into the sight of one that it knows and that can fire? */
static uint8_t exposed(void)
{
    uint8_t i, n, r = 0;
    pos_t keep = at;
    unit_t *who;
    sight_t *s = sights;

    if ((scenario == 4 || scenario == 5) && cur >= COLD_ID)
        return 0;
    at = dest;
    sights_find(2 - side, 1);
    line_b = sight_end;             /* Fault: this can be the place of an enemy, not dest */
    for (i = sights_n; i; --i, ++s) {
        if (!seen_turns[(uint8_t)(s->id - UNIT_ID)])
            continue;
        who = UNIT(s->id);
        line_a = s->at;
        if (aspect(who->facing))
            continue;
        if (scenario == 4 || scenario == 5)
            n = (who->ap_full >> 1) - 1;
        else
            n = (uint8_t)(who->ap_base - who->armour_ap - who->burden) >> 1;
        if (n < who->ap) {
            r = 1;
            break;
        }
    }
    at = keep;
    return r;
}

static void walks(void)
{
    if (!face())
        return;
    if (me->ap < reserve || (uint8_t)(me->ap - reserve) < step_ap
        || ((order->flags & ORDER_CARE || target) && exposed())) {
        stop = 1;
        return;
    }
    unit_step();
    if (been_n != BEEN)
        been.at[been_n++] = at;
    if (scenario == 4)
        s4_bite();
}

static uint8_t opens(uint8_t tile)
{
    uint8_t i, *p = ORIG(ai->doors);

    for (i = 8; i; --i, ++p)
        if (*p == tile)
            return 1;
    return 0;
}

/* To `goal`, or to `target` from there on. `arrived` is 1 when it is there. */
void go(void)
{
    pos_t to;
    uint8_t here, node, i, *next = way, tile;

    arrived = 0;
    if (scenario == 5 && chase) {
        node = 0;
        goto look_around;
    }
    if (node_at(at) == goal) {
        arrived = 1;
        if (!target)
            return;
        node = 0;
    } else {
        here = node_near();
        if (here == goal)
            way[0] = here;
        else {
            way_find(here, goal);
            line_a = at;
            line_b = NODE(way[1]);
            if (!blocked(STOPS_WALK))
                ++next;
        }
next_node:
        node = *next++;
        heading = NODE(node);
        been_clear();
    }
again:
    for (;;) {
        if (arrived && target)
            heading = PLACE_OF(target);
        else {
            here = node_at(at);
            if (here == goal) {
                arrived = 1;
                if (!target)
                    goto stops;
                continue;
            }
            if (here == node)
                goto next_node;
        }
look_around:
        if (over)                   /* nobody can move any more */
            return;
        to = at;
        neighbours(to, heading);
        for (i = 0; i != 8; ++i) {
            if (nearby[i].at.row == NOWHERE)
                continue;
            dest = nearby[i].at;
            if (was_at(dest))
                continue;
            backwards = 0;
            step_check();
            if (step_result == STEP_FIGHT && scenario == 5) {
                hidden = 0;
                ask_look_at(at);
                fight();
                return;
            }
            if (step_result == STEP_NO_AP)
                goto stops;
            if (step_result == STEP_FREE) {
                walks();
                if (scenario == 5 && chase) {
                    if (!me->ap)
                        goto stops;
                    if (stop)
                        goto ends;
                    heading = PLACE_OF(chase);
                    goto look_around;
                }
                if (spotted_n || fired_at)
                    goto ends;
                if (!goes_on())
                    goto stops;
                if (stop)
                    goto ends;
                goto again;
            }
            if (me->ground >= UNIT_ID)
                continue;
            if (step_result != STEP_WALL && !((scenario == 4 || scenario == 5) && step_result >= 6))
                continue;
            tile = *MAP(dest);
            if (terrains[tile].kind == KIND_CLOSED) {
                if (!face())
                    goto stops;
                door_use();
                if (stop)
                    goto stops;
                goto again;
            }
            if (opens(tile)) {
                if (!face())
                    goto stops;
                smash();
                if (stop)
                    goto stops;
                goto again;
            }
        }
        goto ends;
    }
stops:
    stop = 1;
ends:
    if (shares())
        step_undo();
}

/* The next place of its round. */
static void patrol(void)
{
    uint8_t *p;

    target = 0;
    for (;;) {
        p = (uint8_t *)order + order->next;
        goal = *p;
        if (!goal) {
            order->next = 1;
            continue;
        }
        go();
        if (over || !arrived)
            return;
        ++order->next;
    }
}

/* --- whom it goes for --------------------------------------------------------------- */

/* Fault: in the scenarios that also lack ai->found, the last unit of all is
 * still in the original's register when it works out the reserve. */
static unit_t *whose_ap;

static void target_pick(void)
{
    static uint8_t scores[UNITS];
    uint8_t i, n, id, best, *worth = ORIG(ai->worth);
    unit_t *who = units;

    if (!ai->found)
        whose_ap = units + UNITS - 1;
    area_a = area_of(at);
    for (i = 0; i != UNITS; ++i, ++who) {
        scores[i] = 0;
        if (who->flags & UNIT_SIDE || !who->con)
            continue;
        area_b = area_of(places[i].at);
        if (!area_b)
            continue;
        best = who->score;
        if (ai->worth) {
            items_of(UNIT_ID + i);
            for (n = 0; n != items_n; ++n)
                best = above_most(best, worth[(uint8_t)(items[n].type - THING_ID)]);
        }
        if (ai->likes) {
            n = ORIG(ai->likes)[(uint16_t)order->kind * 32 + (uint8_t)(area_b - 1)];
            if (!n)
                continue;
            best = above_most(best, n);
        }
        best = above_most(best, (uint8_t)(255 - area_distance()) >> 1);
        scores[i] = above_most(best, seen_turns[i]);
    }
    target = best = 0;
    for (i = 0, id = UNIT_ID; i != UNITS; ++i, ++id)
        if (scores[i] >= best && (scores[i] || scenario != 5)) {
            best = scores[i];
            target = id;
        }
    if (scenario == 6 && !best)
        target = 0;
}

/* The nodes with a view of p. */
static uint8_t nodes_seen_n;

static void nodes_find(pos_t p)
{
    uint8_t i, n = *ORIG(ai->nodes_n), k = 0;
    pos_t *q = &NODE(1);

    i = node_at(p);
    if (i)
        been.nodes[k++] = i;
    for (i = 1; n; ++i, --n, ++q) {
        line_a = p;
        line_b = *q;
        if (!blocked(STOPS_SIGHT))
            been.nodes[k++] = i;
    }
    nodes_seen_n = k;
}

static void hunt(void)
{
    uint8_t i, from, best = 255;

    from = node_near();
    for (i = 0; i != nodes_seen_n; ++i) {
        way_find(from, been.nodes[i]);
        if (!way_found && ai->found)
            continue;
        if (way_length < best) {
            best = way_length;
            goal = been.nodes[i];
        }
    }
    if (scenario != 7)              /* Fault: scenario 7 keeps the last reserve */
        reserve = 0;
    go();
}

/* --- a unit's turn --------------------------------------------------------------------- */

/* It turns to the one that it saw last, or that fired. */
void turns_round(void)
{
    if (!me->con)
        return;
    neighbours(at, PLACE_OF(last_seen));
    dest = nearby[0].at;
    face();
    fired_at = 0;
    if (spotted_n)
        sees();
}

static void unit_turn(void)
{
    item_t *t;
    static uint8_t tries;

    tries = 20;                     /* the original can stay here for ever */
    whose_ap = me;
    if (scenario == 5) {
        chase = 0;
        goes_on();
        if (chase) {
            patrol();
            return;
        }
    }
    if (!me->ammo) {
        if (scenario == 4 || (scenario == 5 && me->held)) {
            me->ammo = THING(me->held)->ammo = scenario == 4 ? 60 : 20;
        } else if (scenario != 5) {
            items_of(cur);
            t = item_of_type(WEAPON(me->weapon)->takes);
            if (t)
                reload(t);
        }
    }
    if (spotted_n)
        sees();
    if (stop)
        return;
    if (knows())
        goto turns_round;
    if (order->flags & ORDER_ROUND)
        goto rounds;
hunts:
    if (over)
        return;
    target_pick();
    if (target && seen_turns[(uint8_t)(target - UNIT_ID)]) {
        nodes_find(PLACE_OF(target));
        if (nodes_seen_n) {
            hunt();
            if (over)
                return;
            if (fired_at)
                goto turns_round;
            if (stop)
                return;
            if (spotted_n)
                sees();
            if (stop)
                return;
            if (knows())
                goto turns_round;
            if (--tries)
                goto hunts;
            return;
        }
    }
rounds:
    reserve = 0;
    if (!(order->flags & ORDER_ALL) && (order->flags & ORDER_HALF || alarm))
        reserve = whose_ap->ap_full >> 1;
    for (;;) {
        patrol();
        if (over)
            return;
        if (knows() || fired_at)
            break;
        if (stop || !spotted_n)
            return;
        sees();
    }
turns_round:
    if (!me->con)
        return;
    turns_round();
    if (!spotted_n || !stop)
        goto hunts;
}

void ai_turn(void)
{
    uint8_t i;

    ai = ai_places + scenario - 1;
    links_find();
    cover();
    for (i = 0; i != UNITS && !over; ++i) {
        if (places[i].whose != 1)
            continue;
        take(UNIT_ID + i);
        at = places[i].at;
        hidden = 1;
        cover();
        units_show();
        act_start();
        stop = fired_at = 0;
        if (scenario == 4 && cur >= COLD_ID)
            s4_turn();
        else {
            order = (round_t *)ORIG(ai->rounds) + me->route;
            unit_turn();
        }
    }
    hidden = 0;
}
