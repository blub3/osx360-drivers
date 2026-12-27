#!/bin/bash
# AU-1, the lost start after silence (docs/audio-interrupt.md, "AU-1"). Log: $D/audio-au1.log
#
#   audio-au1.sh check                   looks only: the driver's AU-1 keys, the engine state, the tool
#   audio-au1.sh timeline                plays three sentences (no listener needed): the engine state
#                                        from ioreg every few tenths of a second, clip errors. Claim first
#   audio-au1.sh set <keep> <idle>       test switches (XAU1.MKE only), then one warm-up sentence and
#                                        12 s, so the next run starts from the new idle state. Claim first
#   audio-au1.sh runs <label> [n] [gap]  n runs (10) of: gap seconds (10) without sound, then one
#                                        sentence that ends with its run number. Claim first
#   audio-au1.sh wrap <0|1>              timer study switch (XAU4.MKE only, xenon-audio-set-tw1), at
#                                        the next tick; set it between sentences. Claim first
#   audio-au1.sh timer                   decrementer ticks/s of CPU 0, 10 s idle and 10 s while a long
#                                        sentence plays (kernel counters, read only), clip errors, and
#                                        the driver's "Timer:" lines (XAU4.MKE). Claim first
#
# The listener writes down, for each run number, whether "The quick" was heard from its first sound.
. "$(dirname "$0")/xbox-common.sh"
LOG=$D/audio-au1.log
TOOL='~/osx360-audio/xenon-audio-set'
TOOL_TW1='~/osx360-audio/xenon-audio-set-tw1'
SENTENCE='The quick brown fox jumps over the lazy dog, run'

# Engine state (0 stopped, 1 running) and active clients, from one ioreg look.
engine() {
  x 'ioreg -w0 -c XenonAudioEngine | awk -F"= " "/IOAudioEngineState/{s=\$2} /IOAudioEngineNumActiveUserClients/{c=\$2} END{print \"state=\" s \" clients=\" c}"'
}

case "$1" in
check)
  log "== check"
  log "keys: $(x 'ioreg -w0 -c XenonAudioDevice | grep -E "\"XenonAudio(KeepRunning|IdleSignal|TestKnobs|Interrupt)\"" | sed "s/^[ |]*//" | tr "\n" " "')"
  log "engine: $(engine)"
  log "volume: $(x 'ioreg -w0 -c IOAudioLevelControl | grep "\"IOAudioControlValue\"" | sed "s/^[ |]*//" | head -1')"
  log "boot line (XAU1.MKE only): $(x 'grep -h "AU-1 candidates" /var/log/system.log | tail -1 | sed "s/^.*XenonAudioDevice:://"')"
  log "tool: $(x "md5 -q $TOOL 2>&1")"
  log "last timer line (XAU4.MKE only): $(x 'grep -h "XenonAudioDevice::logTimerDiag" /var/log/system.log | tail -1 | sed "s/^.*XenonAudioDevice:://"')"
  ;;
wrap)
  log "== wrap $2"
  log "  $(x "sudo $TOOL_TW1 timer $2" 2>&1 | tr '\n' ' ')"
  log "  driver: $(x 'grep -h "Test switches" /var/log/system.log | tail -1 | sed "s/^.*XenonAudioDevice:://"')"
  ;;
