/* The main CPU's side of the sound, $B28000-$B284CC: sending programs, songs, samples and commands to the sound CPU. docs/sound.md
 *
 * Every message is one 16-bit word in APUIO1/2 and a running number in APUIO0. The sound CPU gives the number back when it has taken the word, so the
 * wait before a message is for the answer to the one before. The routines spin in these waits: a sound CPU that does not answer stops the game.
 * $B28000-$B2802C are only jumps to the routines, for callers in other banks. */
#include "game.h"
#include "sound.h"

enum { APUIO0 = 0x2140, APUIO1 = 0x2141, APUIO2 = 0x2142 };

enum {                                          /* commands to the running sound program: APUIO1 = command, APUIO2 = value */
    CMD_MONO    = 0xFA,                         /* 1: both sides get the mean of left and right */
    CMD_PART    = 0xFB,                         /* play tune <value> of the loaded song */
    CMD_PITCH   = 0xFC,
    CMD_VOLUME  = 0xFD,
    CMD_START   = 0xFE,                         /* the tune begins to run */
    CMD_LOADER  = 0xFF,                         /* 0 = silence, and back to the loader */
};                                              /* below $80: an effect; the value is its voice */

enum {
    SOUND_LOADER        = 0xED0000,             /* $88 bytes for $04D8 */
    SOUND_PROGRAM       = 0xED0088,             /* $67F words for $0560 */
    SOUND_PROGRAM_WORDS = 0x067F,
    SOUND_PROGRAM_AT    = 0x0560,               /* the first $100 bytes are data: 256 numbers, sample number in the game -> number in the sample directory */
    SOUND_ENTRY         = 0x0672,
    SONGS               = 0xED0D86,             /* 9 bytes for each song: 24 bits its data, 24 bits its list of samples, 24 bits its effects */
    COMMON_SAMPLES      = 0xED0F36,             /* list of the samples that stay loaded */
    SAMPLE_POINTERS     = 0xEE078A,             /* 24 bits for each sample of the game: loop offset, size in bytes, data */
    COMMON_EFFECTS      = 0xF1B663,
    SAMPLE_TABLE_AT     = 0x3100,               /* in sound memory: the sound chip's sample directory */
    SAMPLES_AT          = 0x3400,
    TABLE_BUFFER        = 0x2000,               /* in $7E */
    VOICE_BITS          = 0x81F3,               /* 1, 2, 4 ... 128, in this bank */
    SPARE_VOICE         = 4,
    SOUND_IS_OFF        = 0x8000,
};

/* rd8, not regr8: it lets the console's clock go on. The sound CPU runs by that clock and would never answer otherwise. */
static u8 port(u16 r) { return rd8(r); }
static void wait_for_apu(u8 number) { while (port(APUIO0) != number) ; }

/* $B2825E */
void send_to_apu(u16 word)
{
    wait_for_apu(ApuHandshake);
    reg16(APUIO1, word);
    reg8(APUIO0, ++ApuHandshake);
}
static void send_command(u8 command, u8 value) { send_to_apu(command | value << 8); }
/* what the registers are after a message: X the number, Y cut to its low byte (the index registers are 8 bits wide in between), carry from the wait */
static void after_message(void) { cpu.x = ApuHandshake; cpu.y &= 0xFF; cpu.xf = 0; cpu.c = 1; }
NATIVE(0xB2825E, send_to_apu, RTS, A | X | Y | C) { send_to_apu(cpu.a); after_message(); }
NATIVE(0xB2825D, send_x_to_apu, RTS, A | X | Y | C) { cpu.a = cpu.x; send_to_apu(cpu.a); after_message(); }
/* $B281FB, for other banks: X and Y stay */
NATIVE(0xB281FB, send_to_apu_far, RTL, A | X | Y | C) { send_to_apu(cpu.a); cpu.c = 1; }

/* ---- blocks ---------------------------------------------------------------------------------------------- */

static u32 upload_source(void) { return W16(0x1A) | (u32)W8(0x1C) << 16; }
static u32 in_bank(u32 address, u16 step) { return (address & 0xFF0000) | (u16)(address + step); }

/* $B28485: words from anywhere to the sound CPU's memory, for its loader. No words at all: the loader jumps to the address.
 * Leaves its pointer in $1A-$1C (moved on by whole pages), $1D the target, $1F 0 and $21 the number of words. */
