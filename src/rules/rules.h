/* The rules of the game: the state, and what changes it. Nothing here draws or
 * makes a sound: what the player must see or hear, the rules ask for with the
 * functions at the end. The rules compile for the computer too, for the tests.
 *
 * The world is the scenario from the player's file, in RAM. The rules change it
 * in place, so a saved game is a copy of it. docs/map.md has the formats. */
#ifndef RULES_H
#define RULES_H

#include <stdint.h>

/* --- the scenario in memory ---------------------------------------------- */

#define SCENARIO_AT   0xB621U       /* where the original has it */
#define SCENARIO_SIZE 18911U

#ifdef HOST
extern uint8_t scenario_memory[65536];
#define ORIG(a) (scenario_memory + (uint16_t)(a))
#define ADDRESS(p) ((uint16_t)((uint8_t *)(p) - scenario_memory))
#elif defined(FLAT)                 /* test/rules/z80.py: where the original has it */
#define ORIG(a) ((uint8_t *)(uint16_t)(a))
#else
/* MMU0 to MMU2 have it from address 0 on. */
#define ORIG(a) ((uint8_t *)((uint16_t)(a) - SCENARIO_AT))
#endif
#define ORIG16(a) (*(uint16_t *)ORIG(a))

#define ROWS     50
#define COLUMNS  80
#define UNITS    20
#define UNIT_ID  140U               /* the first unit in the map */
#define THING_ID 110U               /* the first thing in the map */
#define SIDE_ID  160                /* names of the two sides, behind those of the units */
#define SIDE_ID_2 161
#define NOWHERE  0xFF

/* The head of the scenario. */
#define things_count (*ORIG(0xB639))
#define seen_turns   ORIG(0xB63A)   /* [20] for how long the computer knows a unit */
#define level_turns  ORIG(0xB655)   /* [levels] what goes in seen_turns */
#define ends_0       (*ORIG(0xB65C))    /* points for side 1 when side 0 has nobody */
#define ends_1       (*ORIG(0xB65D))
#define deploy_tiles ORIG(0xB65E)   /* [6][3] tile, side, tile after */
#define unit_levels  ORIG(0xB670)   /* [20] a bit for each level */
#define levels       (*ORIG(0xB684))
#define prices_0     ORIG(0xB685)   /* [30] for the things from THING_ID on */
#define prices_1     ORIG(0xB6A3)
#define armours      ORIG(0xB6C1)   /* [5][7] */
#define unit_sides   ORIG(0xB6E4)   /* [20] bit 0, 1: side; bit 2: deployed */
#define credits      ORIG(0xB6F8)   /* [2] */
#define level_credit ORIG(0xB6FA)   /* [levels] */
#define turns_most   (*ORIG(0xB701))
#define side_colours ORIG(0xB702)   /* [2] */
#define side_wrecks  ORIG(0xB704)   /* [2] the side gets points for damage */
#define one_player   (*ORIG(0xB706))
#define views        ((view_t *)ORIG(0xB707))   /* [2] */
#define points       ORIG(0xB70F)   /* [2] */
#define turn         (*ORIG(0xB711))
#define side         (*ORIG(0xB712))
#define last_seen    (*ORIG(0xB713))
#define alarm        (*ORIG(0xB714))
#define bodies       ORIG(ORIG16(0xB71C))
#define body_tiles   ORIG(ORIG16(0xB71E))
#define deaths       ORIG(ORIG16(0xB720))
#define terrains     ((terrain_t *)ORIG(ORIG16(0xB726)))
#define weapons      ((weapon_t *)ORIG(ORIG16(0xB728)))
#define things       ((thing_t *)ORIG(ORIG16(0xB72A)))
#define tile_flags   ORIG(0xD2FF)   /* [160] */
#define units        ((unit_t *)ORIG(0xD39F))
#define the_map        ORIG(0xD6BF)
#define tiles        ORIG(0xE65F)   /* [160][2] colours and picture */
#define plan_tiles   ORIG(0xE79F)   /* [160][2] the same from above */
#define tile_bits    ORIG(0xE8DF)   /* [32] a picture */

/* tile_flags */
#define STOPS_SIGHT 1
#define STOPS_THROW 2
#define STOPS_WALK  4

typedef struct {
    uint8_t row, col;
} pos_t;

typedef struct {
    pos_t at;                       /* the first row and column in view */
    pos_t cursor;                   /* from there */
} view_t;

