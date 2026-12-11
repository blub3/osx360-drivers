# XenonStats

A small menu bar program for Mac OS X 10.4 and 10.5 on PowerPC. It shows the
state of the Xbox 360 it runs on: one item of text in the menu bar, the
details in its menu. It is the `stats` thread's work; the design is in
`DESIGN.md`, the record of every test in `LOG.md`.

## What it shows

In the menu bar, by default: `CPU 12%  MEM 96M`, and the processor's
temperature (`65°`) while the sensor values exist.

In the menu, one line each:

- the processor's busy share (user, system), how many processors run, the
  load averages;
- memory in use of all, and the wired, active, inactive and free parts;
- the network: bytes per second in and out on one interface;
- the disk under `/`: space used, total and free; read and write rates;
- the time since the start of the system;
- the temperatures of CPU, GPU, eDRAM and case, the fan target, and when
  the controller last answered;
- what XenonStats itself costs.

Under them, three settings:

- **Update every:** 2, 5 or 10 seconds (default 2).
- **Show in the menu bar:** CPU, Memory, Temperature, Network (the first
  three are on by default). With all switched off the menu bar shows
  `XenonStats`, so there is still something to click.
- **Network interface:** automatic (the first one up with an address), or
  one by name.

A choice is kept in `~/Library/Preferences/io.github.blub3.osx360.XenonStats.plist`.
A value in that file that the menu does not offer (typed by hand, say) is
ignored and the default is used. To go back to all defaults:

```
defaults delete io.github.blub3.osx360.XenonStats
```

## Build

On the G5, from this PC (copies this folder to `~/osx360-build/stats/src/`
on the G5, then builds from clean, checks and runs the unit test):

```
./g5-build.sh
```

The bundle is then `~/osx360-build/stats/src/build/XenonStats.app` on the G5.
On the G5 itself the same is `make rebuild` in that folder.

## Start and quit it on the Xbox by hand

The bundle lives in `~/osx360-stats/XenonStats.app` on the Xbox. To copy a
new build there (nothing may be running from the old one):

```
scp -r -o IgnoreUnknown=UseKeychain g5:osx360-build/stats/src/build/XenonStats.app /tmp/
scp -r -o IgnoreUnknown=UseKeychain /tmp/XenonStats.app xbox:osx360-stats/
```

- **Start:** double-click `XenonStats` in the Finder (your home folder,
  then `osx360-stats`), or in a Terminal, also over SSH:
  `open ~/osx360-stats/XenonStats.app`. It has no window and no Dock icon;
  the text appears at the right of the menu bar.
- **Quit:** its menu's last item, **Quit XenonStats**; or
  `killall XenonStats` in a Terminal.
- It does not start by itself at login.
- After a change of the `XenonSMC` driver on a running system (unloaded and
  loaded again), quit XenonStats and start it again: it finds the driver once,
  at its start.
- **Without the menu bar:** `~/osx360-stats/XenonStats.app/Contents/MacOS/XenonStats --menu`
  prints the menu bar text and every item of the menu as text (two samples,
  one interval apart).

## What the "missing" lines mean

| The menu says | Meaning |
| --- | --- |
| `Temperatures: no sensor data (XenonSMC's sensor poll is off)` | The `XenonSMC` driver is there but publishes no temperatures: its sensor poll is off. That is the default boot; nothing is wrong. |
| `Temperatures: no sensor data yet (XenonSMC's sensor poll is on, no reply so far)` | The poll runs, but the controller's first answer has not been published yet. Normal for a second after the driver starts; if it stays, the controller does not answer. |
| `Temperatures: no sensor data (no XenonSMC driver on this machine)` | No `XenonSMC` driver: a real Mac, or a boot without it. |
| `(stale)` after the temperatures, `[65°]` in the menu bar | The values exist, but the controller has not answered for three polls. The last values are shown. |
| `Fan target: --` | No sensor values (see above). |
| `Disk disk1s3: no throughput (its driver publishes no statistics)` | The disk's driver keeps no read and write counters, so there are no rates. Space is still shown. |
| `Network: no interface up` | No interface is up with an address. |
| `Network (en3): not found, or down` | The interface chosen in the settings is not there, or is down. |
| `measuring`, or `..` in the menu bar | Just started: a rate needs two samples, one interval apart. |
| `--` in the menu bar, `error N` in the menu | The figure could not be read; N is the system's error number. |

## What it never does

- It loads nothing into the kernel, needs no `sudo`, installs nothing and is
  not a login item.
- It never talks to the system controller. Temperatures and the fan value
  are only read from what the `XenonSMC` driver publishes in the registry.
- It never shows a made-up value: what cannot be read is shown as missing,
  with the reason.
- It writes nothing but its own preferences file, and that only when you
  choose a setting.
- It opens no network connection.
- Its cost, measured: about 0.05 to 0.09 % of one processor, about 3 MB of
  memory (`LOG.md`).
