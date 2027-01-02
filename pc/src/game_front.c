/* Donkey Kong Country 3 (USA, version 1.0): what the shared front end asks about this game (game_port.h). Addresses are of work RAM, bank $7E;
 * where each comes from is said beside it (docs/kernel.md, docs/map.md, docs/scene.md, cfg/ram.d). Nothing here writes to the console's
 * memory except game_test_level(), which only a test's switch calls. */
#include <stdio.h>
#include <string.h>
#include "snes.h"
#include "game_port.h"

#define WORD(a) (snes.wram[a] | snes.wram[(a) + 1] << 8)

/* ---- the ROM ---- */
/* start: the cartridge's own header says what a file of the right size is (the name at $FFC0, the country at $FFD9, the version at $FFDB: general documentation
 * of the console); nothing here knows any other edition's bytes */
void game_rom_trouble(const uint8_t *p, const char *name, char *text, size_t room)
{
    static const char title[] = "DONKEY KONG COUNTRY 3";
    int country = p[0xFFD9], version = p[0xFFDB];
    if (memcmp(p + 0xFFC0, title, sizeof title - 1)) {
        if (country == 0 && !memcmp(p + 0xFFC0, "SUPER DONKEY KONG 3", 19))       /* the Japanese edition has another name on it */
            snprintf(text, room, "%s is the Japanese edition of the game. I need the American one (English and French), version 1.0.", name);
        else snprintf(text, room, "%s has the right size but is another game.", name);
    } else if (country != 1 || version != 0)
        snprintf(text, room, "%s is another edition of the game (%s, version 1.%d). I need the American one (English and French), version 1.0.", name,
                 country == 1 ? "American" : country == 0 ? "Japanese" : country < 0x0D ? "European" : "not American", version);
    else snprintf(text, room, "%s is the right game, but some bytes of it were changed. I need an unchanged copy (SHA-1 %.8s...).", name, GAME_ROM_SHA1);
}

/* ---- where the game is ----
 * The game has no loop outside the NMI: each frame ends in a `wai`, and $4E/$50 (ModeRoutine) holds what the next one runs (docs/kernel.md, "A frame").
 * So at a checkpoint the mode names the screen:
 *   $B38076   a level's frame (docs/scene.md): levels, bosses, bonus rooms, and the shops and caves that are levels
 *   $808493   loads level $C0 and goes on to $B38076
 *   $B4B179   a frame of the map; $B49930, $B4813A, $B4874E, $B49CD3, $B49ED0, $B48D82 the frames of its six screens (docs/map.md, "Flow")
 *   $B48009, $B4B087, $B4807B   the map, a map area or a screen is loaded
 *   everything else: logos, the file menu, titles, endings: no game is being played.
 * $0523 (DemoMode) is not 0 while a demonstration plays: that is a level's frame and no game. */
enum { MODE = 0x004E, MODE_BANK = 0x0050, LEVEL = 0x00C0, BRIGHTNESS = 0x04EC, PLAYERS = 0x04C4, TURN = 0x04C6, DEMO = 0x0523,
       LEVEL_FRAME = 0xB38076, LOAD_LEVEL = 0x808493, MAP_FRAME = 0xB4B179, LOAD_AREA = 0xB4B087, LOAD_SCREEN = 0xB4807B, LOAD_MAP = 0xB48009 };
static uint32_t mode(void) { return (uint32_t)snes.wram[MODE_BANK] << 16 | WORD(MODE); }
int game_where(void)
{
    if (WORD(DEMO)) return WHERE_NO_GAME;
    switch (mode()) {
    case LEVEL_FRAME: return WHERE_LEVEL;
    case LOAD_LEVEL: case LOAD_AREA: case LOAD_SCREEN: case LOAD_MAP: return WHERE_BETWEEN;
    case MAP_FRAME: case 0xB49930: case 0xB4813A: case 0xB4874E: case 0xB49CD3: case 0xB49ED0: case 0xB48D82: return WHERE_MAP;
    }
    return WHERE_NO_GAME;
}
/* The front end asks only at the first checkpoint in a level after the map or a screen without a game: bonus rooms and the parts of a level are loaded
 * from inside a level, without either. So every level it asks about is one that was entered. */
