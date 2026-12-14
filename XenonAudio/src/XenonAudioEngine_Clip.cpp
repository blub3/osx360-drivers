//
//  XenonAudioEngine_Clip.cpp
//  Xenon audio engine clipping functions
//
//  Copyright © 2026 John Davis. All rights reserved.
//

/*
 * Copyright (c) 1998-2000 Apple Computer, Inc. All rights reserved.
 *
 * @APPLE_LICENSE_HEADER_START@
 *
 * The contents of this file constitute Original Code as defined in and
 * are subject to the Apple Public Source License Version 1.1 (the
 * "License").  You may not use this file except in compliance with the
 * License.  Please obtain a copy of the License at
 * http://www.apple.com/publicsource and read it before using this file.
 *
 * This Original Code and all software distributed under the License are
 * distributed on an "AS IS" basis, WITHOUT WARRANTY OF ANY KIND, EITHER
 * EXPRESS OR IMPLIED, AND APPLE HEREBY DISCLAIMS ALL SUCH WARRANTIES,
 * INCLUDING WITHOUT LIMITATION, ANY WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE OR NON-INFRINGEMENT.  Please see the
 * License for the specific language governing rights and limitations
 * under the License.
 *
 * @APPLE_LICENSE_HEADER_END@
 */

#include "XenonAudioEngine.hpp"
#include "XenonAudioDevice.hpp"
#include "XenonAudio_Regs.hpp"

#define kMaxSInt16ValueInFloat          (3.2768000000000e4)
#define kMaxFloatMinusLSBSInt32          (0.99999999953434)
#define kMaxFloatMinusLSBSInt16          (0.99996948242188)
#define kMaxFloatMinusLSBSInt8           (0.9921259843)
#define kMinusOne                        (-1.0)

#define ClipFloatValue(x)                \
do {                                     \
    if ((x) > kMaxFloatMinusLSBSInt16)   \
        (x) = kMaxFloatMinusLSBSInt16;   \
    else if ((x) < kMinusOne)            \
        (x) = kMinusOne;                 \
} while(0)

#define ConvertFloatToSInt16(x)          \
  ((SInt16)((x) * kMaxSInt16ValueInFloat))

// Byte-order candidate (XenonAudio_Regs.hpp): the sample as the hardware reads it, little-endian,
// when swap is on; otherwise unchanged, as before.
static inline SInt16 XenonAudioSample(SInt16 value, bool swap) {
  return swap ? (SInt16) OSSwapInt16((UInt16) value) : value;
}

//
// AU-3 candidate (XenonAudioGainTop): the gain the volume control announces to Core Audio,
// 10^(dB/20) with dB from -39.5 at 0 to 0 at 99 in equal steps, and the attenuation 10^(-T/20) for
// T = 0 to 60 dB. Generated with Python; docs/audio-interrupt.md, "AU-3: the volume scale".
//
static const float kXenonAudioGainCurve[kXenonMaxVolume + 1] = {
  1.05925373e-02f, 1.10904583e-02f, 1.16117851e-02f, 1.21576178e-02f, 1.27291082e-02f, 1.33274627e-02f,
  1.39539438e-02f, 1.46098738e-02f, 1.52966370e-02f, 1.60156826e-02f, 1.67685284e-02f, 1.75567629e-02f,
  1.83820498e-02f, 1.92461309e-02f, 2.01508295e-02f, 2.10980552e-02f, 2.20898069e-02f, 2.31281776e-02f,
  2.42153588e-02f, 2.53536449e-02f, 2.65454382e-02f, 2.77932538e-02f, 2.90997253e-02f, 3.04676097e-02f,
  3.18997940e-02f, 3.33993007e-02f, 3.49692943e-02f, 3.66130884e-02f, 3.83341518e-02f, 4.01361170e-02f,
  4.20227867e-02f, 4.39981426e-02f, 4.60663538e-02f, 4.82317848e-02f, 5.04990058e-02f, 5.28728016e-02f,
  5.53581819e-02f, 5.79603919e-02f, 6.06849234e-02f, 6.35375264e-02f, 6.65242210e-02f, 6.96513106e-02f,
  7.29253946e-02f, 7.63533828e-02f, 7.99425096e-02f, 8.37003497e-02f, 8.76348339e-02f, 9.17542654e-02f,
  9.60673382e-02f, 1.00583155e-01f, 1.05311245e-01f, 1.10261588e-01f, 1.15444630e-01f, 1.20871311e-01f,
  1.26553082e-01f, 1.32501936e-01f, 1.38730425e-01f, 1.45251696e-01f, 1.52079511e-01f, 1.59228279e-01f,
  1.66713088e-01f, 1.74549734e-01f, 1.82754756e-01f, 1.91345469e-01f, 2.00340003e-01f, 2.09757342e-01f,
  2.19617360e-01f, 2.29940865e-01f, 2.40749646e-01f, 2.52066512e-01f, 2.63915347e-01f, 2.76321159e-01f,
  2.89310127e-01f, 3.02909665e-01f, 3.17148474e-01f, 3.32056603e-01f, 3.47665516e-01f, 3.64008153e-01f,
  3.81119005e-01f, 3.99034183e-01f, 4.17791496e-01f, 4.37430530e-01f, 4.57992732e-01f, 4.79521496e-01f,
  5.02062259e-01f, 5.25662590e-01f, 5.50372297e-01f, 5.76243528e-01f, 6.03330882e-01f, 6.31691525e-01f,
  6.61385311e-01f, 6.92474907e-01f, 7.25025924e-01f, 7.59107060e-01f, 7.94790240e-01f, 8.32150772e-01f,
  8.71267502e-01f, 9.12222983e-01f, 9.55103651e-01f, 1.00000000e+00f,
};

