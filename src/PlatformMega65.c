#include "PlatformMega65.h"
#include <stddef.h>
#include <string.h>
#include <stdint.h>

/* Raw accesses are used only by the banking helpers below.  All other code
 * must use PEEK()/POKE(), which make sure the I/O page is visible. */
#define RAW_PEEK(X) (*(volatile uint8_t*)(uint16_t)(X))
#define RAW_POKE(X, Y) (*(volatile uint8_t*)(uint16_t)(X)) = (uint8_t)(Y)

#if defined(__OSCAR64_BUILD__)
#include <c64/kernalio.h>
/* oscar64's MEGA65 target does not ship mega65-libc.  Provide the small
 * subset of its API that this port uses.  Extended RAM is reached through
 * the MEGA65 DMA controller, and file I/O goes through the C64-compatible
 * Kernal wrappers in oscar64's stdio. */
#define POKE(X, Y) RAW_POKE(X, Y)
#define PEEK(X) RAW_PEEK(X)

struct m65_dma_list {
    uint8_t option_0b;
    uint8_t option_80;
    uint8_t source_mb;
    uint8_t option_81;
    uint8_t dest_mb;
    uint8_t option_85;
    uint8_t dest_skip;
    uint8_t end_of_options;
    uint8_t command;
    uint16_t count;
    uint16_t source_addr;
    uint8_t source_bank;
    uint16_t dest_addr;
    uint8_t dest_bank;
    uint8_t sub_cmd;
    uint16_t modulo;
};

static struct m65_dma_list oscar_dma_list;
static uint8_t oscar_dma_byte;

static void oscar_mega65_io_enable(void)
{
    POKE(0xD02F, 0x47);
    POKE(0xD02F, 0x53);
}

static void oscar_do_dma(void)
{
    oscar_mega65_io_enable();
    POKE(0xD702, 0);
    POKE(0xD704, 0);
    POKE(0xD701, ((uint16_t)&oscar_dma_list) >> 8);
    POKE(0xD705, ((uint16_t)&oscar_dma_list) & 0xff);
}

static uint8_t oscar_lpeek(uint32_t address)
{
    oscar_dma_list.option_0b = 0x0b;
    oscar_dma_list.option_80 = 0x80;
    oscar_dma_list.source_mb = (uint8_t)(address >> 20);
    oscar_dma_list.option_81 = 0x81;
    oscar_dma_list.dest_mb = 0;
    oscar_dma_list.option_85 = 0x85;
    oscar_dma_list.dest_skip = 1;
    oscar_dma_list.end_of_options = 0;
    oscar_dma_list.sub_cmd = 0;
    oscar_dma_list.command = 0;
    oscar_dma_list.count = 1;
    oscar_dma_list.source_addr = (uint16_t)address;
    oscar_dma_list.source_bank = (uint8_t)((address >> 16) & 0x0f);
    oscar_dma_list.dest_addr = (uint16_t)&oscar_dma_byte;
    oscar_dma_list.dest_bank = 0;
    oscar_do_dma();
    return oscar_dma_byte;
}

static void oscar_lpoke(uint32_t address, uint8_t value)
{
    oscar_dma_byte = value;
    oscar_dma_list.option_0b = 0x0b;
    oscar_dma_list.option_80 = 0x80;
    oscar_dma_list.source_mb = 0;
    oscar_dma_list.option_81 = 0x81;
    oscar_dma_list.dest_mb = (uint8_t)(address >> 20);
    oscar_dma_list.option_85 = 0x85;
    oscar_dma_list.dest_skip = 1;
    oscar_dma_list.end_of_options = 0;
    oscar_dma_list.sub_cmd = 0;
    oscar_dma_list.command = 0;
    oscar_dma_list.count = 1;
    oscar_dma_list.source_addr = (uint16_t)&oscar_dma_byte;
    oscar_dma_list.source_bank = 0;
    oscar_dma_list.dest_addr = (uint16_t)address;
    oscar_dma_list.dest_bank = (uint8_t)((address >> 16) & 0x0f);
    oscar_do_dma();
}

static void oscar_lcopy(uint32_t source, uint32_t destination, uint16_t count)
{
    oscar_dma_list.option_0b = 0x0b;
    oscar_dma_list.option_80 = 0x80;
    oscar_dma_list.source_mb = (uint8_t)(source >> 20);
    oscar_dma_list.option_81 = 0x81;
    oscar_dma_list.dest_mb = (uint8_t)(destination >> 20);
    oscar_dma_list.option_85 = 0x85;
    oscar_dma_list.dest_skip = 1;
    oscar_dma_list.end_of_options = 0;
    oscar_dma_list.sub_cmd = 0;
    oscar_dma_list.command = 0;
    oscar_dma_list.count = count;
    oscar_dma_list.source_addr = (uint16_t)source;
    oscar_dma_list.source_bank = (uint8_t)((source >> 16) & 0x0f);
    oscar_dma_list.dest_addr = (uint16_t)destination;
    oscar_dma_list.dest_bank = (uint8_t)((destination >> 16) & 0x0f);
    oscar_do_dma();
}