bool game_level_starts(void) { return true; }
bool game_picture_bright(void) { return snes.wram[BRIGHTNESS] == 0x0F; }       /* $04EC, as in $2100 (docs/kernel.md) */
int game_level_id(void) { return WORD(LEVEL) | (WORD(PLAYERS) == 2 ? WORD(TURN) & 1 : 0) << 16; }      /* $04C4 = 2: two players by turns, $04C6 whose turn */

/* ---- rumble ----
 * Looked at after each frame of logic of a level; an event is a change against the frame before. The two Kongs are the objects at $0878 and $08E6
 * (docs/kongs.md; c/object.h for an object's fields, c/kong.h for the Kongs' own memory); what the requests do that lead here: c/kong_requests.c.
 *   life lost     $05AF (GameFlags) gets bit $2000: set with the life taken, at the hit already or when the Kong has fallen out of the picture
 *   Kong lost     a Kong comes into state $36 (HURT: it runs away, the partner takes over; or the partner itself was hit), or $5E (falls off the swordfish) with a life left
 *   animal lost   $7C (Mount) becomes 0 and a Kong begins to blink ($1494 or $14E6 rises) in the same frame: the hit took the animal ($B894A1); getting off does not blink
 *   thrown back   a Kong comes into state $21 (PUSHED) or $31 (the same on the bird): it ran into something hard (request $13)
 *   boss hit      in the bosses' levels (29 to 36) $1B75 (HitsLeft) is one less
 *   barrel        a Kong comes into state $1D (shot out of a barrel)
 *   ground shakes $04B2 or $04B4 (the camera's shake, halved every 4 frames) is more than before
 *   hard landing  the active Kong ($04F9) stands (bit 0 of +$28) at least 176 pixels below the highest point since it last stood or rose, and not in water ($050F).
 *                 176 is chosen, as in the sister games: an ordinary jump falls 60 to 100 */
enum { KONG_1 = 0x0878, KONG_2 = 0x08E6, OBJ_Y = 0x16, OBJ_CONTACT = 0x28, OBJ_YSPEED = 0x2E, OBJ_STATE = 0x38, BLINK_1 = 0x1494, BLINK_2 = 0x14E6,
       GAME_FLAGS = 0x05AF, LIFE_TAKEN = 0x2000, MOUNT = 0x007C, ACTIVE_KONG = 0x04F9, WATER_Y = 0x050F, SHAKE_X = 0x04B2, SHAKE_Y = 0x04B4, HITS_LEFT = 0x1B75,
       HURT = 0x36, OFF_SWORDFISH = 0x5E, PUSHED = 0x21, PUSHED_ON_BIRD = 0x31, SHOT = 0x1D, FIRST_BOSS = 29, LAST_BOSS = 36, HARD = 176 };
