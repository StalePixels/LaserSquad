/* The aim of a shot, what a unit is like, and the whole map. */
#include "ui.h"
#include "far.h"

/* --- the panel of a weapon ---------------------------------------------------------- */

static void skill_show(uint8_t row, uint8_t skill, uint8_t cost)
{
    text_at(row, 24);
    if (cost) {
        percent(row, 24, skill);
        count_big(row, 29, cost, 0x46);
    } else
        say_big(0x4D);
}

static void weapon_show(void)
{
    panel_clear();
    label_big(0, 24, arm_type);
    say_big(0x4C);
    count_big(4, 28, me->ap, 0x46);
    count_big(6, 28, me->ammo, 0x46);
    skill_show(10, auto_skill, auto_cost);
    skill_show(14, snap_skill, snap_cost);
    skill_show(18, aim_skill, aim_cost);
    skill_show(22, throw_skill, throw_cost);
}

/* --- the cross ------------------------------------------------------------------------- */

static void cross_show(uint8_t on)
{
    arg[0] = on;
    VIEW(fx_cross);
}

static void view_slide(int8_t rows, int8_t cols)
{
    glide_to = view_at;
    if (rows < 0 ? view_at.row : view_at.row != ROWS - 11)
        glide_to.row += rows;
    if (cols < 0 ? view_at.col : view_at.col != COLUMNS - 11)
        glide_to.col += cols;
    if (SAME(glide_to, view_at))
        return;
    glide_time = 3;
    VIEW(view_glide);
}

/* It moves faster while a key stays down. Until fire. */
static void cross_move(void)
{
    uint8_t speed = 0, n, k;
    int16_t top, left;

    keys_wait_off();
    waits = WAITS_CROSS;
    for (;;) {
        cross_show(1);
        frame();
        keys_read();
        k = keys;
        if (k & KEY_FIRE)
            break;
        if (!k) {
            speed = 0;
            continue;
        }
        if (speed != 40)
            ++speed;
        n = 1 + speed / 14;
        if (speed < 8 && speed & 1)
            continue;
        if (k & KEY_UP)
            cross_row -= n;
        if (k & KEY_DOWN)
            cross_row += n;
        if (k & KEY_RIGHT)
            cross_col += n;
        if (k & KEY_LEFT)
            cross_col -= n;
        top = view_at.row << 4;
        left = view_at.col << 4;
        if (cross_row < top) {
            view_slide(-1, 0);
            cross_row = view_at.row << 4;
        } else if (cross_row > top + 175) {
            view_slide(1, 0);
            cross_row = (view_at.row << 4) + 175;
        }
        left = view_at.col << 4;
        if (cross_col < left) {
            view_slide(0, -1);
            cross_col = view_at.col << 4;
        } else if (cross_col > left + 175) {
            view_slide(0, 1);
            cross_col = (view_at.col << 4) + 175;
        }
    }
    waits = WAITS_NOT;
    sound(SOUND_KEY);
}

static uint8_t on_self(void)
{
    return (uint8_t)(cross_row >> 4) == at.row && (uint8_t)(cross_col >> 4) == at.col;
}

/* Is the cross in front of the unit? If not, it says so. */
static uint8_t in_front(void)
{
    line_a = at;
    line_b.row = cross_row >> 4;
    line_b.col = cross_col >> 4;
    if (!aspect(me->facing))
        return 1;
    arg[0] = 0x67;
    ui_message();
    sound(SOUND_ERROR);
    ask_pause();
    weapon_show();
    return 0;
}

static void aim_here(void)
{
    aim_row = cross_row;
    aim_col = cross_col;
}

static void plan_show(void)
{
    planned = 1;
    VIEW(view_draw);
}

/* --- the shots ---------------------------------------------------------------------------- */

static void burst_start(void)
{
    uint8_t most;
    uint16_t row, col;

    if (me->ap < (uint8_t)(3 * auto_cost)) {
        arg[0] = 0x14;
        ui_message();
        sound(SOUND_ERROR);
        ask_pause();
        return;
    }
    if (!me->ammo) {
        ask_message(0x4E);
        return;
    }
    shot_skill = auto_skill;
    aim_here();
    burst_aim();
    row = aim_row;
    col = aim_col;
    panel_clear();
    say_big(0x4F);
    do
        cross_move();
    while (on_self());
    if (!in_front())
        return;
    aim_here();
    burst_aim();
    burst_row = aim_row;
    burst_col = aim_col;
    aim_row = row;
    aim_col = col;
    panel_clear();
    say_big(0x50);
    most = me->ap / auto_cost;
    shot_n = number_choose(5, 26, 3, most);
    cross_show(0);
    burst();
}