static uint16_t oscar_umul16(uint16_t a, uint16_t b)
{
    return (uint16_t)((uint32_t)a * (uint32_t)b);
}

#define OSCAR_FILE_NUMBER 2

static bool oscar_open_file(const char* filename)
{
    krnio_setnam(filename);
    return krnio_open(OSCAR_FILE_NUMBER, 8, OSCAR_FILE_NUMBER);
}

static uint16_t oscar_read_file(uint8_t* buffer, uint16_t count)
{
    int n = krnio_read(OSCAR_FILE_NUMBER, (char*)buffer, count);
    return n < 0 ? 0 : (uint16_t)n;
}

static void oscar_close_file(void)
{
    krnio_close(OSCAR_FILE_NUMBER);
}

#define mega65_io_enable oscar_mega65_io_enable
#define lpeek oscar_lpeek
#define lpoke oscar_lpoke
#define lcopy oscar_lcopy
#define umul16 oscar_umul16
#else
#include <stdio.h>
#include <mega65/memory.h>
#include <mega65/hal.h>
#include <mega65/fileio.h>
#include <mega65/math.h>
#undef POKE
#undef PEEK
#endif

/* The game's BSS is larger than the 48KB below the I/O page, so part of it
 * lives in RAM under $D000-$DFFF and part under the KERNAL at $E000-$FFFF.
 * Normal execution therefore uses $01=$34 (all RAM, no I/O or ROMs).  Hardware
 * and the hypervisor file calls need the I/O page, so each helper briefly
 * switches to $01=$35 (RAM + I/O, no ROMs) and restores $34.
 *
 * Both modes leave code, DATA and the cc65 parameter stack visible.  A hardware
 * IRQ would jump through a KERNAL vector that is not mapped in either mode, so
 * src/mega65_startup.s disables interrupts in a constructor before main(). */
#define M65_PORT_BANK_MASK 0xF8
#define M65_BANK_ALL_RAM   0x04
#define M65_BANK_IO        0x05

static void m65_bank_all_ram(void)
{
    RAW_POKE(0x01, (uint8_t)((RAW_PEEK(0x01) & M65_PORT_BANK_MASK) | M65_BANK_ALL_RAM));
}

static void m65_bank_io(void)
{
    RAW_POKE(0x01, (uint8_t)((RAW_PEEK(0x01) & M65_PORT_BANK_MASK) | M65_BANK_IO));
}

static uint8_t m65_peek(uint16_t address)
{
    uint8_t value;
    m65_bank_io();
    value = RAW_PEEK(address);
    m65_bank_all_ram();
    return value;
}

static void m65_poke(uint16_t address, uint8_t value)
{
    m65_bank_io();
    RAW_POKE(address, value);
    m65_bank_all_ram();
}

#undef PEEK
#undef POKE
#define PEEK(X) m65_peek((uint16_t)(X))
#define POKE(X, Y) m65_poke((uint16_t)(X), (uint8_t)(Y))

#ifndef PLATFORM_MODULE_BASED_AUDIO
/* The MOD instrument/pattern parsers only run on the built-in music engine,
 * which the modern cc65 build replaces with peppito. */
static uint8_t m65_lpeek(uint32_t address)
{
    uint8_t value;
    m65_bank_io();
    value = lpeek(address);
    m65_bank_all_ram();
    return value;
}
#endif

static void m65_lpoke(uint32_t address, uint8_t value)
{
    m65_bank_io();
    lpoke(address, value);
    m65_bank_all_ram();
}

static void m65_lcopy(uint32_t source, uint32_t destination, uint16_t count)
{
    m65_bank_io();
    lcopy(source, destination, count);
    m65_bank_all_ram();
}

static uint16_t m65_multiply(uint16_t a, uint16_t b)
{
    uint16_t result;
    m65_bank_io();
    result = umul16(a, b);
    m65_bank_all_ram();
    return result;
}

static void m65_enable_chipset(void)
{
    m65_bank_io();
    mega65_io_enable();
    m65_bank_all_ram();
}

#ifndef __OSCAR64_BUILD__
/* mega65-libc's file I/O uses hypervisor traps, so only the I/O page needs to
 * be visible; the KERNAL ROM is not used.  The oscar64 build uses the Kernal
 * wrappers directly in oscar_open_file()/oscar_read_file() below instead. */
static void m65_closeall(void)
{
    m65_bank_io();
    closeall();
    m65_bank_all_ram();
}

static uint8_t m65_open(const char* filename)
{
    uint8_t fd;
    m65_bank_io();
    fd = open((char*)filename);
    m65_bank_all_ram();
    return fd;
}

static uint16_t m65_read512(uint8_t* buffer)
{
    uint16_t count;
    m65_bank_io();
    count = (uint16_t)read512(buffer);
    m65_bank_all_ram();
    return count;
}

static void m65_close(uint8_t fd)
{
    m65_bank_io();
    close(fd);
    m65_bank_all_ram();
}
#endif

