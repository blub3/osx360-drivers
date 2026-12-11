//
//  XenonAudio_Regs.hpp
//  Xbox 360 audio device registers
//
//  Copyright © 2026 John Davis. All rights reserved.
//

#ifndef XenonAudioRegs_hpp

#define XenonAudioRegs_hpp

#include <libkern/OSByteOrder.h>

// 16-bit PCM in stereo.
#define kXenonAudioNumChannels        2
#define kXenonAudioBitWidth           16
#define kXenonAudioBytesPerFrame      (kXenonAudioNumChannels * (kXenonAudioBitWidth / 8))

#define kXenonAudioTimerUpdateUS      200

#define kXenonAudioDescCount          32
#define kXenonAudioDescMask           0x1F
#define kXenonAudioDescBufferLength   (kXenonAudioDescCount * sizeof (UInt32) * 2)
#define kXenonSampleBufferLength      0x10000

//
// Audio registers.
//
// Audio descriptors base address.
#define kXenonAudioRegDescAddr              0x00
// Audio buffer state.
#define kXenonAudioRegState                 0x04
#define kXenonAudioRegStateReadPtrMask      BITRange(0, 4)
#define kXenonAudioRegStateWritePtrShift    8
#define kXenonAudioRegStateWritePtrMask     BITRange(8, 12)
#define kXenonAudioRegStateLengthShift      16
// Audio control.
#define kXenonAudioRegControl               0x08
#define kXenonAudioRegControlRun            BIT24
// Control bits 2-4 are written as 0x1C at init. Bit 3 reads back as the per-descriptor completion
// status and is cleared by writing 1; writing 0x1C also clears the starved status (measured with
// XenonAudioProbe, docs/audio-interrupt.md).
#define kXenonAudioRegControlStatusMask     0xFF
#define kXenonAudioRegControlAck            0x1C
// Audio format? Analog vs digital.
#define kXenonAudioRegFormat                0x0C

// Second DMA channel at 0x10-0x1C. Firmware leaves it stalled with Run set, which holds the audio
// interrupt line active. XenonAudio does not use it.
#define kXenonAudioRegControl1              0x18

// Interrupt mode: more interrupts than this per second (about 94 are expected) count as a storm.
#define kXenonAudioIntStormPerSecond        1000

//
// AU-1 candidates (docs/audio-interrupt.md, "AU-1"). Both are off unless their personality key
// is set, so the default behaves as before.
//
// XenonAudioKeepRunning: 0 = stop the DMA channel when the engine stops (as before);
// 1 = keep it running between sounds on a silent buffer, restart it at descriptor 0 at the next
// engine start (as before); 2 = keep it running and never restart it: the first time stamp is
// taken from the hardware position instead.
#define kXenonAudioKeepRunningMax           2
// While the engine is stopped, the idle timer keeps every descriptor but one valid. 31 descriptors
// are 330 ms of runway; the timer runs every 50 ms.
#define kXenonAudioIdleUpdateUS             50000
// XenonAudioIdleSignal: 0 = off; N = add +N and -N LSB to alternate frames (a 24 kHz square wave
// at the hardware's 48 kHz), so the output never carries exact digital silence.
#define kXenonAudioIdleSignalMax            256

//
// AU-3 candidate (docs/audio-interrupt.md, "AU-3: the volume scale"), off unless its key is set.
// XenonAudioGainTop: absent (or any value above 60) = the old volume table (-120 to -50 dB);
// T = 0 to 60 = the gain the volume control announces (-39.5 dB at 0 to 0 dB at 99), lowered by
// T dB, so T = 50 is as loud as the old table at full volume and T = 0 is the right full scale.
// The test switch may make it at most 10 dB louder per step (the old table counts as T = 50).
#define kXenonAudioGainTopMax               60
#define kXenonAudioGainTopOff               255
#define kXenonAudioGainTopOldEquivalent     50
#define kXenonAudioGainStepMax              10

//
// Byte-order candidate (docs/audio-interrupt.md, "2026-12-06 17:58"), off unless its key is set.
// The hardware reads the samples little-endian (the stream is declared so in XenonAudioEngine.cpp,
// and the descriptors are written so), but clipOutputSamples stores them in the processor's
// big-endian order: a sample of +-127 LSB or less then plays 256 times larger (+48.2 dB, which the
// old table's -50 dB hides), a larger one wraps around. XenonAudioSampleSwap: 0 (absent) = as
// before; 1 = store the samples (and the idle signal) little-endian. With it the old table plays at
// its true level, 48 dB quieter than before, so it is meant with XenonAudioGainTop. The test switch
// changes it only while the level is at most the old table's (gain top 50 to 60, or the old table),
// and refuses a gain top below 50 while it is 0 (that would play the wrapped samples loudly).
#define kXenonAudioSampleSwapMax            1

//
// Timer study (docs/audio-interrupt.md, "Skips with an idle processor"), off unless its key is set.
// XenonAudioTimerWrap: 0 = as before (a wrap is stamped only when a tick sees descriptor 0; the
// last valid descriptor moves 4 ahead at multiples of 4); 1 = as interrupt mode: any read pointer
// below the last one is a wrap, its stamp moved back to the moment of frame 0 when the time base is
// known, and every descriptor but one stays valid (330 ms of runway).
#define kXenonAudioTimerWrapMax             1
// At most this many wraps (68 s) in one run for the mean wrap period: the 32-bit time base
// difference at 50 MHz stays below 2^32 (85.9 s).
#define kXenonAudioWrapsForMeanMax          200

//
// Fills frames of the 16-bit stereo sample buffer with the idle signal (zero when idle is 0).
// Frame parity decides the sign, so the pattern is continuous across calls and buffer wraps.
// Native stores, as clipOutputSamples writes the samples the hardware plays; with swap, little-endian
// (the byte-order candidate above).
//
static inline void XenonAudioFillIdle(void *sampleBuf, UInt32 firstFrame, UInt32 numFrames, UInt32 idle, bool swap) {
  volatile UInt32 *word = ((volatile UInt32 *) sampleBuf) + firstFrame;
  UInt16          plus  = swap ? OSSwapInt16((UInt16) idle) : (UInt16) idle;
  UInt16          minus = swap ? OSSwapInt16((UInt16) (0 - idle)) : (UInt16) (0 - idle);
  UInt32          even  = ((UInt32) plus << 16) | plus;
  UInt32          odd   = ((UInt32) minus << 16) | minus;

  for (UInt32 i = 0; i < numFrames; i++) {
    word[i] = ((firstFrame + i) & 1) ? odd : even;
  }
}

#endif