static const float kXenonAudioGainAtten[kXenonAudioGainTopMax + 1] = {
  1.00000000e+00f, 8.91250938e-01f, 7.94328235e-01f, 7.07945784e-01f, 6.30957344e-01f, 5.62341325e-01f,
  5.01187234e-01f, 4.46683592e-01f, 3.98107171e-01f, 3.54813389e-01f, 3.16227766e-01f, 2.81838293e-01f,
  2.51188643e-01f, 2.23872114e-01f, 1.99526231e-01f, 1.77827941e-01f, 1.58489319e-01f, 1.41253754e-01f,
  1.25892541e-01f, 1.12201845e-01f, 1.00000000e-01f, 8.91250938e-02f, 7.94328235e-02f, 7.07945784e-02f,
  6.30957344e-02f, 5.62341325e-02f, 5.01187234e-02f, 4.46683592e-02f, 3.98107171e-02f, 3.54813389e-02f,
  3.16227766e-02f, 2.81838293e-02f, 2.51188643e-02f, 2.23872114e-02f, 1.99526231e-02f, 1.77827941e-02f,
  1.58489319e-02f, 1.41253754e-02f, 1.25892541e-02f, 1.12201845e-02f, 1.00000000e-02f, 8.91250938e-03f,
  7.94328235e-03f, 7.07945784e-03f, 6.30957344e-03f, 5.62341325e-03f, 5.01187234e-03f, 4.46683592e-03f,
  3.98107171e-03f, 3.54813389e-03f, 3.16227766e-03f, 2.81838293e-03f, 2.51188643e-03f, 2.23872114e-03f,
  1.99526231e-03f, 1.77827941e-03f, 1.58489319e-03f, 1.41253754e-03f, 1.25892541e-03f, 1.12201845e-03f,
  1.00000000e-03f,
};

