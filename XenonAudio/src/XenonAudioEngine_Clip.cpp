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
      XenonAudioFillIdle(sampleBuf, firstSampleFrame, numSampleFrames, idle);
    } else {
      // The original code cleared from one sample before the range; kept as it was.
      bzero(outSInt16BufferPtr, numSamples * sizeof (SInt16));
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

  // Clip/convert samples with volume adjustment.
  adjustment = _logTable[_currentVolume];
  for (UInt32 i = 0; i < (numSamples / 4); i++) {
    float tempFloat1 = *(++inFloatBufferPtr) * adjustment + idleFirst;
    float tempFloat2 = *(++inFloatBufferPtr) * adjustment + idleFirst;
    float tempFloat3 = *(++inFloatBufferPtr) * adjustment + idleSecond;
    float tempFloat4 = *(++inFloatBufferPtr) * adjustment + idleSecond;

    ClipFloatValue(tempFloat1);
    ClipFloatValue(tempFloat2);
    ClipFloatValue(tempFloat3);
    ClipFloatValue(tempFloat4);

    *(++outSInt16BufferPtr) = ConvertFloatToSInt16(tempFloat1);
    *(++outSInt16BufferPtr) = ConvertFloatToSInt16(tempFloat2);
    *(++outSInt16BufferPtr) = ConvertFloatToSInt16(tempFloat3);
    *(++outSInt16BufferPtr) = ConvertFloatToSInt16(tempFloat4);
  }

  // Clip/convert any remaining samples (one stereo frame, with the first frame's parity).
  for (UInt32 i = 0; i < (numSamples % 4); i++) {
    float tempFloat = *(++inFloatBufferPtr) * adjustment + idleFirst;
    ClipFloatValue(tempFloat);
    *(++outSInt16BufferPtr) = ConvertFloatToSInt16(tempFloat);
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
      XenonAudioFillIdle(sampleBuf, firstSampleFrame, numSampleFrames, idle);
    } else {
      int csize = streamFormat->fNumChannels * streamFormat->fBitWidth / 8;
      bzero((UInt8 *) sampleBuf + (firstSampleFrame * csize), numSampleFrames * csize);
    }
  }
  return kIOReturnSuccess;
}