timer)
  # The 200 us timer adds about 5,000 decrementer ticks per second while the engine runs, if it keeps
  # its rate (2026-11-25, three processors: +5,750). The counters are the ones audio-measure.sh reads.
  log "== timer (CPU 0 decrementer ticks, idle and playing)"
  out=$(XT=150 x 'rd() { sudo dd if=/dev/kmem bs=4 skip=$(( $1 / 4 )) count=1 2>/dev/null | od -An -tu4 | tr -d " "; }
    t() { perl -MTime::HiRes=time -e "printf \"%.2f\", time"; }
    p=$(rd $((0x365000 + 0x0C)))
    n=$(wc -l < /var/log/system.log)
    echo "load: $(uptime | sed "s/.*averages: //")"
    t0=$(t); a=$(rd $((p + 0x824))); e=$(rd $((p + 0x814))); sleep 10; b=$(rd $((p + 0x824))); f=$(rd $((p + 0x814))); t1=$(t)
    echo "idle: $(( b - a )) decrementer ticks, $(( f - e )) external interrupts in $(echo "$t1 - $t0" | bc) s"
    s="This is a long audio test sentence for the Xbox three sixty running Mac OS X Tiger, repeated to keep the engine busy."
    say "$s $s $s" &
    sleep 5
    t0=$(t); a=$(rd $((p + 0x824))); e=$(rd $((p + 0x814))); sleep 10; b=$(rd $((p + 0x824))); f=$(rd $((p + 0x814))); t1=$(t)
    echo "playing: $(( b - a )) decrementer ticks, $(( f - e )) external interrupts in $(echo "$t1 - $t0" | bc) s, say running: $(ps -axco command | grep -c "^say$")"
    wait
    echo "clip errors: $(tail -n +$((n + 1)) /var/log/system.log | grep -c "clipIfNecessary() - Error")"
    tail -n +$((n + 1)) /var/log/system.log | grep "XenonAudioDevice::logTimerDiag" | sed "s/^.*XenonAudioDevice:://"')
  echo "$out" | while read -r l; do log "  $l"; done
  ;;
timeline)
  log "== timeline (three sentences, engine state sampled on the Xbox)"
  out=$(XT=120 x 'n=$(wc -l < /var/log/system.log)
    t() { perl -MTime::HiRes=time -e "printf \"%.2f\", time"; }
    ( e=$(( $(date +%s) + 40 )); while [ $(date +%s) -lt $e ]; do
        echo "$(t) $(ioreg -w0 -c XenonAudioEngine | awk -F"= " "/IOAudioEngineState/{print \$2}")"; done ) > /tmp/osx360-audio-tl.txt &
    sleep 3
    echo "$(t) mark E start"; say "[[slnc 2000]] The quick brown fox jumps over the lazy dog."; echo "$(t) mark E end"
    sleep 10
    echo "$(t) mark D start"; say "The quick brown fox jumps over the lazy dog."; echo "$(t) mark D end"
    sleep 10
    echo "$(t) mark F start"; say "Hello. The quick brown fox jumps over the lazy dog."; echo "$(t) mark F end"
    wait
    cat /tmp/osx360-audio-tl.txt; rm -f /tmp/osx360-audio-tl.txt
    echo "clip errors: $(tail -n +$((n + 1)) /var/log/system.log | grep -c "clipIfNecessary() - Error")"')
  echo "$out" >> "$LOG"
  # Engine state changes relative to each sentence's start.
  echo "$out" | python3 -c '
import sys
marks, samples = [], []
for line in sys.stdin:
    f = line.split()
    if len(f) >= 4 and f[1] == "mark": marks.append((float(f[0]), f[2] + " " + f[3]))
    elif len(f) == 2:
        try: samples.append((float(f[0]), f[1]))
        except ValueError: pass
    elif line.startswith("clip errors"): print(line.strip())
prev = None
for t, s in samples:
    if s != prev:
        ref = [m for m in marks if m[0] <= t and m[1].endswith("start")]
        rel = "%s %+.2f s" % (ref[-1][1].split()[0], t - ref[-1][0]) if ref else "before"
        print("state %s from %s" % (s, rel)); prev = s
for t, m in marks: print("%s at %.2f" % (m, t - marks[0][0]))
print("samples: %d, mean spacing %.2f s" % (len(samples), (samples[-1][0] - samples[0][0]) / max(1, len(samples) - 1)) if samples else "no samples")
' | while read -r l; do log "  $l"; done
  ;;
set)
  keep=$2; idle=$3
  log "== set keep $keep idle $idle"
  log "  $(x "sudo $TOOL keep $keep; sudo $TOOL idle $idle" 2>&1 | tr '\n' ' ')"
  x 'say "Warm up."' >/dev/null 2>&1
  sleep 12
  log "  engine after warm-up: $(engine); driver: $(x 'grep -h "Test switches" /var/log/system.log | tail -1 | sed "s/^.*XenonAudioDevice:://"')"
  ;;
runs)
  label=$2; n=${3:-10}; gap=${4:-10}
  log "== runs $label: $n runs, $gap s without sound before each"
  firstline=$(x 'wc -l < /var/log/system.log' | tr -d ' ')
  # A busy processor makes the sound skip (the screen saver did, 2026-12-06 10:19): say so first.
  log "  load: $(x 'uptime | sed "s/.*averages: //"'); screen saver running: $(x 'ps -axco command | grep -c "^ScreenSaverEngine$"')"
  first=$(x 'wc -l < /var/log/system.log' | tr -d ' ')
  for i in $(seq 1 "$n"); do
    sleep "$gap"
    before=$(x 'wc -l < /var/log/system.log' | tr -d ' ')
    t0=$(now); x "say \"$SENTENCE $i.\"" >/dev/null 2>&1; t1=$(now)
    log "  run $i: say $(secs "$t0" "$t1") s, clip errors $(x "tail -n +$((before + 1)) /var/log/system.log | grep -c 'clipIfNecessary() - Error'")"
  done
  sleep 2
  log "  engine: $(engine); clip errors in these runs: $(x "tail -n +$((first + 1)) /var/log/system.log | grep -c 'clipIfNecessary() - Error'")"
  # XAU4.MKE: one line per engine run (ticks, longest gap, wraps stamped and lost).
  x "tail -n +$((firstline + 1)) /var/log/system.log | grep 'XenonAudioDevice::logTimerDiag' | sed 's/^.*logTimerDiag(): //'" 2>/dev/null | while read -r l; do log "  $l"; done
  log "  ask the listener: which run numbers lost the start (\"The quick\" not heard from its first sound)?"
  ;;
*)
  sed -n 2,13p "$0"; exit 2 ;;
esac