//
// Converts mixed samples to 16-bit samples suitable for the hardware.
// Overrides IOAudioEngine::clipOutputSamples().
//
IOReturn XenonAudioEngine::clipOutputSamples(const void *mixBuf, void *sampleBuf, UInt32 firstSampleFrame, UInt32 numSampleFrames,
                                             const IOAudioStreamFormat *streamFormat, IOAudioStream *audioStream) {
  float   *inFloatBufferPtr;
  SInt16  *outSInt16BufferPtr;
  UInt32  numSamples;
  float   adjustment;
  UInt32  idle;
  UInt32  gainTop;
  bool    swap;
  float   idleFirst;
  float   idleSecond;

  numSamples         = numSampleFrames * streamFormat->fNumChannels;
  inFloatBufferPtr   = (float *) mixBuf + firstSampleFrame * streamFormat->fNumChannels;
  outSInt16BufferPtr = (SInt16 *) sampleBuf + firstSampleFrame * streamFormat->fNumChannels;
  inFloatBufferPtr--;
  outSInt16BufferPtr--;

  // AU-1 candidate B (XenonAudioIdleSignal, 0 by default): add +N and -N LSB to alternate frames.
  idle = (streamFormat->fNumChannels == kXenonAudioNumChannels) ? _audioDevice->getIdleSignal() : 0;

  // If we are muted, just zero out the sample buffer (or write the idle signal).
  if (_currentMute) {
    if (idle != 0) {
      XenonAudioFillIdle(sampleBuf, firstSampleFrame, numSampleFrames, idle, _audioDevice->getSampleSwap());
    } else {
      // Clears exactly the range. Until 2026-12-06 this cleared from the already decremented
      // pointer: one sample before the range to one short of its end, so at frame 0 it wrote
      // 2 bytes before the sample buffer (docs/audio-interrupt.md, "AU-3: formats and controls").
      bzero(outSInt16BufferPtr + 1, numSamples * sizeof (SInt16));
    }
    return kIOReturnSuccess;
  }

  // One loop pass covers two stereo frames: the first pair gets the sign of firstSampleFrame's
  // parity, the second pair the other sign. Both are 0 without the idle signal.
  idleFirst  = (float) idle / kMaxSInt16ValueInFloat;
  if (firstSampleFrame & 1) {
    idleFirst = -idleFirst;
  }
  idleSecond = -idleFirst;

  // Clip/convert samples with volume adjustment: the old table unless the AU-3 candidate is on.
  gainTop = _audioDevice->getGainTop();
  swap    = _audioDevice->getSampleSwap();
  if (gainTop <= kXenonAudioGainTopMax) {
    adjustment = kXenonAudioGainCurve[_currentVolume] * kXenonAudioGainAtten[gainTop];
  } else {
    adjustment = _logTable[_currentVolume];
  }
  for (UInt32 i = 0; i < (numSamples / 4); i++) {
    float tempFloat1 = *(++inFloatBufferPtr) * adjustment + idleFirst;
    float tempFloat2 = *(++inFloatBufferPtr) * adjustment + idleFirst;
    float tempFloat3 = *(++inFloatBufferPtr) * adjustment + idleSecond;
    float tempFloat4 = *(++inFloatBufferPtr) * adjustment + idleSecond;

    ClipFloatValue(tempFloat1);
    ClipFloatValue(tempFloat2);
    ClipFloatValue(tempFloat3);
    ClipFloatValue(tempFloat4);

    *(++outSInt16BufferPtr) = XenonAudioSample(ConvertFloatToSInt16(tempFloat1), swap);
    *(++outSInt16BufferPtr) = XenonAudioSample(ConvertFloatToSInt16(tempFloat2), swap);
    *(++outSInt16BufferPtr) = XenonAudioSample(ConvertFloatToSInt16(tempFloat3), swap);
    *(++outSInt16BufferPtr) = XenonAudioSample(ConvertFloatToSInt16(tempFloat4), swap);
  }

  // Clip/convert any remaining samples (one stereo frame, with the first frame's parity).
  for (UInt32 i = 0; i < (numSamples % 4); i++) {
    float tempFloat = *(++inFloatBufferPtr) * adjustment + idleFirst;
    ClipFloatValue(tempFloat);
    *(++outSInt16BufferPtr) = XenonAudioSample(ConvertFloatToSInt16(tempFloat), swap);
  }

  return kIOReturnSuccess;
}

//
// Erases played frames behind the play head. The same as IOAudioEngine::eraseOutputSamples
// (IOAudioFamily-155.2.2), except that the sample buffer gets the idle signal instead of zeros when
// AU-1 candidate B (XenonAudioIdleSignal) is on. Calls nothing new in the kernel or the family.
// Overrides IOAudioEngine::eraseOutputSamples().
//
IOReturn XenonAudioEngine::eraseOutputSamples(const void *mixBuf, void *sampleBuf, UInt32 firstSampleFrame, UInt32 numSampleFrames,
                                              const IOAudioStreamFormat *streamFormat, IOAudioStream *audioStream) {
  UInt32 idle;

  if (mixBuf) {
    int csize = streamFormat->fNumChannels * sizeof (float);
    bzero((UInt8 *) mixBuf + firstSampleFrame * csize, numSampleFrames * csize);
  }
  if (sampleBuf) {
    idle = ((streamFormat->fNumChannels == kXenonAudioNumChannels) && (streamFormat->fBitWidth == kXenonAudioBitWidth))
      ? _audioDevice->getIdleSignal() : 0;
    if (idle != 0) {
      XenonAudioFillIdle(sampleBuf, firstSampleFrame, numSampleFrames, idle, _audioDevice->getSampleSwap());
    } else {
      int csize = streamFormat->fNumChannels * streamFormat->fBitWidth / 8;
      bzero((UInt8 *) sampleBuf + (firstSampleFrame * csize), numSampleFrames * csize);
    }
  }
  return kIOReturnSuccess;
}