/* Extended chip RAM layout.  Everything stays below $60000, the last address
 * range populated on standard MEGA65 hardware. */
#define GRAPHICS_DATA   0x00020000UL
#define MOD_LOAD_ADDR   0x00030000UL
#define SCREEN_RAM      0x00050000UL
#define CHARSET_DATA    0x00051000UL
#define COLOR_RAM       0x0FF80000UL
#define SID_VOICE1      0xD400

extern uint8_t SCREEN_MEMORY[SCREEN_WIDTH_IN_CHARACTERS * SCREEN_HEIGHT_IN_CHARACTERS];

static Platform platformInstance;
Platform* platform = &platformInstance;

static uint8_t standard_controls[26] = {
    0x49, // I (Up)
    0x4b, // K (Down)
    0x4a, // J (Left)
    0x4c, // L (Right)
    0x57, // W (Fire Up)
    0x53, // S (Fire Down)
    0x41, // A (Fire Left)
    0x44, // D (Fire Right)
    0x01, // Cycle weapon
    0x02, // Cycle item
    0x20, // Space (Use)
    0x5a, // Z (Search)
    0x4d, // M (Move)
    0x09, // Tab (Live map)
    0x12, // Live map robots
    0x1b, // ESC (Pause)
    0x06, // F6 (Music)
    0x03, // Cheat
    0x11, // Cursor Up
    0x91, // Cursor Down
    0x9d, // Cursor Left
    0x1d, // Cursor Right
    0x20, // Space
    0x0d, // Return
    0x59, // Y
    0x4e  // N
};

static uint8_t* m65_standardControls(void)
{
    return standard_controls;
}

static void (*user_interrupt)(void) = NULL;

static void m65_setInterrupt(void (*interrupt)(void))
{
    user_interrupt = interrupt;
}

static void m65_show(void)
{
}

static int m65_framesPerSecond(void)
{
    return 50;
}

static void m65_chrout(uint8_t c)
{
    (void)c;
}

static uint8_t m65_readKeyboard(void)
{
    uint8_t key = PEEK(0xD610);
    if (key) {
        POKE(0xD610, 0);
        return key;
    }
    return 0xff;
}

static void m65_keyRepeat(void)
{
}

static void m65_clearKeyBuffer(void)
{
    while (PEEK(0xD610)) {
        POKE(0xD610, 0);
    }
}

static bool m65_isKeyOrJoystickPressed(bool gamepad)
{
    (void)gamepad;
    return (PEEK(0xD610) != 0) || ((PEEK(0xDC00) & 0x1f) != 0x1f);
}

static uint16_t m65_readJoystick(bool gamepad)
{
    uint8_t joy;
    uint16_t result = 0;
    (void)gamepad;
    joy = ~PEEK(0xDC00);
    if (joy & 0x01) result |= PlatformJoystickUp;
    if (joy & 0x02) result |= PlatformJoystickDown;
    if (joy & 0x04) result |= PlatformJoystickLeft;
    if (joy & 0x08) result |= PlatformJoystickRight;
    if (joy & 0x10) result |= PlatformJoystickRed;
    return result;
}

static uint8_t io_buf[512];

static void load_petscii_font(void)
{
    /* The C64 character ROM is at 0x0002D000 in the 28-bit address space.
     * DMA can read it without hiding the I/O page or any program RAM, so copy
     * the whole 2KB charset directly to the VIC-IV character table. */
    m65_lcopy(0x0002D000UL, CHARSET_DATA, 2048);
}

static void sync_screen(void)
{
    /* SCREEN_MEMORY is the game's authoritative 40x25 character buffer in
     * main RAM.  Copy it to the VIC-IV display in one DMA transfer. */
    m65_lcopy((uint32_t)(uint16_t)SCREEN_MEMORY, SCREEN_RAM, 1000);
}

static void setup_viciv_screen(void)
{
    uint16_t offset;
    uint16_t count;

    /* Write $47 then $53 to $D02F to unlock VIC-IV I/O and select 40 MHz. */
    m65_enable_chipset();

    /* Hot VIC-II registers first: changing $D016/$D031 also resets the
     * precise VIC-IV screen/character pointers, so they are set afterwards. */
    POKE(0xD054, 0x00); // 8-bit characters, FCM/CHR16 off
    POKE(0xD031, 0x40); // C65 FAST mode; keep H640/ATTR off for 40x25 text
    POKE(0xD016, 0x09); // 40 columns, fine scroll 1

    POKE(0xD058, 40);   // 40 screen bytes per row
    POKE(0xD059, 0);
    POKE(0xD05E, 40);

    POKE(0xD030, PEEK(0xD030) | 0x04); // enable palette RAM for colours 0-15
    POKE(0xD070, 0x00);                // palette bank 0

    POKE(0xD060, (uint8_t)(SCREEN_RAM & 0xff));
    POKE(0xD061, (uint8_t)((SCREEN_RAM >> 8) & 0xff));
    POKE(0xD062, (uint8_t)((SCREEN_RAM >> 16) & 0xff));
    POKE(0xD063, 0x00);
    POKE(0xD064, 0x00); // colour RAM offset from $FF80000
    POKE(0xD065, 0x00);

    POKE(0xD068, (uint8_t)(CHARSET_DATA & 0xff));
    POKE(0xD069, (uint8_t)((CHARSET_DATA >> 8) & 0xff));
    POKE(0xD06A, (uint8_t)((CHARSET_DATA >> 16) & 0xff));

    load_petscii_font();

    memset(SCREEN_MEMORY, 0x20, 1000);
    sync_screen();

    memset(io_buf, 0x0E, sizeof(io_buf));
    for (offset = 0; offset < 1000; offset += sizeof(io_buf)) {
        count = 1000 - offset;
        if (count > sizeof(io_buf)) count = sizeof(io_buf);
        m65_lcopy((uint32_t)(uint16_t)io_buf, COLOR_RAM + offset, count);
    }
}

