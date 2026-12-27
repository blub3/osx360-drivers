//
//  XenonAudioDevice.hpp
//  Xbox 360 audio device
//
//  Copyright © 2026 John Davis. All rights reserved.
//

#ifndef XenonAudioDevice_hpp
#define XenonAudioDevice_hpp

#include <IOKit/IOBufferMemoryDescriptor.h>
#include <IOKit/audio/IOAudioControl.h>
#include <IOKit/audio/IOAudioDefines.h>
#include <IOKit/audio/IOAudioDevice.h>
#include <IOKit/audio/IOAudioPort.h>
#include <IOKit/audio/IOAudioSelectorControl.h>
#include <IOKit/pci/IOPCIDevice.h>

#include <IOKit/IOTimerEventSource.h>
#include <IOKit/IOFilterInterruptEventSource.h>
#include "XenonCommon.hpp"

class XenonAudioEngine;

//
// Represents the Xbox 360 audio device driver.
//
class XenonAudioDevice : public IOAudioDevice {
  OSDeclareDefaultStructors(XenonAudioDevice);
  XenonDeclareLogFunctions("auddev");
  typedef IOAudioDevice super;

public:
  // IOService overrides.
  bool start(IOService *provider);
  void free(void);

  // IOAudioDevice overrides.
  bool initHardware(IOService *provider);

  // Test switches (XenonAudioTestKnobs personality key only), see setProperties().
  IOReturn setProperties(OSObject *properties);

  // Audio device functions.
  IOReturn startAudio(XenonAudioEngine *audioEngine);
  IOReturn stopAudio(XenonAudioEngine *audioEngine);
  UInt32 getAudioPosition(XenonAudioEngine *audioEngine);

  // AU-1 candidate B: the idle signal in LSB (0 = off), read by the engine's clip and erase code.
  inline UInt32 getIdleSignal(void) {
    return _idleSignal;
  }

  // AU-3 candidate: 0 to 60 = corrected volume table lowered by that many dB, otherwise the old one.
  inline UInt32 getGainTop(void) {
    return _gainTop;
  }

  // Byte-order candidate: true = store the samples little-endian, as the hardware reads them.
  inline bool getSampleSwap(void) {
    return _sampleSwap != 0;
  }

private:
  IOPCIDevice                   *_pciParent;
  IOMemoryMap                   *_mmioMap;
  volatile void                 *_mmioMem;
  IOTimerEventSource            *_timerEventSource;
  UInt32                        _lastReadPtr;

  // Interrupt-driven position updates (XenonAudioInterrupt personality key). The polling timer
  // stays the default and the fallback.
  IOFilterInterruptEventSource  *_intEventSource;
  bool                          _useInterrupt;
  volatile bool                 _intStorm;
  bool                          _intEnabled;
  UInt32                        _intWindowStart;
  UInt32                        _intWindowCount;
  UInt32                        _ticksPerSecond;
  // The boot's delay figures, logged only (au10: the audio clock is the only source of
  // _ticksPerSecond), and the interrupt study's own storm guard window.
  UInt32                        _delayTicksPerSecond[2];
  UInt32                        _delayTries;
  UInt32                        _stormTicksPerSecond;
  volatile UInt32               _intCount;

  // Test switches. Defaults: acknowledge 0x1C, position fix and interrupt mode as configured.
  bool                          _testKnobs;
  bool                          _wantInterrupt;
  volatile bool                 _positionFix;
  volatile UInt32               _ackMask;
  volatile bool                 _resetOnStart;

  // AU-1 candidates (XenonAudioKeepRunning, XenonAudioIdleSignal personality keys, both 0 by
  // default; see XenonAudio_Regs.hpp). _idleRunning: the engine is stopped and the idle timer keeps
  // the channel running. _idleFilled: the idle signal the buffer was last filled with.
  volatile UInt32               _keepRunning;
  volatile UInt32               _idleSignal;
  bool                          _idleRunning;
  UInt32                        _idleFilled;
  UInt32                        _alignCount;

  // AU-3 candidate (XenonAudioGainTop personality key, absent by default; XenonAudio_Regs.hpp).
  volatile UInt32               _gainTop;

  // Byte-order candidate (XenonAudioSampleSwap personality key, 0 by default; XenonAudio_Regs.hpp).
  // _idleFilledSwap: the byte order the idle buffer was last filled in.
  volatile UInt32               _sampleSwap;
  UInt32                        _idleFilledSwap;

  // Timer study (XenonAudioTimerWrap personality key, 0 by default; XenonAudio_Regs.hpp) and its
  // counters for one engine run, written to the log at the engine stop with the test switches.
  volatile UInt32               _timerWrap;
  UInt32                        _diagTicks;
  UInt32                        _diagLastTick;
  UInt32                        _diagStart;
  UInt32                        _diagMaxGap;
  UInt32                        _diagWraps;
  UInt32                        _diagLost;
  // The time between stamped wraps in one engine run (time base ticks at the tick that saw the
  // wrap), and the time base learned from it (wrap mode 1, while the boot's measurement is 0).
  UInt32                        _wrapSeen;
  UInt32                        _wrapFirst;
  UInt32                        _wrapLast;
  UInt32                        _wrapMin;
  UInt32                        _wrapMax;
  UInt32                        _tbTries;

  // Descriptor and sample buffers.
  UInt32                      *_descBuffer;
  IOBufferMemoryDescriptor    *_descBufferDesc;
  IOPhysicalAddress           _descBufferPhysAddr;

  void                        *_sampleBuffer;
  IOBufferMemoryDescriptor    *_sampleBufferDesc;
  IOPhysicalAddress           _sampleBufferPhysAddr;

  // Audio engine.
  XenonAudioEngine    *_audioOutputEngine;

  // Register read/writes.
  inline void writeReg32(UInt32 offset, UInt32 data) {
    OSWriteLittleInt32(_mmioMem, offset, data);
  }
  inline UInt32 readReg32(UInt32 offset) {
    return OSReadLittleInt32(_mmioMem, offset);
  }

  // Internal functions.
  void handleTimer(IOTimerEventSource *sender);
  bool filterInterrupt(IOFilterInterruptEventSource *source);
  void handleInterrupt(IOInterruptEventSource *source, int count);
  void updatePosition(bool keepAllValid);
  bool setupInterrupt(IOService *provider);
  void startTimer(void);
  void startIdle(void);
  void keepIdleSupplied(void);
  void alignToHardware(void);
  void stampWrap(void);
  void logTimerDiag(void);
  void noteWrap(UInt32 now);
  void learnTimeBase(void);
  void measureTimeBase(void);
  UInt32 readKeyNumber(const char *key, UInt32 max);
  bool setAudioMute(bool mute);
  bool allocateSampleDescriptors(void);
  void setupSampleDescriptors(void);
  XenonAudioEngine *createAudioEngine(void *buffer, IOByteCount bufferLength, const char *description);
  bool createAudioPorts(XenonAudioEngine *audioEngine, SInt32 type, const char *name);
};

#endif
