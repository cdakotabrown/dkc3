
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

#include "dsp.h"
#include "apu.h"
#include "statehandler.h"

static const int rateValues[32] = {
  0, 2048, 1536, 1280, 1024, 768, 640, 512,
  384, 320, 256, 192, 160, 128, 96, 80,
  64, 48, 40, 32, 24, 20, 16, 12,
  10, 8, 6, 5, 4, 3, 2, 1
};

static const int rateOffsets[32] = {
  0, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536,
  0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0, 1040, 536, 0
};

static const int gaussValues[512] = {
  0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000,
  0x001, 0x001, 0x001, 0x001, 0x001, 0x001, 0x001, 0x001, 0x001, 0x001, 0x001, 0x002, 0x002, 0x002, 0x002, 0x002,
  0x002, 0x002, 0x003, 0x003, 0x003, 0x003, 0x003, 0x004, 0x004, 0x004, 0x004, 0x004, 0x005, 0x005, 0x005, 0x005,
  0x006, 0x006, 0x006, 0x006, 0x007, 0x007, 0x007, 0x008, 0x008, 0x008, 0x009, 0x009, 0x009, 0x00a, 0x00a, 0x00a,
  0x00b, 0x00b, 0x00b, 0x00c, 0x00c, 0x00d, 0x00d, 0x00e, 0x00e, 0x00f, 0x00f, 0x00f, 0x010, 0x010, 0x011, 0x011,
  0x012, 0x013, 0x013, 0x014, 0x014, 0x015, 0x015, 0x016, 0x017, 0x017, 0x018, 0x018, 0x019, 0x01a, 0x01b, 0x01b,
  0x01c, 0x01d, 0x01d, 0x01e, 0x01f, 0x020, 0x020, 0x021, 0x022, 0x023, 0x024, 0x024, 0x025, 0x026, 0x027, 0x028,
  0x029, 0x02a, 0x02b, 0x02c, 0x02d, 0x02e, 0x02f, 0x030, 0x031, 0x032, 0x033, 0x034, 0x035, 0x036, 0x037, 0x038,
  0x03a, 0x03b, 0x03c, 0x03d, 0x03e, 0x040, 0x041, 0x042, 0x043, 0x045, 0x046, 0x047, 0x049, 0x04a, 0x04c, 0x04d,
  0x04e, 0x050, 0x051, 0x053, 0x054, 0x056, 0x057, 0x059, 0x05a, 0x05c, 0x05e, 0x05f, 0x061, 0x063, 0x064, 0x066,
  0x068, 0x06a, 0x06b, 0x06d, 0x06f, 0x071, 0x073, 0x075, 0x076, 0x078, 0x07a, 0x07c, 0x07e, 0x080, 0x082, 0x084,
  0x086, 0x089, 0x08b, 0x08d, 0x08f, 0x091, 0x093, 0x096, 0x098, 0x09a, 0x09c, 0x09f, 0x0a1, 0x0a3, 0x0a6, 0x0a8,
  0x0ab, 0x0ad, 0x0af, 0x0b2, 0x0b4, 0x0b7, 0x0ba, 0x0bc, 0x0bf, 0x0c1, 0x0c4, 0x0c7, 0x0c9, 0x0cc, 0x0cf, 0x0d2,
  0x0d4, 0x0d7, 0x0da, 0x0dd, 0x0e0, 0x0e3, 0x0e6, 0x0e9, 0x0ec, 0x0ef, 0x0f2, 0x0f5, 0x0f8, 0x0fb, 0x0fe, 0x101,
  0x104, 0x107, 0x10b, 0x10e, 0x111, 0x114, 0x118, 0x11b, 0x11e, 0x122, 0x125, 0x129, 0x12c, 0x130, 0x133, 0x137,
  0x13a, 0x13e, 0x141, 0x145, 0x148, 0x14c, 0x150, 0x153, 0x157, 0x15b, 0x15f, 0x162, 0x166, 0x16a, 0x16e, 0x172,
  0x176, 0x17a, 0x17d, 0x181, 0x185, 0x189, 0x18d, 0x191, 0x195, 0x19a, 0x19e, 0x1a2, 0x1a6, 0x1aa, 0x1ae, 0x1b2,
  0x1b7, 0x1bb, 0x1bf, 0x1c3, 0x1c8, 0x1cc, 0x1d0, 0x1d5, 0x1d9, 0x1dd, 0x1e2, 0x1e6, 0x1eb, 0x1ef, 0x1f3, 0x1f8,
  0x1fc, 0x201, 0x205, 0x20a, 0x20f, 0x213, 0x218, 0x21c, 0x221, 0x226, 0x22a, 0x22f, 0x233, 0x238, 0x23d, 0x241,
  0x246, 0x24b, 0x250, 0x254, 0x259, 0x25e, 0x263, 0x267, 0x26c, 0x271, 0x276, 0x27b, 0x280, 0x284, 0x289, 0x28e,
  0x293, 0x298, 0x29d, 0x2a2, 0x2a6, 0x2ab, 0x2b0, 0x2b5, 0x2ba, 0x2bf, 0x2c4, 0x2c9, 0x2ce, 0x2d3, 0x2d8, 0x2dc,
  0x2e1, 0x2e6, 0x2eb, 0x2f0, 0x2f5, 0x2fa, 0x2ff, 0x304, 0x309, 0x30e, 0x313, 0x318, 0x31d, 0x322, 0x326, 0x32b,
  0x330, 0x335, 0x33a, 0x33f, 0x344, 0x349, 0x34e, 0x353, 0x357, 0x35c, 0x361, 0x366, 0x36b, 0x370, 0x374, 0x379,
  0x37e, 0x383, 0x388, 0x38c, 0x391, 0x396, 0x39b, 0x39f, 0x3a4, 0x3a9, 0x3ad, 0x3b2, 0x3b7, 0x3bb, 0x3c0, 0x3c5,
  0x3c9, 0x3ce, 0x3d2, 0x3d7, 0x3dc, 0x3e0, 0x3e5, 0x3e9, 0x3ed, 0x3f2, 0x3f6, 0x3fb, 0x3ff, 0x403, 0x408, 0x40c,
  0x410, 0x415, 0x419, 0x41d, 0x421, 0x425, 0x42a, 0x42e, 0x432, 0x436, 0x43a, 0x43e, 0x442, 0x446, 0x44a, 0x44e,
  0x452, 0x455, 0x459, 0x45d, 0x461, 0x465, 0x468, 0x46c, 0x470, 0x473, 0x477, 0x47a, 0x47e, 0x481, 0x485, 0x488,
  0x48c, 0x48f, 0x492, 0x496, 0x499, 0x49c, 0x49f, 0x4a2, 0x4a6, 0x4a9, 0x4ac, 0x4af, 0x4b2, 0x4b5, 0x4b7, 0x4ba,
  0x4bd, 0x4c0, 0x4c3, 0x4c5, 0x4c8, 0x4cb, 0x4cd, 0x4d0, 0x4d2, 0x4d5, 0x4d7, 0x4d9, 0x4dc, 0x4de, 0x4e0, 0x4e3,
  0x4e5, 0x4e7, 0x4e9, 0x4eb, 0x4ed, 0x4ef, 0x4f1, 0x4f3, 0x4f5, 0x4f6, 0x4f8, 0x4fa, 0x4fb, 0x4fd, 0x4ff, 0x500,
  0x502, 0x503, 0x504, 0x506, 0x507, 0x508, 0x50a, 0x50b, 0x50c, 0x50d, 0x50e, 0x50f, 0x510, 0x511, 0x511, 0x512,
  0x513, 0x514, 0x514, 0x515, 0x516, 0x516, 0x517, 0x517, 0x517, 0x518, 0x518, 0x518, 0x518, 0x518, 0x519, 0x519
};

