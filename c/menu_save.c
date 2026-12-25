/* Saved games: three files in the battery memory, the copy of the one that is played at $7E2AF4, and the table of the best times. docs/menu.md */
#include "menu.h"

#define GameProgressFlags W16(0x06A1)

/* $80912F: 5 lives, or 50 with the code for them */
void set_lives(void)
{
    Lives = (ModeFlags & 0x0010) ? 50 : 5;
}
NATIVE(0x80912F, set_lives, RTS, 0) { set_lives(); }

/* $809177: the sum and the exclusive or of the words from +6 to the end. A sum of 0 is stored as 1: a file whose first word is 0 is empty. */
void checksums(void)
{
    u32 file = save_ptr();
    ASSUME(file == (0x7E0000 | SAVE_COPY) || (file >> 16 == SRAM_BANK && (file & 0xFFFF) >= 0x6000 && (file & 0xFFFF) + SAVE_SIZE <= 0x6800));     /* the copy, or a file of the table $809171: never the memory that holds the sums themselves */
    u16 sum = 0, x = 0;
    for (int i = SAVE_CHECKED_FROM; i != SAVE_SIZE; i += 2) sum += mem16(file + i);
    for (int i = SAVE_CHECKED_FROM; i != SAVE_SIZE; i += 2) x ^= mem16(file + i);
    Check1 = sum ? sum : 1;
    Check2 = x;
}
NATIVE(0x809177, checksums, RTS, 0) { checksums(); }

/* $809141: the mark ($52, and whose turn it was) with 0-2 for the players, and both checksums */
bool slot_is_valid(void)
{
    u32 file = save_ptr();
    u16 mark = mem16(file + SAVE_MARK) & 0xFFFE;
    if (mark != 0x0052 && mark != 0x0152 && mark != 0x0252) return false;
    checksums();
    return mem16(file + SAVE_SUM) == Check1 && mem16(file + SAVE_XOR) == Check2;
}
NATIVE(0x809141, slot_is_valid, RTS, C) { cpu.c = slot_is_valid(); }

static u16 slot_address(void)
{
    ASSUME(SaveSlot < 3);                       /* the cursor on one of three files; the table has three entries */
    return rom16(SLOT_TABLE + SaveSlot * 2);
}

/* $8091CB: the copy goes to its file */
void write_slot(void)
{
    Tmp1A = slot_address();
    Tmp1C = SRAM_BANK;
    for (int i = 0; i < SAVE_SIZE; i++) SRAM8(Tmp1A + i) = W8(SAVE_COPY + i);
}
NATIVE(0x8091CB, write_slot, RTS, 0) { write_slot(); cpu.db = 0x80; }

/* $8091EC: the file to the copy */
void read_slot(void)
{
    Tmp1A = slot_address();
    Tmp1C = SRAM_BANK;
    for (int i = 0; i < SAVE_SIZE; i++) W8(SAVE_COPY + i) = SRAM8(Tmp1A + i);
}
NATIVE(0x8091EC, read_slot, RTS, 0) { read_slot(); cpu.db = 0x80; }

/* where the player whose turn it is has his part of the copy */
static u16 point_to_player(void)
{
    SavePtr = SAVE_COPY;
    SavePtrBank = 0x7E;
    u16 part = SAVE_COPY + ((TwoPlayerMode == 2 && PlayersTurn != 0) ? SAVE_PLAYER_2 : SAVE_PLAYER_1);
    PlayerPtr = part;
    PlayerPtrBank = 0x7E;
    return part;
}

/* $80B18E: how much of the game is done, in per cent (to 103, probably): each level's bits $1C all set, its bit 2, and some more */
u16 count_percent(void)
{
    u16 n = 0;
    for (int i = 0x4C; i >= 0x10; i--) {
        u8 level = W8(0x0632 + i);
        if (level & 0x02) n++;
        if ((level & 0x1C) == 0x1C) n++;
    }
    n--;
    if (W16(0x0655) & 0x0002) n++;
    if (W16(0x0655) & 0x0200) n++;
    if (GameFlags2 & 0x0040) n++;
    if (n == 0x67) {
        if (!(GameProgressFlags & 0xC000)) n++;
        if ((GameProgressFlags & 0x8080) == 0x8080) n += 2;
    }
    Tmp1A = n;
    return n;
}
NATIVE(0x80B18E, count_percent, RTS, A) { cpu.a = count_percent(); }

