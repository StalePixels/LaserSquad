/* The rules that are in another bank, for bank ui. */
#ifndef UI_FAR_H
#define UI_FAR_H

#define RULE(f)      FAR(f, BANK_RULES)
#define RULE_U8(f, n) ((uint8_t)(uint16_t)sp_far16_u8((sp_far16_u8_fn_t)(f), n, SP_BANK16(BANK_RULES)))

#define game_level()     RULE(game_level)
#define equip_start()    RULE(equip_start)
#define armour_buy(n)    RULE_U8(armour_buy, n)
#define price_of(n)      RULE_U8(price_of, n)
#define thing_buy(n)     RULE_U8(thing_buy, n)
#define thing_sell(n)    RULE_U8(thing_sell, n)
#define deploys(n)       RULE_U8(deploys, n)
#define deploy()         ((uint8_t)(uint16_t)RULE(deploy))
#define act_start()      RULE(act_start)
#define step_check()     RULE(step_check)
#define unit_step()           RULE(unit_step)
#define step_undo()      RULE(step_undo)
#define turn_by(n)       RULE_U8(turn_by, n)
#define door_use()       RULE(door_use)
#define door_lock()      RULE(door_lock)
#define fight()          RULE(fight)
#define smash()          RULE(smash)
#define hold(n)          RULE_U8(hold, n)
#define pick(n)          RULE_U8(pick, n)
#define drop(n)          RULE_U8(drop, n)
#define hides()          ((uint8_t)(uint16_t)RULE(hides))
#define reload(t)        sp_far16_ptr((sp_far16_ptr_fn_t)(reload), t, SP_BANK16(BANK_RULES))
#define fuse_set(n)      RULE_U8(fuse_set, n)
#define special_menu()   ((uint8_t)(uint16_t)RULE(special_menu))
#define special_action() RULE(special_action)
#define aim_set()        RULE(aim_set)
#define fire()           RULE(fire)
#define burst_aim()      RULE(burst_aim)
#define burst()          RULE(burst)
#define hurl()           RULE(hurl)

#endif