// libble: from here on the file is rewritten. LakeSnes worked a whole sample out at one instant; the chip
// spreads it over 32 clocks, and what the sound CPU writes in between takes effect at the clock at which
// the chip reads that register. The registers are therefore read from dsp->ram at those clocks instead of
// being decoded when written. See README.md.

static uint8_t dsp_ramRead(Dsp* dsp, int adr);

static int clamp16(int val) {
  return val < -0x8000 ? -0x8000 : (val > 0x7fff ? 0x7fff : val);
}

static int clip16(int val) {
  return (int16_t) (val & 0xffff);
}

Dsp* dsp_init(Apu* apu) {
  Dsp* dsp = calloc(1, sizeof(Dsp));
  dsp->split.tune = dsp->split.effects = 1;
  dsp->apu = apu;
  return dsp;
}

void dsp_free(Dsp* dsp) {
  free(dsp);
}

void dsp_reset(Dsp* dsp) {
  Apu* apu = dsp->apu;
  double tune = dsp->split.tune, effects = dsp->split.effects;
  uint16_t flags = dsp->split.effectFlags;
  memset(dsp, 0, sizeof(Dsp));
  dsp->apu = apu;
  dsp->split.tune = tune;
  dsp->split.effects = effects;
  dsp->split.effectFlags = flags;
  dsp->flg = 0xe0; // reset, mute, no echo writes
  dsp->ram[0x6c] = dsp->flg;
  dsp->echoOffLatch = dsp->flg;
  dsp->evenCycle = true;
  // counter and step are 0: the phase Mesen2 has after power-on (measured)
  dsp->noiseSample = 0x4000;
  for(int i = 0; i < 8; i++) {
    dsp->channel[i].adsrState = 3;
    dsp->channel[i].blockOffset = 1;
  }
}

void dsp_handleState(Dsp* dsp, StateHandler* sh) {
  sh_handleBools(sh, &dsp->evenCycle, NULL);
  sh_handleBytes(sh,
    &dsp->step, &dsp->hold, &dsp->flg, &dsp->konLatch, &dsp->newKon, &dsp->koffLatch, &dsp->pmonLatch, &dsp->nonLatch, &dsp->eonLatch,
    &dsp->dirLatch, &dsp->srcnLatch, &dsp->adsr0Latch, &dsp->esaLatch, &dsp->echoOffLatch, &dsp->brrHeader,
    &dsp->brrByte, &dsp->loopedLatch, &dsp->endxBuf, &dsp->outxBuf, &dsp->envxBuf, &dsp->firBufferIndex, NULL
  );
  sh_handleWords(sh,
    &dsp->counter, &dsp->dirAdr, &dsp->brrNextAdr, &dsp->pitchLatch, &dsp->echoPtr, &dsp->echoLength,
    &dsp->echoBufferIndex, NULL
  );
  sh_handleWordsS(sh,
    &dsp->outLatch, &dsp->mainOut[0], &dsp->mainOut[1], &dsp->echoOut[0], &dsp->echoOut[1], &dsp->echoIn[0],
    &dsp->echoIn[1], &dsp->firSum[0], &dsp->firSum[1], &dsp->sampleOutL, &dsp->noiseSample,
    &dsp->firBufferL[0], &dsp->firBufferL[1], &dsp->firBufferL[2], &dsp->firBufferL[3], &dsp->firBufferL[4],
    &dsp->firBufferL[5], &dsp->firBufferL[6], &dsp->firBufferL[7], &dsp->firBufferR[0], &dsp->firBufferR[1],
    &dsp->firBufferR[2], &dsp->firBufferR[3], &dsp->firBufferR[4], &dsp->firBufferR[5], &dsp->firBufferR[6],
    &dsp->firBufferR[7], NULL
  );
  for(int i = 0; i < 8; i++) {
    DspChannel* c = &dsp->channel[i];
    sh_handleBytes(sh, &c->bufferOffset, &c->blockOffset, &c->startDelay, &c->adsrState, &c->envxLatch, NULL);
    sh_handleWords(sh, &c->pitchCounter, &c->decodeOffset, &c->preclampGain, &c->gain, NULL);
    sh_handleWordsS(sh,
      &c->decodeBuffer[0], &c->decodeBuffer[1], &c->decodeBuffer[2], &c->decodeBuffer[3], &c->decodeBuffer[4],
      &c->decodeBuffer[5], &c->decodeBuffer[6], &c->decodeBuffer[7], &c->decodeBuffer[8], &c->decodeBuffer[9],
      &c->decodeBuffer[10], &c->decodeBuffer[11], NULL
    );
  }
  sh_handleByteArray(sh, dsp->ram, 0x80);
}