/* $80920D: the game as it stands goes into the copy: the file's head, the part of the player whose turn it is, the checksums */
void pack_game(void)
{
    W8(SAVE_COPY + SAVE_PLAYERS) = TwoPlayerMode;
    W8(SAVE_COPY + SAVE_MARK) = (PlayersTurn & 1) | 0x52;
    u16 p = point_to_player();
    W16(p + PL_TIME) = PlayTime0;
    W16(p + PL_TIME + 2) = PlayTime1;
    for (int i = 9; i >= 0; i--) W8(p + PL_NAME + i) = W8(PLAYER_NAME + i);
    W8(p + PL_PERCENT) = count_percent();
    W16(p + PL_FLAGS) = GameFlags;
    W16(p + PL_FLAGS2) = GameFlags2 & 0xFFDF;
    W16(p + PL_BEAR_COINS) = BearCoins;
    W16(p + PL_BONUS_COINS) = BonusCoins;
    W16(p + PL_BIRDS) = BirdsFound;
    W16(p + PL_DK_COINS) = DkCoins;
    W16(p + PL_05D1) = W16(0x05D1);
    for (int i = 0xBF; i >= 0; i--) W8(p + PL_PROGRESS + i) = W8(0x05E3 + i);
    W8(p + PL_LANGUAGE) = Language;
    W8(p + PL_STEREO) = StereoMono;
    W8(p + PL_KONG) = KongInFront;
    checksums();
    W16(SAVE_COPY + SAVE_SUM) = Check1;
    W16(SAVE_COPY + SAVE_XOR) = Check2;
}
NATIVE(0x80920D, pack_game, RTS, 0) { pack_game(); }

/* $8092F2: the other way: the part of the player whose turn it is becomes the game's variables. Not the lives. */
void unpack_game(void)
{
    u16 p = point_to_player();
    GameFlags = W16(p + PL_FLAGS);
    GameFlags2 = W16(p + PL_FLAGS2);
    PlayTime0 = W16(p + PL_TIME);
    PlayTime1 = W16(p + PL_TIME + 2);
    for (int i = 9; i >= 0; i--) W8(PLAYER_NAME + i) = W8(p + PL_NAME + i);
    BearCoins = W16(p + PL_BEAR_COINS);
    BonusCoins = W16(p + PL_BONUS_COINS);
    BirdsFound = W16(p + PL_BIRDS);
    DkCoins = W16(p + PL_DK_COINS);
    W16(0x05D1) = W16(p + PL_05D1);
    for (int i = 0xBF; i >= 0; i--) W8(0x05E3 + i) = W8(p + PL_PROGRESS + i);
    W8(0x06D6) = W8(p + PL_LANGUAGE);
    W8(0x0432) = W8(p + PL_STEREO);
    W8(0x05B5) = W8(p + PL_KONG);
}
NATIVE(0x8092F2, unpack_game, RTS, 0) { unpack_game(); }

/* $8092EB: the file SaveSlot is read and becomes the game */
NATIVE(0x8092EB, load_game, RTL, 0) { read_slot(); unpack_game(); cpu.db = 0x80; }

/* $8093C7, $8093FF: the variables that each player has for himself ($C0-$C5, $05AF-$06A2) go to his place in the buffer, and come from there */
static u16 swap_place(void)
{
    TextBank = 0x7E;
    TextAt = SWAP_BUFFER + (PlayersTurn ? 0xFA : 0);
    return TextAt;
}
void store_player(void)
{
    u16 to = swap_place();
    for (int i = 0; i < 6; i++) W8(to + i) = W8(0x00C0 + i);
    for (int i = 0; i < 0xF4; i++) W8(to + 6 + i) = W8(0x05AF + i);
}
NATIVE(0x8093C7, store_player, RTS, 0) { store_player(); }
void fetch_player(void)
{
    u16 from = swap_place();
    for (int i = 0; i < 6; i++) W8(0x00C0 + i) = W8(from + i);
    for (int i = 0; i < 0xF4; i++) W8(0x05AF + i) = W8(from + 6 + i);
}
NATIVE(0x8093FF, fetch_player, RTS, 0) { fetch_player(); }

