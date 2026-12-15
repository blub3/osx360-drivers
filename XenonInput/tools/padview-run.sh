#!/bin/bash
# padview-run.sh: the padview run on the Xbox (the input thread; the owner's wish of 2026-12-14 21:50, the lead's task of
# 21:51; docs/input-controller-study.md section 7). Under the input thread's claim, with the owner at the console:
#   0  padview from the G5 (md5 pinned), the bundle script and tonight's replay (docs/input-i2-2026-12-14.md) here
#   1  before: the receiver's node, its interfaces, user clients, crash logs, system.log's length, the GUI processes
#   2  copy into ~/osx360-input on the Xbox (a folder of the input thread's; nothing in /System or /Library), make
#      ~/osx360-input/padview.app (padview-bundle.sh)
#   3  the replay check, no device touched: `open` padview.app with tonight's I2 packets at 4x for 22 s; it must show
#      its window (its own picture at 18 s), quit at its time and leave the receiver as it was. If not: no live step
#   4  live: `open` padview.app at a time told to the owner (PV_START_AT, else 5 s later), reading up to PV_SECONDS
#      (300) s; the owner quits with Cmd-Q or by closing the window; at PV_SECONDS + 30 s a SIGTERM, 10 s later a
#      SIGKILL (recorded: then there is no put-back)
#   5  after: as step 1, and the new usb lines of system.log
#   6  the logs and the three pictures (replay at 18 s, live at 10 s, live at the quit) back here
#   7  clean: the run files and the args file removed; padview.app and the replay stay in ~/osx360-input (the owner's
#      tool) unless PV_KEEP=0; tools/host/xbox-health.sh --no-gpu-suite --crashes N
#   8  criteria V1 to V7 (V8 is the owner's eye, recorded by the lead)
# Never a reset, never a restart, nothing to the system controller, no kext.
#
# Usage: padview-run.sh --dry | --go | --print state|copy NAME|bundle|replay|live|after [LINES]|hang|fetch NAME|clean
# Output: ${XBOX_TEST_OUT:-$HOME/xbox-test-logs}/pv-<date>-<time>/ (run.txt, replay.log, live.log, *.png, health.txt).
# Host and user names are replaced on the Xbox (<host>, <user>), the home folder by ~; every line with "serial" in it
# is dropped.
# Test without the Xbox: XenonInput/tools/padview-fake-test.sh (a fake ssh and a fake desk).
set -u

VID=${PV_VID:-1118}   # 0x045e
PID=${PV_PID:-682}    # 0x02aa
MD5=${PV_MD5:-92ebea097a184832c5edb8e36f04211c}   # padview as built on the G5 on 2026-12-14 (112,820 bytes; P3 with two quake3 profiles, the presence inquiry and Rescan, the Xbox button's box)
SECS=${PV_SECONDS:-300}
LIVE_TIMEOUT=${PV_LIVE_TIMEOUT:-$(( SECS + 120 ))}
REPLAY_TIMEOUT=${PV_REPLAY_TIMEOUT:-90}
APP=${PV_DIR:-osx360-input}   # under the home folder on the Xbox
KEEP=${PV_KEEP:-1}
P2=${PV_P2:-0}        # 1: P2's row (Identify, Rumble; one pad): its owner lines and its verdict
P3=${PV_P3:-0}        # 1: P3's row (Send into TextEdit; one pad): TextEdit opened first, its owner lines and its verdict
TE=${PV_TEXTEDIT:-$P3}   # 1: TextEdit opened before padview (the default in P3's row). 0 with PV_P3=1: row 157 (Quake 3 in
                         # front, started by gpu): no TextEdit, the game's owner lines, and P3d not judged when the look
                         # ran on the profile quake3-keys (keys, no pointer moves)
case $TE in 0|1) ;; *) echo "padview-run: PV_TEXTEDIT 0 or 1" >&2; exit 2 ;; esac
TWO=${PV_TWO:-0}      # 1: the two-pad row (queue 162): two pads on before the start; its owner lines and its verdict (T0 to T5)
case $TWO in 0|1) ;; *) echo "padview-run: PV_TWO 0 or 1" >&2; exit 2 ;; esac
[ $(( P2 + P3 + TWO )) -le 1 ] || { echo "padview-run: one of PV_P2, PV_P3 and PV_TWO at a time" >&2; exit 2; }
if [ "$TE" = 1 ]; then
  TE_OPEN='te0=$(ps -axco command | grep -cx TextEdit)
open -a TextEdit; echo "TextEdit open exit $? (running before: $te0)"; sleep 3'
else
  TE_OPEN='# TextEdit is not opened (PV_TEXTEDIT=0)'
fi

RED='h=$(hostname -s 2>/dev/null); u=$(id -un 2>/dev/null)
red() { sed "s|$HOME|~|g" | awk -v h="$h" -v u="$u" '"'"'{ if (length(h) >= 3) gsub(h, "<host>"); if (length(u) >= 3) gsub(u, "<user>"); print }'"'"' | grep -v -i serial; }
A="$HOME/'"$APP"'"
pv_n() { ps -axc -o command | grep -c "^padview\$"; }
pv_pids() { ps -axc -o pid,command | awk '"'"'$2 == "padview" { print $1 }'"'"'; }'

ifaces() {
  cat <<EOF
ioreg -c IOUSBInterface -l -w0 | awk -v V=$VID -v P=$PID '
  function flush() { if (c == "IOUSBInterface" && v == V && p == P) n++ }
  /\+-o / { flush(); c = ""; v = -1; p = -1; if (match(\$0, /<class [A-Za-z0-9_]+/)) c = substr(\$0, RSTART + 7, RLENGTH - 7) }
  /"idVendor" = / { v = \$NF + 0 }
  /"idProduct" = / { p = \$NF + 0 }
  END { flush(); print "$1" n + 0 }'
EOF
}