// libble: a state written by the DSP before the rewrite (LakeSnes's dsp_handleState, in its order), turned into one of this DSP. The sound
// CPU's RAM must be loaded already. The registers, the echo position and filter history, the noise and each voice's sample position,
// decoded samples, envelope and key-on state are carried over as they are. The old DSP stood between two samples (it did a whole one
// when the SPC's cycle count was a multiple of 32); this one is put at step 22, where voices 1 to 7 are through with a sample and the
// echo begins, the latches are set to what they hold there, and it stands still (hold) until the SPC's cycle count says step 22, so
// that the steps keep their place against the SPC's cycles. What the voices gave to the last sample is mixed once more: the first
// sample after the load repeats the last one before it instead of being a hole.
void dsp_loadOldState(Dsp* dsp, StateHandler* sh) {
  Apu* apu = dsp->apu;
  bool evenCycle, mute, reset, echoWrites;
  uint8_t noiseRate, firBufferIndex;
  int8_t unusedS[13];
  uint16_t counter, dirPage, echoBufferAdr, echoDelay, echoLength, echoBufferIndex;
  int16_t unusedW[4], noiseSample, firL[8], firR[8];
  sh_handleBools(sh, &evenCycle, &mute, &reset, &echoWrites, NULL);
  sh_handleBytes(sh, &noiseRate, &firBufferIndex, NULL);
  for(int i = 0; i < 13; i++) sh_handleBytesS(sh, &unusedS[i], NULL); // volumes and filter values: they are in the registers
  sh_handleWords(sh, &counter, &dirPage, &echoBufferAdr, &echoDelay, &echoLength, &echoBufferIndex, NULL);
  sh_handleWordsS(sh, &unusedW[0], &unusedW[1], &unusedW[2], &unusedW[3], &noiseSample, NULL);
  for(int i = 0; i < 8; i++) sh_handleWordsS(sh, &firL[i], NULL);
  for(int i = 0; i < 8; i++) sh_handleWordsS(sh, &firR[i], NULL);
  memset(dsp, 0, sizeof(Dsp));
  dsp->apu = apu;
  uint8_t keyOn = 0;
  int16_t sampleOut[8];
  for(int i = 0; i < 8; i++) {
    DspChannel* c = &dsp->channel[i];
    bool flags[7];
    uint8_t unused[9], srcn, brrHeader;
    uint16_t pitch, gainValue;
    sh_handleBools(sh, &flags[0], &flags[1], &flags[2], &flags[3], &flags[4], &flags[5], &flags[6], NULL);
    if(flags[4]) keyOn |= 1 << i; // written to KON and not yet polled
    sh_handleBytes(sh, &c->bufferOffset, &srcn, &c->blockOffset, &brrHeader, &c->startDelay, NULL);
    sh_handleBytes(sh, &unused[0], &unused[1], &unused[2], &unused[3], &c->adsrState, &unused[4], &unused[5], &unused[6], NULL);
    sh_handleBytesS(sh, &unusedS[0], &unusedS[1], NULL);
    sh_handleWords(sh, &pitch, &c->pitchCounter, &c->decodeOffset, &gainValue, &c->preclampGain, &c->gain, NULL);
    for(int k = 0; k < 12; k++) sh_handleWordsS(sh, &c->decodeBuffer[k], NULL);
    sh_handleWordsS(sh, &sampleOut[i], NULL);
  }
  sh_handleByteArray(sh, dsp->ram, 0x80);
  // FLG: the old DSP kept the three flags apart from the register (after power-on they were set and the register 0)
  dsp->flg = (dsp->ram[0x6c] & 0x1f) | (reset ? 0x80 : 0) | (mute ? 0x40 : 0) | (echoWrites ? 0 : 0x20);
  dsp->evenCycle = !evenCycle; // it turns at step 29, before the poll at step 30; the old one turned after its sample
  dsp->counter = counter % 30720;
  dsp->noiseSample = noiseSample;
  dsp->newKon = keyOn;
  dsp->koffLatch = dsp->ram[0x5c];
  dsp->pmonLatch = dsp->ram[0x2d] & 0xfe;
  dsp->nonLatch = dsp->ram[0x3d];
  dsp->eonLatch = dsp->ram[0x4d];
  dsp->dirLatch = dsp->ram[0x5d];
  dsp->esaLatch = dsp->ram[0x6d];
  dsp->echoOffLatch = dsp->flg;
  dsp->echoLength = echoLength;
  dsp->echoBufferIndex = echoBufferIndex;
  dsp->echoPtr = (dsp->esaLatch << 8) + echoBufferIndex;
  dsp->firBufferIndex = firBufferIndex;
  memcpy(dsp->firBufferL, firL, sizeof(firL));
  memcpy(dsp->firBufferR, firR, sizeof(firR));
  // step 22: voice 0 has read its directory entry, the low byte of its pitch and ADSR1; voice 1's source number is latched;
  // voice 7's sample waits for OUTX, voice 6's envelope for ENVX
  dsp->step = 22;
  dsp->hold = (22 - apu->cycles) & 31;
  dsp->srcnLatch = dsp->ram[0x14];
  dsp->dirAdr = (dsp->dirLatch << 8) + (dsp->ram[0x04] << 2);
  int entry = dsp->dirAdr + (dsp->channel[0].startDelay == 0 ? 2 : 0);
  dsp->brrNextAdr = dsp_ramRead(dsp, entry) | (dsp_ramRead(dsp, entry + 1) << 8);
  dsp->adsr0Latch = dsp->ram[0x05];
  dsp->pitchLatch = dsp->ram[0x02];
  dsp->outLatch = sampleOut[7];
  dsp->endxBuf = dsp->ram[0x7c];
  dsp->envxBuf = dsp->ram[0x68];
  dsp->outxBuf = dsp->ram[0x79];
  for(int i = 0; i < 8; i++) {
    dsp->channel[i].envxLatch = dsp->ram[(i << 4) | 8];
    for(int side = 0; side < 2; side++) {
      int amp = (sampleOut[i] * (int8_t) dsp->ram[(i << 4) | side]) >> 7;
      dsp->mainOut[side] = clamp16(dsp->mainOut[side] + amp);
      if(dsp->eonLatch & (1 << i)) dsp->echoOut[side] = clamp16(dsp->echoOut[side] + amp);
    }
  }
}

