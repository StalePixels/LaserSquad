/* Damage: shots, blasts, wounds, deaths. */
#include <string.h>
#include "rules.h"

/* --- blasts that one thing starts -------------------------------------------- *
 *
 * Ground that bursts goes in a ring of 20. A place that is still in use is not
 * written over. */

#define BLASTS 20

static struct {
    uint8_t power;
    pos_t at;
} blasts[BLASTS];
static uint8_t blast_in, blast_out;

void blasts_clear(void)
{
    memset(blasts, 0, sizeof(blasts));
    blast_in = blast_out = 0;
}

void blasts_run(void)
{
    while (blasts[blast_out].power && !over) {
        blast = blasts[blast_out].power;
        blasts[blast_out].power = 0;
        blast_at = blasts[blast_out].at;
        if (++blast_out == BLASTS)
            blast_out = 0;
        explode();
    }
}

/* --- the ground ---------------------------------------------------------------- */

void damage_roll(void)
{
    damage = above_most(chance(damage + 1), damage >> 1);
}

void damage_ground(void)
{
    uint8_t left = damage;
    terrain_t *t;

    scored = 0;
    dest_tile = ground_at(dest);
    while (dest_tile) {
        t = terrains + dest_tile;
        if (left < t->strength)
            break;
        scored += t->score;
        dest_tile = t->broken;
        if (t->kind == KIND_BANG && !blasts[blast_in].power) {
            blasts[blast_in].power = t->other;
            blasts[blast_in].at = dest;
            if (++blast_in == BLASTS)
                blast_in = 0;
        }
        if (left < t->absorbs)
            break;
        left -= t->absorbs;
    }
}

uint8_t winner;              /* the side with the better morale */

/* The winner's side takes heart, the others lose it. */
static void morale(uint8_t n)
{
    uint8_t i;
    unit_t *p = units;

    for (i = UNITS; i; --i, ++p) {
        if (p->flags & UNIT_COLD)
            continue;
        if ((p->flags & UNIT_SIDE) == winner) {
            p->morale = above_most(p->morale, n);
            if (p->morale_full < p->morale)
                p->morale = p->morale_full;
        } else
            p->morale = p->morale < n ? 0 : p->morale - n;
    }
}

/* Fault: the morale goes to the side that won it last, not to the one that
 * scores here. */
void wreck_score(void)
{
    uint8_t i;

    for (i = 0; i != 2; ++i)
        if (side_wrecks[i]) {
            points[i] += scored;
            morale(scored);
        }
}

/* --- units ---------------------------------------------------------------------- */

uint8_t armour_side;

void armour_stops(void)
{
    uint8_t *a, n;

    n = terrains[ground_at(dest)].cover;
    if (damage < n) {
        damage = 0;
        return;
    }
    damage -= n;
    line_a = dest;
    line_b = at;
    armour_side = aspect(victim->facing);
    a = victim->armour + armour_side;
    if (damage < *a) {
        damage = 0;
        return;
    }
    damage -= *a;
    n = damage >> 1;
    *a = *a < n ? 0 : *a - n;
    if (victim->con < damage)
        damage = victim->con;
}

/* `victim` at dest. */
static void dies(uint8_t id)
{
    uint8_t n = things_count;
    thing_t *t = things;

    PLACE(id)->whose = 3;
    for (; n; --n, ++t)
        if (t->owner == id) {
            t->at = dest;
            t->ground = under;
            t->owner = 0;
            if (victim->flags & UNIT_BURSTS)
                t->type = 0;
        }
    *MAP(dest) = victim->corpse;
    thing_add(victim->corpse, 0);
    winner = (victim->flags & UNIT_SIDE) ^ 1;
    points[winner] += victim->score;
    morale(victim->worth);
}

/* Fault: the original leaves out the effect of a wound on the morale, by a
 * test that is always true. */
void hurt(void)
{
    victim->con -= damage;
    if (!victim->con)
        dies((uint8_t)(victim - units) + UNIT_ID);
}

/* --- a blast ----------------------------------------------------------------------- */

static uint8_t force[11 * 11];      /* what comes to each place around it */
static uint8_t first_row, last_row, first_col, last_col;

