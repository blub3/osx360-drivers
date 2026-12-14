/*
 * padusb.h: the reader of the console's receiver 045e:02aa for programs that keep running (padview, padkeys): padread's
 * open, configure and put-back (docs/input-controller-study.md section 7.1; measured in I2, 2026-12-14), as a module.
 *
 *   padusb_open   finds the device, USBDeviceOpen, SetConfiguration(1) only when it has no interfaces, opens the pad
 *                 interfaces (255/93/129, at most four) and starts a read on each; the reads complete on the current
 *                 CFRunLoop (common modes), and each packet goes to the callback with its slot (0 to 3)
 *   padusb_led    sends a slot's LED command once (12 bytes on its interrupt-out pipe)
 *   padusb_rumble sends a slot's rumble command once (12 bytes on the same pipe; [read: Linux xpad])
 *   padusb_close  the put-back: aborts the pipes, closes the interfaces, SetConfiguration(0) only when padusb_open set
 *                 a configuration, USBDeviceClose; then checks that the interface count equals the one before
 * Every IOKit call is announced on the log first, with a 10 s watchdog (exit 3). Never a reset or re-enumeration;
 * nothing to the system controller.
 */
#ifndef PADUSB_H
#define PADUSB_H

#include <stdio.h>
#include <stdint.h>

typedef void (*padusb_packet_fn)(void *ctx, int slot, const uint8_t *p, unsigned n);

/* Returns 0 when at least one pad interface reads; 1 no device, 2 an IOKit call failed (the put-back is done),
 * 4 more than one device, 5 the device is open by someone else. The log gets one line per step. */
int padusb_open(FILE *log, padusb_packet_fn fn, void *ctx);
int padusb_led(int slot);
/* Sends LED command 0 to 15 of the table in Linux xpad (10: rotate; 2 + slot: that quadrant blinks, then on). */
int padusb_led_cmd(int slot, int command);
/* Sends a slot's rumble command once: large and small 0 to 255; 0 and 0 stops it (never blocked by a pending "on"). */
int padusb_rumble(int slot, int large, int small);
/* Asks the receiver whether a pad is linked on the slot (Linux xpad's presence inquiry): a linked pad sends its join. */
int padusb_presence(int slot);
/* Returns 0 when every put-back step returned ok and the interfaces are as found. Safe to call twice. */
int padusb_close(void);
/* The number of slots reading, and the interfaces counted before the open. */
int padusb_slots(void);
int padusb_interfaces_before(void);

#endif