state_script() {
  cat <<EOF
# pv:state
$RED
echo "time \$(date '+%Y-%m-%d %H:%M:%S')"
echo "system Mac OS X \$(sw_vers -productVersion); processors running \$(sysctl -n hw.availcpu)"
uptime | red
ioreg -p IOUSB -l -w0 | awk -v V=$VID -v P=$PID '
  function flush() { if (v == V && p == P) print "node:" k }
  /\+-o / { flush(); v = -1; p = -1; k = "" }
  /"idVendor" = / { v = \$NF + 0 }
  /"idProduct" = / { p = \$NF + 0 }
  /"(USB Address|locationID|sessionID)" = / { s = \$0; sub(/^[ |]*/, "", s); k = k " " s }
  END { flush() }'
$(ifaces "interfaces ")
ioreg -c IOUSBDeviceUserClient -w0 | awk '/\+-o / && /<class IOUSBDeviceUserClient/ { n++ } END { print "user clients " n + 0 }'
echo "crash logs \$(ls ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter 2>/dev/null | grep -c crash)"
if [ -r /var/log/system.log ]; then echo "system.log lines \$(wc -l < /var/log/system.log | tr -d ' ')"; else echo "system.log unreadable"; fi
echo "padview processes \$(pv_n)"
echo "console login \$(who | awk '\$2 == "console" { n++ } END { print (n ? "yes" : "no") }')"
for p in WindowServer loginwindow Finder Dock ScreenSaverEngine; do printf '%s %s; ' \$p \$(ps -axc -o command | grep -c "^\$p\\\$"); done; echo
EOF
}

# $1: padview, padview-bundle.sh or replay-i2.txt (stdin: the file)
copy_script() {
  cat <<EOF
# pv:copy $1
$RED
mkdir -p "\$A/run" && cat > "\$A/$1" && chmod 644 "\$A/$1" && md5 -q "\$A/$1"
EOF
}

bundle_script() {
  cat <<EOF
# pv:bundle
$RED
cd "\$A" || exit 9
[ "\$(pv_n)" = 0 ] || { echo "padview already runs"; exit 7; }
bash ./padview-bundle.sh ./padview . | red && rm -f padview padview-bundle.sh
echo "bundle md5 \$(md5 -q padview.app/Contents/MacOS/padview)"
EOF
}

replay_script() {
  cat <<EOF
# pv:replay
$RED
[ "\$(pv_n)" = 0 ] || { echo "padview already runs"; exit 7; }
rm -f "\$A/run/replay.log" "\$A/run/replay-18s.png"
printf '%s\n' --replay "\$A/replay-i2.txt" --speed 4 --seconds 22 --shot "18:\$A/run/replay-18s.png" --log "\$A/run/replay.log" > "\$A/padview.args"
open "\$A/padview.app"; echo "open exit \$?"
i=0
while [ \$i -lt 45 ]; do sleep 1; i=\$((i + 1)); grep -q '^padview: done' "\$A/run/replay.log" 2>/dev/null && break; done
sleep 1
n=\$(pv_n)
echo "replay waited \$i s; padview processes \$n"
if [ "\$n" -gt 0 ]; then echo "still running: SIGTERM"; kill -TERM \$(pv_pids); sleep 5; echo "padview processes \$(pv_n)"; fi
rm -f "\$A/padview.args"
$(ifaces "interfaces after the replay ")
EOF
}

live_script() {
  cat <<EOF
# pv:live
$RED
[ "\$(pv_n)" = 0 ] || { echo "padview already runs"; exit 7; }
rm -f "\$A/run/live.log" "\$A/run/live-10s.png" "\$A/run/live-end.png"
printf '%s\n' --seconds $SECS --shot "10:\$A/run/live-10s.png" --end-shot "\$A/run/live-end.png" --log "\$A/run/live.log" > "\$A/padview.args"
# padmap.txt still the old built-in text of the build 76f32616 (one profile): removed, so padview writes the new one;
# a file the owner changed is kept
if [ "\$(md5 -q "\$A/padmap.txt" 2>/dev/null)" = 3c3fc6451fd71487da262525374210fa ]; then
  rm -f "\$A/padmap.txt"; echo "padmap.txt: the old built-in text (unchanged) removed; padview writes the new one"
fi
te0=1
$TE_OPEN
open "\$A/padview.app"; echo "open exit \$?"
i=0
while [ \$i -lt $(( SECS + 30 )) ]; do sleep 2; i=\$((i + 2)); grep -q '^padview: done' "\$A/run/live.log" 2>/dev/null && break; done
sleep 1
n=\$(pv_n)
echo "live waited \$i s; padview processes \$n"
if [ "\$n" -gt 0 ]; then
  echo "still running: SIGTERM"; kill -TERM \$(pv_pids); sleep 10; n=\$(pv_n)
  if [ "\$n" -gt 0 ]; then echo "still running after SIGTERM: SIGKILL (no put-back)"; kill -9 \$(pv_pids); sleep 2; fi
  echo "padview processes \$(pv_n)"
fi
rm -f "\$A/padview.args"
if [ "\$te0" = 0 ]; then
  osascript -e 'tell application "TextEdit" to quit saving no' >/dev/null 2>&1; sleep 2
  echo "TextEdit quit, not saved: processes \$(ps -axco command | grep -cx TextEdit)"
fi
EOF
}

hang_script() {
  cat <<EOF
# pv:hang
$RED
ps -axc -o pid,stat,command | awk '\$3 == "padview" { print "still running: pid " \$1 " state " \$2 }'
n=\$(pv_n)
if [ "\$n" -gt 0 ]; then kill -TERM \$(pv_pids); sleep 10; n=\$(pv_n); fi
if [ "\$n" -gt 0 ]; then echo "SIGKILL (no put-back)"; kill -9 \$(pv_pids); sleep 2; fi
echo "padview processes after the look \$(pv_n)"
rm -f "\$A/padview.args"
EOF
}

# $1: replay.log, live.log, replay-18s.png, live-10s.png or live-end.png
fetch_script() {
  cat <<EOF
# pv:fetch $1
$RED
case $1 in *.log) red < "\$A/run/$1" ;; *) cat "\$A/run/$1" ;; esac
EOF
}