static uint8_t *force_at(uint8_t row, uint8_t col)
{
    return force + (uint8_t)((uint8_t)(row - first_row) * 11 + (uint8_t)(col - first_col));
}

/* From the blast to a place at the edge. The ground on the way takes its part. */
static void ray(uint8_t row, uint8_t col)
{
    uint8_t power = blast, n, lose = blast >> 4, *f;
    terrain_t *t;

    line_start(blast_at.row, blast_at.col, row, col);
    while ((uint8_t)line_row != row || (uint8_t)line_col != col) {
        line_long = 0;
        line_step();
        dest.row = line_row;
        dest.col = line_col;
        f = force_at(dest.row, dest.col);
        if (power >= *f)
            *f = power;
        n = ground_at(dest);
        do {
            t = terrains + n;
            if (power < t->absorbs)
                return;
            power -= t->absorbs;
            n = t->broken;
        } while (n);
        for (n = line_long; n; --n) {
            if (power < lose)
                return;
            power -= lose;
        }
    }
}

/* What the blast does at dest. */
static void blast_place(void)
{
    uint8_t power = *force_at(dest.row, dest.col), n, was, i, any = 0, *m = MAP(dest);
    place_t *p = places;
    thing_t *t = things;

    damage = power;
    damage_ground();
    wreck_score();
    was = *m;
    *m = under = dest_tile;
    for (i = UNIT_ID; i != UNIT_ID + UNITS; ++i, ++p)
        if (p->whose != 3 && SAME(p->at, dest)) {
            p->ground = *m;
            *m = i;
            victim = UNIT(i);
            victim->ground = dest_tile;
            damage = power;
            at = dest;
            armour_stops();
            hurt();
            if (!victim->con)
                was = THING_ID;
            break;
        }
    for (n = things_count; n; --n, ++t) {
        if (!t->type || t->owner || !SAME(t->at, dest))
            continue;
        any = 1;
        t->ground = dest_tile;
        if (power >= WEAPON(t->type)->toughness) {
            t->type = 0;
            if (*m < UNIT_ID)
                *m = dest_tile;
            else
                UNIT(*m)->ground = dest_tile;
        }
    }
    if (!any || was < THING_ID)
        return;
    n = item_top(dest);
    if (!items_n)
        return;
    if (*m < UNIT_ID)
        *m = n;
    else
        UNIT(*m)->ground = n;
}

void explode(void)
{
    pos_t keep = at;
    uint8_t row, col;

    if (computer)
        units_hide(1);
    alarm = 1;
    memset(force, 0, sizeof(force));
    first_row = blast_at.row < 5 ? 0 : blast_at.row - 5;
    last_row = blast_at.row + 5 < ROWS ? blast_at.row + 5 : ROWS - 1;
    first_col = blast_at.col < 5 ? 0 : blast_at.col - 5;
    last_col = blast_at.col + 5 < COLUMNS ? blast_at.col + 5 : COLUMNS - 1;
    for (row = first_row; row <= last_row; ++row) {
        ray(row, first_col);
        ray(row, last_col);
    }
    for (col = first_col + 1; col != last_col; ++col) {
        ray(first_row, col);
        ray(last_row, col);
    }
    *force_at(blast_at.row, blast_at.col) = blast;
    ask_look_at(blast_at);
    for (dest.row = first_row; dest.row <= last_row; ++dest.row)
        for (dest.col = first_col; dest.col <= last_col; ++dest.col)
            blast_place();
    ask_blast();
    at = keep;
    side_look();
    show();
    ask_panel();
    ends_check();
}

/* --- a shot ---------------------------------------------------------------------------- *
 *
 * It goes from pixel to pixel over the plan of the map, the pictures in
 * plan_tiles, and stops at the first set pixel. */

/* The most is 100. */
static uint8_t skill(uint8_t a, uint8_t b)
{
    a += b;
    return a > 99 ? 100 : a;
}

/* The price of an action that has n parts for all the points: in eighths. */
static uint8_t price(uint8_t n)
{
    return n ? ((uint16_t)me->ap_full << 3) / n : 0;
}