static void m65_loadMap(PlatformMap map, uint8_t* destination)
{
    char filename[16];

    strcpy(filename, "level-");
    filename[6] = (char)('a' + (int)map);
    filename[7] = '\0';
#if defined(__OSCAR64_BUILD__)
    if (oscar_open_file(filename)) {
        (void)oscar_read_file(destination, 8960);
        oscar_close_file();
    }
#else
    {
        uint8_t fd;
        m65_closeall();
        fd = m65_open(filename);
        if (fd != 0xff) {
            uint16_t count;
            uint32_t dest_addr = 0;
            while ((count = m65_read512(destination + dest_addr)) > 0) {
                dest_addr += count;
                if (dest_addr >= 8960 || count < 512) break;
            }
            m65_close(fd);
        }
    }
#endif
}

static uint8_t* m65_loadTileset(void)
{
    extern uint8_t tileset[];
    return tileset;
}

static void m65_displayImage(PlatformImage image)
{
    const char* filename;
    uint32_t addr = GRAPHICS_DATA;

    switch (image) {
    case ImageIntro:
        filename = "introscreen.iff";
        break;
    case ImageGameOver:
        filename = "gameover.iff";
        break;
    case ImageGame:
    default:
        filename = "gamescreen.iff";
        break;
    }

#if defined(__OSCAR64_BUILD__)
    if (oscar_open_file(filename)) {
        uint16_t count;
        while ((count = oscar_read_file(io_buf, sizeof(io_buf))) > 0) {
            m65_lcopy((uint32_t)(uint16_t)io_buf, addr, count);
            addr += count;
            if (count < sizeof(io_buf)) break;
        }
        oscar_close_file();
    }
#else
    {
        uint8_t fd;
        uint16_t count;
        m65_closeall();
        fd = m65_open(filename);
        if (fd != 0xff) {
            while ((count = m65_read512(io_buf)) > 0) {
                m65_lcopy((uint32_t)(uint16_t)io_buf, addr, count);
                addr += count;
                if (count < 512) break;
            }
            m65_close(fd);
        }
    }
#endif
}

static void m65_generateTiles(uint8_t* tileData, uint8_t* tileAttributes)
{
    (void)tileData;
    (void)tileAttributes;
}

static void m65_updateTiles(uint8_t* tileData, uint8_t* tiles, uint8_t numTiles)
{
    (void)tileData;
    (void)tiles;
    (void)numTiles;
}

static void m65_renderTile(uint8_t tile, uint16_t x, uint16_t y, uint8_t variant, bool transparent)
{
    uint8_t cx = (uint8_t)(x >> 3);
    uint8_t cy = (uint8_t)(y >> 3);
    uint16_t dest;
    uint8_t tx, ty;
    (void)variant;
    (void)transparent;

    for (ty = 0; ty < 3; ty++) {
        if (cy + ty >= 25) break;
        for (tx = 0; tx < 3; tx++) {
            if (cx + tx >= 40) break;
            dest = (uint16_t)((cy + ty) * SCREEN_WIDTH_IN_CHARACTERS + cx + tx);
            SCREEN_MEMORY[dest] = tile;
            m65_lpoke(COLOR_RAM + dest, 0x0E);
        }
    }
}

static void m65_renderTiles(uint8_t backgroundTile, uint8_t foregroundTile, uint16_t x, uint16_t y, uint8_t backgroundVariant, uint8_t foregroundVariant)
{
    (void)backgroundVariant;
    (void)foregroundVariant;
    if (foregroundTile != 0) {
        m65_renderTile(foregroundTile, x, y, foregroundVariant, true);
    } else {
        m65_renderTile(backgroundTile, x, y, backgroundVariant, false);
    }
}

static void m65_renderItem(uint8_t item, uint16_t x, uint16_t y)
{
    (void)item;
    (void)x;
    (void)y;
}

static void m65_renderKey(uint8_t key, uint16_t x, uint16_t y)
{
    (void)key;
    (void)x;
    (void)y;
}

static void m65_renderHealth(uint8_t health, uint16_t x, uint16_t y)
{
    (void)health;
    (void)x;
    (void)y;
}

