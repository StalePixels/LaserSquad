/* What the rules share with the other banks. rules.h describes it. */
#include "rules.h"

uint8_t step_result, turned, fired_at;
uint8_t fight_chance, fight_from;
pos_t blast_at;
uint8_t blast;
weapon_t *arm;
uint8_t arm_type;
uint8_t auto_skill, auto_cost, aim_skill, aim_cost, snap_skill, snap_cost, throw_skill, throw_cost;
uint16_t aim_row, aim_col, shot_row, shot_col, burst_row, burst_col;
uint8_t shot_ap, shot_skill, shot_n;
uint8_t equip_list[10], equip_n;
uint8_t level_players, level;