#define IS_DATA(a) ((((a) & 0x8000) || ((a) & 0x400000)) && ((a) & 0xFFE000) != 0x7E0000)
static void upload_to_apu(u32 from, u16 to, u16 words)
{
    W16(0x1A) = from; W8(0x1C) = from >> 16;
    W16(0x1D) = to;
    W16(0x1F) = words;
    send_to_apu(to);
    W16(0x21) = words;
    send_to_apu(words);
    /* the pointer goes on by a page each 128 words and the count runs down in memory, as in the original */
    for (u8 at = 0; words != 0; W16(0x1F) = --words) {
        u32 source = upload_source() + at;
        /* what is sent lies in the ROM ($ED-$F1) or in the buffer at $7E2000; registers and the stack give the C other values than the original */
        ASSUME(IS_DATA(source) && IS_DATA(source + 1));
        u16 word = mem8(source & 0xFFFFFF) | mem8((source + 1) & 0xFFFFFF) << 8;
        at += 2;
        if (at == 0) W16(0x1B)++;
        send_to_apu(word);
    }
}
static void after_upload(u16 words)
{
    cpu.y = words ? (u8)(words * 2) : cpu.y;
    after_message();
    cpu.a = words * 2; cpu.c = words >> 15; set_nz(cpu.a);
}
NATIVE(0xB28485, upload_to_apu, RTS, A | X | Y | C) { u16 words = W16(0x1F); upload_to_apu(upload_source(), W16(0x1D), words); after_upload(words); }

/* $B2846C: a block that brings its target and its size (in words) along */
static u16 upload_block(u32 block)
{
    u16 to = W16(0x1D) = mem16(block);          /* kept there before the size is read, as the original does */
    u16 words = mem16(in_bank(block, 2));
    upload_to_apu(in_bank(block, 4), to, words);
    return words;
}
NATIVE(0xB2846C, upload_block, RTS, A | X | Y | C) { after_upload(upload_block(upload_source())); }

/* $B2847E */
static void start_sound_program(void) { upload_to_apu(upload_source(), SOUND_ENTRY, 0); }
NATIVE(0xB2847E, start_sound_program, RTS, A | X | Y | C) { start_sound_program(); after_upload(0); }

/* $B28273: the console's own start program in the sound CPU ($BBAA = ready) takes the first bytes: a better loader */
static void upload_sound_loader(void)
{
    enum { LOADER_AT = 0x04D8, LOADER_BYTES = 0x88 };
    for (;;) {                                  /* low byte first, and always both */
        u8 low = port(APUIO0);
        if ((low | port(APUIO1) << 8) == 0xBBAA) break;
    }
    reg16(APUIO2, LOADER_AT);
    reg16(APUIO0, 0x01CC);                      /* $CC = begin, 1 = data follow */
    wait_for_apu(0xCC);
    for (u8 i = 0; i < LOADER_BYTES; i++) {
        reg8(APUIO1, rom8(SOUND_LOADER + i));
        reg8(APUIO0, i);
        wait_for_apu(i);
    }
    reg16(APUIO0, LOADER_BYTES + 1);            /* a number skipped and a 0: jump to it */
    wait_for_apu(LOADER_BYTES + 1);
    W16(0x06) = 0;                              /* ApuHandshake, and the byte behind it */
}
NATIVE(0xB28273, upload_sound_loader, RTS, 0) { upload_sound_loader(); cpu.a = cpu.x = 0x89; cpu.y = rom8(SOUND_LOADER + 0x87); cpu.xf = 0; }

/* $B282E5 */
static void upload_sound_program(void) { upload_to_apu(SOUND_PROGRAM, SOUND_PROGRAM_AT, SOUND_PROGRAM_WORDS); }
NATIVE(0xB282E5, upload_sound_program, RTS, 0) { upload_sound_program(); after_upload(SOUND_PROGRAM_WORDS); }

/* ---- samples --------------------------------------------------------------------------------------------- */

/* In the ROM: +0 loop point from the start, +2 size, both in bytes, then the sound chip's own format */
static u32 sample_address(u16 sample)
{
    u16 times3 = (u16)(sample << 1) + sample + (sample >> 15);          /* the original's sum, with the carry it lets in */
    return rom24(SAMPLE_POINTERS + times3);
}

/* the running numbers of the samples of a list, into the table of 256 */
static void number_samples(u32 list)
{
    for (u16 sample; (sample = mem16(list)) != 0xFFFF; list += 2) {
        W8(0x7E0000 + TABLE_BUFFER + sample) = ApuNewSampleNo;
        ApuNewSampleNo = (u8)(ApuNewSampleNo + 1);
    }
}

/* $B28349: loads the samples of the list at SampleList behind what is there: first the sample directory (it always sends all up to its end),
 * then for a song's list the table that gives each sample its number, then the samples themselves. */