/* $80939D: the other player's turn */
void swap_players(void)
{
    store_player();
    PlayersTurn ^= 1;
    fetch_player();
}
NATIVE(0x80939D, swap_players, RTS, 0) { swap_players(); }
NATIVE(0x809399, swap_players_far, RTL, 0) { swap_players(); }

/* $8093AD, $8093BA: the present player is put away, and player 1 (or 2) is taken as the file has him */
static void player_from_file(u16 which)
{
    PlayersTurn = which;
    read_slot();
    unpack_game();
}
NATIVE(0x8093AD, player_1_from_file, RTS, 0) { store_player(); player_from_file(0); cpu.db = 0x80; }
NATIVE(0x8093BA, player_2_from_file, RTS, 0) { player_from_file(1); cpu.db = 0x80; }

/* $8091A9: the game is saved */
void save_game(void)
{
    pack_game();
    write_slot();
}
NATIVE(0x8091A9, save_game, RTS, 0) { save_game(); cpu.db = 0x80; }
NATIVE(0x8091A3, save_game_far, RTL, 0) { save_game(); }

/* $8091B0: in a game by turns the other player's part is saved first */
void save_both_players(void)
{
    if (TwoPlayerMode == 2) {
        swap_players();
        save_game();
        swap_players();
    }
    save_game();
}
NATIVE(0x8091B0, save_both_players, RTS, 0) { save_both_players(); cpu.db = 0x80; }

/* $8099B3: flags of a code; one with an upper byte replaces the upper byte that is there */
void set_mode_flags(u16 flags)
{
    Tmp1A = flags;
    if (flags & 0xFF00) ModeFlags &= ~0xFF00;
    ModeFlags |= flags;
}
NATIVE(0x8099B3, set_mode_flags, RTS, 0) { set_mode_flags(cpu.a); }

/* $8096C2: on to the map */
void go_to_map(void)
{
    ModeRoutine = 0x8009;
    W16(0x0050) = cpu.x = 0x00B4;
    cpu.a = 0x8362;
    leave_to(0x80803C);
}

/* $8090F4: the copy becomes the game, for one player or for both, with new lives */
void start_game(void)
{
    PlayersTurn = 0;
    TwoPlayerMode = W16(SAVE_COPY + SAVE_PLAYERS) & 3;
    unpack_game();
    if (TwoPlayerMode == 2) {
        swap_players();
        unpack_game();
        set_lives();
        swap_players();
    }
    set_lives();
    PlayersTurn = 0;
    ModeFlags &= ~0xC000;
    set_mode_flags(GameProgressFlags);
    go_to_map();
}

/* ---- the best times ---- */

/* $80BBCB */
void checksum_times(void)
{
    u16 sum = 0, x = 0;
    for (int i = 0; i != 0x50; i += 2) sum += SRAM16(SRAM_TIMES + i);
    for (int i = 0; i != 0x50; i += 2) x ^= SRAM16(SRAM_TIMES + i);
    Check1 = sum;
    Check2 = x;
}
NATIVE(0x80BBCB, checksum_times, RTS, 0) { checksum_times(); }

/* $80BC0B: the table as the cartridge has it ($80C608: five addresses; a name whose last letter has bit 7, then time and per cent), into memory, last record first */
void default_times(void)
{
    Tmp1A = 0;
    for (int n = 8; n >= 0; n -= 2) {
        u32 from = 0x800000 | rom16(0x80C608 + n);
        u16 record = TIMES_COPY + Tmp1A, to = record + TIME_NAME;
        u8 letter;
        do { letter = rom8(from++); W8(to++) = letter; } while (!(letter & 0x80));
        W8(record + TIME_PLAYERS) = 0;
        W16(record + TIME_TIME) = rom16(from);
        W16(record + TIME_TIME + 2) = rom16(from + 2);
        W16(record + TIME_TIME + 3) = rom16(from + 3);
        Tmp1A += TIME_SIZE;
    }
}
NATIVE(0x80BC0B, default_times, RTS, 0) { default_times(); }

/* $80BC7E */
static void times_to_battery(void)
{
    for (int i = 0; i < 0x50; i++) SRAM8(SRAM_TIMES + i) = W8(TIMES_COPY + i);
}
NATIVE(0x80BC7E, times_to_battery, RTS, 0) { times_to_battery(); }

