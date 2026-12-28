/* The beeper of the original, on the DAC.
 *
 * The original stops for each sound. Here the interrupt works out when the
 * speaker changes and makes a level of that for each video line. The copper
 * writes one level to the DAC on each line, so the game and its pictures go on.
 *
 * A sound is 10 bytes from the core: how many times, how many repeats in each,
 * then four pairs of a step and a length. A repeat has four half waves with
 * these lengths, and after the repeats each length changes by its step. */
#include <stdint.h>
#include <arch/zxn.h>

#include "copper/copper.h"
#include "irq/irq.h"
#include "game.h"

#define DAC_REG    0x2D         /* DACs A and D */
#define LINE_T     224          /* T-states of a 48K Spectrum in a line */
#define LINES_MAX  320
#define AHEAD      8            /* lines from the beam to the first new level */
#define WAVE_T     63           /* T-states for each 1 of a length */
#define EDGE_T     96           /* and for a change */

static struct {
    uint8_t times, repeats;
    uint8_t step[4], length[4];
} now;
static uint8_t repeat, half;
static volatile uint8_t idle = 1;

static uint8_t volts;           /* 1: the speaker is on */
static uint16_t edge;           /* T-states to the next change */
static uint8_t silent = 2;      /* frames of silence that the copper has: 2 is enough */

/* The copper's list: for each line a wait, and a move to the DAC with the
 * level in the last of its 4 bytes. It is in PAGE_COPPER, in MMU1. */
#define LIST ((uint8_t *)0x2000)
#define made ((uint8_t *)0x3000)    /* the levels of a frame, behind it */
static uint16_t lines;
static uint8_t whole = 0x80;    /* the level of a line in which nothing changes */

static uint16_t line_now(void)
{
    uint8_t high, low;

    /* the two bytes can change between two reads */
    do {
        high = ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H);
        low = ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_L);
    } while (high != ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H));
    return (uint16_t)(high & 1) << 8 | low;
}

/* --- the interrupt ------------------------------------------------------- */

static void next_edge(void)
{
    uint8_t i;

    if (idle) {
        edge = 0x7FFF;          /* 32767 T-states: half a frame. It comes back here */
        return;
    }
    if (half == 4) {
        half = 0;
        if (!--repeat) {
            if (!--now.times) {
                idle = 1;
                volts = 0;
                edge = 0x7FFF;
                return;
            }
            repeat = now.repeats;
            for (i = 0; i != 4; ++i)
                now.length[i] += now.step[i];
        }
    }
    volts ^= 1;
    i = now.length[half++];
    edge = (i ? i * WAVE_T : 256 * WAVE_T) + EDGE_T;
}

static uint8_t *make_to;
static uint16_t make_count;

/* A line in which the speaker changes. */
static uint8_t line_split(void)
{
    uint8_t room = LINE_T, on = 0;

    while (edge <= room) {
        if (volts)
            on += (uint8_t)edge;
        room -= (uint8_t)edge;
        next_edge();
    }
    edge -= room;
    if (volts)
        on += room;
    whole = volts ? 0x80 + LINE_T / 2 : 0x80;
    return 0x80 + (on >> 1);    /* 0x80 is silence */
}

/* The levels of make_count lines, to make_to. */
static void levels_make(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld bc,(_make_count)
    ld de,(_make_to)
    ld hl,(_edge)
levels_line:
    ld a,LINE_T
    inc h
    dec h
    jr nz,levels_whole
    cp l
    jr nc,levels_split
levels_whole:
    neg
    add a,l
    ld l,a
    jr c,levels_store
    dec h
levels_store:
    ld a,(_whole)
levels_next:
    ld (de),a
    inc de
    dec bc
    ld a,b
    or c
    jr nz,levels_line
    ld (_edge),hl
    ld (_make_to),de
    ret
levels_split:
    ld (_edge),hl
    push bc
    push de
    call _line_split
    ld a,l
    pop de
    pop bc
    ld hl,(_edge)
    jr levels_next
__endasm;
}
/* The same in C:
static void levels_make(void)
{
    for (; make_count; --make_count, ++make_to)
        if (edge > LINE_T) {
            edge -= LINE_T;
            *make_to = whole;
        } else
            *make_to = line_split();
}
 */

static uint8_t *send_to;
static uint16_t send_count;