void aim_set(void)
{
    uint8_t s = 0;

    arm_type = me->weapon;
    arm = WEAPON(arm_type);
    if (arm->flags & WEAPON_LOADS)
        s = part(me->shooting, arm->shot_part);
    auto_skill = skill(arm->autos, s >> 2);
    snap_skill = skill(arm->snap, s >> 1);
    aim_skill = skill(arm->aim, s);
    auto_cost = price(arm->auto_ap);
    if (arm->auto_ap && !auto_cost)
        auto_cost = 1;
    snap_cost = price(arm->snap_ap);
    aim_cost = price(arm->aim_ap);
    throw_skill = me->agility;
    throw_cost = me->flags & UNIT_NO_TAKE ? 0 : part(me->ap_full, 5);
}

/* Is there something at line_row, line_col? The shooter's own place is empty. */
static uint8_t solid(void)
{
    uint8_t row = (uint16_t)line_row >> 4, col = (uint16_t)line_col >> 4, x = line_col & 15, y = line_row & 15;
    uint8_t *p;

    if (row == at.row && col == at.col)
        return 0;
    p = tile_bits + ((uint16_t)plan_tiles[(uint16_t)the_map[row_starts[row] + col] * 2 + 1] << 5);
    if (y & 8)
        p += 16;
    if (x & 8)
        p += 8;
    return p[y & 7] & (uint8_t)(0x80 >> (x & 7));
}

static uint16_t miss_by;

/* One of the two coordinates of a shot that misses. */
static uint16_t miss(uint16_t to)
{
    uint8_t n = shot_skill;
    uint16_t by, by_part;

    n = 0x55 + n + (n >> 1);
    n = chance(n) + 0x14;
    by_part = miss_by >> 3;
    if (!n)
        n = 1;
    by = by_part / n;
    if (by_part - by * n < n >> 1)      /* Fault: it rounds the wrong way */
        ++by;
    by = (uint8_t)by;
    if (chance(100) >= 50)
        return to + by;
    return to < by ? 0 : to - by;
}

/* Turns the aim to where the shot really goes. */
static void stray(void)
{
    uint8_t n = chance(100);
    uint16_t down, right;

    if (n < shot_skill)
        return;
    n = (uint8_t)(n - shot_skill + 1);
    right = aim_col > shot_col ? aim_col - shot_col : shot_col - aim_col;
    down = aim_row > shot_row ? aim_row - shot_row : shot_row - aim_row;
    miss_by = down < right ? 2 * right + down : 2 * down + right;
    miss_by *= (n >> 1) + 1;
    aim_col = miss(aim_col);
    aim_row = miss(aim_row);
}

/* From shot_* to aim_*, and on, until it hits: then 1, and dest is the place. */
static uint8_t fly(uint16_t most)
{
    uint8_t hit;

    line_start(shot_row, shot_col, aim_row, aim_col);
    ask_shot();
    for (;;) {
        if (line_row < 0 || line_col < 0 || line_row >= ROWS * 16 || line_col >= COLUMNS * 16) {
            hit = 0;
            break;
        }
        hit = solid();
        if (hit)
            break;
        ask_shot_at();
        line_step();
        if (line_long >= most)
            break;
    }
    ask_shot_end();
    dest.row = (uint16_t)line_row >> 4;
    dest.col = (uint16_t)line_col >> 4;
    return hit;
}

/* A blast in a wall is at the last free place before it. */
static void blast_free(void)
{
    uint8_t i;

    neighbours(dest, at);
    for (i = 0; i != 8; ++i) {
        if (nearby[i].at.row == NOWHERE)
            return;
        if (!(tile_flags[*MAP(nearby[i].at)] & STOPS_THROW)) {
            dest = nearby[i].at;
            return;
        }
    }
}

static void impact(void)
{
    if (arm->flags & WEAPON_BANG) {
        blast_free();
        blast_at = dest;
        blast = arm->damage;
        explode();
        blasts_run();
        ends_check();
        return;
    }
    show();
    ask_impact();
    damage = arm->damage;
    damage_roll();
    if (*MAP(dest) < UNIT_ID) {
        damage_ground();
        *MAP(dest) = dest_tile;
        wreck_score();
        blasts_run();
        look();
        show();
        noise(dest);
    } else {
        victim = UNIT(*MAP(dest));
        armour_stops();
        ask_wound();
        hurt();
        if (!victim->con) {
            victim->facing = 4;         /* it falls */
            ask_death();
        }
        show();
        ask_sound(SOUND_STEP);
    }
    ends_check();
}