static void m65_renderFace(uint8_t face, uint16_t x, uint16_t y)
{
    (void)face;
    (void)x;
    (void)y;
}

static void m65_renderLiveMap(uint8_t* map)
{
    (void)map;
}

static void m65_renderLiveMapTile(uint8_t* map, uint8_t x, uint8_t y)
{
    (void)map;
    (void)x;
    (void)y;
}

static void m65_renderLiveMapUnits(uint8_t* map, uint8_t* unitTypes, uint8_t* unitX, uint8_t* unitY, uint8_t playerColor, bool showRobots)
{
    (void)map;
    (void)unitTypes;
    (void)unitX;
    (void)unitY;
    (void)playerColor;
    (void)showRobots;
}

static void m65_showCursor(uint16_t x, uint16_t y)
{
    (void)x;
    (void)y;
}

static void m65_hideCursor(void)
{
}

static void m65_setCursorShape(PlatformCursorShape shape)
{
    (void)shape;
}

static void m65_copyRect(uint16_t sourceX, uint16_t sourceY, uint16_t destinationX, uint16_t destinationY, uint16_t width, uint16_t height)
{
    uint8_t sx = (uint8_t)(sourceX >> 3);
    uint8_t sy = (uint8_t)(sourceY >> 3);
    uint8_t dx = (uint8_t)(destinationX >> 3);
    uint8_t dy = (uint8_t)(destinationY >> 3);
    uint8_t w  = (uint8_t)(width >> 3);
    uint8_t h  = (uint8_t)(height >> 3);
    uint8_t row;

    for (row = 0; row < h; row++) {
        uint16_t source;
        uint16_t dest;
        uint8_t row_width = w;
        if (sy + row >= 25 || dy + row >= 25) break;
        if (sx >= 40 || dx >= 40) continue;
        if (sx + row_width > 40) row_width = (uint8_t)(40 - sx);
        if (dx + row_width > 40) row_width = (uint8_t)(40 - dx);
        source = (uint16_t)((sy + row) * SCREEN_WIDTH_IN_CHARACTERS + sx);
        dest = (uint16_t)((dy + row) * SCREEN_WIDTH_IN_CHARACTERS + dx);
        memmove(&SCREEN_MEMORY[dest], &SCREEN_MEMORY[source], row_width);
        m65_lcopy(COLOR_RAM + source, COLOR_RAM + dest, row_width);
    }
}

static void m65_clearRect(uint16_t x, uint16_t y, uint16_t width, uint16_t height)
{
    uint8_t cx = (uint8_t)(x >> 3);
    uint8_t cy = (uint8_t)(y >> 3);
    uint8_t w  = (uint8_t)(width >> 3);
    uint8_t h  = (uint8_t)(height >> 3);
    uint8_t row;

    for (row = 0; row < h; row++) {
        uint16_t dest;
        uint8_t row_width = w;
        if (cy + row >= 25) break;
        if (cx >= 40) continue;
        if (cx + row_width > 40) row_width = (uint8_t)(40 - cx);
        dest = (uint16_t)((cy + row) * SCREEN_WIDTH_IN_CHARACTERS + cx);
        memset(&SCREEN_MEMORY[dest], 0x20, row_width);
    }
}

static void m65_fillRect(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint8_t color)
{
    uint8_t cx = (uint8_t)(x >> 3);
    uint8_t cy = (uint8_t)(y >> 3);
    uint8_t w  = (uint8_t)(width >> 3);
    uint8_t h  = (uint8_t)(height >> 3);
    uint8_t row, col;

    for (row = 0; row < h; row++) {
        uint16_t dest;
        uint8_t row_width = w;
        if (cy + row >= 25) break;
        if (cx >= 40) continue;
        if (cx + row_width > 40) row_width = (uint8_t)(40 - cx);
        dest = (uint16_t)((cy + row) * SCREEN_WIDTH_IN_CHARACTERS + cx);
        memset(&SCREEN_MEMORY[dest], 0xA0, row_width);
        for (col = 0; col < row_width; col++) {
            m65_lpoke(COLOR_RAM + dest + col, color);
        }
    }
}

static uint8_t screen_base_low;

static void m65_startShakeScreen(void)
{
    screen_base_low = (uint8_t)(SCREEN_RAM & 0xff);
}

static void m65_shakeScreen(void)
{
    /* $D016 is a "hot" VIC-II register: writing it resets the precise VIC-IV
     * screen/character pointers.  Shift the screen pointer instead. */
    POKE(0xD060, screen_base_low | (PEEK(0xD012) & 0x03));
}

static void m65_stopShakeScreen(void)
{
    POKE(0xD060, screen_base_low);
}

static void m65_startFadeScreen(uint16_t color, uint16_t intensity)
{
    (void)color;
    (void)intensity;
}

static void m65_fadeScreen(uint16_t intensity, bool immediate)
{
    (void)intensity;
    (void)immediate;
}

static void m65_stopFadeScreen(void)
{
}