bool dsp_stateValid(const Dsp* dsp) {
  bool good = dsp->step < 32 && dsp->hold < 32 && dsp->firBufferIndex < 8;
  for(int i = 0; i < 8; i++) {
    const DspChannel* c = &dsp->channel[i];
    good &= c->bufferOffset < 12 && (c->bufferOffset & 3) == 0 && c->adsrState < 4 && c->startDelay <= 5;
  }
  return good;
}

static bool dsp_checkCounter(Dsp* dsp, int rate) {
  if(rate == 0) return false;
  return ((dsp->counter + rateOffsets[rate]) % rateValues[rate]) == 0;
}

static uint8_t dsp_ramRead(Dsp* dsp, int adr) {
  return dsp->apu->ram[adr & 0xffff];
}

// ---- envelope

static void dsp_handleGain(Dsp* dsp, int ch) {
  DspChannel* c = &dsp->channel[ch];
  int newGain = c->gain;
  if(c->adsrState == 3) { // release: 8 down with every sample, whatever the counter says
    newGain -= 8;
    c->gain = newGain < 0 ? 0 : newGain;
    return;
  }
  int rate;
  int data = dsp->ram[(ch << 4) | 6];
  if(dsp->adsr0Latch & 0x80) {
    if(c->adsrState >= 1) { // decay, sustain
      newGain -= ((newGain - 1) >> 8) + 1;
      rate = c->adsrState == 1 ? ((dsp->adsr0Latch >> 3) & 0xe) + 16 : (data & 0x1f);
    } else { // attack
      rate = (dsp->adsr0Latch & 0xf) * 2 + 1;
      newGain += rate == 31 ? 1024 : 32;
    }
  } else {
    data = dsp->ram[(ch << 4) | 7];
    if((data & 0x80) == 0) { // direct gain
      rate = 31;
      newGain = data * 16;
    } else {
      rate = data & 0x1f;
      switch((data >> 5) & 3) {
        case 0: newGain -= 32; break; // linear decrease
        case 1: newGain -= ((newGain - 1) >> 8) + 1; break; // exponential decrease
        case 2: newGain += 32; break; // linear increase
        case 3: newGain += (c->preclampGain < 0x600) ? 32 : 8; break; // bent increase
      }
    }
  }
  // the sustain level comes from whichever register was used above
  if(c->adsrState == 1 && (newGain >> 8) == (data >> 5)) {
    c->adsrState = 2; // go to sustain
  }
  // store pre-clamped gain (for bent increase)
  c->preclampGain = newGain & 0xffff;
  // clamp gain
  if(newGain < 0 || newGain > 0x7ff) {
    newGain = newGain < 0 ? 0 : 0x7ff;
    if(c->adsrState == 0) {
      c->adsrState = 1; // go to decay
    }
  }
  // store new value
  if(dsp_checkCounter(dsp, rate)) c->gain = newGain;
}

// ---- samples

static int16_t dsp_getSample(Dsp* dsp, int ch) {
  DspChannel* c = &dsp->channel[ch];
  int pos = (c->pitchCounter >> 12) + c->bufferOffset;
  int offset = (c->pitchCounter >> 4) & 0xff;
  int16_t news = c->decodeBuffer[(pos + 3) % 12];
  int16_t olds = c->decodeBuffer[(pos + 2) % 12];
  int16_t olders = c->decodeBuffer[(pos + 1) % 12];
  int16_t oldests = c->decodeBuffer[pos % 12];
  int out = (gaussValues[0xff - offset] * oldests) >> 11;
  out += (gaussValues[0x1ff - offset] * olders) >> 11;
  out += (gaussValues[0x100 + offset] * olds) >> 11;
  out = clip16(out) + ((gaussValues[offset] * news) >> 11);
  return clamp16(out) & ~1;
}

// four samples from two bytes: the first was read a few clocks ago (brrByte), the second is read now
static void dsp_decodeBrr(Dsp* dsp, int ch) {
  DspChannel* c = &dsp->channel[ch];
  int shift = dsp->brrHeader >> 4;
  int filter = (dsp->brrHeader & 0xc) >> 2;
  int bOff = c->bufferOffset;
  int old = c->decodeBuffer[bOff == 0 ? 11 : bOff - 1] >> 1;
  int older = c->decodeBuffer[bOff == 0 ? 10 : bOff - 2] >> 1;
  int nybbles = (dsp->brrByte << 8) | dsp_ramRead(dsp, c->decodeOffset + c->blockOffset + 1);
  for(int i = 0; i < 4; i++) {
    int s = (nybbles >> (12 - 4 * i)) & 0xf;
    if(s > 7) s -= 16;
    if(shift <= 0xc) {
      s = (s << shift) >> 1;
    } else {
      s = s < 0 ? -2048 : 0; // libble: was -4096
    }
    switch(filter) {
      case 1: s += old + (-old >> 4); break;
      case 2: s += 2 * old + ((3 * -old) >> 5) - older + (older >> 4); break;
      case 3: s += 2 * old + ((13 * -old) >> 6) - older + ((3 * older) >> 4); break;
    }
    c->decodeBuffer[bOff + i] = clamp16(s) * 2; // cuts off bit 15
    older = old;
    old = c->decodeBuffer[bOff + i] >> 1;
  }
  c->bufferOffset += 4;
  if(c->bufferOffset >= 12) c->bufferOffset = 0;
}

