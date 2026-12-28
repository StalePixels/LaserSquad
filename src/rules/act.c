/* What a unit does with its body: it walks, turns, opens doors and fights. */
#include <string.h>
#include "rules.h"

pos_t note_at;                      /* where step_undo() goes back to */
uint8_t note_ap, note_facing;

uint8_t dodged[UNITS], dodged_n;     /* those that have fired at `me` */

void act_start(void)
{
    uint8_t i;

    for (i = 0; i != UNITS; ++i)
        dodged[i] = 0;
    dodged_n = 0;
    if (!computer && me->held && !(me->flags & UNIT_PANIC)) {
        i = chance(0x34);
        if (i < 32 && i >= me->morale) {
            me->flags |= UNIT_PANIC;
            ask_panic();
            drop(0);
            ask_pause();
        }
    }
    look();
    ask_panel();
    ask_look_at(at);
    step_note();
}

/* --- a step ----------------------------------------------------------------- */

/* A unit at dest that is not in the map comes into it. */
static void bump(void)
{
    uint8_t i;
    place_t *p = places;

    for (i = UNIT_ID; i != UNIT_ID + UNITS; ++i, ++p)
        if (p->whose != 3 && SAME(p->at, dest)) {
            *MAP(dest) = i;
            show();
            return;
        }
}

void step_check(void)
{
    uint8_t cost;

    step_ap = 0;
    if (backwards)
        bump();
    dest_id = dest_tile = *MAP(dest);
    if (dest_id >= UNIT_ID) {
        unit_t *who = UNIT(dest_id);

        if ((who->flags & UNIT_SIDE) != side) {
            victim = who;
            step_result = backwards || me->ground >= UNIT_ID ? STEP_BLOCKED : STEP_FIGHT;
            return;
        }
        dest_tile = who->ground;
        if ((uint8_t)(who->bulk + me->bulk) >= 21) {
            step_result = STEP_BULKY;
            return;
        }
    }
    if (dest_tile >= THING_ID) {
        step_ap = WEAPON(dest_tile)->lift;
        items_at(dest);
        dest_tile = under;
    }
    cost = terrains[dest_tile].cost[me->gait];
    if (cost == 255) {
        /* Fault: the original gives the number of the tile under the unit in
         * place of STEP_WALL. Only scenario 6 puts that right. */
        step_result = me->ground >= UNIT_ID ? STEP_BLOCKED : scenario == 6 ? STEP_WALL : me->ground;
        return;
    }
    step_ap += cost + step_more;
    if (backwards)
        step_ap <<= 1;
    step_result = me->ap < step_ap ? STEP_NO_AP : STEP_FREE;
}

void step_note(void)
{
    note_at = at;
    note_ap = me->ap;
    note_facing = me->facing;
}

void step_undo(void)
{
    pos_t from = at;
    uint8_t before = me->facing;

    *MAP(at) = me->ground;
    at = note_at;
    me->ground = *MAP(at);
    *MAP(at) = cur;
    me->ap = note_ap;
    me->facing = note_facing;
    body_set(cur);
    place_set();
    ask_walk(from, before);
    ask_panel();
    step_note();
    stop = 1;
}

/* To dest, after step_check(). */
void unit_step(void)
{
    if (!special_step() && !over)
        step_on();
}

void step_on(void)
{
    pos_t from = at;

    me->ap -= step_ap;
    me->used += step_ap;
    *MAP(at) = me->ground;
    me->ground = dest_id;
    *MAP(dest) = cur;
    at = dest;
    place_set();
    look();
    ask_walk(from, me->facing);
    if (!me->ap && shares()) {
        step_undo();
        return;
    }
    if (!shares())
        step_note();
    if (!was_shot_at)
        react();
    if (!computer || over)
        return;
    if (hidden)
        cover();
    else if (covered) {
        /* it comes into view: everybody of the player looks again */
        side = 0;
        side_look();
        side = 1;
        show();
        look();
        ask_pause();
    }
}

void turn_by(uint8_t clockwise)
{
    turned = 0;
    if (!can_pay(1)) {
        ask_panel();
        return;
    }
    me->facing = (clockwise ? me->facing + 1 : me->facing - 1) & 7;
    me->ap = ap_left;
    body_set(cur);
    spot();
    if (!hidden)
        show();
    ask_sound(SOUND_TURN);
    if (!shares())
        step_note();
    if (!me->ap) {
        if (!shares())
            return;
        step_undo();
    }
    turned = 1;
}

/* --- enemies fire at one that moves ------------------------------------------ */