# $1: system.log's length before (a number, or empty when it could not be read)
after_script() {
  local from
  state_script | sed 's/^# pv:state$/# pv:after/'
  if [ -n "$1" ]; then
    case $1 in *[!0-9]*) from="<N+1>" ;; *) from=$(( $1 + 1 )) ;; esac
    cat <<EOF
if [ -r /var/log/system.log ]; then
  new=\$(tail -n +$from /var/log/system.log | grep -i usb | red)
  echo "new usb lines \$(printf '%s' "\$new" | grep -c .)"
  printf '%s\n' "\$new" | grep . | head -20 | sed 's/^/  log: /'
fi
EOF
  fi
}

clean_script() {
  cat <<EOF
# pv:clean
$RED
rm -rf "\$A/run" "\$A/padview.args" "\$A/padview" "\$A/padview-bundle.sh"
if [ $KEEP = 1 ]; then
  echo "clean: run files removed; kept: \$(cd "\$A" 2>/dev/null && ls | tr '\n' ' ')"
else
  rm -rf "\$A"; [ -e "\$A" ] && echo "clean: \$A left" || echo "clean: removed"
fi
EOF
}

# --- helpers ----------------------------------------------------------------------------------------------------
X() { local t=$1; shift; timeout "$t" ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10 "$@"; }
val() { sed -n "s/^$1 //p" | head -1; }   # the value after a line's leading words
md5of() { md5sum < "$1" | cut -d' ' -f1; }