// ---- libble: the tune and the effects apart
//
// Beside the chip's own sums runs the effects' share of them: of the voices, of the echo they leave behind, of the filter. The chip's sums
// are not touched, so the echo buffer in the sound memory and the registers stay what they are; only the finished sample is put together
// anew, and not even that while both volumes are 1. A voice belongs to an effect if the flag of the sound program was set when its note
// was keyed on, until the next one is: a note that dies away keeps its volume.

static bool dsp_fromEffect(Dsp* dsp, int ch) {
  return dsp->split.effectFlags && dsp->apu->ram[(dsp->split.effectFlags + ch) & 0xffff] != 0;
}

// after a state was loaded nothing is known about notes that sound; what the echo still holds counts as the tune's
void dsp_splitClear(Dsp* dsp) {
  dsp->split.voiceEffect = 0;
  for(int ch = 0; ch < 8; ch++) dsp->split.voiceEffect |= dsp_fromEffect(dsp, ch) << ch;
  dsp->split.konEffect = dsp->split.voiceEffect;
  dsp->split.outL = dsp->sampleOutL; // the state may lie between the left sample and the right one
  for(int side = 0; side < 2; side++) dsp->split.mainOut[side] = dsp->split.echoOut[side] = dsp->split.echoIn[side] = 0;
  memset(dsp->split.buffer, 0, sizeof dsp->split.buffer);
  memset(dsp->split.fir, 0, sizeof dsp->split.fir);
}

static void dsp_splitFilter(Dsp* dsp) { // at the clock at which the chip's filter is complete
  int at = dsp->firBufferIndex;
  for(int side = 0; side < 2; side++) {
    // the sound CPU clears the buffer or puts another song there: then what the effects left behind is gone, too
    int adr = dsp->echoPtr + side * 2;
    int16_t there = dsp_ramRead(dsp, adr) | (dsp_ramRead(dsp, adr + 1) << 8);
    dsp->split.fir[at][side] = there == dsp->split.written[dsp->split.place][side] ? dsp->split.buffer[dsp->split.place][side] >> 1 : 0;
    int sum = 0;
    for(int i = 0; i < 8; i++) sum += (dsp->split.fir[(at + i + 1) & 7][side] * (int8_t) dsp->ram[(i << 4) | 0xf]) >> 6;
    dsp->split.echoIn[side] = clamp16(sum);
  }
}

static int dsp_splitMix(Dsp* dsp, int side, int whole) {
  if(dsp->split.tune == 1 && dsp->split.effects == 1) return whole;
  int effects = ((dsp->split.mainOut[side] * (int8_t) dsp->ram[side ? 0x1c : 0x0c]) >> 7) +
    ((dsp->split.echoIn[side] * (int8_t) dsp->ram[side ? 0x3c : 0x2c]) >> 7);
  return clamp16((int) floor((whole - effects) * dsp->split.tune + effects * dsp->split.effects + 0.5));
}

static void dsp_splitFeedback(Dsp* dsp, int side) {
  dsp->split.echoOut[side] = clamp16(dsp->split.echoOut[side] + ((dsp->split.echoIn[side] * (int8_t) dsp->ram[0x0d]) >> 7));
}

static void dsp_splitWrite(Dsp* dsp, int side) {
  if((dsp->echoOffLatch & 0x20) == 0) {
    dsp->split.buffer[dsp->split.place][side] = dsp->split.echoOut[side];
    dsp->split.written[dsp->split.place][side] = dsp->echoOut[side];
  }
  dsp->split.echoOut[side] = 0;
}

// ---- a voice's nine steps. Voice n+1 runs three clocks behind voice n; voice 0's third step is spread out.

// Step 1 of voice ch: the address in the sample directory, from the source number read three clocks ago.
// It is done one voice ahead: at the same clock the next voice's source number is read.
static void dsp_voiceStep1(Dsp* dsp, int next) {
  dsp->dirAdr = (dsp->dirLatch << 8) + (dsp->srcnLatch << 2);
  dsp->srcnLatch = dsp->ram[(next << 4) | 4];
}

static void dsp_voiceStep2(Dsp* dsp, int ch) {
  // start address while the voice is being keyed on, loop address afterwards
  int adr = dsp->dirAdr + (dsp->channel[ch].startDelay == 0 ? 2 : 0);
  dsp->brrNextAdr = dsp_ramRead(dsp, adr) | (dsp_ramRead(dsp, adr + 1) << 8);
  dsp->adsr0Latch = dsp->ram[(ch << 4) | 5];
  dsp->pitchLatch = dsp->ram[(ch << 4) | 2];
}

static void dsp_voiceStep3a(Dsp* dsp, int ch) {
  dsp->pitchLatch |= (dsp->ram[(ch << 4) | 3] & 0x3f) << 8;
}

static void dsp_voiceStep3b(Dsp* dsp, int ch) {
  DspChannel* c = &dsp->channel[ch];
  dsp->brrByte = dsp_ramRead(dsp, c->decodeOffset + c->blockOffset);
  dsp->brrHeader = dsp_ramRead(dsp, c->decodeOffset);
}

