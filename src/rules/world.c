/* What all the rules use: lines of sight, places, things, action points.
 * In main memory: the rules, the computer's player and the screens call it. */
#include <string.h>
#include "rules.h"

const uint16_t row_starts[ROWS] = {
    0, 80, 160, 240, 320, 400, 480, 560, 640, 720,
    800, 880, 960, 1040, 1120, 1200, 1280, 1360, 1440, 1520,
    1600, 1680, 1760, 1840, 1920, 2000, 2080, 2160, 2240, 2320,
    2400, 2480, 2560, 2640, 2720, 2800, 2880, 2960, 3040, 3120,
    3200, 3280, 3360, 3440, 3520, 3600, 3680, 3760, 3840, 3920
};

uint8_t scenario;
place_t places[UNITS];
sight_t sights[UNITS];
uint8_t sights_n, spotted[UNITS], spotted_n;
item_t items[11];
uint8_t items_n, under;
uint8_t computer, hidden, covered, persist, over, stop, was_shot_at;
uint8_t cur, backwards;
unit_t *me, *victim;
pos_t at, dest;
uint8_t dest_id, dest_tile, step_ap, step_more, ap_left, ap_spent, damage, scored;
pos_t line_a, line_b;

/* --- numbers -------------------------------------------------------------- */

uint8_t part(uint8_t a, uint8_t b)
{
    uint8_t n, half = b + 1;        /* Fault: this is 0 for 255, and the answer 1 more */

    if (!b)
        return 0;
    n = a / b;
    half >>= 1;
    if ((uint8_t)(a - n * b) >= half)
        ++n;
    return n;
}

uint8_t above_most(uint8_t a, uint8_t b)
{
    uint8_t n = a + b;

    return n < a ? 255 : n;
}

uint8_t chance(uint8_t limit)
{
    uint8_t n;

    if (!limit)
        return 0;
    do
        n = random_byte();
    while (n >= limit);
    return n;
}

/* --- what the player sees ------------------------------------------------- */

void show(void)
{
    covered = 0;
    ask_view();
}

void cover(void)
{
    if (!covered) {
        covered = 1;
        ask_cover();
    }
}

/* --- lines ---------------------------------------------------------------- *
 *
 * A step is along the longer way, or along both. The original counts 2 for the
 * first and 3 for the second. */

int16_t line_row, line_col;
uint16_t line_long;
static uint16_t line_most, line_least, line_sum;
static int8_t go_row, go_col, both_row, both_col;

void line_start(uint16_t row, uint16_t col, uint16_t to_row, uint16_t to_col)
{
    uint16_t down, right;

    line_row = row;
    line_col = col;
    line_long = 0;
    both_row = both_col = 1;
    down = to_row - row;
    if (to_row < row) {
        down = -down;
        both_row = -1;
    }
    right = to_col - col;
    if (to_col < col) {
        right = -right;
        both_col = -1;
    }
    go_row = go_col = 0;
    if (right >= down) {
        line_most = right;
        line_least = down;
        go_col = both_col;
    } else {
        line_most = down;
        line_least = right;
        go_row = both_row;
    }
    line_sum = line_most >> 1;
}

void line_step(void)
{
    line_sum += line_least;
    line_long += 2;
    if (line_sum < line_most) {
        line_row += go_row;
        line_col += go_col;
    } else {
        line_sum -= line_most;
        line_row += both_row;
        line_col += both_col;
        ++line_long;
    }
}

/* The same steps, in bytes: this runs for each pair of units after each move. */
uint8_t blocked(uint8_t flag)
{
    uint8_t most, least, sum, row = line_a.row, col = line_a.col;
    int8_t down = 1, right = 1, one_row = 0, one_col = 0;
    int16_t go, one;
    const uint8_t *p, *q;

    most = line_b.col - col;
    if (line_b.col < col) {
        most = -most;
        right = -1;
    }
    least = line_b.row - row;
    if (line_b.row < row) {
        least = -least;
        down = -1;
    }
    if (most >= least)
        one_col = right;
    else {
        sum = most;
        most = least;
        least = sum;
        one_row = down;
    }
    sum = most >> 1;
    p = MAP(line_a);
    q = MAP(line_b);
    one = one_row ? (one_row > 0 ? COLUMNS : -COLUMNS) : one_col;
    go = (down > 0 ? COLUMNS : -COLUMNS) + right;
    do {
        sum += least;
        if (sum < most)
            p += one;
        else {
            sum -= most;
            p += go;
        }
        if (p == q)
            return 0;
    } while (!(tile_flags[*p] & flag));
    return 1;
}

static uint8_t apart(uint8_t a, uint8_t b)
{
    return a < b ? b - a : a - b;
}

uint8_t distance(void)
{
    uint8_t down = apart(line_a.row, line_b.row), right = apart(line_a.col, line_b.col);

    return right < down ? right + 2 * down : 2 * right + down;
}