main() {
  local mode=${1:-}
  case "$mode" in
    --dry|--go) ;;
    --print)
      case "${2:-}" in
        state) state_script ;; copy) copy_script "${3:-padview}" ;; bundle) bundle_script ;; replay) replay_script ;;
        live) live_script ;; after) after_script "${3:-100}" ;; hang) hang_script ;; fetch) fetch_script "${3:-live.log}" ;;
        clean) clean_script ;;
        *) echo "usage: $0 --print state|copy NAME|bundle|replay|live|after [LINES]|hang|fetch NAME|clean" >&2; return 2 ;;
      esac
      return 0 ;;
    *) echo "usage: $0 --dry | --go | --print NAME" >&2; return 2 ;;
  esac

  local root desk d here
  here=$(cd "$(dirname "$0")" && pwd)
  root=$(git -C "$here" rev-parse --show-toplevel 2>/dev/null) || { echo "padview-run: not in the repository" >&2; return 2; }
  desk=${OSX360_DESK_SH:-}
  if [ -z "$desk" ]; then
    for d in "$root/../coordination/xbox/desk.sh" "$root/../../coordination/xbox/desk.sh"; do
      [ -x "$d" ] && { desk=$d; break; }
    done
  fi
  [ -n "$desk" ] && [ -x "$desk" ] || { echo "padview-run: desk.sh not found (set OSX360_DESK_SH)" >&2; return 2; }
  local health_src=$root/tools/host/xbox-health.sh replay_src=$root/docs/input-i2-2026-12-14.md
  [ -f "$health_src" ] && [ -f "$replay_src" ] && [ -f "$here/padview-bundle.sh" ] ||
    { echo "padview-run: xbox-health.sh, the I2 record or padview-bundle.sh missing" >&2; return 2; }

  if [ "$mode" = --dry ]; then
    local h
    h=$("$desk" holder 2>/dev/null) || h=""
    echo "padview-run --dry: the Xbox and the G5 are not contacted"
    echo "desk: ${h:-free}${h:+ holds the Xbox}; --go would $([ "$h" = input ] && echo run || echo "be refused (input does not hold the Xbox)")"
    echo "device ${VID}:${PID}; padview md5 $MD5; live up to ${SECS} s (ssh timeout ${LIVE_TIMEOUT} s); replay ssh timeout ${REPLAY_TIMEOUT} s; keep the app: $KEEP"
    echo "row: P2 $P2, P3 $P3, TextEdit first $TE, two pads $TWO"
    echo "output: ${XBOX_TEST_OUT:-$HOME/xbox-test-logs}/pv-<date>-<time>/"
    echo "0 ssh -n g5 'cat osx360-build/input/padview' > OUT/padview (md5 checked); the replay: docs/input-i2-2026-12-14.md"
    echo "1 ssh -n xbox:"; state_script | sed 's/^/    /'
    echo "2 ssh xbox (stdin: each file, no -n), three times:"; copy_script padview | sed 's/^/    /'
    echo "  ssh -n xbox:"; bundle_script | sed 's/^/    /'
    echo "3 timeout $REPLAY_TIMEOUT ssh -n xbox:"; replay_script | sed 's/^/    /'
    echo "4 a line for the owner, then timeout $LIVE_TIMEOUT ssh -n xbox:"; live_script | sed 's/^/    /'
    echo "  if no answer: ssh -n xbox:"; hang_script | sed 's/^/    /'
    echo "5 ssh -n xbox (N = system.log's length from step 1):"; after_script N | sed 's/^/    /'
    echo "6 ssh -n xbox, five times (replay.log, live.log, replay-18s.png, live-10s.png, live-end.png):"; fetch_script live.log | sed 's/^/    /'
    echo "7 ssh -n xbox:"; clean_script | sed 's/^/    /'
    echo "  then: xbox-health.sh --no-gpu-suite --crashes <count from step 1> OUT/health.txt"
    return 0
  fi

  # --go
  "$desk" check input || { echo "padview-run: refused: the input thread does not hold the Xbox" >&2; return 1; }
  local out=${XBOX_TEST_OUT:-$HOME/xbox-test-logs}/pv-$(date +%Y%m%d-%H%M%S)
  mkdir -p "$out" || return 2
  cp "$health_src" "$out/xbox-health.sh" || return 2
  exec > >(tee -a "$out/run.txt") 2>&1
  local t0; t0=$(date +%s)
  echo "padview-run --go $(date "+%Y-%m-%d %H:%M:%S"); output $(basename "$out")"
  "$desk" state input 2>&1 | sed 's/^/desk state: /'

  echo "## 0 padview from the G5"
  if ! X 60 -n g5 'cat osx360-build/input/padview' > "$out/padview"; then
    echo "PADVIEW NOT RUN: padview could not be fetched from the G5"; return 1
  fi
  local got; got=$(md5of "$out/padview")
  echo "padview md5 $got (pinned $MD5), $(wc -c < "$out/padview") bytes"
  [ "$got" = "$MD5" ] || { echo "PADVIEW NOT RUN: md5 differs from the pinned build"; return 1; }

  echo "## 1 before"
  local before; before=$(X 60 -n xbox "$(state_script)" 2>&1 | grep -v -i serial)
  printf '%s\n' "$before"
  local nodes_b; nodes_b=$(printf '%s\n' "$before" | grep -c '^node:')
  [ "$nodes_b" = 1 ] || { echo "PADVIEW NOT RUN: $nodes_b devices ${VID}:${PID} in the USB plane before (1 expected)"; return 1; }
  printf '%s\n' "$before" | grep -q '^console login yes' || { echo "PADVIEW NOT RUN: nobody is logged in at the console"; return 1; }
  local crash_b log_b
  crash_b=$(printf '%s\n' "$before" | val 'crash logs')
  log_b=$(printf '%s\n' "$before" | val 'system.log lines')
  case "$crash_b" in ''|*[!0-9]*) echo "PADVIEW NOT RUN: crash-log count not read"; return 1 ;; esac

  echo "## 2 copy"
  local verdict="" f want copied src
  for f in padview padview-bundle.sh replay-i2.txt; do
    case $f in
      padview) src=$out/padview ;; padview-bundle.sh) src=$here/padview-bundle.sh ;; *) src=$replay_src ;;
    esac
    want=$(md5of "$src")
    copied=$(X 60 xbox "$(copy_script "$f")" < "$src" 2>&1 | tail -1)
    echo "$f: md5 on the Xbox $copied$([ "$copied" = "$want" ] && echo " (as sent)" || echo " (sent $want)")"
    [ "$copied" = "$want" ] || verdict="NOT RUN"
  done
  if [ -z "$verdict" ]; then
    local bout; bout=$(X 60 -n xbox "$(bundle_script)" 2>&1 | grep -v -i serial)
    printf '%s\n' "$bout"
    printf '%s\n' "$bout" | grep -q "^bundle md5 $MD5\$" || { echo "PADVIEW NOT RUN: the bundle was not made"; verdict="NOT RUN"; }
  fi

  local rout="" r_ifaces="" v1=FAIL
  if [ -z "$verdict" ]; then
    echo "## 3 replay check ($(date '+%H:%M:%S')): tonight's I2 packets at 4x for 22 s, no device touched"
    echo "OWNER: a window \"padview (replay)\" shows tonight's run for 22 s and closes by itself; please do not touch it"
    rout=$(X "$REPLAY_TIMEOUT" -n xbox "$(replay_script)" 2>&1 | grep -v -i serial; exit "${PIPESTATUS[0]}")
    [ $? = 124 ] && { echo "HANG: the replay check gave no answer in $REPLAY_TIMEOUT s"; X 60 -n xbox "$(hang_script)" 2>&1 | grep -v -i serial; }
    printf '%s\n' "$rout"
    X 60 -n xbox "$(fetch_script replay.log)" > "$out/replay.log" 2>/dev/null
    X 60 -n xbox "$(fetch_script replay-18s.png)" > "$out/replay-18s.png" 2>/dev/null
    grep -E 'window:|quit|done|replay of' "$out/replay.log" | sed 's/^/  replay.log: /'
    r_ifaces=$(printf '%s\n' "$rout" | val 'interfaces after the replay')
    if grep -q 'window: visible 1, .*shot .* written$' "$out/replay.log" && grep -q 'the time is up: quit$' "$out/replay.log" &&
       grep -q '^padview: done, exit 0$' "$out/replay.log" && printf '%s\n' "$rout" | grep -q '^replay waited .* padview processes 0$' &&
       [ "$r_ifaces" = "$(printf '%s\n' "$before" | val interfaces)" ]; then v1=PASS; fi
    echo "V1 $v1: the window on Tiger (replay): $(grep -c 'window: visible 1' "$out/replay.log") window line, quit at its time, exit 0, interfaces after the replay ${r_ifaces:-?}"
    [ $v1 = PASS ] || { echo "the live step is not run (V1 failed)"; verdict="NO LIVE"; }
  fi

  local lout="" lrc=0 hung=0
  if [ -z "$verdict" ]; then
    "$desk" check input || { echo "PADVIEW: the claim is gone: no live step"; verdict="NO LIVE"; }
  fi
  if [ -z "$verdict" ]; then
    local wait=5
    [ -n "${PV_START_AT:-}" ] && wait=$(( PV_START_AT - $(date +%s) ))
    echo "## 4 live: padview opens the receiver at $(date -d "@$(( $(date +%s) + (wait > 0 ? wait : 0) ))" '+%H:%M:%S') (${wait} s from now), up to ${SECS} s"
    if [ "$TWO" = 1 ]; then
      echo "OWNER: both pads ON before the start (no battery pull); \"padview\" opens: two boxes show \"a pad\" by themselves;"
      echo "OWNER: press the Xbox button on one pad, then on the other (that pad's box lights blue); in each pad's box click"
      echo "OWNER: Identify (that pad's ring rotates), then Rumble (that pad shakes); then a pad in each hand: press A on both"
      echo "OWNER: together ten times, then move both left sticks round together for 10 s; Send stays off; Cmd-Q; say which"
      echo "OWNER: pad answered each click and which box lit for each pad"
    elif [ "$P3" = 1 ] && [ "$TE" = 0 ]; then
      echo "OWNER: Quake 3 runs in its window; then \"padview\" opens: the pad's box shows \"a pad\"; click \"Send: off\" (on);"
      echo "OWNER: click into Quake 3's window and play: left stick walks, right stick looks, RT fires, A jumps, LB/RB weapons;"
      echo "OWNER: if looking does nothing: click into padview, click the profile (quake3-keys), back into the game, try again;"
      echo "OWNER: at the end: click into padview, click \"Send: on\" (off); Cmd-Q; say what worked and with which profile"
    elif [ "$P3" = 1 ]; then
      echo "OWNER: the pad ON before the start (no battery pull); TextEdit opens, then \"padview\": the pad's box shows \"a pad\" by itself;"
      echo "OWNER: press the pad's Xbox button (its box lights blue); click \"Send: off\" (it turns on);"
      echo "OWNER: click into TextEdit's page; press A, B, X, Y (space, c, return, tab), push the left stick (w a s d), move the"
      echo "OWNER: right stick (the pointer moves); click into padview, click \"Send: on\" (off); Cmd-Q; say what TextEdit shows"
    elif [ "$P2" = 1 ]; then
      echo "OWNER: the window \"padview\" opens with four slot boxes on top; the pad on, press a button (its box shows \"a pad\");"
      echo "OWNER: click Identify in that box and watch the pad's ring: it rotates for 2 s, then that quadrant blinks and stays"
      echo "OWNER: on (the box says the same); then Rumble (a half-second shake); leave \"Send\" off; then Cmd-Q (it also ends by"
      echo "OWNER: itself after ${SECS} s); say what you saw and felt"
    else
      echo "OWNER: the window \"padview\" opens; the pad on; press every button (it lights while pressed), move both sticks"
      echo "OWNER: to all four edges (the dots follow), pull both triggers fully and let go (the bars fill and empty);"
      echo "OWNER: then Cmd-Q or close the window (it also ends by itself after ${SECS} s); say what you saw"
    fi
    if [ "$wait" -gt 0 ]; then sleep "$wait"; else echo "the start time passed $(( -wait )) s ago: starting now"; fi
    echo "## 4 live ($(date '+%H:%M:%S'))"
    lout=$(X "$LIVE_TIMEOUT" -n xbox "$(live_script)" 2>&1 | grep -v -i serial; exit "${PIPESTATUS[0]}")
    lrc=$?
    printf '%s\n' "$lout"
    if [ "$lrc" = 124 ]; then
      hung=1
      echo "HANG: no answer in $LIVE_TIMEOUT s ($(date '+%H:%M:%S'))"
      X 60 -n xbox "$(hang_script)" 2>&1 | grep -v -i serial
    fi
    X 60 -n xbox "$(fetch_script live.log)" > "$out/live.log" 2>/dev/null
    X 60 -n xbox "$(fetch_script live-10s.png)" > "$out/live-10s.png" 2>/dev/null
    X 60 -n xbox "$(fetch_script live-end.png)" > "$out/live-end.png" 2>/dev/null
    echo "## 4 live.log (the reports that changed are left out here; all are in live.log)"
    grep -v -E '^ *[0-9.]+ slot [0-9] report: ' "$out/live.log"
    echo "report lines in live.log: $(grep -c -E '^ *[0-9.]+ slot [0-9] report: ' "$out/live.log")"
  fi

  local after=""
  if [ "$verdict" != "NOT RUN" ]; then
    echo "## 5 after"
    after=$(X 60 -n xbox "$(after_script "$log_b")" 2>&1 | grep -v -i serial)
    printf '%s\n' "$after"
  fi

  echo "## 7 clean and health"
  local clean; clean=$(X 60 -n xbox "$(clean_script)" 2>&1 | tail -1)
  echo "$clean"
  bash "$out/xbox-health.sh" --no-gpu-suite --crashes "$crash_b" "$out/health.txt"
  local hrc=$?
  for f in replay-18s.png live-10s.png live-end.png; do [ -s "$out/$f" ] || rm -f "$out/$f"; done
  echo "pictures: $(cd "$out" && ls *.png 2>/dev/null | tr '\n' ' ')"

  echo "## 8 criteria"
  local v7=FAIL
  case "$clean" in "clean: run files removed; kept: "*|"clean: removed") [ "$hrc" = 0 ] && v7=PASS ;; esac
  if [ "$verdict" = "NOT RUN" ] || [ "$verdict" = "NO LIVE" ]; then
    echo "V7 $v7: $clean; health exit $hrc"
    echo "PADVIEW $verdict ($(( $(date +%s) - t0 )) s)"
    return 1
  fi
  local v2 v3 v4 v5 v6 slot line j1 st q
  if grep -q '^padview: padusb_open 0$' "$out/live.log" && grep -q 'reading on [1-4] slots$' "$out/live.log"; then v2=PASS; else v2=FAIL; fi
  echo "V2 $v2: $(grep -m1 '^padview: padusb_open' "$out/live.log" || echo 'no padusb_open line'); $(grep -m1 -o 'reading on [0-9] slots' "$out/live.log" || echo 'no reading line')"
  j1=$(grep -m1 -E '^ *[0-9.]+ slot [0-9] join ' "$out/live.log")
  if [ -n "$j1" ]; then v3=PASS; else v3=FAIL; fi
  echo "V3 $v3: joins $(grep -c -E '^ *[0-9.]+ slot [0-9] join ' "$out/live.log"); first: ${j1:-none}"
  slot=$(sed -n 's/^summary slot \([0-9]\): joins .* reports \([0-9]*\) .*/\2 \1/p' "$out/live.log" | sort -n | tail -1 | cut -d' ' -f2)
  line=""
  [ -n "$slot" ] && line=$(grep "^summary slot $slot: buttons " "$out/live.log")
  if printf '%s\n' "$line" | grep -q 'buttons 15 of 15 '; then v4=PASS; else v4=FAIL; fi
  echo "V4 $v4: ${line:-no reports}"
  if [ -n "$line" ] && printf '%s\n' "$line" | awk '{
      if (!match($0, /lt max [0-9]+ rt max [0-9]+/)) exit 1
      split(substr($0, RSTART, RLENGTH), t, " "); if (t[3] < 250 || t[6] < 250) exit 1
      n = split($0, w, /[ ;.]+/); ok = 0
      for (i = 1; i <= n; i++) if (w[i] ~ /^-?[0-9]+$/ && w[i-1] ~ /^(x|y)$/) { lo = w[i] + 0; hi = w[i+1] + 0; if (lo > -30000 || hi < 30000) exit 1; ok++ }
      exit !(ok == 4) }'; then v5=PASS; else v5=FAIL; fi
  echo "V5 $v5: each stick axis to -30000 and 30000, both triggers to 250 or more (the line above)"
  st=$(grep '^state after: ' "$out/live.log" | head -1)
  q=$(grep -m1 -E 'padview: (quit \(the menu|the time is up|a signal)' "$out/live.log" | sed 's/^ *[0-9.]* padview: //')
  local nb na ib ia ub ua pa newusb note=""
  nb=$(printf '%s\n' "$before" | grep '^node:'); na=$(printf '%s\n' "$after" | grep '^node:')
  ib=$(printf '%s\n' "$before" | val interfaces); ia=$(printf '%s\n' "$after" | val interfaces)
  ub=$(printf '%s\n' "$before" | val 'user clients'); ua=$(printf '%s\n' "$after" | val 'user clients')
  pa=$(printf '%s\n' "$after" | val 'padview processes')
  newusb=$(printf '%s\n' "$after" | val 'new usb lines')
  if [ "$hung" = 0 ] && grep -q '^padview: done, exit 0$' "$out/live.log" && printf '%s\n' "$st" | grep -q '^state after: interfaces \([0-9-]*\) (before \1)$' &&
     case "$q" in "quit (the menu"*|"the time is up"*) true ;; *) false ;; esac &&
     [ -n "$na" ] && [ "$nb" = "$na" ] && [ -n "$ia" ] && [ "$ib" = "$ia" ] && [ -n "$ua" ] && [ "$ub" = "$ua" ] && [ "$pa" = 0 ] &&
     { [ -z "$log_b" ] || [ -z "$newusb" ] || [ "$newusb" = 0 ]; }; then v6=PASS; else v6=FAIL; fi
  [ -z "$log_b" ] || [ -z "$newusb" ] && note=" (system.log not read: that part not judged)"
  echo "V6 $v6: ended by ${q:-no quit line}; ${st:-no state line}; node $([ "$nb" = "$na" ] && echo same || echo DIFFERENT); interfaces $ib / ${ia:-?}; user clients $ub / ${ua:-?}; padview processes after ${pa:-?}; new usb lines ${newusb:-?}$note"
  echo "V7 $v7: $clean; health exit $hrc ($(tail -1 "$out/health.txt" 2>/dev/null))"
  echo "V8 the owner's eye: each button lit while pressed, the dots followed the sticks, the bars filled and emptied, the ring showed the slot (asked by the lead)"
  # P2 (recorded in every run; judged in P2's row): Identify, Rumble, one pad
  local p2a p2b p2c ia ra np
  ia=$(LC_ALL=C awk '/click: slot [0-9] Identify/ { c++ } / LED command: 0x/ { n++; if ($NF != "0x00000000") bad++ } END { print c + 0, n + 0, bad + 0 }' "$out/live.log")
  ra=$(LC_ALL=C awk '/click: slot [0-9] Rumble/ { c++ } / rumble on: 0x/ { on++; t[$3] = $1; if ($NF != "0x00000000") bad++ }
            / rumble off: 0x/ { off++; if ($NF != "0x00000000") bad++; if (($3 in t) && $1 - t[$3] > 1.0) late++ }
            END { print c + 0, on + 0, off + 0, bad + 0, late + 0 }' "$out/live.log")
  np=$(grep -o -E 'slot [0-3] (join|report|status|info|other)' "$out/live.log" | cut -d' ' -f2 | sort -u | wc -l | tr -d ' ')
  set -- $ia; if [ "$1" -ge 1 ] && [ "$2" -ge 1 ] && [ "$3" = 0 ]; then p2a=PASS; else p2a=FAIL; fi
  echo "P2a $p2a: Identify clicks $1, LED results $2, not 0x0 $3 (the quadrant: the owner's eye)"
  set -- $ra; if [ "$1" -ge 1 ] && [ "$2" -ge 1 ] && [ "$3" -ge "$2" ] && [ "$4" = 0 ] && [ "$5" = 0 ]; then p2b=PASS; else p2b=FAIL; fi
  echo "P2b $p2b: Rumble clicks $1, on $2, off $3, not 0x0 $4, off later than 1 s $5 (felt: the owner's hand)"
  if [ "$np" = 1 ]; then p2c=PASS; else p2c=FAIL; fi
  echo "P2c $p2c: slots that sent packets: $np (one pad: 1)"
  # P3 (recorded in every run; judged in P3's row): the mapping read, Send only by a click, keys paired, moves, no error
  local p3a=FAIL p3b=FAIL p3c=FAIL p3d=FAIL p3e=FAIL sum kd mv
  grep -q '^padmap: .*; profiles quake3' "$out/live.log" && ! grep -q 'Send stays off' "$out/live.log" && p3a=PASS
  echo "P3a $p3a: $(grep -m1 '^padmap: ' "$out/live.log" | cut -c1-120)"
  set -- $(LC_ALL=C awk '/click: Send$/ { clicked = 1; c++ } / send: on, / { on++; if (!clicked) bad++; clicked = 0 }
                         END { print c + 0, on + 0, bad + 0 }' "$out/live.log")
  [ "$2" -ge 1 ] && [ "$3" = 0 ] && p3b=PASS
  echo "P3b $p3b: Send clicks $1, Send on $2, on without a click $3"
  set -- $(LC_ALL=C awk '/ send: key [0-9]+ (down|up)$/ { k = $4; if ($5 == "down") d[k]++; else { d[k]--; if (d[k] < 0) neg++ } }
                         / send: mouse button [0-9] (down|up)$/ { k = "b" $5; if ($6 == "down") d[k]++; else { d[k]--; if (d[k] < 0) neg++ } }
                         END { for (k in d) if (d[k] != 0) open++; print open + 0, neg + 0 }' "$out/live.log")
  sum=$(grep -m1 '^send summary: ' "$out/live.log")
  kd=$(printf '%s\n' "$sum" | sed -n 's/.*key downs \([0-9]*\).*/\1/p'); mv=$(printf '%s\n' "$sum" | sed -n 's/.*moves \([0-9]*\).*/\1/p')
  case "$sum" in "send summary: posted;"*) [ "$1" = 0 ] && [ "$2" = 0 ] && [ "${kd:-0}" -ge 4 ] && p3c=PASS ;; esac
  echo "P3c $p3c: keys or buttons left down $1, ups without a down $2; ${sum:-no send summary}"
  [ "${mv:-0}" -ge 1 ] && p3d=PASS
  # row 157 (PV_TEXTEDIT=0): no pointer moves are expected when the look ran on quake3-keys
  [ $p3d = FAIL ] && [ "$TE" = 0 ] && grep -q ' send: profile quake3-keys$' "$out/live.log" && p3d=NOT-JUDGED
  echo "P3d $p3d: pointer moves ${mv:-0} (at least 1)$([ $p3d = NOT-JUDGED ] && echo "; the look ran on quake3-keys (row 157)")"
  grep -q 'CGPost[A-Za-z]* error' "$out/live.log" || p3e=PASS
  echo "P3e $p3e: post errors $(grep -c 'CGPost[A-Za-z]* error' "$out/live.log")"
  # P3f: the presence inquiry at the start (Linux xpad's), and a pad already linked answering with its join within 3 s
  local p3f=FAIL
  set -- $(LC_ALL=C awk '/presence inquiry on [0-9]+ slots \(the start\)/ { t0 = $1; n = $5 }
                         / presence inquiry: 0x/ { r++; if ($NF != "0x00000000") bad++ }
                         / slot [0-3] join / { if (t0 != "" && j == "" && $1 - t0 <= 3.0) j = $1 - t0 }
                         END { printf "%s %d %d %s\n", (n == "" ? 0 : n), r, bad, (j == "" ? "none" : sprintf("%.2f", j)) }' "$out/live.log")
  [ "$1" -ge 1 ] && [ "$2" -ge "$1" ] && [ "$3" = 0 ] && [ "$4" != none ] && p3f=PASS
  echo "P3f $p3f: presence inquiry on $1 slots at the start, results $2, not 0x0 $3; a join $4 s after it (within 3 s)"
  echo "Xbox button presses: $(grep -c ' Xbox button: its box lights' "$out/live.log"); Rescan clicks: $(grep -c 'click: Rescan$' "$out/live.log")"
  # T (recorded in every run; judged in the two-pad row, queue 162): two pads, each answering in its own slot
  local t0r t1r t2r t3r t4r t5r pads p1 p2s
  pads=$(grep -o -E ' slot [0-3] report: ' "$out/live.log" | cut -d' ' -f3 | sort -u | tr '\n' ' ' | sed 's/ $//')
  if [ "$np" = 2 ]; then t0r=PASS; else t0r=FAIL; fi
  echo "T0 $t0r: slots that sent packets: $np (two pads: 2); slots with reports: ${pads:-none}"
  set -- $(LC_ALL=C awk '/presence inquiry on [0-9]+ slots \(the start\)/ { t0 = $1; n = $5 }
                         / presence inquiry: 0x/ { r++; if ($NF != "0x00000000") bad++ }
                         / slot [0-3] join / { if (t0 != "" && $1 - t0 <= 3.0 && !($3 in j)) { j[$3] = 1; nj++; s = s "," $3; last = $1 - t0 } }
                         END { printf "%d %d %d %d %s %s\n", n, r, bad, nj, (nj ? sprintf("%.2f", last) : "none"), (s == "" ? "-" : substr(s, 2)) }' "$out/live.log")
  if [ "$1" -ge 1 ] && [ "$2" -ge "$1" ] && [ "$3" = 0 ] && [ "$4" -ge 2 ]; then t1r=PASS; else t1r=FAIL; fi
  echo "T1 $t1r: presence inquiry on $1 slots, results $2, not 0x0 $3; slots joined within 3 s of it: $4 (slots $6; the last $5 s after it)"
  # per pad slot: Identify clicks, Rumble clicks / on / off, Xbox button presses; all results 0x0, every off within 1 s
  set -- $(LC_ALL=C awk -v pads="$pads" 'BEGIN { np = split(pads, P, " ") }
      /click: slot [0-3] Identify$/ { ic[$4]++ }
      /click: slot [0-3] Rumble$/ { rc[$4]++ }
      / slot [0-3] LED command: 0x/ { if ($NF != "0x00000000") bad++ }
      / slot [0-3] rumble on: 0x/ { on[$3]++; t[$3] = $1; if ($NF != "0x00000000") bad++ }
      / slot [0-3] rumble off: 0x/ { off[$3]++; if ($NF != "0x00000000") bad++; if (($3 in t) && $1 - t[$3] > 1.0) late++ }
      / slot [0-3] Xbox button: its box lights/ { xb[$3]++ }
      END { mi = mr = mx = 0
            for (i = 1; i <= np; i++) { k = P[i]; if (!ic[k]) mi++; if (!rc[k] || !on[k] || off[k] < on[k]) mr++; if (!xb[k]) mx++
                                        d = d sprintf("%s%s:%d/%d/%d/%d/%d", (i > 1 ? "," : ""), k, ic[k], rc[k], on[k], off[k], xb[k]) }
            printf "%d %d %d %d %d %s\n", mi, mr, mx, bad + 0, late + 0, (d == "" ? "-" : d) }' "$out/live.log")
  if [ "$np" -ge 2 ] && [ "$1" = 0 ] && [ "$4" = 0 ]; then t2r=PASS; else t2r=FAIL; fi
  if [ "$np" -ge 2 ] && [ "$2" = 0 ] && [ "$4" = 0 ] && [ "$5" = 0 ]; then t3r=PASS; else t3r=FAIL; fi
  if [ "$np" -ge 2 ] && [ "$3" = 0 ]; then t4r=PASS; else t4r=FAIL; fi
  echo "T2 $t2r: pad slots without an Identify click $1; LED and rumble results not 0x0 $4 (the ring of the clicked pad: the owner's eye)"
  echo "T3 $t3r: pad slots without a Rumble click, its on and its off $2; rumble off later than 1 s $5 (the clicked pad shook: the owner's hand)"
  echo "T4 $t4r: pad slots without an Xbox button press $3 (the box of the pad in hand lit: the owner's eye)"
  echo "   per pad slot (Identify clicks/Rumble clicks/rumble on/rumble off/Xbox button presses): $6"
  # both at once: no read error, no short packet; A pressed together on both pads, the same count (8 or more) on each,
  # every press with its release, the n-th presses of the two slots within 0.5 s of each other
  p1=${pads%% *}; p2s=${pads#* }; [ "$p2s" = "$pads" ] && p2s=""
  set -- $(LC_ALL=C awk -v a="${p1:-9}" -v b="${p2s:-9}" '
      / slot [0-3] read error / { err++ }
      /^summary slot [0-3]: joins / { sh += $NF }
      / slot [0-3] report: buttons / { s = $3; x = $0; sub(/.*report: buttons /, "", x); sub(/;.*/, "", x)
                                       h = (" " x " " ~ / a /); if (h && !held[s]) { d[s]++; dt[s, d[s]] = $1 } if (!h && held[s]) u[s]++
                                       held[s] = h; sec[s, int($1)] = 1; secs[int($1)] = 1 }
      END { for (k in secs) if (((a, k) in sec) && ((b, k) in sec)) both++
            n = (d[a] < d[b] ? d[a] : d[b]); far = 0; worst = 0
            for (i = 1; i <= n; i++) { g = dt[a, i] - dt[b, i]; if (g < 0) g = -g; if (g > 0.5) far++; if (g > worst) worst = g }
            printf "%d %d %d %d %d %d %d %.3f %d\n", err, sh, d[a], d[b], u[a], u[b], far, worst, both }' "$out/live.log")
  if [ -n "$p2s" ] && [ "$1" = 0 ] && [ "$2" = 0 ] && [ "$3" -ge 8 ] && [ "$3" = "$4" ] && [ "$5" = "$3" ] && [ "$6" = "$4" ] && [ "$7" = 0 ]; then
    t5r=PASS; else t5r=FAIL; fi
  echo "T5 $t5r: read errors $1, short packets $2; A presses slot ${p1:-?} $3 and slot ${p2s:-?} $4 (the same, 8 or more), releases $5 and $6; pairs more than 0.5 s apart $7 (the widest $8 s); seconds with reports from both $9"
  echo "   reports per slot: $(sed -n 's/^summary slot \([0-3]\): joins .* reports \([0-9]*\) .*/\1: \2/p' "$out/live.log" | tr '\n' ';' | sed 's/;$//; s/;/; /g')"
  local all=$(( $(date +%s) - t0 ))
  if [ "$TWO" = 1 ]; then
    if [ $v1 = PASS ] && [ $v2 = PASS ] && [ $v6 = PASS ] && [ $v7 = PASS ] && [ $t0r = PASS ] && [ $t1r = PASS ] && [ $t2r = PASS ] &&
       [ $t3r = PASS ] && [ $t4r = PASS ] && [ $t5r = PASS ]; then
      echo "TWO PASS by V1, V2, V6, V7, T0 to T5 (${all} s; $(date '+%H:%M:%S'))"; return 0
    fi
    echo "TWO FAIL (${all} s; $(date '+%H:%M:%S'))"; return 1
  fi
  if [ "$P3" = 1 ]; then
    if [ $v1 = PASS ] && [ $v2 = PASS ] && [ $v6 = PASS ] && [ $v7 = PASS ] && [ $p2c = PASS ] && [ $p3a = PASS ] && [ $p3b = PASS ] &&
       [ $p3c = PASS ] && { [ $p3d = PASS ] || [ $p3d = NOT-JUDGED ]; } && [ $p3e = PASS ] && [ $p3f = PASS ]; then
      echo "P3 PASS by V1, V2, V6, V7, P2c, P3a to P3f$([ $p3d = NOT-JUDGED ] && echo " (P3d not judged: the look on quake3-keys)") (${all} s; $(date '+%H:%M:%S'))"; return 0
    fi
    echo "P3 FAIL (${all} s; $(date '+%H:%M:%S'))"; return 1
  fi
  if [ "$P2" = 1 ]; then
    if [ $v1 = PASS ] && [ $v2 = PASS ] && [ $v6 = PASS ] && [ $v7 = PASS ] && [ $p2a = PASS ] && [ $p2b = PASS ] && [ $p2c = PASS ]; then
      echo "P2 PASS by V1, V2, V6, V7, P2a, P2b, P2c (${all} s; $(date '+%H:%M:%S'))"; return 0
    fi
    echo "P2 FAIL (${all} s; $(date '+%H:%M:%S'))"; return 1
  fi
  if [ $v1 = PASS ] && [ $v2 = PASS ] && [ $v3 = PASS ] && [ $v4 = PASS ] && [ $v5 = PASS ] && [ $v6 = PASS ] && [ $v7 = PASS ]; then
    echo "PADVIEW PASS by V1 to V7 (${all} s; $(date '+%H:%M:%S'))"; return 0
  fi
  echo "PADVIEW FAIL (${all} s; $(date '+%H:%M:%S'))"; return 1
}

main "$@"; exit $?