static void dsp_voiceStep3c(Dsp* dsp, int ch) {
  DspChannel* c = &dsp->channel[ch];
  int bit = 1 << ch;
  // pitch modulation by the voice before
  if(dsp->pmonLatch & bit) {
    dsp->pitchLatch += ((dsp->outLatch >> 5) * dsp->pitchLatch) >> 10;
  }
  // handle starting of sample
  if(c->startDelay > 0) {
    if(c->startDelay == 5) {
      // first keyed on
      c->decodeOffset = dsp->brrNextAdr;
      c->blockOffset = 1;
      c->bufferOffset = 0;
      dsp->brrHeader = 0;
    }
    c->gain = 0;
    c->preclampGain = 0;
    c->startDelay--;
    c->pitchCounter = 0;
    if(c->startDelay > 0 && c->startDelay < 4) {
      c->pitchCounter = 0x4000;
    }
    dsp->pitchLatch = 0;
  }
  // get sample
  int sample = dsp_getSample(dsp, ch);
  if(dsp->nonLatch & bit) {
    sample = clip16(dsp->noiseSample * 2);
  }
  sample = ((sample * c->gain) >> 11) & ~1;
  dsp->outLatch = sample;
  c->envxLatch = c->gain >> 4;
  // handle reset and release
  if((dsp->flg & 0x80) || (dsp->brrHeader & 0x03) == 1) {
    c->adsrState = 3; // go to release
    c->gain = 0;
  }
  // handle keyon/keyoff
  if(dsp->evenCycle) {
    if(dsp->koffLatch & bit) {
      c->adsrState = 3; // go to release
    }
    if(dsp->konLatch & bit) {
      dsp->split.voiceEffect = (dsp->split.voiceEffect & ~bit) | (dsp->split.konEffect & bit);
      c->startDelay = 5;
      c->adsrState = 0; // go to attack
    }
  }
  // handle envelope
  if(c->startDelay == 0) {
    dsp_handleGain(dsp, ch);
  }
}

// front (dkc3): how often the chip's own sum of the voices went over its limit. Where it does, the whole is no longer the sum of its parts, and
// the tune alone cannot be what the chip gives without the effects (tools/check_window.py, volumes). Counted only; not part of a state.
unsigned dsp_overTheLimit;

static void dsp_voiceOutput(Dsp* dsp, int ch, int side) {
  int amp = (dsp->outLatch * (int8_t) dsp->ram[(ch << 4) | side]) >> 7;
  if(dsp->mainOut[side] + amp != clamp16(dsp->mainOut[side] + amp)) dsp_overTheLimit++;       // front (dkc3)
  dsp->mainOut[side] = clamp16(dsp->mainOut[side] + amp);
  if(dsp->eonLatch & (1 << ch)) {
    if(dsp->echoOut[side] + amp != clamp16(dsp->echoOut[side] + amp)) dsp_overTheLimit++;     // front (dkc3)
    dsp->echoOut[side] = clamp16(dsp->echoOut[side] + amp);
  }
  if(dsp->split.voiceEffect & (1 << ch)) {
    dsp->split.mainOut[side] = clamp16(dsp->split.mainOut[side] + amp);
    if(dsp->eonLatch & (1 << ch)) dsp->split.echoOut[side] = clamp16(dsp->split.echoOut[side] + amp);
  }
}

static void dsp_voiceStep4(Dsp* dsp, int ch) {
  DspChannel* c = &dsp->channel[ch];
  // decode new brr samples if needed and update offsets
  dsp->loopedLatch = 0;
  if(c->pitchCounter >= 0x4000) {
    dsp_decodeBrr(dsp, ch);
    if(c->blockOffset >= 7) {
      if(dsp->brrHeader & 0x1) {
        c->decodeOffset = dsp->brrNextAdr;
        dsp->loopedLatch = 1 << ch;
      } else {
        c->decodeOffset += 9;
      }
      c->blockOffset = 1;
    } else {
      c->blockOffset += 2;
    }
  }
  // update pitch counter
  c->pitchCounter &= 0x3fff;
  c->pitchCounter += dsp->pitchLatch;
  if(c->pitchCounter > 0x7fff) c->pitchCounter = 0x7fff;
  dsp_voiceOutput(dsp, ch, 0);
}

static void dsp_voiceStep5(Dsp* dsp, int ch) {
  dsp_voiceOutput(dsp, ch, 1);
  // ENDX reaches the register two clocks later
  dsp->endxBuf = dsp->ram[0x7c] | dsp->loopedLatch;
  if(dsp->channel[ch].startDelay == 5) dsp->endxBuf &= ~(1 << ch);
}

static void dsp_voiceStep6(Dsp* dsp, int ch) {
  dsp->outxBuf = dsp->outLatch >> 8;
}

static void dsp_voiceStep7(Dsp* dsp, int ch) {
  dsp->ram[0x7c] = dsp->endxBuf;
  dsp->envxBuf = dsp->channel[ch].envxLatch;
}

static void dsp_voiceStep8(Dsp* dsp, int ch) {
  dsp->ram[(ch << 4) | 9] = dsp->outxBuf;
}

static void dsp_voiceStep9(Dsp* dsp, int ch) {
  dsp->ram[(ch << 4) | 8] = dsp->envxBuf;
}

static void dsp_voiceStep3(Dsp* dsp, int ch) {
  dsp_voiceStep3a(dsp, ch);
  dsp_voiceStep3b(dsp, ch);
  dsp_voiceStep3c(dsp, ch);
}

// ---- echo, clocks 22 to 30

static void dsp_echoRead(Dsp* dsp, int side) {
  int adr = dsp->echoPtr + side * 2;
  int16_t s = dsp_ramRead(dsp, adr) | (dsp_ramRead(dsp, adr + 1) << 8);
  (side ? dsp->firBufferR : dsp->firBufferL)[dsp->firBufferIndex] = s >> 1;
}