static void upload_samples(void)
{
    const u32 list = SampleList | (u32)(SampleListBank & 0xFF) << 16;
    const bool common = SampleList == (COMMON_SAMPLES & 0xFFFF) && SampleListBank == COMMON_SAMPLES >> 16;
    const u16 table_at = ApuNewSampleAt, first_data_at = ApuNewDataAt;
    u16 sample, count = 0;

    ApuNewSampleNo = 0;                         /* the common samples have the numbers from 0 on, in every list again */
    W16(0x22) = 0;                              /* scratch; the uploads leave their size in $21-$22 */
    for (; (sample = mem16(list + 2 * count)) != 0xFFFF; count++) {
        u32 head = sample_address(sample);
        u16 entry = TABLE_BUFFER + 4 * count;
        W16(0x7E0000 + entry) = ApuNewDataAt;
        W16(0x7E0002 + entry) = ApuNewDataAt + mem16(head);
        ApuNewDataAt += mem16(head + 2);
    }
    ApuNewSampleAt += 4 * count;
    upload_to_apu(0x7E0000 + TABLE_BUFFER, table_at, (u16)(SAMPLES_AT - table_at + 1) >> 1);

    if (!common) {
        number_samples(COMMON_SAMPLES);
        number_samples(list);
        upload_to_apu(0x7E0000 + TABLE_BUFFER, SOUND_PROGRAM_AT, 0x80);
    }

    ApuNewDataAt = first_data_at;
    for (count = 0; (sample = mem16(list + 2 * count)) != 0xFFFF; count++) {
        u32 head = sample_address(sample);
        u16 size = mem16(in_bank(head, 2)), to = ApuNewDataAt;
        ApuNewDataAt += size;
        upload_to_apu(in_bank(head, 4), to, (u16)(size + 1) >> 1);
    }
    W16(0x24) = 2 * count; W16(0x26) = SampleList; W16(0x28) = SampleListBank; W16(0x2A) = table_at; W16(0x2C) = first_data_at;       /* scratch */
}
NATIVE(0xB28349, upload_samples, RTS, 0) { upload_samples(); after_message(); }

/* $B282FD: the samples that stay loaded (effects). Remembers where a song's own ones begin. */
static void upload_common_samples(void)
{
    SampleList = COMMON_SAMPLES & 0xFFFF;
    SampleListBank = COMMON_SAMPLES >> 16;
    ApuNewSampleAt = SAMPLE_TABLE_AT;
    ApuNewDataAt = SAMPLES_AT;
    upload_samples();
    ApuSongSamples = ApuNewSampleAt;
    ApuSongData = ApuNewDataAt;
    ApuSongSampleNo = ApuNewSampleNo;           /* always 0: upload_samples counts a song's list only */
}
NATIVE(0xB282FD, upload_common_samples, RTS, 0) { upload_common_samples(); after_message(); }

/* ---- songs ----------------------------------------------------------------------------------------------- */

static u32 song_record(void)
{
    u16 song = SongNumber;
    return SONGS + (u16)(song * 9 + (song >> 13 & 1));                  /* the original's sum, with the carry it lets in */
}

/* $B28325: over the samples of the song before */
static void upload_song_samples(void)
{
    u32 record = song_record();
    SampleList = rom16(record + 3);
    SampleListBank = rom16(record + 5);         /* with a byte of the next pointer above it */
    ApuNewSampleAt = ApuSongSamples;
    ApuNewDataAt = ApuSongData;
    ApuNewSampleNo = ApuSongSampleNo;
    upload_samples();
}
NATIVE(0xB28325, upload_song_samples, RTS, 0) { upload_song_samples(); after_message(); }

/* $B282B5 */
static void upload_song_at(u8 field)
{
    u32 record = song_record();
    W16(0x1A) = rom16(record + field);
    W16(0x1C) = rom16(record + field + 2);      /* the bank, with a byte of the next pointer above it; upload_block() overwrites that one */
    upload_block(upload_source());
}
static void upload_song_data(void) { upload_song_at(0); }
NATIVE(0xB282B5, upload_song_data, RTS, 0) { upload_song_data(); after_message(); }

/* $B282CD: effects that belong to the song's kind of level */
static void upload_song_effects(void) { upload_song_at(6); }
NATIVE(0xB282CD, upload_song_effects, RTS, 0) { upload_song_effects(); after_message(); }