uint8_t aspect(uint8_t facing)
{
    uint8_t r, down = apart(line_a.row, line_b.row), right = apart(line_a.col, line_b.col);

    switch (facing & 3) {
    case 0:
        if (down < right)
            r = line_b.col < line_a.col ? 3 : 1;
        else
            r = line_b.row < line_a.row ? 0 : 2;
        break;
    case 2:
        if (right < down)
            r = line_b.row < line_a.row ? 3 : 1;
        else
            r = line_b.col < line_a.col ? 2 : 0;
        break;
    case 1:
        if (line_a.row >= line_b.row && line_b.col >= line_a.col)
            r = 0;
        else if (line_b.row < line_a.row)
            r = 3;
        else
            r = line_a.col < line_b.col ? 1 : 2;
        break;
    default:
        if (line_b.row >= line_a.row && line_b.col >= line_a.col)
            r = 0;
        else if (line_a.row < line_b.row)
            r = 1;
        else
            r = line_a.col < line_b.col ? 3 : 2;
    }
    return facing & 4 ? r ^ 2 : r;
}

/* --- who sees whom -------------------------------------------------------- */

pos_t sight_end;

void sights_find(uint8_t who, uint8_t except)
{
    uint8_t i;
    place_t *p = places;
    sight_t *s = sights;

    sights_n = 0;
    sight_end = at;
    for (i = UNIT_ID; i != UNIT_ID + UNITS; ++i, ++p) {
        if (i == except || p->whose == 3 || !(who & (p->whose + 1)))
            continue;
        line_a = at;
        sight_end = line_b = p->at;
        if (blocked(STOPS_SIGHT))
            continue;
        sight_end = at;
        line_a = p->at;
        line_b = at;
        if (blocked(STOPS_SIGHT))
            continue;
        s->at = p->at;
        s->id = i;
        ++s;
        ++sights_n;
    }
}

void spot(void)
{
    uint8_t i;
    sight_t *s = sights;

    spotted_n = 0;
    line_a = at;
    for (i = sights_n; i; --i, ++s) {
        line_b = s->at;
        if (aspect(me->facing))
            continue;
        *MAP(line_b) = s->id;
        spotted[spotted_n++] = s->id;
        if (computer)
            seen_turns[(uint8_t)(s->id - UNIT_ID)] = persist;
    }
}

/* --- the units on the map ------------------------------------------------- */

void units_hide(uint8_t which)
{
    uint8_t i;
    place_t *p = places;

    for (i = UNITS; i; --i, ++p)
        if (p->whose == which)
            *MAP(p->at) = p->ground;
}

void units_show(void)
{
    uint8_t i;
    place_t *p = places;

    for (i = UNIT_ID; i != UNIT_ID + UNITS; ++i, ++p)
        if (p->whose != 3)
            *MAP(p->at) = i;
}

void take(uint8_t id)
{
    cur = id;
    me = UNIT(id);
}

void place_set(void)
{
    place_t *p = PLACE(cur);

    p->whose = me->flags & UNIT_SIDE;
    p->at = at;
    p->ground = me->ground;
}

void units_find(void)
{
    uint8_t *p = the_map, row, col;

    memset(places, 3, sizeof(places));
    for (row = 0; row != ROWS; ++row)
        for (col = 0; col != COLUMNS; ++col, ++p)
            if (*p >= UNIT_ID) {
                take(*p);
                at.row = row;
                at.col = col;
                place_set();
            }
}

uint8_t shares(void)
{
    uint8_t i;
    place_t *p = places;

    for (i = UNIT_ID; i != UNIT_ID + UNITS; ++i, ++p)
        if (p->whose == side && SAME(p->at, at) && i != cur)
            return 1;
    return 0;
}

void side_look(void)
{
    uint8_t i;
    pos_t keep = at;
    unit_t *who = me;
    place_t *p = places;

    units_show();
    units_hide(1 - side);
    for (i = UNIT_ID; i != UNIT_ID + UNITS; ++i, ++p)
        if (p->whose == side) {
            me = UNIT(i);
            at = p->at;
            look();
        }
    at = keep;
    me = who;
}

void body_set(uint8_t id)
{
    uint8_t n = bodies[(uint8_t)(me->type >> 3 | me->type << 5) + (me->held ? me->weapon - (THING_ID - 1) : 0)];

    tiles[(uint16_t)id * 2 + 1] = body_tiles[(uint16_t)n * 8 + me->facing];
}

/* --- things ---------------------------------------------------------------- */

void items_at(pos_t p)
{
    uint8_t i, n = things_count;
    thing_t *t = things;
    item_t *to = items;

    memset(items, 0, sizeof(items));
    items_n = 0;
    for (i = 1; n; ++i, --n, ++t)
        if (!t->owner && t->type && SAME(t->at, p)) {
            to->index = i;
            to->type = t->type;
            to->ammo = t->ammo;
            ++to;
            under = t->ground;
            if (++items_n == 10)
                break;
        }
}

