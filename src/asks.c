/* What the rules ask for. In main memory: the rules call these from their banks. */
#include <stdint.h>
#include <z80.h>
#include "game.h"
#include "ai/ai.h"

/* What the player does not see makes no sound and takes no time. */
#define SEEN (!hidden && !covered)

uint8_t random_byte(void)
{
    static uint16_t seed = 0xACE1;
    uint8_t bit = (uint8_t)seed & 1;

    seed >>= 1;
    if (bit)
        seed ^= 0xB400;
    return (uint8_t)seed ^ (uint8_t)(seed >> 8) ^ ticks ^ ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_L);
}

void ask_sound(uint8_t n)
{
    if (!computer || SEEN)
        sound(n);
}

static uint8_t text_there;          /* the text of the covered view */

void ask_view(void)
{
    if (text_there) {
        text_there = 0;
        FAR(ui_uncover, BANK_UI);
    }
    FAR(view_draw, BANK_VIEW);
}

void ask_cover(void)
{
    FAR(view_hide, BANK_VIEW);
    arg[0] = 0x65;
    FAR(ui_message, BANK_UI);
    text_there = 1;
}

/* glide_to: the view with p in the middle, or as near as the map lets it. */
static void middle(pos_t p)
{
    glide_to.row = p.row < 5 ? 0 : p.row > ROWS - 6 ? ROWS - 11 : p.row - 5;
    glide_to.col = p.col < 5 ? 0 : p.col > COLUMNS - 6 ? COLUMNS - 11 : p.col - 5;
}

void ask_look_at(pos_t p)
{
    middle(p);
    if (SEEN) {
        glide_time = 16;
        FAR(view_glide, BANK_VIEW);
    } else
        view_at = glide_to;
    cursor.row = p.row - view_at.row;
    cursor.col = p.col - view_at.col;
}

void ask_message(uint8_t text)
{
    if (computer)
        return;
    arg[0] = text;
    FAR(ui_message, BANK_UI);
    if (text == 0x14 || text == 0x2D || text == 0x4E) {
        sound(SOUND_ERROR);
        ask_pause();
        ask_panel();
    }
}

void ask_panel(void)
{
    if (!computer)
        FAR(ui_panel, BANK_UI);
}

/* Until a key is down, and not much longer than two seconds. */
void ask_pause(void)
{
    uint8_t n = 130;

    frames(20);
    do {
        frame();
        keys_read();
    } while (!keys && --n);
}

void ask_walk(pos_t from, uint8_t before)
{
    (void)before;
    if (computer) {
        ask_look_at(at);
        return;
    }
    walk_from = from;
    middle(at);
    sound(SOUND_STEP);
    FAR(view_walk, BANK_VIEW);
    cursor.row = at.row - view_at.row;
    cursor.col = at.col - view_at.col;
}

void ask_panic(void)
{
    FAR(ui_panic, BANK_UI);
}

void ask_smash(void)
{
    sound(SOUND_HIT);
    FAR(fx_smash, BANK_VIEW);
}

void ask_fight(uint8_t hit)
{
    arg[0] = hit;
    FAR(ui_fight, BANK_UI);
    sound(SOUND_HIT);
    FAR(fx_smash, BANK_VIEW);
}

void ask_wound(void)
{
    FAR(fx_wound, BANK_VIEW);
}

void ask_death(void)
{
    sound(SOUND_DEATH_1);
    FAR(fx_death, BANK_VIEW);
}

void ask_shot(void)
{
    FAR(fx_shot, BANK_VIEW);
}

void ask_shot_at(void)
{
    static uint8_t n;

    if (++n & 7)
        return;
    FAR(fx_shot_at, BANK_VIEW);
}

void ask_shot_end(void)
{
    FAR(fx_shot_end, BANK_VIEW);
}

void ask_impact(void)
{
    sound(SOUND_BANG_1);
    FAR(fx_impact, BANK_VIEW);
}

void ask_blast(void)
{
    sound(SOUND_HIT);
    FAR(fx_blast, BANK_VIEW);
}

void ask_animation(uint8_t tile, uint8_t colour, uint8_t n)
{
    anim_tile = tile;
    anim_colour = colour;
    anim_n = n;
    FAR(fx_animation, BANK_VIEW);
}

void ask_landed(uint8_t caught)
{
    if (caught) {
        arg[0] = 0x51;
        arg[1] = caught;
        FAR(ui_caught, BANK_UI);
    }
    ask_look_at(dest);
    FAR(fx_smash, BANK_VIEW);
    ask_pause();
}

void ask_react(void)
{
    FAR(ui_react, BANK_UI);
}

void ask_react_end(void)
{
    FAR(ui_frame, BANK_UI);
    if (computer)
        return;
    ask_look_at(at);
    show();
}

void ask_ai_react(void)
{
    FAR(ai_react, BANK_AI);
}