/* $B2802D: everything that stays in the sound CPU's memory; it is left waiting, without a tune */
void init_sound(void)
{
    upload_sound_loader();
    upload_sound_program();
    upload_common_samples();
    upload_block(COMMON_EFFECTS);
    start_sound_program();
}
NATIVE(0xB2802D, init_sound, RTL, 0) { init_sound(); after_message(); }

/* $B2804B: silence, and the song into the sound CPU's memory. It is heard after start_song. */
void load_song(u16 song)
{
    SongNumber = song;
    send_command(CMD_LOADER, 0);
    upload_song_samples();
    upload_song_data();
    upload_song_effects();
    start_sound_program();
}
NATIVE(0xB2804B, load_song, RTL, 0) { load_song(cpu.a); after_message(); }

/* $B28104: nothing waits, no voice is held. What voice 0 was sent last stays, and what voices 1-7 are to hold: the original clears $0421-$0428. */
void reset_effects(void)
{
    for (int i = 0x0421; i <= 0x0428; i++) W8(i) = 0;
    for (int i = 0; i < 16; i += 2) EFFECT_QUEUE(i) = 0;
    W16(0x0430) = 0;                            /* ReservedVoices, and the byte behind it */
    QueueWrite = 0;
    QueueSentFrame = 0;
    QueueRead = 2;                              /* the first effect goes into the slot behind QueueWrite */
}
NATIVE(0xB28104, reset_effects, RTL, 0) { reset_effects(); cpu.a = 2; cpu.x = 0xFFFF; }

static void start_tune(void)
{
    send_command(CMD_START, 0);
    send_to_apu((u16)(MonoSound << 8 | MonoSound >> 8) | CMD_MONO);     /* 0 or 1, as the value */
}

/* $B28064 */
void start_song(void)
{
    reset_effects();
    start_tune();
}
NATIVE(0xB28064, start_song, RTL, 0) { start_song(); after_message(); }

/* $B2807D */
void play_song(u16 song)
{
    load_song(song);                            /* the original has the same calls here once more */
    start_song();
}
NATIVE(0xB2807D, play_song, RTL, 0) { play_song(cpu.a); after_message(); }

/* $B280E5 */
void change_song_part(u16 part)
{
    send_command(CMD_PART, part);
    start_tune();
}
NATIVE(0xB280E5, change_song_part, RTL, 0) { change_song_part(cpu.a); after_message(); }

/* $B280AA */
void play_song_part(u16 part_and_song)
{
    load_song(part_and_song & 0xFF);
    reset_effects();
    change_song_part(part_and_song >> 8);
}
NATIVE(0xB280AA, play_song_part, RTL, 0) { play_song_part(cpu.a); after_message(); }

/* ---- effects --------------------------------------------------------------------------------------------- */

static bool sound_is_off(void) { return SoundOff & SOUND_IS_OFF; }
static u8 voice_bit(u8 voice) { return rom8(0xB20000 + VOICE_BITS + voice); }

/* $B28249, $B28235: never seen running. In DKC2 they change the effect that sounds on voice 5. */
void set_sound_volume(u16 percent) { if (!sound_is_off()) send_command(CMD_VOLUME, percent); }
NATIVE(0xB28249, set_sound_volume, RTL, 0) { bool off = sound_is_off(); set_sound_volume(cpu.a); if (!off) after_message(); }
void set_sound_pitch(u16 pitch) { if (!sound_is_off()) send_command(CMD_PITCH, pitch); }
NATIVE(0xB28235, set_sound_pitch, RTL, 0) { bool off = sound_is_off(); set_sound_pitch(cpu.a); if (!off) after_message(); }

/* $B28172: at once, also while the sound is off. The voice is held until effect 0 is sent to it.
 * Bug of the original: it does not set the data bank. What was sent, the held voices and the voice's bit are read and written in the bank of
 * whoever calls; banks other than $B2 have other bytes at $81F3. Voices 8-15 would write into what the voices are to hold. */
void play_effect(u16 request)
{
    u8 voice = request >> 8 & 15, effect = request;
    u32 theirs = (u32)cpu.db << 16;
    bus_write(theirs + 0x0420 + voice, effect);
    u8 bit = mem8(theirs + VOICE_BITS + voice), held = mem8(theirs + 0x0430);
    bus_write(theirs + 0x0430, effect ? held | bit : held & ~bit);
    send_to_apu(voice << 8 | mem8(theirs + 0x0420 + voice));
}
NATIVE(0xB28172, play_effect, RTL, A | X | Y | C) { play_effect(cpu.a); cpu.a &= 0x0FFF; cpu.m = 0; after_message(); }