typedef struct { int state[2], taken, mount, blink[2], shake, hits; } RumbleSeen;
bool game_rumble(const char **what, int *strength, int *ms, int *players)
{
    static RumbleSeen before;
    static int active_before, top;
    static uint64_t frame;
    static bool known;
    bool going_on = known && snes.frame > frame && snes.frame - frame < 60;      /* not after a state, a retry, a rewind */
    frame = snes.frame;
    *what = NULL;
    if (game_where() != WHERE_LEVEL) { known = false; return false; }

    int shake_x = WORD(SHAKE_X), shake_y = WORD(SHAKE_Y), level = WORD(LEVEL);
    RumbleSeen now = { { snes.wram[KONG_1 + OBJ_STATE], snes.wram[KONG_2 + OBJ_STATE] }, WORD(GAME_FLAGS) & LIFE_TAKEN, WORD(MOUNT), { WORD(BLINK_1), WORD(BLINK_2) },
                       shake_x > shake_y ? shake_x : shake_y, WORD(HITS_LEFT) };
    int k = WORD(ACTIVE_KONG) == KONG_2 ? KONG_2 : KONG_1, y = (int16_t)WORD(k + OBJ_Y), water = (int16_t)WORD(WATER_Y);
    bool ground = snes.wram[k + OBJ_CONTACT] & 1;
    if (!going_on || active_before != k) top = y;
    if (going_on) {                                       /* the strongest comes last */
        #define FELT(name, how, long) (*what = (name), *strength = (how), *ms = (long))
        #define INTO(s) ((now.state[0] == (s) && before.state[0] != (s)) || (now.state[1] == (s) && before.state[1] != (s)))
        if (ground && active_before == k && y - top >= HARD && !(water >= 0 && y >= water)) FELT("hard landing", 35, 100);
        if (now.shake > before.shake && now.shake >= 0x200) FELT("ground shakes", now.shake >= 0x800 ? 60 : now.shake >= 0x400 ? 45 : 30, 150);
        if (INTO(SHOT)) FELT("barrel", 45, 120);
        if (level >= FIRST_BOSS && level <= LAST_BOSS && now.hits == before.hits - 1) FELT("boss hit", 50, 150);
        if (INTO(PUSHED) || INTO(PUSHED_ON_BIRD)) FELT("thrown back", 50, 150);
        if (before.mount && !now.mount && (now.blink[0] > before.blink[0] || now.blink[1] > before.blink[1])) FELT("animal lost", 60, 220);
        if (INTO(HURT) || INTO(OFF_SWORDFISH)) FELT("Kong lost", 70, 300);
        if (now.taken && !before.taken) FELT("life lost", 100, 500);
        #undef INTO
        #undef FELT
    }
    if (ground || (int16_t)WORD(k + OBJ_YSPEED) < 0 || y < top) top = y;       /* Y grows downward: it stands, rises, or is higher than before */
    known = true;
    before = now; active_before = k;
    *players = WORD(PLAYERS) == 1 ? 3 : WORD(PLAYERS) == 2 ? 1 << (WORD(TURN) & 1) : 1;              /* a team: both feel it; by turns: whose turn it is */
    return *what != NULL;
}

/* ---- for tests ----
 * As LEVEL in main.c and tools/lua/random_input.lua (docs/kernel.md, "Levels"): when the map has loaded and is about to run ($B4B179 is next) and no demonstration
 * plays, the level's number goes into $C0 and $808493 into the mode. At $B48009, before the load, the sound driver goes astray and the next upload waits for ever
 * (docs/TRAPS.md). A room (kinds 2, 5, 6 in the level's record, bank $FD) has no song of its own: a level with one first (41; for 26-28 the level that leads there,
 * 53-55) and, when that has loaded and before its first frame, the room: step 1 between the two. */
static int room_first(int level)
{
    const uint8_t *fd = snes.rom + 0x3D0000, *rec = fd + (fd[2 * (level & 0xFF)] | fd[2 * (level & 0xFF) + 1] << 8);
    return level >= 256 || rec[1] ? 0 : rec[0] == 6 ? level + 27 : rec[0] == 2 || rec[0] == 5 ? 41 : 0;
}
static void go_to_level(int n)
{
    uint8_t *w = snes.wram;
    w[LEVEL] = n & 0xFF; w[LEVEL + 1] = n >> 8 & 0xFF; w[MODE] = LOAD_LEVEL & 0xFF; w[MODE + 1] = LOAD_LEVEL >> 8 & 0xFF; w[MODE_BANK] = LOAD_LEVEL >> 16;
}
int game_test_level(int level, int step, bool mode_changes)
{
    if (mode_changes) {
        if (WORD(DEMO) || mode() != MAP_FRAME) return step;
        int first = room_first(level);
        go_to_level(first ? first : level);
        return first ? 1 : GAME_LEVEL_DONE;
    }
    if (step != 1 || mode() != LEVEL_FRAME) return step;
    go_to_level(level);
    return GAME_LEVEL_DONE;
}