static uint8_t may_fire(void)
{
    uint8_t i;

    if ((uint8_t)((me->ap_full >> 1) - 1) >= me->ap)
        return 0;
    for (i = 0; i != UNITS - 1; ++i)
        if (dodged[i] == cur)
            return 0;
    dodged[dodged_n++] = cur;
    return 1;
}

static void side_change(void)
{
    side = 1 - side;
    computer = one_player && side;
}

/* Everybody leaves the map, and those that the player sees come back. */
static void player_look(void)
{
    units_hide(1);
    units_hide(0);
    side = 0;
    side_look();
    side = 1;
}

void react(void)
{
    static sight_t list[UNITS];     /* `sights` changes on the way */
    uint8_t n = sights_n, mover = cur, any = 0;
    pos_t place = at;
    sight_t *s = list;

    if (computer)
        hidden = 1;
    if (!n || me->ground >= UNIT_ID)
        return;
    fired_at = 0;
    memcpy(list, sights, sizeof(list));
    was_shot_at = 1;
    side_change();
    for (; n && !over; --n, ++s) {
        take(s->id);
        at = s->at;
        line_a = at;
        line_b = place;
        if (aspect(me->facing))
            continue;
        hidden = 0;
        if (!may_fire())
            continue;
        if (computer) {
            player_look();
            look();
        } else {
            if (!any) {
                units_hide(1);
                units_hide(0);
            }
            sights_find(3, cur);
            spot();
        }
        *MAP(at) = last_seen = cur;
        any = fired_at = 1;
        if (!me->held) {
            show();
            continue;
        }
        ask_look_at(at);
        if (computer) {
            look();
            if (spotted_n)
                ask_ai_react();
        } else
            ask_react();
    }
    side_change();
    was_shot_at = 0;
    take(mover);
    at = place;
    if (!any || over)
        return;
    units_hide(1);
    units_hide(0);
    side_look();
    if (computer)
        units_hide(1);
    sights_find(2 - side, 1);
    if (me->con)
        *MAP(at) = cur;
    ask_react_end();
    ask_panel();
}

/* --- doors -------------------------------------------------------------------- */

/* Open a closed door, or close an open one. */
void door_use(void)
{
    if (!can_pay(part(me->ap_full, 5)))
        return;
    me->ap = ap_left;
    *MAP(dest) = terrains[*MAP(dest)].other;
    if (!hidden)
        show();
}

/* Lock it, or unlock it. */
void door_lock(void)
{
    if (!can_pay(part(me->ap_full, 4)))
        return;
    me->ap = ap_left;
    *MAP(dest) = terrains[*MAP(dest)].locks;
    show();
}

/* --- close combat --------------------------------------------------------------- */

static uint8_t blow_skill;

/* Damage, skill and price of a blow of `me`. Returns 0 when it costs too much. */
static uint8_t blow_set(void)
{
    uint8_t share = 5;
    weapon_t *w = WEAPON(me->weapon);

    if (me->held && w->flags & WEAPON_BLOW) {
        share = w->blow_ap;
        damage = w->blow + part(me->strength, w->blow_part);
        blow_skill = w->blow_skill + part(me->agility, w->skill_part);
    } else {
        damage = me->fighting;
        blow_skill = me->agility << 1;
    }
    ap_spent = part(me->ap_full, share);
    if (me->ap < ap_spent) {
        ask_message(0x2D);
        stop = 1;
        return 0;
    }
    ap_left = me->ap - ap_spent;
    damage_roll();
    return 1;
}

void smash(void)
{
    if (!blow_set())
        return;
    blasts_clear();
    damage_ground();
    if (!hidden)
        ask_smash();
    *MAP(dest) = dest_tile;
    wreck_score();
    if (!hidden)
        show();
    blasts_run();
    me->ap = ap_left;
    look();
    ask_panel();
    react();
    ends_check();
}

void fight(void)
{
    uint8_t agile;

    if (!blow_set())
        return;
    armour_stops();
    fight_from = armour_side;
    agile = victim->agility;
    if (fight_from) {
        agile >>= 1;
        if (fight_from == 2)
            agile >>= 1;
    }
    fight_chance = blow_skill < agile ? 0 : blow_skill - agile;
    if (chance(100) >= fight_chance)
        ask_fight(0);
    else {
        ask_fight(1);
        hurt();
        look();
        if (!victim->con) {
            victim->facing = 4;
            ask_death();
        }
        show();
        ask_sound(SOUND_STEP);
    }
    ask_pause();
    me->ap = ap_left;
    ends_check();
}