typedef struct {
    uint8_t type;
    uint8_t worth;                  /* what its death does to morale */
    uint8_t bulk;
    uint8_t corpse;
    uint8_t gait;                   /* its column in terrain_t.cost */
    uint8_t ap_full, ap;
    uint8_t con_full, con;          /* constitution: 0 is dead */
    uint8_t stamina_full, stamina;
    uint8_t morale_full, morale;
    uint8_t armour[4];              /* front, right, rear, left as aspect() counts */
    uint8_t armour_ap;
    uint8_t shooting, fighting;     /* weapon skill, close combat skill */
    uint8_t strength, agility;
    uint8_t ground;                 /* the tile under it */
    uint8_t held;                   /* the thing in its hands, from 1 */
    uint8_t wound_part;
    uint8_t burden;
    uint8_t route;
    uint8_t ap_base;
    uint8_t arrives;                /* the turn */
    uint8_t row, rows, col, cols;   /* the area where it arrives */
    uint8_t facing;                 /* 0 up, then clockwise */
    uint8_t used;                   /* action points in this turn */
    uint8_t weapon, ammo;           /* type and state of what it holds */
    uint8_t flags;
    uint8_t carries;                /* the most bulk */
    uint8_t score;
} unit_t;

/* unit_t.flags */
#define UNIT_SIDE    0x01
#define UNIT_NO_TAKE 0x02
#define UNIT_NO_HAND 0x04
#define UNIT_BURSTS  0x08           /* its things go with it */
#define UNIT_COLD    0x10           /* no morale */
#define UNIT_PANIC   0x40
#define UNIT_AWAY    0x80

typedef struct {
    uint8_t flags;
    uint8_t weight, bulk;
    uint8_t lift;                   /* action points to step on it */
    uint8_t blow_ap;                /* close combat: a part of the full action points */
    uint8_t blow_skill, blow;       /* skill and damage of its own */
    uint8_t blow_part, skill_part;  /* the part of strength and agility that adds */
    uint8_t snap_ap, snap;
    uint8_t aim_ap, aim;
    uint8_t auto_ap, autos;
    uint8_t damage;
    uint8_t takes;                  /* its ammunition, or how much it has */
    uint8_t toughness;
    uint8_t range;
    uint8_t shot_part;              /* the part of the weapon skill that adds */
} weapon_t;

/* weapon_t.flags */
#define WEAPON_BLOW  0x01
#define WEAPON_LOADS 0x02
#define WEAPON_BANG  0x04
#define WEAPON_FUSE  0x08
#define WEAPON_COUNT 0x20

typedef struct {
    uint8_t cost[3];
    uint8_t strength;               /* damage that changes it */
    uint8_t broken;                 /* into this tile */
    uint8_t absorbs;
    uint8_t cover;
    uint8_t score;
    uint8_t kind;
    uint8_t other;
    uint8_t key;
    uint8_t locks;
} terrain_t;

/* terrain_t.kind */
#define KIND_CLOSED 1
#define KIND_OPEN   2
#define KIND_LOCKED 3
#define KIND_BANG   7
#define KIND_HOLDS  9              /* a thing can be hidden in it */

typedef struct {
    uint8_t type;                   /* 0: none */
    pos_t at;
    uint8_t ground;
    uint8_t ammo;
    uint8_t owner;                  /* the unit that has it, or 0 */
} thing_t;

/* --- what is going on ---------------------------------------------------- */

typedef struct {
    uint8_t whose;                  /* the side. 3: not on the map */
    pos_t at;
    uint8_t ground;
} place_t;

typedef struct {
    pos_t at;
    uint8_t id;                     /* or a value to sort by */
} sight_t;

typedef struct {
    uint8_t index, type, ammo;      /* index from 1, 0 is the end */
} item_t;

extern uint8_t scenario;            /* 1 to 7 */
extern place_t places[UNITS];
extern sight_t sights[UNITS];       /* enemies that can see the unit, and it them */
extern uint8_t sights_n;
extern uint8_t spotted[UNITS], spotted_n;   /* those in front of it */
extern item_t items[11];
extern uint8_t items_n;
extern uint8_t under;               /* the ground under things or a unit */

extern uint8_t computer;            /* the computer plays this turn */
extern uint8_t hidden;              /* the player does not see what happens */
extern uint8_t covered;             /* the view is covered */
extern uint8_t persist;             /* what seen_turns starts with */
extern uint8_t over;                /* the game has ended: every loop returns */
extern uint8_t stop;                /* the unit does no more */
extern uint8_t was_shot_at;         /* react() is at work */
extern uint8_t fired_at;            /* somebody could fire at the unit in its last move */