/* $B28207: on a voice that holds an effect it is played on voice 4 instead, or not at all */
void play_effect_if_free(u16 request)
{
    u8 voice = request >> 8, effect = request;
    if (sound_is_off()) return;
    if (ReservedVoices & voice_bit(voice)) {
        voice = SPARE_VOICE;
        if (ReservedVoices & voice_bit(voice)) return;
    }
    send_to_apu(voice << 8 | effect);
}
NATIVE(0xB28207, play_effect_if_free, RTL, X | Y | C) { u8 number = ApuHandshake; play_effect_if_free(cpu.a); if (ApuHandshake != number) cpu.c = 1; }      /* carry: set by the wait if it was sent */

/* $B28124: puts an effect into the queue. The same as the last one, or no room: nothing happens. */
void queue_effect(u16 request)
{
    if (sound_is_off()) return;
    ASSUME(QueueWrite <= 14);                   /* set only here and in reset_effects */
    if (EFFECT_QUEUE(QueueWrite) == request) return;
    u16 next = (QueueWrite + 2) & 14;
    if (EFFECT_QUEUE(next)) return;
    EFFECT_QUEUE(next) = request;
    QueueWrite = next;
}
NATIVE(0xB28124, queue_effect, RTL, X | Y | C | V)
{
    if (!sound_is_off()) cpu.c = cpu.a >= EFFECT_QUEUE(QueueWrite);     /* from the comparison with the last one */
    cpu.v = SoundOff >> 14 & 1;
    queue_effect(cpu.a);
}

/* $B2814E: the effect that shall sound on a voice and hold it; run_effect_queue sends it when the queue has nothing. 0 gives the voice back.
 * It is taken if nothing is wanted there yet, or if it is what sounds there now. */
void hold_effect(u16 request)
{
    u8 voice = request >> 8 & 7, effect = request;
    if (sound_is_off()) return;
    if (HELD_ON_VOICE(voice) == 0 || effect == SENT_ON_VOICE(voice)) HELD_ON_VOICE(voice) = effect;
}
NATIVE(0xB2814E, hold_effect, RTL, X | Y | C)
{
    u8 voice = cpu.a >> 8 & 7;
    if (!sound_is_off() && HELD_ON_VOICE(voice)) cpu.c = (u8)cpu.a >= SENT_ON_VOICE(voice);     /* from the comparison with what sounds; else as it was */
    hold_effect(cpu.a);
}

/* $B28196: once in a frame. Sends one effect of the queue, but not in a frame in which the queue sent one already; if there is none, the first voice
 * (from 7 down) that is to hold another effect than it was sent. */
static int voice_to_change(void)                 /* the highest voice that is to hold another effect than it was sent last; -1: none */
{
    for (int voice = 7; voice >= 0; voice--) if (HELD_ON_VOICE(voice) != SENT_ON_VOICE(voice)) return voice;
    return -1;
}
void run_effect_queue(void)
{
    ASSUME(QueueRead <= 14);                    /* set only here and in reset_effects */
    bool sent_this_frame = QueueSentFrame == FrameCount;
    if (!sent_this_frame) {
        u16 request = EFFECT_QUEUE(QueueRead);
        if (request) {
            EFFECT_QUEUE(QueueRead) = 0;
            play_effect_if_free(request);       /* lost if the sound is off */
            QueueRead = (QueueRead + 2) & 14;
            QueueSentFrame = FrameCount;
            return;
        }
    }
    int voice = voice_to_change();
    if (voice < 0) return;
    u8 effect = SENT_ON_VOICE(voice) = HELD_ON_VOICE(voice);
    /* The original's bug: "no effect" is tested with 16 bits, and the high byte is left over from the frame count when the queue has sent in this frame
     * already. From frame 256 on a voice that is let go then stays reserved. docs/sound.md */
    bool lets_go = effect == 0 && !(sent_this_frame && FrameCount >> 8);
    if (lets_go) ReservedVoices &= ~voice_bit(voice);
    else ReservedVoices |= voice_bit(voice);
    send_to_apu(voice << 8 | effect);
}
NATIVE(0xB28196, run_effect_queue, RTL, X | Y)
{
    u16 slot = QueueRead;
    bool from_queue = QueueSentFrame != FrameCount && EFFECT_QUEUE(QueueRead) != 0;
    int voice = voice_to_change();
    run_effect_queue();
    if (from_queue) cpu.x = slot;                                       /* play_effect_if_free keeps X and Y */
    else if (voice < 0) cpu.x = 0xFFFF;
    else { cpu.y = SENT_ON_VOICE(voice); after_message(); }
}