/* A shot leaves the weapon. Returns 0 when there is none left. */
static uint8_t load_use(void)
{
    thing_t *t = THING(me->held);

    if (!t->ammo) {
        ask_message(0x4E);
        return 0;
    }
    --t->ammo;
    --me->ammo;
    return 1;
}

static void fired(void)
{
    me->ap = ap_left;
    me->used += ap_spent >> 1;
    show();
    if (computer)
        return;
    noise(at);
}

static void shoot(void)
{
    stray();
    if (fly((uint16_t)arm->range << 4))
        impact();
}

void fire(void)
{
    if (!can_pay(shot_ap) || !load_use())
        return;
    blasts_clear();
    shoot();
    ask_pause();
    fired();
}

/* --- shots between two places ------------------------------------------------ */

/* The way from a to b, shot n of the burst. */
static uint16_t between(uint16_t a, uint16_t b, uint16_t q)
{
    uint16_t n = a < b ? b - a : a - b, r;

    if (!q)
        return a;
    n <<= 5;
    r = n / q;
    if (n - r * q >= q >> 1)
        ++r;
    return a < b ? a + r : a - r;
}

/* Each end of a burst strays by itself. */
void burst_aim(void)
{
    stray();
}

void burst(void)
{
    uint8_t i, spent = 0;
    uint16_t row = aim_row, col = aim_col, q;

    for (i = 0; i != shot_n; ++i) {
        if (!can_pay(auto_cost) || !load_use())
            break;
        spent = 1;
        if (!i)
            blasts_clear();
        q = i ? (uint16_t)(shot_n - 1) * 32 / i : 0;
        aim_row = between(row, burst_row, q);
        aim_col = between(col, burst_col, q);
        if (fly((uint16_t)arm->range << 4))
            impact();
        me->ap = ap_left;
        if (over || !me->con)
            break;
    }
    if (spent)
        fired();
}

/* --- a throw -------------------------------------------------------------------- */

static void lands(void)
{
    thing_t *t = THING(me->held);
    uint8_t *m = MAP(dest);

    t->owner = 0;
    t->at = dest;
    t->ground = ground_at(dest);
    if (*m < UNIT_ID)
        *m = arm_type;
    else
        UNIT(*m)->ground = arm_type;
}

void hurl(void)
{
    uint8_t n, id, held = me->held, thrower = cur;
    uint16_t most;
    unit_t *who = me;

    shot_skill = throw_skill;
    if (!can_pay(throw_cost))
        return;
    me->ap = ap_left;
    line_a = at;
    from_col = at.col;
    line_b.row = aim_row >> 4;
    line_b.col = aim_col >> 4;
    most = distance() >> 1;
    n = part(me->strength, arm->weight);
    if (n < most)
        most = n;
    stray();
    fly(most << 5);
    if ((uint16_t)line_row >= ROWS * 16 || (uint16_t)line_col >= COLUMNS * 16) {
        /* it stays at the edge of the map */
        line_row = line_row < 0 ? 0 : line_row >= ROWS * 16 ? ROWS * 16 - 1 : line_row;
        line_col = line_col < 0 ? 0 : line_col >= COLUMNS * 16 ? COLUMNS * 16 - 1 : line_col;
        dest.row = (uint16_t)line_row >> 4;
        dest.col = (uint16_t)line_col >> 4;
    }
    id = *MAP(dest);
    if (id < UNIT_ID) {
        if (tile_flags[id] & STOPS_THROW)
            blast_free();
        id = 0;
    } else {
        victim = UNIT(id);
        line_a = dest;
        line_b = at;
        items_of(id);
        if (aspect(victim->facing) || victim->held || items_n == 10)
            id = 0;
    }
    lands();
    if (id) {
        victim->weapon = me->weapon;
        victim->ammo = me->ammo;
        victim->held = held;
        victim->ground = under;
        THING(held)->owner = id;
        take(id);
        body_set(id);
        take(thrower);
    }
    who->held = 0;
    body_set(cur);
    who->weapon = 0;
    show();
    ask_landed(id);
}