extern uint8_t cur;                 /* the unit that acts: its id, record, place */
extern unit_t *me;
extern pos_t at;
extern uint8_t backwards;
extern pos_t dest;
extern uint8_t dest_id, dest_tile;  /* what the map has there, the ground there */
extern uint8_t step_ap, step_more;
extern unit_t *victim;
extern uint8_t ap_left;             /* after the action that can_pay() allowed */
extern uint8_t ap_spent;
extern uint8_t damage;
extern uint8_t scored;

extern weapon_t *arm;               /* for aim_set() and fire() */
extern uint8_t arm_type;
extern uint8_t auto_skill, auto_cost, aim_skill, aim_cost, snap_skill, snap_cost, throw_skill, throw_cost;
extern uint16_t aim_row, aim_col;   /* where the shot goes, in pixels of the map */
extern uint16_t shot_row, shot_col; /* where it is, and from where it goes */
extern pos_t blast_at;              /* a blast */
extern uint8_t blast;

/* Results of step_check(). */
#define STEP_FIGHT   0
#define STEP_WALL    1
#define STEP_NO_AP   2
#define STEP_BLOCKED 3
#define STEP_BULKY   4
#define STEP_FREE    5

/* --- main memory: world.c ------------------------------------------------ */

extern const uint16_t row_starts[ROWS];             /* where each row is in the map */
#define MAP(p) (the_map + row_starts[(p).row] + (p).col)
#define SAME(a, b) ((a).row == (b).row && (a).col == (b).col)
#define UNIT(id) (units + (uint8_t)((id) - UNIT_ID))
#define PLACE(id) (places + (uint8_t)((id) - UNIT_ID))
#define WEAPON(type) (weapons + (uint8_t)((type) - THING_ID))
#define THING(n) (things + (uint8_t)((n) - 1))

uint8_t part(uint8_t a, uint8_t b);                 /* a / b, rounded */
uint8_t above_most(uint8_t a, uint8_t b);           /* a + b, 255 at most */
uint8_t chance(uint8_t limit);                      /* 0 to limit - 1 */
uint8_t blocked(uint8_t flag);                      /* the line from line_a to line_b */
extern pos_t line_a, line_b;
uint8_t distance(void);                             /* from line_a to line_b */
uint8_t aspect(uint8_t facing);                     /* the side of line_a that line_b is on: 0 front */
void line_start(uint16_t row, uint16_t col, uint16_t to_row, uint16_t to_col);
void line_step(void);
extern int16_t line_row, line_col;
extern uint16_t line_long;                          /* twice the distance so far, about */
void sights_find(uint8_t who, uint8_t except);      /* who: bit 0 side 0, bit 1 side 1 */
extern pos_t sight_end;                             /* where the last line of sight went to */
void spot(void);                                    /* what `me` sees comes into the map */
#define look() (sights_find(2 - side, 1), spot())
void units_hide(uint8_t which);
void units_show(void);
void units_find(void);                              /* places[] from the map */
void place_set(void);
void items_at(pos_t p);
void items_of(uint8_t id);
item_t *item_of_type(uint8_t type);
uint8_t item_top(pos_t p);                          /* the largest thing there, or 0 */
uint8_t ground_at(pos_t p);
uint8_t shares(void);                               /* a friend is in the same place */
uint8_t can_pay(uint8_t ap);
void take(uint8_t id);                              /* id becomes `me` */
void side_look(void);                               /* everybody of the side looks */
void body_set(uint8_t id);                          /* the picture of a unit */
uint8_t compass(uint8_t direction);                 /* `dest` is one step from `at`: 0 outside */
void neighbours(pos_t from, pos_t to);              /* nearby[]: the places around `from`, best first */
extern sight_t nearby[8];
extern uint8_t from_col;                            /* the column that the last distance began from */
void near_sort(void);
void ends_check(void);
void show(void);                                    /* the map changed: the player sees it */
void cover(void);                                   /* the player sees nothing */
void burden_set(void);
uint8_t thing_add(uint8_t type, uint8_t owner);     /* at dest. Its number, or 0 */
extern uint8_t burden_weight, burden_bulk;
void burden_add(void);

/* --- bank rules ---------------------------------------------------------- */