static void m65_writeToScreenMemory(address_t address, uint8_t value)
{
    if (address < SCREEN_WIDTH_IN_CHARACTERS * SCREEN_HEIGHT_IN_CHARACTERS) {
        SCREEN_MEMORY[address] = value;
    }
}

static void m65_writeToScreenMemoryColor(address_t address, uint8_t value, uint8_t color, uint8_t yOffset)
{
    (void)yOffset;
    if (address < SCREEN_WIDTH_IN_CHARACTERS * SCREEN_HEIGHT_IN_CHARACTERS) {
        SCREEN_MEMORY[address] = value;
        m65_lpoke(COLOR_RAM + address, color);
    }
}

#ifdef PLATFORM_MODULE_BASED_AUDIO
/* Peppito MOD playback driver (src/peppito.s).  The driver talks to the
 * MEGA65 audio DMA and multiplier registers directly, so callers must make
 * the I/O page visible for the duration of each call. */
extern void peppitoInit(void);
extern void peppitoPlay(void);
extern void peppitoStop(void);
extern volatile unsigned short adrPepMODL;
extern volatile unsigned short adrPepMODH;
#endif

static bool mod_playing = false;
static bool module_loaded = false;

static void m65_playNote(uint8_t note)
{
    uint16_t frequency = m65_multiply((uint16_t)note + 9, 40);

    /* Simple SID voice for the built-in tune.  The 45GS02 multiplier keeps
     * this cheap even at 40 MHz. */
    POKE(SID_VOICE1 + 0, (uint8_t)(frequency & 0xff));
    POKE(SID_VOICE1 + 1, (uint8_t)(frequency >> 8));
    POKE(SID_VOICE1 + 4, 0x11); // triangle + gate
}

static void m65_stopNote(void)
{
    POKE(SID_VOICE1 + 4, 0x10); // release gate

    /* A module owns the audio DMA channels; never silence it just because a
     * SID note or a platform "stop note" request arrived. */
    if (!mod_playing) {
        /* Clear the enable bits (bit 7) on all four audio DMA channels. */
        POKE(0xD720, (uint8_t)(PEEK(0xD720) & 0x7f));
        POKE(0xD730, (uint8_t)(PEEK(0xD730) & 0x7f));
        POKE(0xD740, (uint8_t)(PEEK(0xD740) & 0x7f));
        POKE(0xD750, (uint8_t)(PEEK(0xD750) & 0x7f));
    }
}

#ifndef PLATFORM_MODULE_BASED_AUDIO
#define MAX_INSTRUMENTS 32
static unsigned short instrument_lengths[MAX_INSTRUMENTS];
static unsigned short instrument_loopstart[MAX_INSTRUMENTS];
static unsigned short instrument_looplen[MAX_INSTRUMENTS];
static unsigned long instrument_addr[MAX_INSTRUMENTS];
static unsigned char instrument_vol[MAX_INSTRUMENTS];
static unsigned char song_pattern_list[128];
static unsigned char song_length = 0;
static unsigned char current_pattern = 0;
static unsigned char current_pattern_pos = 0;
static unsigned short song_offset = 1084;
#endif

static void audioxbar_setcoefficient(uint8_t n, uint8_t value)
{
    uint8_t delay;

    POKE(0xD6F4, n);
    /* The mixer needs 32 cycles to revisit a coefficient after it is
     * selected; writing the data too soon can be discarded. */
    for (delay = 0; delay < 16; delay++) {
        (void)PEEK(0xD012);
    }
    POKE(0xD6F5, value);
}

