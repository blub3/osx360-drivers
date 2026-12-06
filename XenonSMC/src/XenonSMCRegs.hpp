//
//  XenonSMCRegs.hpp
//  Xbox 360 system management controller registers
//
//  See https://github.com/wurthless-elektroniks/smc360/blob/main/docs/ipc.md
//
//  Copyright © 2026 John Davis. All rights reserved.
//

#ifndef XenonSMCRegs_hpp
#define XenonSMCRegs_hpp

#include "XenonCommon.hpp"

#define kXenonSMCTimeout        10000000

//
// Sensor poll (SC-1, SC-2). Read only: the poll sends nothing but the "get temperature" message.
// Off unless the personality key kXenonSMCSensorPollKey is true (a test profile's mkext).
//
#define kXenonSMCSensorPollKey          "XenonSMCSensorPoll"
#define kXenonSMCSensorSecondsKey       "XenonSMCSensorSeconds"
#define kXenonSMCSensorSecondsDefault   10
#define kXenonSMCSensorSecondsMin       2
#define kXenonSMCSensorSecondsMax       300
#define kXenonSMCSensorFirstMS          1000
// writeMessage() steps of IODelay(1): at least 10 ms for a free FIFO, as for the HDMI I2C exchange.
// IODelay(1) spins: Tiger's clock_delay_until blocks only for waits of 8 context switches or more
// (xnu-792 osfmk/kern/clock.c). The work loop can lose the processor at the end of its 10 ms
// quantum, so the wait is bounded by the count, not by time; not measured on the console
// (docs/platform-log.md, 2026-12-06, "Time base study").
#define kXenonSMCSensorWriteTimeout     10000

// Seconds since Nov 15, 2001 at 00:00 UTC (original Xbox release date).
#define kXenonSMCRTCBase        1005782400

//
// SMC registers.
//
// UART.
#define kXenonSMCRegUartOutData         0x10
#define kXenonSMCRegUartInData          0x14
#define kXenonSMCRegUartStatus          0x18
#define kXenonSMCRegUartConfig          0x1C

// Interrupts.
#define kXenonSMCRegIntStatus           0x50
#define kXenonSMCRegIntStatusPending    BIT28
#define kXenonSMCRegIntAck              0x58
#define kXenonSMCRegIntEnabled          0x5C
#define kXenonSMCRegIntEnabledBit       0xC

// Clock.
#define kXenonSMCRegClockIntEnabled     0x64
#define kXenonSMCRegClockIntStatus      0x6C
// FIFO.
#define kXenonSMCRegFifoOutData         0x80
#define kXenonSMCRegFifoOutStatus       0x84
#define kXenonSMCRegFifoOutStatusReady  BIT2
#define kXenonSMCRegFifoInData          0x90
#define kXenonSMCRegFifoInStatus        0x94
#define kXenonSMCRegFifoInStatusReady   BIT2

#pragma pack(1)

//
// SMC commands.
//
#define kXenonSMCCommandGetRTC          0x04
#define kXenonSMCCommandGetTemp         0x07
#define kXenonSMCCommandGetTrayStatus   0x0A
#define kXenonSMCCommandGetAVStatus     0x0F
#define kXenonSMCCommandGetVersion      0x12
#define kXenonSMCCommandGetIRAddr       0x16
#define kXenonSMCCommandGetTiltStatus   0x17
#define kXenonSMCCommandSetPower        0x82
#define kXenonSMCCommandAsync           0x83
#define kXenonSMCCommandSetRTC          0x85
#define kXenonSMCCommandOpenCloseTray   0x8B
#define kXenonSMCCommandSetPowerLED     0x8C
#define kXenonSMCCommandMuteAudio       0x8D
#define kXenonSMCCommandSetRingLED      0x99

// Temperature status.
typedef struct {
  UInt8 cpuTempFraction;
  UInt8 cpuTemp;
  UInt8 gpuTempFraction;
  UInt8 gpuTemp;
  UInt8 edramTempFraction;
  UInt8 edramTemp;
  UInt8 chassisTempFraction;
  UInt8 chassisTemp;
  UInt8 fanTargetSpeed;
} XenonSMCTempStatus;

// Tray status.
#define kXenonSMCTrayStatusOpen         0x60
#define kXenonSMCTrayStatusClosed       0x62
#define kXenonSMCTrayStatusOpening      0x63
#define kXenonSMCTrayStatusClosing      0x64
#define kXenonSMCTrayStatusError        0x65

// Tilt switch.
#define kXenonSMCTiltPresent            BIT0

// Power messages.
#define kXenonSMCPowerPowerOff          0x01
#define kXenonSMCPowerReboot            0x04
#define kXenonSMCPowerRebootHard        0x30
#define kXenonSMCPowerRebootSoft        0x31
#define kXenonSMCPowerRebootCancel      0x33

typedef struct {
  UInt8 type;
  UInt8 special;
  UInt8 delay;
  UInt8 flags;
} XenonSMCPowerState;

// Async messages.
#define kXenonSMCAsyncPowerButton       0x11
#define kXenonSMCAsyncSyncButton        0x13
#define kXenonSMCAsyncTiltSwitch        0x14
#define kXenonSMCAsyncInfraredButton    0x20
#define kXenonSMCAsyncSoftResetAck      0x31
#define kXenonSMCAsyncAVChange          0x40
#define kXenonSMCAsyncEject             0x61
// "Thermal shutdown triggered" (Trinity and later, public source W1 in docs/platform-log.md): the
// system controller has started its own thermal shutdown; the CPU goes off within about 5 s.
#define kXenonSMCAsyncThermalShutdown   0x70

//
// SC-3, read only: the controller's own 0x83 messages in system.log, and temperature limits for the
// sensor poll. Both off unless a test profile's mkext sets the keys; nothing is sent for either.
//
#define kXenonSMCLogAsyncKey            "XenonSMCLogAsync"
#define kXenonSMCAsyncRingSize          8         // a power of two
#define kXenonSMCTempLimitCPUKey        "XenonSMCTempLimitCPU"
#define kXenonSMCTempLimitGPUKey        "XenonSMCTempLimitGPU"
#define kXenonSMCTempLimitEDRAMKey      "XenonSMCTempLimitEDRAM"
#define kXenonSMCTempLimitChassisKey    "XenonSMCTempLimitChassis"
#define kXenonSMCTempLimitMin           30        // whole degrees Celsius; other values mean no limit
#define kXenonSMCTempLimitMax           110
#define kXenonSMCTempLimitBack          300       // hundredths of a degree below the limit to count as back
#define kXenonSMCTempSensors            4

//
// SMC combined message.
//
typedef struct {
  union {
    struct {
      // Command byte.
      UInt8 command;

      // Data bytes.
      union {
        UInt8 data[15];

        UInt8 trayStatus;
        UInt8 tiltStatus;

        XenonSMCTempStatus  temp;
        XenonSMCPowerState  power;
      };
    };

    UInt32 bytes32[4];
  };
} XenonSMCMessage;
OSCompileAssert(sizeof(XenonSMCMessage) == 16);

#pragma pack()

#endif