extern uint8_t level_players, level;
void game_level(void);
extern uint8_t equip_list[10], equip_n;
void equip_start(void);
void armour_buy(uint8_t n);
uint8_t price_of(uint8_t type);
uint8_t thing_buy(uint8_t type);
uint8_t thing_sell(uint8_t type);
uint8_t deploys(uint8_t id);
uint8_t deploy(void);
void deploy_end(void);
void game_begin(void);
void turn_arrivals(void);
void turn_start(void);
void side_start(void);
void side_end(void);                /* side is then the next one; 0 ends the turn */

void act_start(void);               /* `me` starts to act: panic */
void step_check(void);              /* the result is in step_result */
extern uint8_t step_result;
void unit_step(void);                    /* moves to dest */
void step_on(void);                 /* the same with no special rules */
void step_undo(void);
void step_note(void);               /* where step_undo() goes back to */
void turn_by(uint8_t clockwise);
extern uint8_t turned;              /* 0: it has too few points */
void door_use(void);
void door_lock(void);
void fight(void);                   /* close combat with `victim` */
void smash(void);                   /* close combat with the terrain at dest */
void react(void);                   /* enemies fire at `me` in its move */

void aim_set(void);                 /* what `me` can do with its weapon */
uint8_t shot_pixel(void);
void fire(void);                    /* one shot: shot_ap, shot_skill */
extern uint8_t shot_ap, shot_skill, shot_n;
void burst_aim(void);
void burst(void);                   /* shot_n shots between two places */
extern uint16_t burst_row, burst_col;
void hurl(void);                    /* throws it to the place in `aim_*` */
void explode(void);
void damage_roll(void);             /* half of `damage`, and up to all of it more */
void damage_ground(void);           /* `damage` at dest: the new ground is in dest_tile */
void wreck_score(void);
void blasts_clear(void);            /* what burns because of that */
void blasts_run(void);
void armour_stops(void);            /* `damage` from `at` to `victim`, less its armour */
extern uint8_t armour_side;
void hurt(void);
void reload(item_t *with);
void fuse_set(uint8_t n);
void noise(pos_t p);
uint8_t hides(void);
void hold(uint8_t n);               /* n of items[], from 1; 0 nothing */
void drop(uint8_t hide);            /* hide: it is under the ground's own picture */
extern uint8_t fight_chance, fight_from;
uint8_t pick(uint8_t n);            /* 0 done, 1 too heavy, 2 too large, 3 done and no more */

/* --- bank ai ------------------------------------------------------------- */

void ai_turn(void);
void ai_react(void);

/* The special rules of a scenario (special.c). */
uint8_t special_step(void);         /* 1: the step is done */
void special_end(void);
uint8_t special_menu(void);         /* the unit can open what is at dest */
void special_action(void);

/* --- what the rules ask for ---------------------------------------------- */

#define SOUND_KEY     1
#define SOUND_TAKE    2
#define SOUND_STEP    3
#define SOUND_TURN    4
#define SOUND_SELECT  5
#define SOUND_DEPLOY  6
#define SOUND_SPOT    7
#define SOUND_BANG_1  8
#define SOUND_HIT     9
#define SOUND_DEATH   10
#define SOUND_ERROR   11
#define SOUND_DEATH_1 12
#define SOUND_SHOT    13

void ask_sound(uint8_t n);
void ask_view(void);                    /* the map changed */
void ask_cover(void);
void ask_look_at(pos_t p);              /* the view goes to p */
void ask_message(uint8_t text);         /* a line of the core's messages */
void ask_panel(void);                   /* the points or the unit changed */
void ask_pause(void);
void ask_walk(pos_t from, uint8_t before);  /* `me` has moved */
void ask_panic(void);
void ask_smash(void);                   /* at dest */
void ask_fight(uint8_t hit);
void ask_wound(void);                   /* `victim` at dest loses `damage` */
void ask_death(void);                   /* and is dead */
void ask_shot(void);                    /* a shot starts at shot_*, goes on, ends */
void ask_shot_at(void);
void ask_shot_end(void);
void ask_impact(void);                  /* it hits dest */
void ask_blast(void);                   /* at blast_at */
void ask_animation(uint8_t tile, uint8_t colour, uint8_t n);
void ask_landed(uint8_t caught);        /* a throw ends at dest */
void ask_react(void);                   /* a person may fire with `me` */
void ask_react_end(void);
void ask_ai_react(void);                /* ai_react(), in its bank */
uint8_t random_byte(void);

#endif