static int dsp_firTap(Dsp* dsp, int i, int side) {
  return ((side ? dsp->firBufferR : dsp->firBufferL)[(dsp->firBufferIndex + i + 1) & 0x7] * (int8_t) dsp->ram[(i << 4) | 0xf]) >> 6;
}

static void dsp_echoWrite(Dsp* dsp, int side) {
  if((dsp->echoOffLatch & 0x20) == 0) {
    int adr = dsp->echoPtr + side * 2;
    dsp->apu->ram[adr & 0xffff] = dsp->echoOut[side] & 0xff;
    dsp->apu->ram[(adr + 1) & 0xffff] = (dsp->echoOut[side] >> 8) & 0xff;
  }
  dsp->echoOut[side] = 0;
}

static int dsp_mixOutput(Dsp* dsp, int side) {
  return clamp16(((dsp->mainOut[side] * (int8_t) dsp->ram[side ? 0x1c : 0x0c]) >> 7) +
    ((dsp->echoIn[side] * (int8_t) dsp->ram[side ? 0x3c : 0x2c]) >> 7));
}

// what goes into the echo buffer: the voices with echo, and the filtered old echo times the feedback
static void dsp_echoFeedback(Dsp* dsp, int side) {
  dsp->echoOut[side] = clamp16(dsp->echoOut[side] + clip16((dsp->echoIn[side] * (int8_t) dsp->ram[0x0d]) >> 7)) & ~1;
}

static void dsp_handleNoise(Dsp* dsp) {
  if(dsp_checkCounter(dsp, dsp->flg & 0x1f)) {
    int bit = (dsp->noiseSample & 1) ^ ((dsp->noiseSample >> 1) & 1);
    dsp->noiseSample = ((dsp->noiseSample >> 1) & 0x3fff) | (bit << 14);
  }
}