void items_of(uint8_t id)
{
    uint8_t i, n = things_count;
    thing_t *t = things;
    item_t *to = items;

    memset(items, 0, sizeof(items));
    items_n = 0;
    for (i = 1; n; ++i, --n, ++t)
        if (t->owner == id && items_n != 10) {
            to->index = i;
            to->type = t->type;
            to->ammo = t->ammo;
            ++to;
            ++items_n;
        }
}

item_t *item_of_type(uint8_t type)
{
    uint8_t i;
    item_t *p = items;

    for (i = 10; i; --i, ++p)
        if (p->type == type)
            return p;
    return 0;
}

uint8_t item_top(pos_t p)
{
    uint8_t i, most = 0, bulk;
    static uint8_t top;             /* Fault: with no bulk the last answer stays */
    item_t *t = items;

    items_at(p);
    if (!items_n)
        return 0;
    for (i = items_n; i; --i, ++t) {
        bulk = WEAPON(t->type)->bulk;
        if (bulk > most) {
            most = bulk;
            top = t->type;
        }
    }
    return top;
}

uint8_t ground_at(pos_t p)
{
    uint8_t n = *MAP(p);

    if (n >= UNIT_ID)
        n = UNIT(n)->ground;
    if (n < THING_ID)
        under = n;
    else
        items_at(p);
    return under;
}

uint8_t thing_add(uint8_t type, uint8_t owner)
{
    uint8_t i, n = things_count;
    thing_t *t = things;

    for (i = 1; n; ++i, --n, ++t)
        if (!t->type) {
            t->type = type;
            t->at = dest;
            t->ground = under;
            t->ammo = 0;
            t->owner = owner;
            return i;
        }
    return 0;
}

/* --- action points --------------------------------------------------------- */

uint8_t can_pay(uint8_t ap)
{
    ap_spent = ap;
    stop = 0;
    if (me->ap < ap) {
        stop = 1;
        ask_message(0x14);
        return 0;
    }
    ap_left = me->ap - ap;
    return 1;
}

uint8_t burden_weight, burden_bulk;

void burden_add(void)
{
    uint8_t n = things_count;
    thing_t *t = things;
    weapon_t *w;

    burden_weight = burden_bulk = 0;
    for (; n; --n, ++t)
        if (t->owner == cur) {
            w = WEAPON(t->type);
            burden_weight += w->weight;
            burden_bulk += w->bulk;
        }
}

/* The weight as a part of the strength takes that part of half the points. */
void burden_set(void)
{
    uint16_t n, q, r;

    burden_add();
    me->burden = 0;
    if (!burden_weight)
        return;
    q = ((uint16_t)me->strength << 5) / burden_weight;
    if (q) {
        n = (uint16_t)me->ap_base << 5;
        r = n / q;
        if (n - r * q >= q >> 1)
            ++r;
        me->burden = r >> 1;
    }
    me->ap_full = me->ap_base - me->burden;
    if (me->ap_full < me->ap)
        me->ap = me->ap_full;
}

/* --- directions ------------------------------------------------------------ */

static const int8_t step_rows[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };
static const int8_t step_cols[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };

uint8_t compass(uint8_t direction)
{
    uint8_t n = at.row + step_rows[direction];

    if (n >= ROWS)
        return 0;
    dest.row = n;
    n = at.col + step_cols[direction];
    if (n >= COLUMNS)
        return 0;
    dest.col = n;
    step_more = direction & 1 ? 2 : 0;
    return 1;
}

sight_t nearby[8];
uint8_t from_col;

void neighbours(pos_t from, pos_t to)
{
    /* Fault: the original stays at a direction that leads out of the map, so
     * the places after it are lost too. */
    static const uint8_t table[8] = { 2, 3, 4, 5, 6, 7, 0, 1 };
    const uint8_t *t = table;
    sight_t *n = nearby;
    pos_t keep_at = at, keep_dest = dest;
    uint8_t i, keep_more = step_more;

    line_a = to;
    from_col = to.col;
    at = from;
    for (i = 8; i; --i, ++n)
        if (compass(*t)) {
            ++t;
            line_b = dest;
            n->at = dest;
            n->id = distance();
        } else
            n->at.row = n->at.col = n->id = NOWHERE;
    at = keep_at;
    dest = keep_dest;
    step_more = keep_more;
    near_sort();
}

void near_sort(void)
{
    uint8_t i, j;
    sight_t *p, keep;

    for (i = 7; i; --i)
        for (p = nearby + 7, j = 7; j; --j, --p)
            if (p->id < p[-1].id) {
                keep = *p;
                *p = p[-1];
                p[-1] = keep;
            }
}

/* --- the end of the game ---------------------------------------------------- */

static uint8_t nobody(uint8_t which)
{
    uint8_t i;

    for (i = 0; i != UNITS; ++i)
        if (places[i].whose == which)
            return 0;
    return 1;
}

void ends_check(void)
{
    if (over)
        return;
    if (nobody(0))
        points[1] += ends_0;
    if (nobody(1))
        points[0] += ends_1;
    if (points[0] >= 100 || points[1] >= 100 || turn == turns_most)
        over = 1;
}
