# padview: the plan (the `input` thread, 2026-12-14)

The owner, 22:24:05 (desk note): "the pad view application can we use and develop further, especially for configuring
the xbox controller and checking the connection of more than one." So `padview` is the thread's main product, and
I3's `padkeys` becomes a part of it. Steps in this order. Each console run gets a queue row with criteria written first and a
fake-ssh dry run, and runs in a slot the lead names. Fixed conditions for every step:
- the app in `~/osx360-input`, nothing in /System or /Library, no kext;
- the put-back on every exit;
- nothing to the system controller.

## One program, not two

The receiver is opened by one program at a time: `USBDeviceOpen` is exclusive, and `padread` exits 5 when the
device is busy. So a separate `padkeys` could never run beside `padview`. Instead, `padview` gets a **Send** switch
(off at start) that posts keys and mouse events from the mapping. It keeps running behind the game: its reads complete
on its run loop whether or not its window is in front. One reader, one mapping file, one put-back.

## Steps

**P1. Text on Tiger, and the triggers** (from row 149)
- Fix: the text matrix is reset before each label. AppKit on Tiger leaves its own in the window's context: the
  labels were about five times too large on the owner's screen at 22:21.
- Test without the owner, under a claim, no device touched: the replay drawn through AppKit (`--shot`) on Tiger.
  - Pass: every label inside its shape.
  - Pass: the bottom lines inside the window.
  - Pass: the label height in pixels as on the G5's picture (±2 px).
- Then the owner's short second look, with both triggers pulled.
  - Pass: LT and RT bars to the top, and max 250 or more in the log.

**P2. Four slots at once**
- What the window shows: a strip per slot (1 to 4) above the pad picture. Each strip holds:
  - joined or not;
  - the time since the last report;
  - the reports per second over the last 2 s;
  - its ring quadrant.
- The pad picture shows the slot clicked last (or the last one that sent).
- Each strip has two buttons:
  - **Identify:** the LED command for its quadrant, already sent in I2: `00 00 08 42+slot`.
  - **Rumble:** 0.5 s at a low strength, then off. The command `00 01 0f c0 00 <large> <small> 00 00 00 00 00` is
    [read: Linux xpad, not yet tried]. This is the first rumble write; its own criteria are below.
- Testable with one pad:
  - the strip of its slot, with the time and the rate;
  - the other three strips showing "no pad";
  - Identify and Rumble on its slot, by the owner's eye and hand.
- Testable without a pad: the replay of four made-up slots, drawn and checked by picture.
- Needs a second pad:
  - two strips live at once;
  - Identify telling the two pads apart;
  - a leave on one slot leaving the other undisturbed.
- Pass:
  - each strip as its slot's packets say;
  - the rate near the pad's report rate;
  - Identify lights the right quadrant;
  - the rumble stops by itself within 1 s;
  - the put-back as row 149.

**P3. The mapping: a file, shown on the pad**
- The file: `~/osx360-input/padview-<profile>.txt`, plain text, one line per control. A `#` starts a comment. The
  format is documented in the file's head and in the study:
  - `button a key space`
  - `button rb mouse left`
  - `stick left keys w s a d deadzone 8000`
  - `stick right mouse speed 12 deadzone 6000`
  - `trigger rt mouse left threshold 128`
- Loaded at start, and again by a "Reload" button. Each control's label shows its key.
- `quake3` is the default profile, written out before the run (I3's mapping).
- Pass:
  - the file and the labels agree;
  - a malformed line is named in the log and skipped;
  - a host test of the parser (as `padproto-test`).

**P4. Editing in the window**
- A click on a control, then the key pressed next is its key. A click with the mouse button chosen in a small
  menu sets a mouse button.
- For a stick: mode (keys or mouse), speed, dead zone. For a trigger: the threshold.
- Saved to the profile file.
- Pass: an edit is saved, and survives a quit and a start.

**P5. Send (padkeys, I3)**
- The Send switch posts the mapping's keys and mouse events (CGPostKeyboardEvent and CGPostMouseEvent, both in
  10.4).
- I3's criteria, with Quake 3 1.32c windowed on Apple's renderer, run together with `gpu`:
  - walk, turn, jump and fire from the pad;
  - no key left held after Send is switched off or padview quits (key-ups for everything held).

**Out for now:** a kernel driver; anything to the system controller; pairing by command; the headset interfaces
(protocol 130); a pad wired by USB (the owner chose wireless only).