/* $80BBF5: the cartridge's table goes to the battery memory */
void reset_times(void)
{
    default_times();
    times_to_battery();
    checksum_times();
    SRAM16(SRAM_TIMES_SUM) = Check1;
    SRAM16(SRAM_TIMES_XOR) = Check2;
}
NATIVE(0x80BBF5, reset_times, RTS, 0) { reset_times(); }

/* $80BBA6: a battery memory without the mark gets it, and the table */
static void mark_battery(void)
{
    if (SRAM16(SRAM_MARK) == 0x5269 && SRAM16(SRAM_MARK + 2) == 0x5241) return;
    SRAM16(SRAM_MARK) = 0x5269;
    SRAM16(SRAM_MARK + 2) = 0x5241;
    reset_times();
}
NATIVE(0x80BBA6, mark_battery, RTS, 0) { mark_battery(); }

/* $80BC55: the table into memory; the cartridge's if the checksums are wrong (the battery memory stays as it is) */
void load_times(void)
{
    checksum_times();
    if (SRAM16(SRAM_TIMES_SUM) != Check1 || SRAM16(SRAM_TIMES_XOR) != Check2) { default_times(); return; }
    for (int i = 0; i < 0x50; i++) W8(TIMES_COPY + i) = SRAM8(SRAM_TIMES + i);
}
NATIVE(0x80BC55, load_times, RTS, 0) { load_times(); }

/* $80B53B: the game that has ended is written above record `above` (offset; -$10 = it is the best); `moved` bytes below go down by one record */
static void insert_time(u16 above, u16 moved, u16 percent)
{
    Check1 = above;
    TimesRank = (u16)(0x40 - above) >> 4;
    for (int i = 0; i < moved; i++) SRAM8(0x6061 - i) = SRAM8(0x6051 - i);
    u16 record = SRAM_TIMES + (u16)(above + TIME_SIZE);
    SRAM8(record + TIME_PERCENT) = percent;
    SRAM16(record + TIME_TIME) = PlayTime0;
    SRAM16(record + TIME_TIME + 2) = PlayTime1;
    SRAM16(record + TIME_PLAYERS) = TwoPlayerMode;
    for (int i = 0; i < 10; i++) SRAM8(record + TIME_NAME + i) = W8(PLAYER_NAME + i);
}
NATIVE(0x80B53B, insert_time, RTS, 0) { ASSUME((s16)cpu.x >= -0x10 && (s16)cpu.x <= 0x30 && cpu.x % 16 == 0 && Tmp1C <= 0x40);     /* record_time() counts both in steps of a record */ insert_time(cpu.x, Tmp1C, Tmp1A); cpu.db = 0x80; }

/* $80B4C8: the game of file SaveSlot has ended: does it belong into the table? More per cent is better, then less time. A game that used a
 * code (GameFlags2 $40 without $80, probably) is not taken. Returns whether it went in. */
static bool record_time(void)
{
    read_slot();
    unpack_game();
    TimesRank = 0;
    u16 percent = count_percent();
    GameFlags2 |= 0x0800;
    if ((GameFlags2 & 0x0040) && !(GameFlags2 & 0x0080)) return false;
    Tmp1C = 0xFFF0;
    s16 at = 0x40;
    for (; at >= 0; at -= TIME_SIZE) {
        u16 theirs = SRAM8(SRAM_TIMES + TIME_PERCENT + at);
        bool better;
        if ((s16)(theirs - percent) < 0) better = true;
        else if (theirs != percent) better = false;
        else if (SRAM16(SRAM_TIMES + TIME_TIME + 2 + at) != PlayTime1) better = !((u16)(SRAM16(SRAM_TIMES + TIME_TIME + 2 + at) - PlayTime1) & 0x8000);
        else better = !((u16)(SRAM16(SRAM_TIMES + TIME_TIME + at) - PlayTime0) & 0x8000);
        if (!better) break;
        Tmp1C += TIME_SIZE;
    }
    if ((s16)Tmp1C < 0) return false;
    insert_time(at, Tmp1C, percent);
    checksum_times();
    SRAM16(SRAM_TIMES_SUM) = Check1;
    SRAM16(SRAM_TIMES_XOR) = Check2;
    return true;
}
NATIVE(0x80B4C8, record_time, RTL, C) { cpu.c = record_time(); cpu.db = 0x80; }
