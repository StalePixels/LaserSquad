/* The rules on this computer: it reads a memory image, runs a list of commands
 * from the standard input, and writes the image after each `dump`. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../src/rules/rules.h"
#include "../../src/ai/ai.h"

uint8_t scenario_memory[65536];
#define M scenario_memory

static int verbose;
#define SAY(...) do { if (verbose) { printf(__VA_ARGS__); fputc('\n', stdout); } } while (0)

uint8_t random_byte(void)
{
    uint16_t p = M[0x5D9D] | M[0x5D9E] << 8;

    ++p;
    M[0x5D9D] = (uint8_t)p;
    M[0x5D9E] = p >> 8;
    return M[p] + M[0x5D9C];
}

void ask_sound(uint8_t n) { (void)n; }
void ask_view(void) { }
void ask_cover(void) { }
void ask_look_at(pos_t p) { (void)p; }
void ask_message(uint8_t text) { SAY("  message %02x", text); }
void ask_panel(void) { }
void ask_pause(void) { }
void ask_walk(pos_t from, uint8_t before) { (void)before; SAY("  %d walks %d,%d to %d,%d ap %d", cur, from.row, from.col, at.row, at.col, me->ap); }
void ask_panic(void) { SAY("  panic %d", cur); }
void ask_smash(void) { SAY("  smash %d,%d", dest.row, dest.col); }
void ask_fight(uint8_t hit) { SAY("  fight %d", hit); }
void ask_wound(void) { SAY("  wound %d", damage); }
void ask_death(void) { SAY("  death"); }
void ask_shot(void) { SAY("  %d fires at %d,%d ap %d", cur, aim_row >> 4, aim_col >> 4, me->ap); }
void ask_shot_at(void) { }
void ask_shot_end(void) { }
void ask_impact(void) { SAY("  hits %d,%d", dest.row, dest.col); }
void ask_blast(void) { SAY("  blast %d,%d power %d", blast_at.row, blast_at.col, blast); }
void ask_animation(uint8_t tile, uint8_t colour, uint8_t n) { (void)tile; (void)colour; (void)n; }
void ask_landed(uint8_t caught) { (void)caught; }
void ask_react(void) { covered = 0; SAY("  %d may react", cur); }     /* as the screen of ui_react() does */
void ask_react_end(void) { }
void ask_ai_react(void) { SAY("  %d reacts", cur); ai_react(); }

extern uint8_t winner, dodged[], dodged_n, note_ap, note_facing;
extern pos_t note_at;

/* Where each scenario keeps cover_ap and target. */
static const uint16_t covers[7] = { 0xBDDD, 0xBDCC, 0xBDE4, 0xBE3C, 0xBEA1, 0xBDE6, 0xBDE0 };
static const uint16_t targets[7] = { 0xBFD4, 0xBFC3, 0xBFDB, 0xC033, 0xC0A1, 0xBFDD, 0xBFD7 };

static void load(const char *name)
{
    FILE *f = fopen(name, "rb");
    int i;

    if (!f || fread(M, 1, 65536, f) != 65536)
        exit(2);
    fclose(f);
    for (i = 0; i != UNITS; ++i) {
        places[i].whose = M[0x5C50 + 4 * i];
        places[i].at.row = M[0x5C51 + 4 * i];
        places[i].at.col = M[0x5C52 + 4 * i];
        places[i].ground = M[0x5C53 + 4 * i];
    }
    persist = M[0x5DF8];
    winner = M[0x5DA0];
    dest.row = M[0x5D3A];
    dest.col = M[0x5D3B];
    under = M[0x5D23];
    step_more = M[0x5D1E];
    for (i = 0; i != 19; ++i)
        dodged[i] = M[0x5C3C + i];
    dodged_n = M[0x5D67] - 0x3C;
    note_at.row = M[0x5D40];
    note_at.col = M[0x5D41];
    note_ap = M[0x5D42];
    note_facing = M[0x5D43];
    for (sights_n = 0; sights_n != UNITS && M[0x5B97 + 3 * sights_n] != 255; ++sights_n) {
        sights[sights_n].at.row = M[0x5B97 + 3 * sights_n];
        sights[sights_n].at.col = M[0x5B98 + 3 * sights_n];
        sights[sights_n].id = M[0x5B99 + 3 * sights_n];
    }
    spotted_n = M[0x5D59];
    memcpy(spotted, M + 0x5CA0, UNITS);
}

