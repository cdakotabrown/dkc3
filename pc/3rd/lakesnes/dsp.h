#ifndef DSP_H
#define DSP_H

#include <stdint.h>
#include <stdbool.h>

typedef struct Dsp Dsp;

#include "apu.h"
#include "statehandler.h"

typedef struct DspChannel {
  // pitch
  uint16_t pitchCounter;
  // brr decoding
  int16_t decodeBuffer[12];
  uint8_t bufferOffset;
  uint16_t decodeOffset;
  uint8_t blockOffset; // offset within brr block
  uint8_t startDelay;
  // envelope
  uint8_t adsrState; // 0: attack, 1: decay, 2: sustain, 3: release
  uint16_t preclampGain; // for bent increase
  uint16_t gain;
  uint8_t envxLatch; // envelope as ENVX will show it, on its way to the register
} DspChannel;

struct Dsp {
  Apu* apu;
  // the registers as the sound CPU reads and writes them
  uint8_t ram[0x80];
  // 8 channels
  DspChannel channel[8];
  // libble: the chip works a sample out over 32 clocks (one per SPC cycle); step says which is next
  uint8_t step;
  uint8_t hold; // libble: cycles for which the chip stands still; not 0 only after a state of the old DSP was loaded (dsp_loadOldState)
  // libble: FLG as the chip uses it. After power-on it is $E0; what the register shows then is ram[0x6c]
  uint8_t flg;
  uint16_t counter;
  bool evenCycle;
  // libble: values the chip reads from its registers or the RAM at one clock and uses at later ones
  uint8_t konLatch;      // KON as polled every second sample
  uint8_t newKon;        // KON as written, bits taken away once they were polled
  uint8_t koffLatch;
  uint8_t pmonLatch;
  uint8_t nonLatch;
  uint8_t eonLatch;
  uint8_t dirLatch;
  uint8_t srcnLatch;
  uint8_t adsr0Latch;
  uint8_t esaLatch;
  uint8_t echoOffLatch;  // FLG as read for the echo writes
  uint8_t brrHeader;
  uint8_t brrByte;
  uint8_t loopedLatch;
  uint8_t endxBuf;       // on their way to ENDX, OUTX, ENVX
  uint8_t outxBuf;
  uint8_t envxBuf;
  uint16_t dirAdr;
  uint16_t brrNextAdr;
  uint16_t pitchLatch;
  uint16_t echoPtr;
  int16_t outLatch;      // the last voice's sample (with envelope)
  // accumulation
  int16_t mainOut[2];
  int16_t echoOut[2];
  int16_t echoIn[2];
  int16_t firSum[2];
  int16_t sampleOutL;
  // noise
  int16_t noiseSample;
  // echo
  uint16_t echoLength;
  uint16_t echoBufferIndex;
  uint8_t firBufferIndex;
  int16_t firBufferL[8];
  int16_t firBufferR[8];
  // sample ring buffer (1024 samples, *2 for stereo)
  int16_t sampleBuffer[0x400 * 2];
  uint16_t sampleOffset; // current offset in samplebuffer
  // libble: volumes for the tune and for the effects, see dsp_split. Not part of a state: nothing the chip does depends on it
  struct {
    double tune, effects;    // 1 = as on the console
    uint16_t effectFlags;    // where the game's sound program says for each voice whether an effect has it; 0 = no split
    uint8_t konEffect, voiceEffect; // bit per voice: the note keyed on last, the one that sounds
    int mainOut[2], echoOut[2], echoIn[2]; // the effects' share of the values of the same names
    int buffer[0x2000][2];   // ... of the echo buffer
    int16_t written[0x2000][2]; // what the chip wrote there: something else = the sound CPU has been at it
    int fir[8][2];
    int outL;
    uint16_t place;          // the chip's place in the echo buffer, counted from its start
  } split;
};

Dsp* dsp_init(Apu* apu);
void dsp_free(Dsp* dsp);
void dsp_reset(Dsp* dsp);
void dsp_handleState(Dsp* dsp, StateHandler* sh);
enum { DSP_OLD_STATE_SIZE = 681 };              // libble: bytes of a state in LakeSnes's layout
void dsp_loadOldState(Dsp* dsp, StateHandler* sh); // libble: reads one (states of the program before the DSP was rewritten)
bool dsp_stateValid(const Dsp* dsp); // libble: nothing in a loaded state can make the DSP index outside its arrays
void dsp_cycle(Dsp* dsp);            // libble: once per SPC cycle (it was once per 32)
void dsp_splitClear(Dsp* dsp);
extern unsigned dsp_overTheLimit;   // front (dkc3): see dsp.c
uint8_t dsp_read(Dsp* dsp, uint8_t adr);
void dsp_write(Dsp* dsp, uint8_t adr, uint8_t val);
void dsp_getSamples(Dsp* dsp, int16_t* sampleData, int samplesPerFrame);

#endif
