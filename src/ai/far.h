/* The rules that are in another bank, for the bank of the computer's player. */
#ifndef FAR_H
#define FAR_H
#if !defined(HOST) && !defined(FLAT)
#include "../game.h"
#define step_check()  FAR(step_check, BANK_RULES)
#define unit_step()        FAR(unit_step, BANK_RULES)
#define act_start()   FAR(act_start, BANK_RULES)
#define door_use()    FAR(door_use, BANK_RULES)
#define smash()       FAR(smash, BANK_RULES)
#define fight()       FAR(fight, BANK_RULES)
#define step_undo()   FAR(step_undo, BANK_RULES)
#define aim_set()     FAR(aim_set, BANK_RULES)
#define fire()        FAR(fire, BANK_RULES)
#define blasts_clear() FAR(blasts_clear, BANK_RULES)
#define turn_by(n)    sp_far16_u8((sp_far16_u8_fn_t)turn_by, n, SP_BANK16(BANK_RULES))
#define reload(t)     sp_far16_ptr((sp_far16_ptr_fn_t)reload, t, SP_BANK16(BANK_RULES))
#endif
#endif
