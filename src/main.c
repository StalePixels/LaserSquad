/* The start, the clock, and the course of a game. */
#include <stdint.h>
#include <arch/zxn.h>
#include <intrinsic.h>

#include "irq/irq.h"
#include "game.h"
#include "ai/ai.h"

volatile uint8_t ticks;
uint8_t arg[6];
uint16_t late;

static volatile uint8_t pictures;
static uint8_t vectors[32 + 31];

static void frame_interrupt(void)
{
    ++pictures;
    ++ticks;
    if (quiet)
        return;
    attributes_out();
    sound_frame();
}

void frame(void)
{
    static uint8_t last;
    uint8_t n = pictures;

    if (n != last)
        ++late;
    while (n == pictures)
        intrinsic_halt();
    last = pictures;
}

void frames(uint8_t n)
{
    while (n--)
        frame();
}

/* Equipment and places for one side. */
static void side_ready(void)
{
    if (side && one_player)
        return;
    FAR(ui_equip, BANK_UI);
    FAR(ui_deploy, BANK_UI);
}

/* A new game: 0 when the card fails. */
static uint8_t game_new(void)
{
    arg[0] = NOTICE_LOADING;
    FAR(ui_notice, BANK_UI);
    if (scenario_load(chosen))
        return 0;
    FAR(ui_controls, BANK_UI);
    FAR(ui_players, BANK_UI);
    side = 0;
    side_ready();
    units_find();
    units_hide(0);
    side = 1;
    side_ready();
    FAR(deploy_end, BANK_RULES);
    units_show();
    FAR(game_begin, BANK_RULES);
    side = 0;
    return 1;
}

static void side_play(void)
{
    view_t *v = views + side;

    FAR(side_start, BANK_RULES);
    view_at = v->at;
    cursor = v->cursor;
    if (computer) {
        FAR(view_open, BANK_VIEW);
        FAR(ui_frame, BANK_UI);
        FAR(ai_turn, BANK_AI);
        frames(40);
    } else {
        FAR(ui_turn, BANK_UI);
        FAR(view_open, BANK_VIEW);
        FAR(ui_frame, BANK_UI);
        FAR(ui_play, BANK_UI);
    }
    v = views + side;
    v->at = view_at;
    v->cursor = cursor;
    if (!over)
        FAR(side_end, BANK_RULES);
}

/* What the player asks for between two turns. Returns 0 when the game is left. */
static uint8_t between(void)
{
    for (;;) {
        FAR(ui_options, BANK_UI);
        switch (chosen) {
        case 0:
            return 1;
        case 1:
            FAR(ui_controls, BANK_UI);
            break;
        case 2:
            units_show();
            arg[0] = game_save() ? NOTICE_CARD : NOTICE_SAVED;
            FAR(ui_notice, BANK_UI);
            break;
        case 3:
            return 0;
        default:
            arg[0] = game_check() ? NOTICE_NO_GAME : NOTICE_GOOD;
            FAR(ui_notice, BANK_UI);
        }
    }
}

int main(void)
{
    intrinsic_di();
    ZXN_NEXTREG(REG_TURBO_MODE, 0x03);      /* 28 MHz */
    sp_far8(boot_run, SPO_PAGE_BOOT);
    files_start();
    sound_start();
    sp_irq_im2_on((void *)(((uint16_t)vectors + 31) & ~31), frame_interrupt);
    FAR(ui_start, BANK_UI);
    for (;;) {
        FAR(ui_scenario, BANK_UI);
        over = 0;
        if (chosen == 8) {
            if (game_load()) {
                arg[0] = NOTICE_NO_GAME;
                FAR(ui_notice, BANK_UI);
                continue;
            }
        } else if (!game_new()) {
            arg[0] = NOTICE_CARD;
            FAR(ui_notice, BANK_UI);
            continue;
        }
        while (!over) {
            if (!side && !between())
                break;
            FAR(turn_start, BANK_RULES);
            do
                side_play();
            while (side && !over);
        }
        if (over)
            FAR(ui_end, BANK_UI);
    }
}