static void m65_loadModule(PlatformModule module)
{
    const char* modname;
#ifndef PLATFORM_MODULE_BASED_AUDIO
    uint8_t i;
    uint8_t max_pattern = 0;
    uint32_t sample_data_start;
#endif

    module_loaded = false;

#ifdef PLATFORM_MODULE_BASED_AUDIO
    /* Stop any current playback before overwriting the module buffer. */
    m65_bank_io();
    peppitoStop();
    m65_bank_all_ram();
#endif

    switch (module) {
    case ModuleSoundFX:   modname = "mod.soundfx"; break;
    case ModuleIntro:     modname = "mod.metal heads"; break;
    case ModuleWin:       modname = "mod.win"; break;
    case ModuleLose:      modname = "mod.lose"; break;
    case ModuleInGame1:   modname = "mod.get psyched"; break;
    case ModuleInGame2:   modname = "mod.metallic bop"; break;
    case ModuleInGame3:   modname = "mod.robot attack"; break;
    case ModuleInGame4:
    default:              modname = "mod.rushin in"; break;
    }

#if defined(__OSCAR64_BUILD__)
    {
        uint32_t addr = MOD_LOAD_ADDR;
        if (!oscar_open_file(modname)) return;
        {
            uint16_t count;
            while ((count = oscar_read_file(io_buf, sizeof(io_buf))) > 0) {
                m65_lcopy((uint32_t)(uint16_t)io_buf, addr, count);
                addr += count;
                if (count < sizeof(io_buf)) break;
            }
        }
        oscar_close_file();
    }
#else
    {
        uint8_t fd;
        uint32_t addr = MOD_LOAD_ADDR;
        uint16_t count;
        m65_closeall();
        fd = m65_open(modname);
        if (fd == 0xff) return;
        while ((count = m65_read512(io_buf)) > 0) {
            m65_lcopy((uint32_t)(uint16_t)io_buf, addr, count);
            addr += count;
            if (count < 512) break;
        }
        m65_close(fd);
    }
#endif

#ifdef PLATFORM_MODULE_BASED_AUDIO
    adrPepMODL = (unsigned short)(MOD_LOAD_ADDR & 0xffffUL);
    adrPepMODH = (unsigned short)(MOD_LOAD_ADDR >> 16);

    /* Peppito parses the instrument, pattern and sample tables itself. */
    m65_bank_io();
    peppitoInit();
    m65_bank_all_ram();
#else
    for (i = 0; i < 31; i++) {
        uint8_t h0 = m65_lpeek(MOD_LOAD_ADDR + 0x14 + i * 30 + 22);
        uint8_t h1 = m65_lpeek(MOD_LOAD_ADDR + 0x14 + i * 30 + 23);
        instrument_lengths[i] = ((uint16_t)h0 << 9) | ((uint16_t)h1 << 1);
        instrument_vol[i] = m65_lpeek(MOD_LOAD_ADDR + 0x14 + i * 30 + 25);
        h0 = m65_lpeek(MOD_LOAD_ADDR + 0x14 + i * 30 + 26);
        h1 = m65_lpeek(MOD_LOAD_ADDR + 0x14 + i * 30 + 27);
        instrument_loopstart[i] = ((uint16_t)h0 << 8) | h1;
        h0 = m65_lpeek(MOD_LOAD_ADDR + 0x14 + i * 30 + 28);
        h1 = m65_lpeek(MOD_LOAD_ADDR + 0x14 + i * 30 + 29);
        instrument_looplen[i] = ((uint16_t)h0 << 8) | h1;
    }

    song_length = m65_lpeek(MOD_LOAD_ADDR + 950);
    for (i = 0; i < 128; i++) {
        song_pattern_list[i] = m65_lpeek(MOD_LOAD_ADDR + 952 + i);
        if (i < song_length && song_pattern_list[i] > max_pattern) {
            max_pattern = song_pattern_list[i];
        }
    }

    song_offset = 1084;
    sample_data_start = MOD_LOAD_ADDR + song_offset + (uint32_t)(max_pattern + 1) * 1024L;
    for (i = 0; i < MAX_INSTRUMENTS; i++) {
        instrument_addr[i] = sample_data_start;
        sample_data_start += instrument_lengths[i];
    }

    current_pattern = song_pattern_list[0];
    current_pattern_pos = 0;
#endif

    module_loaded = true;
}

static void m65_playModule(PlatformModule module)
{
    m65_loadModule(module);
#ifdef PLATFORM_MODULE_BASED_AUDIO
    /* Only arm the frame hook once the file was loaded and parsed. */
    mod_playing = module_loaded;
#else
    mod_playing = true;
#endif
}

static void m65_pauseModule(void)
{
    mod_playing = false;
#ifdef PLATFORM_MODULE_BASED_AUDIO
    /* Peppito owns $D711 and the four audio DMA channels. */
    m65_bank_io();
    peppitoStop();
    m65_bank_all_ram();
#else
    m65_stopNote();
#endif
}

static void m65_stopModule(void)
{
    mod_playing = false;
#ifdef PLATFORM_MODULE_BASED_AUDIO
    m65_bank_io();
    peppitoStop();
    m65_bank_all_ram();
#else
    m65_stopNote();
#endif
}

static void m65_playSample(uint8_t sample)
{
    /* The MEGA65 port has no per-effect sample bank.  Music and effects are
     * MOD files, so there is nothing to trigger here. */
    (void)sample;
}

static void m65_stopSample(void)
{
}

static void m65_renderFrame(bool waitForNextFrame)
{
    if (waitForNextFrame) {
        uint8_t raster = PEEK(0xD012);
        while (PEEK(0xD012) == raster);
    }
    if (user_interrupt) {
        user_interrupt();
    }
#ifdef PLATFORM_MODULE_BASED_AUDIO
    if (mod_playing) {
        /* Peppito advances one 50 Hz tick per rendered frame. */
        m65_bank_io();
        peppitoPlay();
        m65_bank_all_ram();
    }
#endif
    sync_screen();
}

static void m65_waitForScreenMemoryAccess(void)
{
}

static void m65_setHighlightedMenuRow(uint16_t row)
{
    (void)row;
}