static void dump(const char *name)
{
    FILE *f = fopen(name, "wb");
    int i;

    for (i = 0; i != UNITS; ++i) {
        M[0x5C50 + 4 * i] = places[i].whose;
        M[0x5C51 + 4 * i] = places[i].at.row;
        M[0x5C52 + 4 * i] = places[i].at.col;
        M[0x5C53 + 4 * i] = places[i].ground;
    }
    fwrite(M, 1, 65536, f);
    fclose(f);
}

static void select_unit(int id)
{
    take(id);
    at = PLACE(id)->at;
    line_a = at;
    computer = hidden = 0;
}

int main(void)
{
    char word[20], name[400];
    int a, b, c, d;

    while (scanf("%19s", word) == 1) {
        if (!strcmp(word, "verbose"))
            verbose = 1;
        else if (!strcmp(word, "load") && scanf("%399s %d", name, &a) == 2) {
            load(name);
            scenario = a;
            cover_ap = M[covers[a - 1]];
            target = M[targets[a - 1]];
            from_col = M[0xA54C];
            reserve = a == 7 ? M[0xB8A5] : 0;
            victim = (unit_t *)(M + (M[0x5D3C] | M[0x5D3D] << 8));
        } else if (!strcmp(word, "dump") && scanf("%399s", name) == 1)
            dump(name);
        else if (!strcmp(word, "begin"))
            game_begin();
        else if (!strcmp(word, "turn")) {
            SAY("turn");
            turn_start();
        } else if (!strcmp(word, "side"))
            side_start();
        else if (!strcmp(word, "side_ai")) {
            computer = 1;
            step_more = 255;
            ai_turn();
        } else if (!strcmp(word, "unit") && scanf("%d", &a) == 1) {
            select_unit(a);
        }
        else if (!strcmp(word, "end"))
            side_end();
        else if (!strcmp(word, "leave")) {
            if (shares())
                step_undo();
        } else if (!strcmp(word, "act") && scanf("%d", &a) == 1) {
            select_unit(a);
            stop = 0;
            act_start();
        } else if (!strcmp(word, "clockwise") && scanf("%d", &a) == 1)
            turn_by(a);
        else if (!strcmp(word, "move") && scanf("%d", &a) == 1) {
            backwards = a;
            if (compass(a ? (me->facing + 4) & 7 : me->facing)) {
                step_check();
                if (step_result == STEP_FREE)
                    unit_step();
                else if (!backwards && step_result == STEP_FIGHT)
                    fight();
                else if (!backwards && step_result == STEP_WALL)
                    smash();
            }
        } else if (!strcmp(word, "fire") && scanf("%d %d %d", &a, &b, &c) == 3) {
            aim_set();
            aim_row = b;
            aim_col = c;
            shot_row = at.row * 16 + 8;
            shot_col = at.col * 16 + 8;
            shot_ap = a == 0 ? auto_cost : a == 1 ? snap_cost : aim_cost;
            shot_skill = a == 0 ? auto_skill : a == 1 ? snap_skill : aim_skill;
            fire();
        } else if (!strcmp(word, "throw") && scanf("%d %d", &a, &b) == 2) {
            aim_set();
            aim_row = a;
            aim_col = b;
            shot_row = at.row * 16 + 8;
            shot_col = at.col * 16 + 8;
            hurl();
        } else if (!strcmp(word, "burst") && scanf("%d %d %d %d", &a, &b, &c, &d) == 4) {
            aim_set();
            shot_row = at.row * 16 + 8;
            shot_col = at.col * 16 + 8;
            shot_skill = auto_skill;
            aim_row = b;
            aim_col = c;
            burst_aim();
            c = aim_col;
            burst_row = aim_row;
            aim_row = b;
            aim_col = d;
            burst_aim();
            b = burst_row;
            burst_row = aim_row;
            burst_col = aim_col;
            aim_row = b;
            aim_col = c;
            shot_n = a;
            burst();
        } else if (!strcmp(word, "drop"))
            drop(0);
        else {
            fprintf(stderr, "what is %s?\n", word);
            return 3;
        }
        if (over) {
            SAY("over");
            break;
        }
    }
    printf("over %d\n", over);
    return 0;
}