/* Puts send_count levels from `from` in the list at send_to, and sends these
 * lines of it to the copper, from the place that is set. */
static void levels_send(const uint8_t *from) __naked __z88dk_fastcall __preserves_regs(iyl,iyh)
{
    (void)from;
__asm
    ld bc,0x243B
    ld a,0x60                 ; the copper data, with a step after each byte
    out (c),a
    inc b
    ld de,(_send_count)
    ld a,d
    or e
    ret z
    push de
    ld de,(_send_to)
    ex (sp),hl                ; hl: the count, then the source on the stack
    ex de,hl                  ; de: the count, hl: the list
levels_out:
    ex (sp),hl
    ld a,(hl)
    inc hl
    ex (sp),hl
    outinb
    outinb
    outinb
    ld (hl),a
    outinb
    dec de
    ld a,d
    or e
    jr nz,levels_out
    pop hl
    ret
__endasm;
}
/* The same in C:
static void levels_send(const uint8_t *from)
{
    uint16_t n;
    uint8_t i;

    for (n = send_count; n; --n) {
        send_to[3] = *from++;
        for (i = 4; i; --i)
            ZXN_NEXTREGA(REG_COPPER_DATA, *send_to++);
    }
}
 */

static void send_from(uint16_t line, uint16_t n, const uint8_t *from)
{
    uint16_t at = line << 2;

    ZXN_NEXTREGA(REG_COPPER_CONTROL_H, 0xC0 | (uint8_t)(at >> 8));
    ZXN_NEXTREGA(REG_COPPER_CONTROL_L, (uint8_t)at);
    send_to = LIST + at;
    send_count = n;
    levels_send(from);
}

void sound_frame(void)
{
    uint16_t line;
    uint8_t slot1;

    if (idle) {
        if (silent == 2)
            return;
        ++silent;
        edge = 0x7FFF;
        whole = 0x80;
    } else
        silent = 0;
    slot1 = ZXN_READ_REG(REG_MMU1);
    ZXN_NEXTREG(REG_MMU1, PAGE_COPPER);
    make_to = made;
    make_count = lines;
    levels_make();
    line = line_now() + AHEAD;
    if (line >= lines)
        line = 0;
    send_from(line, lines - line, made);
    if (line)
        send_from(0, line, made + (lines - line));
    ZXN_NEXTREGA(REG_MMU1, slot1);
}

void sound_start(void)
{
    uint16_t *pair = (uint16_t *)LIST;
    uint16_t n, last = 0;

    sp_scanline_wait(1);
    for (;;) {
        n = line_now();
        if (n < last)
            break;
        last = n;
    }
    lines = last + 1;
    if (lines > LINES_MAX)
        lines = LINES_MAX;
    ZXN_WRITE_REG(REG_PERIPHERAL_3, ZXN_READ_REG(REG_PERIPHERAL_3) | 0x08);
    sp_copper_mode(SP_COPPER_STOP);
    ZXN_NEXTREG(REG_MMU1, PAGE_COPPER);
    for (n = 0; n != lines; ++n, pair += 2) {
        pair[0] = SP_COPPER_WAIT(n, 0);
        pair[1] = SP_COPPER_MOVE(DAC_REG, 0x80);
    }
    sp_copper_load(0, (uint16_t *)LIST, lines << 1);
    n = SP_COPPER_HALT;
    sp_copper_load(lines << 1, &n, 1);
    ZXN_NEXTREG(REG_MMU1, PAGE_SCENARIO_1);
    edge = 0x7FFF;
    sp_copper_mode(SP_COPPER_FRAME);
}

/* --- the sounds ---------------------------------------------------------- */

void sound(uint8_t n)
{
    static const uint8_t shot[10] = { 30, 1, 2, 2, 3, 3, 2, 4, 3, 2 };     /* a shot: ours */
    const uint8_t *p = n == SOUND_SHOT ? shot : CORE(0xB531) + n * 10;
    uint8_t i;

    idle = 1;
    now.times = *p++;
    now.repeats = repeat = *p++;
    for (i = 0; i != 4; ++i) {
        now.step[i] = *p++;
        now.length[i] = *p++;
    }
    half = 0;
    edge = 1;
    idle = 0;
}

uint8_t sounding(void)
{
    return !idle;
}