#define AIM_AUTO  0
#define AIM_SNAP  1
#define AIM_AIM   2
#define AIM_THROW 3
#define AIM_INFO  4
#define AIM_END   5
#define AIM_BACK  6

/* Until the player leaves it, or the unit can do no more. */
void aim(void)
{
    uint8_t id;
    pos_t p;

    aim_set();
    cross_row = shot_row = ((uint16_t)at.row << 4) + 8;
    cross_col = shot_col = ((uint16_t)at.col << 4) + 8;
    ask_look_at(at);
    plan_show();
    weapon_show();
    for (;;) {
        cross_move();
        if (!on_self() && !in_front())
            continue;
        menu_start();
        p.row = cross_row >> 4;
        p.col = cross_col >> 4;
        if (!on_self()) {
            if (auto_cost) {
                say(0x47);
                menu_add(AIM_AUTO);
            }
            if (snap_cost) {
                say(0x48);
                menu_add(AIM_SNAP);
            }
            if (aim_cost) {
                say(0x49);
                menu_add(AIM_AIM);
            }
            if (throw_cost) {
                say(0x4A);
                menu_add(AIM_THROW);
            }
        }
        id = *MAP(p);
        if (id >= UNIT_ID) {
            say_big(8);
            menu_add(AIM_INFO);
        }
        say_big(0x4B);
        menu_add(AIM_END);
        menu_add(AIM_BACK);
        id = menu_choose();
        aim_here();
        shot_row = ((uint16_t)at.row << 4) + 8;
        shot_col = ((uint16_t)at.col << 4) + 8;
        cross_show(0);
        switch (id) {
        case AIM_AUTO:
            burst_start();
            break;
        case AIM_SNAP:
            shot_ap = snap_cost;
            shot_skill = snap_skill;
            fire();
            break;
        case AIM_AIM:
            shot_ap = aim_cost;
            shot_skill = aim_skill;
            fire();
            break;
        case AIM_THROW:
            hurl();
            if (!stop)
                id = AIM_END;
            break;
        case AIM_INFO:
            info(*MAP(p));
        }
        if (id == AIM_END || !me->con || over)
            break;
        plan_show();
        weapon_show();
    }
    cross_show(0);
    planned = 0;
    if (over)
        return;
    ask_look_at(at);
    show();
}

/* An enemy moved in front of a unit of the player, that may fire now. */
void *ui_react(void)
{
    ui_frame();
    panel_clear();
    say(0x19);
    label_big(4, 24, cur);
    say(0x1A);
    sound(SOUND_SPOT);
    show();
    pause_key();
    if (me->held)
        aim();
    return 0;
}

/* --- what a unit is like ---------------------------------------------------------------------- */

static void bar_pair(uint8_t row, uint8_t n, uint8_t most)
{
    count_big(row, 13, n, 0x46);
    arg[0] = row;
    arg[1] = n;
    arg[2] = most;
    VIEW(view_bar);
}

void info(uint8_t id)
{
    unit_t *u = UNIT(id);
    uint8_t plan = planned, facing = u->facing, keep = cur;
    unit_t *who = me;

    planned = 0;
    VIEW(view_page);
    cls();
    say_big(0x46);
    label_big(2, 0, id);
    take(id);
    me->facing = 4;
    body_set(id);
    box_clear(3, 21, 2, 2);
    arg[0] = 3;
    arg[1] = 21;
    arg[2] = id;
    VIEW(view_picture);
    me->facing = facing;
    body_set(id);
    take(keep);
    me = who;
    count_big(6, 21, u->armour[0], 0x46);
    count_big(3, 17, u->armour[1], 0x46);
    count_big(0, 21, u->armour[2], 0x46);
    count_big(3, 24, u->armour[3], 0x46);
    count_small(6, 14, u->armour_ap, 0x46);
    bar_pair(8, u->shooting, u->shooting);
    bar_pair(10, u->fighting, u->fighting);
    bar_pair(12, u->agility, u->agility);
    bar_pair(14, u->strength, u->strength);
    bar_pair(16, u->con, u->con_full);
    bar_pair(18, u->ap, u->ap_base);
    bar_pair(20, u->morale, u->morale_full);
    bar_pair(22, u->stamina, u->stamina_full);
    pause_key();
    VIEW(view_open);
    ui_frame();
    if (plan)
        planned = 1;
}

/* --- the whole map ---------------------------------------------------------------------------------- */

void scan(void)
{
    VIEW(view_page);
    cls();
    say_big(0x45);
    label(21, 3, SIDE_ID);
    label(22, 3, SIDE_ID_2);
    VIEW(view_scanner);
    pause_key();
    VIEW(view_open);
    ui_frame();
}
