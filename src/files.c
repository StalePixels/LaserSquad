/* The files on the card: the scenarios on the original tapes, our own pictures
 * at the end of the NEX, and the saved game.
 *
 * A file call needs the ROM in MMU0 and MMU1 and the system variables in MMU2.
 * In play the scenario is there. rom_in() and rom_out() change them. */
#include <errno.h>
#include <string.h>
#include <arch/zxn.h>
#include <arch/zxn/esxdos.h>

#include "game.h"
#include "own.h"

volatile uint8_t quiet;             /* 1: the interrupt only counts */

static void rom_in(void)
{
    quiet = 1;
    ZXN_NEXTREG(REG_MMU0, 255);
    ZXN_NEXTREG(REG_MMU1, 255);
    ZXN_NEXTREG(REG_MMU2, PAGE_TEXT);
    ZXN_NEXTREG(REG_MMU3, PAGE_TILES);
}

static void rom_out(void)
{
    ZXN_NEXTREG(REG_MMU0, PAGE_SCENARIO);
    ZXN_NEXTREG(REG_MMU1, PAGE_SCENARIO_1);
    ZXN_NEXTREG(REG_MMU2, PAGE_SCENARIO_2);
    quiet = 0;
}

/* --- our own pictures ---------------------------------------------------------- *
 *
 * tools/tiles.py says what is in them: a palette, a table, the scenarios. After
 * them come the pictures for effects. All of it ends where SPO/OGE's data starts. */

static uint8_t own_read(uint32_t at, uint8_t page, uint16_t size)
{
    uint16_t n;

    if (sp_nex_data_seek(at - OWN_SIZE))
        return 1;
    for (; size; size -= n, ++page) {
        n = size > 8192 ? 8192 : size;
        window(page);
        if (sp_nex_data_read(WINDOW, n) != n)
            return 1;
    }
    return 0;
}

void files_start(void)
{
    uint8_t i;

    own_read(0, PAGE_NAMES, 512);
    /* the colours of the map, and of the sprites */
    for (i = 0; i != 2; ++i) {
        const uint8_t *p = WINDOW;
        uint16_t n;

        ZXN_NEXTREGA(REG_PALETTE_CONTROL, i ? 0x20 : 0x50);     /* sprites first, Layer 2 second */
        ZXN_NEXTREG(REG_PALETTE_INDEX, 0);
        for (n = 512; n; --n)
            ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *p++);
    }
    own_read(OWN_EFFECTS, PAGE_EFFECTS, OWN_SIZE - OWN_EFFECTS);
    load_group(GROUP_CORE);
    /* the texts go after the scenario */
    window(PAGE_CORE);
    ZXN_NEXTREG(REG_MMU2, PAGE_SCENARIO_2);
    memcpy((void *)CORE_AT, WINDOW, CORE_SIZE);
    rom_out();
}

/* --- a scenario ------------------------------------------------------------------- */

static uint8_t pictures_load(uint8_t n)
{
    uint32_t at;
    uint8_t *p, count;

    if (own_read(512 + 3 * (n - 1), PAGE_NAMES, 3))
        return 1;
    p = WINDOW;
    at = (uint32_t)p[2] << 16 | (uint16_t)(p[1] << 8 | p[0]);
    if (own_read(at, PAGE_NAMES, 513))
        return 1;
    count = *WINDOW;
    return own_read(at + 1 + 2 * count, PAGE_PICTURES, (uint16_t)count << 8);
}

static uint8_t region_load(uint8_t n)
{
    uint8_t r;

    rom_in();
    r = load_group(GROUP_S1 + n - 1) || pictures_load(n);
    rom_out();
    if (r)
        return 1;
    scenario = n;
    FAR(view_load, BANK_VIEW);
    return 0;
}

uint8_t scenario_load(uint8_t n)
{
    return region_load(n);
}

/* --- the saved game ------------------------------------------------------------------ *
 *
 * A head, then the scenario as it is in memory. The game goes on before the
 * next turn, as with the tape of the original. */

static const char save_name[] = "LaserSquad.sav";

typedef struct {
    char mark[4];
    uint8_t scenario, persist;
    uint16_t sum;
} save_t;

static save_t head;

static uint16_t sum_of(void)
{
    uint16_t n = SCENARIO_SIZE, s = 0;
    const uint8_t *p = (const uint8_t *)0;

    for (; n; --n)
        s = (s << 1 | s >> 15) + *p++;
    return s;
}

uint8_t game_save(void)
{
    uint8_t f, i, bad = 1;
    uint16_t n, left;

    memcpy(head.mark, "LSQ1", 4);
    head.scenario = scenario;
    head.persist = persist;
    head.sum = sum_of();
    rom_in();
    errno = 0;
    f = esx_f_open(save_name, ESX_MODE_W | ESX_MODE_OPEN_CREAT_TRUNC);
    if (f != 0xFF && !errno) {
        bad = esx_f_write(f, &head, sizeof(head)) != sizeof(head);
        for (i = 0, left = SCENARIO_SIZE; left && !bad; ++i, left -= n) {
            n = left > 8192 ? 8192 : left;
            window(PAGE_SCENARIO + i);
            bad = esx_f_write(f, WINDOW, n) != n;
        }
        esx_f_close(f);
    }
    rom_out();
    return bad;
}

/* Reads the head, and with `whole` the scenario too. */
static uint8_t save_read(uint8_t whole)
{
    uint8_t f, i, bad = 1;
    uint16_t n, left;

    rom_in();
    errno = 0;
    f = esx_f_open(save_name, ESX_MODE_R | ESX_MODE_OPEN_EXIST);
    if (f != 0xFF && !errno) {
        bad = esx_f_read(f, &head, sizeof(head)) != sizeof(head) || memcmp(head.mark, "LSQ1", 4)
            || !head.scenario || head.scenario > 7;
        for (i = 0, left = SCENARIO_SIZE; left && !bad; ++i, left -= n) {
            n = left > 8192 ? 8192 : left;
            window((whole ? PAGE_SCENARIO : PAGE_PICTURES) + i);
            bad = esx_f_read(f, WINDOW, n) != n;
        }
        esx_f_close(f);
    }
    rom_out();
    return bad;
}

uint8_t game_check(void)
{
    uint8_t bad = save_read(0);

    /* the pictures were where the game went */
    rom_in();
    pictures_load(scenario);
    rom_out();
    FAR(view_load, BANK_VIEW);
    return bad;
}

uint8_t game_load(void)
{
    /* the pictures of the scenario first: they need its tiles from the tape */
    rom_in();
    head.scenario = 0;
    rom_out();
    if (save_read(0) || region_load(head.scenario) || save_read(1) || sum_of() != head.sum)
        return 1;
    persist = head.persist;
    computer = 0;
    units_find();
    side = 0;
    return 0;
}