void PlatformMega65_init(void)
{
    uint16_t i;

    /* The cc65 startup constructor already selected this mode; do it here too
     * so the oscar64 build and a plain JSR into the platform both work. */
    m65_bank_all_ram();

    platformInstance.quit = false;
    *(void**)&platformInstance.standardControls = (void*)&m65_standardControls;
    *(void**)&platformInstance.setInterrupt = (void*)&m65_setInterrupt;
    *(void**)&platformInstance.show = (void*)&m65_show;
    *(void**)&platformInstance.framesPerSecond = (void*)&m65_framesPerSecond;
    *(void**)&platformInstance.chrout = (void*)&m65_chrout;
    *(void**)&platformInstance.readKeyboard = (void*)&m65_readKeyboard;
    *(void**)&platformInstance.keyRepeat = (void*)&m65_keyRepeat;
    *(void**)&platformInstance.clearKeyBuffer = (void*)&m65_clearKeyBuffer;
    *(void**)&platformInstance.isKeyOrJoystickPressed = (void*)&m65_isKeyOrJoystickPressed;
    *(void**)&platformInstance.readJoystick = (void*)&m65_readJoystick;
    *(void**)&platformInstance.loadMap = (void*)&m65_loadMap;
    *(void**)&platformInstance.loadTileset = (void*)&m65_loadTileset;
    *(void**)&platformInstance.displayImage = (void*)&m65_displayImage;
    *(void**)&platformInstance.generateTiles = (void*)&m65_generateTiles;
    *(void**)&platformInstance.updateTiles = (void*)&m65_updateTiles;
    *(void**)&platformInstance.renderTile = (void*)&m65_renderTile;
    *(void**)&platformInstance.renderTiles = (void*)&m65_renderTiles;
    *(void**)&platformInstance.renderItem = (void*)&m65_renderItem;
    *(void**)&platformInstance.renderKey = (void*)&m65_renderKey;
    *(void**)&platformInstance.renderHealth = (void*)&m65_renderHealth;
    *(void**)&platformInstance.renderFace = (void*)&m65_renderFace;
    *(void**)&platformInstance.renderLiveMap = (void*)&m65_renderLiveMap;
    *(void**)&platformInstance.renderLiveMapTile = (void*)&m65_renderLiveMapTile;
    *(void**)&platformInstance.renderLiveMapUnits = (void*)&m65_renderLiveMapUnits;
    *(void**)&platformInstance.showCursor = (void*)&m65_showCursor;
    *(void**)&platformInstance.hideCursor = (void*)&m65_hideCursor;
    *(void**)&platformInstance.setCursorShape = (void*)&m65_setCursorShape;
    *(void**)&platformInstance.copyRect = (void*)&m65_copyRect;
    *(void**)&platformInstance.clearRect = (void*)&m65_clearRect;
    *(void**)&platformInstance.fillRect = (void*)&m65_fillRect;
    *(void**)&platformInstance.startShakeScreen = (void*)&m65_startShakeScreen;
    *(void**)&platformInstance.shakeScreen = (void*)&m65_shakeScreen;
    *(void**)&platformInstance.stopShakeScreen = (void*)&m65_stopShakeScreen;
    *(void**)&platformInstance.startFadeScreen = (void*)&m65_startFadeScreen;
    *(void**)&platformInstance.fadeScreen = (void*)&m65_fadeScreen;
    *(void**)&platformInstance.stopFadeScreen = (void*)&m65_stopFadeScreen;
    *(void**)&platformInstance.writeToScreenMemory = (void*)&m65_writeToScreenMemory;
    *(void**)&platformInstance.writeToScreenMemoryColor = (void*)&m65_writeToScreenMemoryColor;
    *(void**)&platformInstance.playNote = (void*)&m65_playNote;
    *(void**)&platformInstance.stopNote = (void*)&m65_stopNote;
    *(void**)&platformInstance.loadModule = (void*)&m65_loadModule;
    *(void**)&platformInstance.playModule = (void*)&m65_playModule;
    *(void**)&platformInstance.pauseModule = (void*)&m65_pauseModule;
    *(void**)&platformInstance.stopModule = (void*)&m65_stopModule;
    *(void**)&platformInstance.playSample = (void*)&m65_playSample;
    *(void**)&platformInstance.stopSample = (void*)&m65_stopSample;
    *(void**)&platformInstance.renderFrame = (void*)&m65_renderFrame;
    *(void**)&platformInstance.waitForScreenMemoryAccess = (void*)&m65_waitForScreenMemoryAccess;
    *(void**)&platformInstance.setHighlightedMenuRow = (void*)&m65_setHighlightedMenuRow;

    setup_viciv_screen();

    /* SID voice 1: fast attack, short release, full volume. */
    POKE(SID_VOICE1 + 2, 0x00);
    POKE(SID_VOICE1 + 3, 0xF0);
    POKE(0xD418, 0x0F);

    /* $D711 AUDEN (bit 7) enables audio DMA and selects it instead of the
     * $D6F8/$D6FB digi registers as the crossbar source.  The individual DMA
     * channels are enabled by bit 7 of $D720/$D730/$D740/$D750. */
    POKE(0xD711, 0x80);

    /* Maximum gain on every crossbar coefficient.  There are 8 outputs x 16
     * sources = 128 16-bit coefficients, addressed as 256 byte registers. */
    for (i = 0; i < 256; i++) {
        audioxbar_setcoefficient((uint8_t)i, 0xff);
    }
}
