/* c/sound.c: what the main CPU does for the sound, $B28000-$B284CC. docs/sound.md
 * A request is voice << 8 | effect: effect $00-$7F, voice 0-7 of the sound chip. */
#ifndef SOUND_H
#define SOUND_H
#include "game.h"

/* what the main CPU remembers about the sound CPU (names: cfg/ram.d/sound.txt) */
#define ApuHandshake     W8(0x0006)             /* number of the next message; the sound CPU answers a message by giving its number back */
#define SongNumber       W16(0x0008)
#define SampleList       W16(0x000A)            /* 24-bit address of a list of samples (words, ends with $FFFF) */
#define SampleListBank   W16(0x000C)
#define ApuNewDataAt     W16(0x000E)            /* sound memory: where the next sample goes */
#define ApuSongData      W16(0x0010)            /* ... where a song's own samples start, behind the ones that always stay */
#define ApuNewSampleAt   W16(0x0012)            /* sound memory: where the next entries of the sample directory go */
#define ApuSongSamples   W16(0x0014)            /* ... where a song's own entries start */
#define ApuNewSampleNo   W16(0x0016)            /* number the next sample gets */
#define ApuSongSampleNo  W16(0x0018)
#define SENT_ON_VOICE(v) W8(0x0420 + (v))       /* the effect sent last for each of the 8 voices, by play_effect and run_effect_queue */
#define HELD_ON_VOICE(v) W8(0x0428 + (v))       /* the effect that shall sound on each voice (hold_effect); run_effect_queue sends what differs */
#define ReservedVoices   W8(0x0430)             /* a bit for each voice that holds an effect: queued effects keep off it */
#define MonoSound        W16(0x0432)            /* 1: both sides get the same; sent whenever a tune starts */
#define QueueRead        W16(0x0434)            /* 0-14 */
#define QueueWrite       W16(0x0436)            /* the slot filled last */
#define QueueSentFrame   W16(0x0438)            /* FrameCount when the queue sent something last: at most one effect in a frame */
#define EFFECT_QUEUE(i)  W16(0x043A + (i))      /* 8 words, i even; 0 = free */
#define SoundOff         W16(0x044A)            /* bit 15: effects are not played (the pictures before the title, the end of a demonstration) */

void send_to_apu(u16 word);                     /* $B2825E, far $B28027: waits for the sound CPU */
void init_sound(void);                          /* $B28000: loader, program, the samples and effects that always stay */
void load_song(u16 song);                       /* $B28003: silence, and the song into the sound CPU's memory */
void start_song(void);                          /* $B28006: forgets waiting effects, the tune begins */
void play_song(u16 song);                       /* $B28009: both */
void play_song_part(u16 part_and_song);         /* $B2800C: part << 8 | song */
void change_song_part(u16 part);                /* $B2800F: another tune of the song that is loaded */
void queue_effect(u16 request);                 /* $B28012: plays it in one of the next frames, on voice 4 if its own holds an effect */
void run_effect_queue(void);                    /* $B28015: once in a frame */
void play_effect_if_free(u16 request);          /* $B28018: at once; on voice 4 if its own holds an effect, or not at all */
void play_effect(u16 request);                  /* $B2801B: at once; the voice is held until effect 0 is sent to it. cpu.db must be the caller's, as for original(): the original reads a table through it */
void set_sound_volume(u16 percent);             /* $B2801E: probably the volume of the effect on voice 5, as in DKC2; never seen */
void set_sound_pitch(u16 pitch);                /* $B28021: probably its pitch; never seen */
void hold_effect(u16 request);                  /* $B28024: this effect shall sound on this voice from the next free frame on; 0 lets go */
void reset_effects(void);                       /* $B2802A: nothing waits, no voice is held */
#endif