void dsp_cycle(Dsp* dsp) {
  if(dsp->hold) { // only after dsp_loadOldState
    dsp->hold--;
    return;
  }
  switch(dsp->step) {
    case 0: dsp_voiceStep5(dsp, 0); dsp_voiceStep2(dsp, 1); break;
    case 1: dsp_voiceStep6(dsp, 0); dsp_voiceStep3(dsp, 1); break;
    case 2: dsp_voiceStep7(dsp, 0); dsp_voiceStep4(dsp, 1); dsp_voiceStep1(dsp, 3); break;
    case 3: dsp_voiceStep8(dsp, 0); dsp_voiceStep5(dsp, 1); dsp_voiceStep2(dsp, 2); break;
    case 4: dsp_voiceStep9(dsp, 0); dsp_voiceStep6(dsp, 1); dsp_voiceStep3(dsp, 2); break;
    case 5: dsp_voiceStep7(dsp, 1); dsp_voiceStep4(dsp, 2); dsp_voiceStep1(dsp, 4); break;
    case 6: dsp_voiceStep8(dsp, 1); dsp_voiceStep5(dsp, 2); dsp_voiceStep2(dsp, 3); break;
    case 7: dsp_voiceStep9(dsp, 1); dsp_voiceStep6(dsp, 2); dsp_voiceStep3(dsp, 3); break;
    case 8: dsp_voiceStep7(dsp, 2); dsp_voiceStep4(dsp, 3); dsp_voiceStep1(dsp, 5); break;
    case 9: dsp_voiceStep8(dsp, 2); dsp_voiceStep5(dsp, 3); dsp_voiceStep2(dsp, 4); break;
    case 10: dsp_voiceStep9(dsp, 2); dsp_voiceStep6(dsp, 3); dsp_voiceStep3(dsp, 4); break;
    case 11: dsp_voiceStep7(dsp, 3); dsp_voiceStep4(dsp, 4); dsp_voiceStep1(dsp, 6); break;
    case 12: dsp_voiceStep8(dsp, 3); dsp_voiceStep5(dsp, 4); dsp_voiceStep2(dsp, 5); break;
    case 13: dsp_voiceStep9(dsp, 3); dsp_voiceStep6(dsp, 4); dsp_voiceStep3(dsp, 5); break;
    case 14: dsp_voiceStep7(dsp, 4); dsp_voiceStep4(dsp, 5); dsp_voiceStep1(dsp, 7); break;
    case 15: dsp_voiceStep8(dsp, 4); dsp_voiceStep5(dsp, 5); dsp_voiceStep2(dsp, 6); break;
    case 16: dsp_voiceStep9(dsp, 4); dsp_voiceStep6(dsp, 5); dsp_voiceStep3(dsp, 6); break;
    case 17: dsp_voiceStep1(dsp, 0); dsp_voiceStep7(dsp, 5); dsp_voiceStep4(dsp, 6); break;
    case 18: dsp_voiceStep8(dsp, 5); dsp_voiceStep5(dsp, 6); dsp_voiceStep2(dsp, 7); break;
    case 19: dsp_voiceStep9(dsp, 5); dsp_voiceStep6(dsp, 6); dsp_voiceStep3(dsp, 7); break;
    case 20: dsp_voiceStep1(dsp, 1); dsp_voiceStep7(dsp, 6); dsp_voiceStep4(dsp, 7); break;
    case 21: dsp_voiceStep8(dsp, 6); dsp_voiceStep5(dsp, 7); dsp_voiceStep2(dsp, 0); break;
    case 22:
      dsp_voiceStep3a(dsp, 0); dsp_voiceStep9(dsp, 6); dsp_voiceStep6(dsp, 7);
      // echo: the next place in the filter's history, the left sample out of the buffer, the first tap
      dsp->firBufferIndex = (dsp->firBufferIndex + 1) & 0x7;
      dsp->echoPtr = (dsp->esaLatch << 8) + dsp->echoBufferIndex;
      dsp->split.place = (dsp->echoBufferIndex >> 2) & 0x1fff;
      dsp_echoRead(dsp, 0);
      dsp->firSum[0] = dsp_firTap(dsp, 0, 0);
      dsp->firSum[1] = dsp_firTap(dsp, 0, 1);
      break;
    case 23:
      dsp_voiceStep7(dsp, 7);
      dsp->firSum[0] += dsp_firTap(dsp, 1, 0) + dsp_firTap(dsp, 2, 0);
      dsp->firSum[1] += dsp_firTap(dsp, 1, 1) + dsp_firTap(dsp, 2, 1);
      dsp_echoRead(dsp, 1);
      break;
    case 24:
      dsp_voiceStep8(dsp, 7);
      dsp->firSum[0] += dsp_firTap(dsp, 3, 0) + dsp_firTap(dsp, 4, 0) + dsp_firTap(dsp, 5, 0);
      dsp->firSum[1] += dsp_firTap(dsp, 3, 1) + dsp_firTap(dsp, 4, 1) + dsp_firTap(dsp, 5, 1);
      break;
    case 25:
      dsp_voiceStep3b(dsp, 0); dsp_voiceStep9(dsp, 7);
      // the first seven taps wrap at 16 bits, the last one is added with a clamp
      for(int side = 0; side < 2; side++) {
        int sum = clip16(dsp->firSum[side] + dsp_firTap(dsp, 6, side));
        sum += clip16(dsp_firTap(dsp, 7, side));
        dsp->echoIn[side] = clamp16(sum) & ~1;
      }
      dsp_splitFilter(dsp);
      break;
    case 26:
      dsp->sampleOutL = dsp_mixOutput(dsp, 0);
      dsp->split.outL = dsp_splitMix(dsp, 0, dsp->sampleOutL); // apart, because sampleOutL is part of a state
      dsp_splitFeedback(dsp, 0);
      dsp_splitFeedback(dsp, 1);
      dsp_echoFeedback(dsp, 0);
      dsp_echoFeedback(dsp, 1);
      break;
    case 27: {
      dsp->pmonLatch = dsp->ram[0x2d] & 0xfe;
      int outL = dsp->split.outL;
      int outR = dsp_splitMix(dsp, 1, dsp_mixOutput(dsp, 1));
      dsp->split.mainOut[0] = dsp->split.mainOut[1] = 0;
      dsp->mainOut[0] = 0;
      dsp->mainOut[1] = 0;
      if(dsp->flg & 0x40) { // mute
        outL = 0;
        outR = 0;
      }
      // put final sample in the samplebuffer
      dsp->sampleBuffer[(dsp->sampleOffset & 0x3ff) * 2] = outL;
      dsp->sampleBuffer[(dsp->sampleOffset++ & 0x3ff) * 2 + 1] = outR;
      break;
    }
    case 28:
      dsp->nonLatch = dsp->ram[0x3d];
      dsp->eonLatch = dsp->ram[0x4d];
      dsp->dirLatch = dsp->ram[0x5d];
      dsp->echoOffLatch = dsp->flg;
      break;
    case 29:
      dsp->evenCycle = !dsp->evenCycle;
      if(dsp->evenCycle) dsp->newKon &= ~dsp->konLatch; // what was polled two samples ago is done with
      dsp->esaLatch = dsp->ram[0x6d];
      if(dsp->echoBufferIndex == 0) {
        dsp->echoLength = (dsp->ram[0x7d] & 0xf) * 0x800;
      }
      dsp->echoBufferIndex += 4;
      if(dsp->echoBufferIndex >= dsp->echoLength) {
        dsp->echoBufferIndex = 0;
      }
      dsp_splitWrite(dsp, 0);
      dsp_echoWrite(dsp, 0);
      dsp->echoOffLatch = dsp->flg;
      break;
    case 30:
      if(dsp->evenCycle) {
        dsp->konLatch = dsp->newKon;
        dsp->koffLatch = dsp->ram[0x5c];
      }
      dsp->counter = dsp->counter == 0 ? 30719 : dsp->counter - 1; // libble: the period is 30720, it was 30721
      dsp_handleNoise(dsp);
      dsp_voiceStep3c(dsp, 0);
      dsp_splitWrite(dsp, 1);
      dsp_echoWrite(dsp, 1);
      break;
    case 31: dsp_voiceStep4(dsp, 0); dsp_voiceStep1(dsp, 2); break;
  }
  dsp->step = (dsp->step + 1) & 31;
}

uint8_t dsp_read(Dsp* dsp, uint8_t adr) {
  return dsp->ram[adr];
}

void dsp_write(Dsp* dsp, uint8_t adr, uint8_t val) {
  switch(adr) {
    case 0x4c:
      dsp->newKon = val;
      for(int ch = 0; ch < 8; ch++) if(val & (1 << ch)) dsp->split.konEffect = (dsp->split.konEffect & ~(1 << ch)) | (dsp_fromEffect(dsp, ch) << ch);
      break;
    case 0x6c: dsp->flg = val; break;
    case 0x7c: val = 0; dsp->endxBuf = 0; break; // any write clears ENDx
    default:
      // a write to ENVX or OUTX is overwritten by the chip's next one, unless that one is already on its way
      if((adr & 0xf) == 8) dsp->envxBuf = val;
      if((adr & 0xf) == 9) dsp->outxBuf = val;
  }
  dsp->ram[adr] = val;
}

void dsp_getSamples(Dsp* dsp, int16_t* sampleData, int samplesPerFrame) {
  // resample from 534 / 641 samples per frame to wanted value
  float wantedSamples = (dsp->apu->snes->palTiming ? 641.0 : 534.0);
  double adder = wantedSamples / samplesPerFrame;
  double location = dsp->sampleOffset - wantedSamples;
  for(int i = 0; i < samplesPerFrame; i++) {
    sampleData[i * 2] = dsp->sampleBuffer[(((int) location) & 0x3ff) * 2];
    sampleData[i * 2 + 1] = dsp->sampleBuffer[(((int) location) & 0x3ff) * 2 + 1];
    location += adder;
  }
}
