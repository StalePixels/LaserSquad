/* The rules with nothing around them, for the computer (HOST) and for the Z80
 * (FLAT): whole turns in which only the computer's side moves. The random numbers
 * come from a formula, so both must end with the same memory. */
#ifdef HOST
#include <stdio.h>
#include <stdlib.h>
uint8_t scenario_memory[65536];
#endif
#include "../../src/rules/rules.h"
#include "../../src/ai/ai.h"

static uint16_t seed = 0xACE1;

uint8_t random_byte(void)
{
    uint8_t bit = (uint8_t)seed & 1;

    seed >>= 1;
    if (bit)
        seed ^= 0xB400;
    return (uint8_t)seed ^ (uint8_t)(seed >> 8);
}

void ask_sound(uint8_t n) { (void)n; }
void ask_view(void) { }
void ask_cover(void) { }
void ask_look_at(pos_t p) { (void)p; }
void ask_message(uint8_t text) { (void)text; }
void ask_panel(void) { }
void ask_pause(void) { }
void ask_walk(pos_t from, uint8_t before) { (void)from; (void)before; }
void ask_panic(void) { }
void ask_smash(void) { }
void ask_fight(uint8_t hit) { (void)hit; }
void ask_wound(void) { }
void ask_death(void) { }
void ask_shot(void) { }
void ask_shot_at(void) { }
void ask_shot_end(void) { }
void ask_impact(void) { }
void ask_blast(void) { }
void ask_animation(uint8_t tile, uint8_t colour, uint8_t n) { (void)tile; (void)colour; (void)n; }
void ask_landed(uint8_t caught) { (void)caught; }
void ask_react(void) { covered = 0; }
void ask_react_end(void) { }
void ask_ai_react(void) { ai_react(); }

/* The player's units walk and fire a little too. */
static void player(void)
{
    uint8_t i, n;

    for (i = 0; i != UNITS && !over; ++i) {
        if (places[i].whose)
            continue;
        take(UNIT_ID + i);
        at = places[i].at;
        stop = was_shot_at = 0;
        act_start();
        for (n = 12; n && me->con && me->ap && !over; --n) {
            backwards = 0;
            switch (chance(5)) {
            case 0:
                turn_by(1);
                break;
            case 1:
                turn_by(0);
                break;
            case 2:
                if (me->held && me->ammo) {
                    aim_set();
                    compass(me->facing);
                    shot_row = ((uint16_t)at.row << 4) + 8;
                    shot_col = ((uint16_t)at.col << 4) + 8;
                    aim_row = shot_row + 3 * (((int16_t)dest.row - at.row) << 4);
                    aim_col = shot_col + 3 * (((int16_t)dest.col - at.col) << 4);
                    shot_ap = snap_cost;
                    shot_skill = snap_skill;
                    fire();
                }
                break;
            default:
                if (!compass(me->facing))
                    break;
                step_check();
                if (step_result == STEP_FREE)
                    unit_step();
            }
        }
        if (shares())
            step_undo();
    }
}

static void turns(uint8_t n)
{
    units_find();
    while (n-- && !over) {
        turn_start();
        do {
            side_start();
            if (computer)
                ai_turn();
            else
                player();
            if (!over)
                side_end();
        } while (side && !over);
    }
}

#ifdef HOST
int main(int argc, char **argv)
{
    FILE *f = fopen(argv[1], "rb");

    (void)argc;
    if (!f || fread(scenario_memory, 1, 65536, f) != 65536)
        return 2;
    fclose(f);
    scenario = atoi(argv[2]);
    persist = 5;
    turns(atoi(argv[3]));
    f = fopen(argv[4], "wb");
    fwrite(scenario_memory, 1, 65536, f);
    fclose(f);
    printf("%u\n", seed);
    return 0;
}
#else
/* z80.py stops the emulator here. */
void finished(void) __naked
{
__asm
    di
finished_loop:
    jr finished_loop
__endasm;
}

/* z80.py puts the scenario and the number of turns below the program. */
int main(void)
{
    scenario = *(uint8_t *)0x0100;
    persist = 5;
    turns(*(uint8_t *)0x0101);
    *(uint16_t *)0x0102 = seed;
    finished();
    return 0;
}
#endif
