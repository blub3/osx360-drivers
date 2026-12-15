#!/bin/bash
# padview-fake-test.sh: runs padview-run.sh in its cases behind a fake ssh and a fake desk, as i2-fake-test.sh does
# for i2-run.sh. Neither the Xbox nor the G5 is contacted: the fake ssh is first on PATH (checked before each case)
# and answers from stubs by the remote script's first line ("# pv:<step>"); -n gives no input, as the real one does.
#
#   padview-fake-test.sh            all cases; exit 0 when every case passes
#   padview-fake-test.sh CASE...    only these
#   PV_FAKE_SHOW=1 padview-fake-test.sh ...   also print what the runner printed
set -u
here=$(cd "$(dirname "$0")" && pwd)
runner=${PV_RUNNER:-$here/padview-run.sh}   # another runner only to show that the cases catch a fault
work=$(mktemp -d) || exit 2
trap 'rm -rf "$work"' EXIT
fake=$work/bin
mkdir -p "$fake"
printf 'fake padview for padview-fake-test\n' > "$work/padview"
printf 'another build\n' > "$work/padview-other"
fixture_md5=$(md5sum < "$work/padview" | cut -d' ' -f1)

cat > "$fake/ssh" <<'EOF'
#!/bin/bash
n=0; host=
while [ $# -gt 0 ]; do
  case $1 in
    -n) n=1; shift ;;
    -o|-i|-p|-l|-F) shift 2 ;;
    -*) shift ;;
    *) host=$1; shift; break ;;
  esac
done
cmd="$*"
first=$(printf '%s\n' "$cmd" | head -1)
printf 'host=%s n=%s first=%s\n' "$host" "$n" "$first" >> "$FAKE_DIR/calls.log"
[ $n = 1 ] && exec < /dev/null
case $host in xbox|g5) ;; *) echo "fake ssh: unknown host '$host'" >&2; exit 255 ;; esac
has() { case " $FAKE_CASE " in *" $1 "*) return 0 ;; esac; return 1; }

state() {   # $1: before or after
  echo "time 2026-12-14 22:30:00"
  echo "system Mac OS X 10.4.11; processors running 3"
  echo "22:30  up 1:19, 2 users, load averages: 0.40 0.30 0.20"
  has no-device || echo 'node: "sessionID" = 42 "locationID" = 88080384 "USB Address" = 2'
  if [ "$1" = after ] && has putback-fail; then echo "interfaces 4"; else echo "interfaces 0"; fi
  echo "user clients 0"
  echo "crash logs 20"
  echo "system.log lines 3300"
  echo "padview processes 0"
  if has no-console; then echo "console login no"; else echo "console login yes"; fi
  echo "WindowServer 1; loginwindow 1; Finder 1; Dock 1; ScreenSaverEngine 0; "
}

live_log() {
  echo "padview: the receiver 045e:02aa, 300 s at most; never a reset, nothing to the system controller"
  echo "   0.000 step: find the device 045e:02aa"
  echo "   0.004   -> 0x00000000 ok"
  echo "state before: interfaces 0 (not configured); configuration value 1"
  echo "   0.013 step: SetConfiguration(1): the first write"
  echo "   0.268   -> 0x00000000 ok"
  echo "   0.300 reading on 4 slots"
  echo "padview: padusb_open 0"
  if has no-join && has p2; then
    echo "  55.400 slot 0 report: buttons -; lt 0 rt 0; left 0 0; right 0 0"   # as at 22:37: reports with no join before them
  fi
  if ! has no-join; then
    echo "   0.302 slot 0 join (08 80)"
    echo "   0.302 slot 0 LED command sent: 00 00 08 42, 0x00000000"
    echo "   6.000 slot 0 report: buttons up; lt 0 rt 0; left 0 0; right 0 0"
  fi
  echo "  10.000 window: visible 1, number 12, miniaturized 0, key 1, app active 1, frame 192 252 640 462; shot ~/osx360-input/run/live-10s.png written"
  if has p2; then
    echo "  20.000 click: slot 0 Identify"
    echo "  20.001 slot 0 LED command sent: 00 00 08 4a, 0x00000000"
    echo "  20.000 slot 0 identify: the ring rotates 2 s (LED command 10), then light 1 (command 2)"
    if has led-error; then echo "  20.010 slot 0 LED command: 0xe00002ed"; else echo "  20.010 slot 0 LED command: 0x00000000"; fi
    echo "  22.000 slot 0 LED command sent: 00 00 08 42, 0x00000000"
    echo "  22.010 slot 0 LED command: 0x00000000"
    echo "  25.000 click: slot 0 Rumble"
    echo "  25.001 slot 0 rumble sent: 00 01 0f c0 00 40 40 00 00 00 00 00, 0x00000000"
    echo "  25.010 slot 0 rumble on: 0x00000000"
    if has rumble-late; then echo "  26.600 slot 0 rumble off: 0x00000000"; else echo "  25.512 slot 0 rumble off: 0x00000000"; fi
    has two-pads && echo "  30.000 slot 1 report: buttons a; lt 0 rt 0; left 0 0; right 0 0"
  fi
  if has p3; then
    echo "   0.290 presence inquiry on 4 slots (the start)"
    for k in 0 1 2 3; do echo "   0.300 slot $k presence inquiry: 0x00000000"; done
    has no-answer || echo "   0.450 slot 0 join (08 80)"
    echo "   5.000 slot 0 Xbox button: its box lights"
    if has map-error; then echo "padmap: padmap.txt: line 9: unknown key \"periodd\"; Send stays off"; else echo "padmap: padmap.txt; profiles quake3"; fi
    has no-click || echo "  40.000 click: Send"
    echo "  40.000 send: on, profile quake3"
    has keys && echo "  44.000 send: profile quake3-keys"
    for k in 49 8 36 48; do echo "  41.000 send: key $k down"; has unpaired && [ $k = 36 ] || echo "  41.200 send: key $k up"; done
    has no-moves || echo "  45.000 send: move 14 0"
    has post-error && echo "  45.000 send: CGPostMouseEvent error 1001"
    echo "  50.000 click: Send"
    echo "  50.000 send: off, profile quake3"
    if has unpaired; then echo "send summary: posted; key downs 4, button downs 0, moves 1"
    elif has no-moves; then echo "send summary: posted; key downs 4, button downs 0, moves 0"
    else echo "send summary: posted; key downs 4, button downs 0, moves 31"; fi
  fi
  if has two; then   # two pads: slots 0 and 1
    echo "   0.290 presence inquiry on 4 slots (the start)"
    for k in 0 1 2 3; do echo "   0.300 slot $k presence inquiry: 0x00000000"; done
    echo "   0.311 slot 0 join (08 80)"
    has no-second || echo "   0.313 slot 1 join (08 80)"
    echo "   0.312 slot 2 leave (08 00)"; echo "   0.312 slot 3 leave (08 00)"
    pads="0 1"; has no-second && pads=0
    for k in $pads; do
      echo "  12.00$k slot $k report: buttons xbox; lt 0 rt 0; left 0 0; right 0 0"
      has xbox-one && [ $k = 1 ] || echo "  12.00$k slot $k Xbox button: its box lights"
      echo "  12.50$k slot $k report: buttons -; lt 0 rt 0; left 0 0; right 0 0"
      echo "  20.00$k click: slot $k Identify"
      echo "  20.00$k slot $k LED command sent: 00 00 08 4a, 0x00000000"
      echo "  20.01$k slot $k LED command: 0x00000000"
      has rumble-one && [ $k = 1 ] && continue
      echo "  25.00$k click: slot $k Rumble"
      echo "  25.01$k slot $k rumble on: 0x00000000"
      echo "  25.51$k slot $k rumble off: 0x00000000"
    done
    for i in 1 2 3 4 5 6 7 8 9 10; do
      t=$((40 + i))
      for k in $pads; do
        has a-lost && [ $k = 1 ] && [ $i = 5 ] && continue
        off=0.0$k; has apart && [ $k = 1 ] && off=0.8
        LC_ALL=C awk -v t=$t -v o=$off -v k=$k 'BEGIN { printf "%8.3f slot %s report: buttons a; lt 0 rt 0; left 0 0; right 0 0\n%8.3f slot %s report: buttons -; lt 0 rt 0; left 0 0; right 0 0\n", t + o, k, t + o + 0.15, k }'
      done
    done
    has read-error && echo "  55.000 slot 1 read error 0xe000404f (1)"
    for k in $pads; do echo "summary slot $k: joins 1 leaves 0 reports 400 info 1 status 10 other 2 short 0"; done
  fi
  if has killed; then echo " 330.000 padview: a signal: quit"
  elif has time-up; then echo " 300.000 padview: the time is up: quit"
  else echo "  95.000 padview: quit (the menu, the window or a quit request)"; fi
  echo "  95.010 window: visible 1, number 12, miniaturized 0, key 1, app active 1, frame 192 252 640 462; shot ~/osx360-input/run/live-end.png written"
  echo "  95.020 put back: begin"
  echo "  95.400 step: SetConfiguration(0): back to not configured"
  if has putback-fail; then echo "  95.410   -> 0xe00002ed"; echo "state after: interfaces 4 (before 0): NOT as found"
  else echo "  95.410   -> 0x00000000 ok"; echo "state after: interfaces 0 (before 0)"; fi
  if ! has no-join; then
    b="15 of 15 (up down left right start back lstick rstick lb rb xbox a b x y)"
    has buttons-14 && b="14 of 15 (up down left right start back lstick rstick lb rb a b x y)"
    lt=255; has triggers-low && lt=200
    has two || echo "summary slot 0: joins 1 leaves 0 reports 900 info 1 status 10 other 2 short 0"
    echo "summary slot 0: buttons $b; lt max $lt rt max 254; left x -32768..32767 y -32768..32767; right x -32768..32767 y -32768..32767"
  fi
  if has putback-fail; then echo "padview: done, exit 2"; else echo "padview: done, exit 0"; fi
}

if [ "$host" = g5 ]; then
  case $cmd in
    "cat osx360-build/input/padview") if has g5-md5; then cat "$FAKE_DIR/padview-other"; else cat "$FAKE_DIR/padview"; fi; exit 0 ;;
  esac
  echo "UNEXPECTED g5: $first" >> "$FAKE_DIR/calls.log"; exit 97
fi

case $first in
  "# pv:state") state before; exit 0 ;;
  "# pv:after")
    state after
    if has usb-log; then echo "new usb lines 1"; echo "  log: Dec 14 22:31:01 <host> kernel[0]: USBF: an error"; else echo "new usb lines 0"; fi
    exit 0 ;;
  "# pv:copy "*)
    if has copy-bad; then cat > /dev/null; echo 00000000000000000000000000000000; else md5sum | cut -d' ' -f1; fi
    exit 0 ;;
  "# pv:bundle")
    echo "bundle: ./padview.app"
    if has bundle-bad; then echo "bundle md5 ffffffffffffffffffffffffffffffff"; else echo "bundle md5 $FAKE_MD5"; fi
    exit 0 ;;
  "# pv:replay")
    if has replay-hang; then sleep 10; exit 0; fi
    echo "open exit 0"; echo "replay waited 23 s; padview processes 0"; echo "interfaces after the replay 0"; exit 0 ;;
  "# pv:live")
    if has live-hang; then sleep 10; exit 0; fi
    te=0; case $cmd in *"open -a TextEdit"*) te=1; echo "TextEdit open exit 0 (running before: 0)" ;; esac   # by the script's text
    echo "open exit 0"
    if has killed; then echo "live waited 330 s; padview processes 1"; echo "still running: SIGTERM"; echo "padview processes 0"
    else echo "live waited 96 s; padview processes 0"; fi
    [ $te = 1 ] && echo "TextEdit quit, not saved: processes 0"
    exit 0 ;;
  "# pv:hang") echo "still running: pid 4242 state S"; echo "padview processes after the look 0"; exit 0 ;;
  "# pv:fetch replay.log")
    echo "padview: a replay, 22 s at most; no device touched"
    echo "padview: replay of 534 packets from ~/osx360-input/replay-i2.txt"
    echo "   0.302 slot 0 join (08 80)"
    has replay-nowindow || echo "  18.000 window: visible 1, number 11, miniaturized 0, key 1, app active 1, frame 192 252 640 462; shot ~/osx360-input/run/replay-18s.png written"
    echo "  22.010 padview: the time is up: quit"
    echo "padview: done, exit 0"
    exit 0 ;;
  "# pv:fetch live.log") live_log; exit 0 ;;
  "# pv:fetch "*.png) printf 'PNG fake\n'; exit 0 ;;
  "# pv:clean") echo "clean: run files removed; kept: padview.app replay-i2.txt "; exit 0 ;;
esac
case $cmd in
  "date; uptime") echo "Mon Dec 14 22:35:30 CET 2026"; echo "22:35  up 1:24, 2 users"; exit 0 ;;
  "ps -axc -o command") echo COMMAND; echo WindowServer; echo loginwindow; echo Finder; has health-fail || echo Dock; exit 0 ;;
  *CrashReporter*) echo 20; exit 0 ;;
  "ls /Library/Logs/panic.log") exit 1 ;;
  cat) cat; exit 0 ;;
  say*) exit 0 ;;
esac
echo "UNEXPECTED xbox: $first" >> "$FAKE_DIR/calls.log"; exit 97
EOF

cat > "$fake/desk.sh" <<'EOF'
#!/bin/bash
case ${1:-} in
  holder) [ -n "$FAKE_HOLDER" ] && echo "$FAKE_HOLDER" || exit 1 ;;
  check)
    c=$(( $(cat "$FAKE_DIR/checks" 2>/dev/null || echo 0) + 1 )); echo $c > "$FAKE_DIR/checks"
    case " $FAKE_CASE " in *" claim-lost "*) [ $c -ge 2 ] && { echo "desk: the Xbox is free; '$2' has no claim" >&2; exit 1; } ;; esac
    [ "${2:-}" = "$FAKE_HOLDER" ] || { echo "desk: the Xbox is held by '$FAKE_HOLDER', not by '${2:-}'" >&2; exit 1; } ;;
  state) echo "booted 12-14 21:11:22; (fake desk)" ;;
  *) echo "fake desk: $*" >&2; exit 2 ;;
esac
EOF
chmod +x "$fake/ssh" "$fake/desk.sh"

# case: name|mode|holder|exit|checks: +TEXT printed, -TEXT not printed, calls:PATTERN=N lines in the call log
CASES=(
  "pass|--go|input|0|+PADVIEW PASS by V1 to V7|+V1 PASS|+V2 PASS|+V3 PASS|+V4 PASS|+V5 PASS|+V6 PASS: ended by quit (the menu|+V7 PASS|+OWNER: the window|+pictures: live-10s.png live-end.png replay-18s.png|calls:n=0 first=# pv:copy=3|calls:first=# pv:replay=1|calls:first=# pv:live=1|calls:first=# pv:fetch=5|calls:first=# pv:clean=1|calls:first=say=1|calls:UNEXPECTED=0"
  "dry|--dry|input|0|+--go would run|+# pv:live|+--seconds 300|calls:host==0"
  "not-holder|--go|gpu|1|+refused|calls:host==0"
  "g5-md5|--go|input|1|+PADVIEW NOT RUN: md5 differs from the pinned build|calls:host=xbox=0"
  "no-device|--go|input|1|+PADVIEW NOT RUN: 0 devices|calls:first=# pv:copy=0"
  "no-console|--go|input|1|+PADVIEW NOT RUN: nobody is logged in at the console|calls:first=# pv:copy=0"
  "copy-bad|--go|input|1|+PADVIEW NOT RUN|calls:first=# pv:bundle=0|calls:first=# pv:replay=0|calls:first=# pv:clean=1|calls:first=say=1"
  "bundle-bad|--go|input|1|+PADVIEW NOT RUN: the bundle was not made|calls:first=# pv:replay=0|calls:first=# pv:clean=1"
  "replay-nowindow|--go|input|1|+V1 FAIL|+the live step is not run|+PADVIEW NO LIVE|calls:first=# pv:live=0|calls:first=# pv:after=1|calls:first=# pv:clean=1"
  "replay-hang|--go|input|1|+HANG: the replay check gave no answer in 2 s|+V1 FAIL|calls:first=# pv:hang=1|calls:first=# pv:live=0|calls:first=# pv:clean=1"
  "claim-lost|--go|input|1|+the claim is gone: no live step|+V1 PASS|calls:first=# pv:live=0|calls:first=# pv:clean=1"
  "live-hang|--go|input|1|+HANG: no answer in 2 s|+V6 FAIL|+PADVIEW FAIL|calls:first=# pv:hang=1|calls:first=# pv:clean=1"
  "no-join|--go|input|1|+V3 FAIL|+V4 FAIL|+PADVIEW FAIL|-PADVIEW PASS"
  "buttons-14|--go|input|1|+V4 FAIL|+V5 PASS|+PADVIEW FAIL"
  "triggers-low|--go|input|1|+V4 PASS|+V5 FAIL|+PADVIEW FAIL"
  "killed|--go|input|1|+still running: SIGTERM|+V6 FAIL: ended by a signal: quit|+PADVIEW FAIL"
  "time-up|--go|input|0|+V6 PASS: ended by the time is up: quit|+PADVIEW PASS"
  "putback-fail|--go|input|1|+NOT as found|+V6 FAIL|+PADVIEW FAIL"
  "usb-log|--go|input|1|+new usb lines 1|+V6 FAIL|+PADVIEW FAIL"
  "health-fail|--go|input|1|+HEALTH FAIL: Dock not running|+V7 FAIL|+PADVIEW FAIL"
  "p2 pass|--go|input|0|+P2 PASS by V1, V2, V6, V7, P2a, P2b, P2c|+P2a PASS: Identify clicks 1, LED results 2|+P2b PASS: Rumble clicks 1, on 1, off 1|+P2c PASS|+OWNER: the window \"padview\" opens with four slot boxes|+it rotates for 2 s"
  "p2 led-error|--go|input|1|+P2a FAIL|+P2 FAIL"
  "p2 rumble-late|--go|input|1|+P2b FAIL|+off later than 1 s 1|+P2 FAIL"
  "p2 two-pads|--go|input|1|+P2c FAIL: slots that sent packets: 2|+P2 FAIL"
  "p2 no-join|--go|input|0|+V3 FAIL|+P2 PASS by V1"
  "p3 pass|--go|input|0|+P3 PASS by V1, V2, V6, V7, P2c, P3a to P3f|+P3f PASS: presence inquiry on 4 slots at the start, results 4, not 0x0 0; a join 0.16 s after it|+Xbox button presses: 1|+P3b PASS: Send clicks 2, Send on 1, on without a click 0|+P3c PASS: keys or buttons left down 0|+TextEdit open exit 0|+TextEdit quit, not saved|+OWNER: the pad ON before the start"
  "p3 map-error|--go|input|1|+P3a FAIL|+P3 FAIL"
  "p3 no-click|--go|input|1|+P3b FAIL: Send clicks 1, Send on 1, on without a click 1|+P3 FAIL"
  "p3 unpaired|--go|input|1|+P3c FAIL: keys or buttons left down 1|+P3 FAIL"
  "p3 no-moves|--go|input|1|+P3d FAIL|+P3 FAIL"
  "p3 post-error|--go|input|1|+P3e FAIL: post errors 1|+P3 FAIL"
  "p3 no-answer|--go|input|1|+P3f FAIL: presence inquiry on 4 slots at the start, results 4, not 0x0 0; a join none s|+P3 FAIL"
  "p3 no-moves keys|--go|input|1|+P3d FAIL: pointer moves 0|+P3 FAIL|-NOT-JUDGED"
  "p3 game|--go|input|0|+P3 PASS by V1, V2, V6, V7, P2c, P3a to P3f (|+P3d PASS: pointer moves 31|+OWNER: click into Quake 3's window|-TextEdit open exit|-TextEdit quit|-OWNER: click into TextEdit|-not judged"
  "p3 game no-moves|--go|input|1|+P3d FAIL: pointer moves 0 (at least 1)|+P3 FAIL|-NOT-JUDGED"
  "p3 game no-moves keys|--go|input|0|+P3d NOT-JUDGED: pointer moves 0 (at least 1); the look ran on quake3-keys (row 157)|+P3 PASS by V1, V2, V6, V7, P2c, P3a to P3f (P3d not judged: the look on quake3-keys)"
  "p3 game dry|--dry|input|0|+row: P2 0, P3 1, TextEdit first 0|+# TextEdit is not opened (PV_TEXTEDIT=0)|-open -a TextEdit|calls:host==0"
  "p3 dry|--dry|input|0|+row: P2 0, P3 1, TextEdit first 1|+open -a TextEdit|calls:host==0"
  "two pass|--go|input|0|+TWO PASS by V1, V2, V6, V7, T0 to T5|+T0 PASS: slots that sent packets: 2 (two pads: 2); slots with reports: 0 1|+T1 PASS: presence inquiry on 4 slots, results 4, not 0x0 0; slots joined within 3 s of it: 2 (slots 0,1; the last 0.02 s after it)|+T2 PASS|+T3 PASS|+T4 PASS|+per pad slot (Identify clicks/Rumble clicks/rumble on/rumble off/Xbox button presses): 0:1/1/1/1/1,1:1/1/1/1/1|+T5 PASS: read errors 0, short packets 0; A presses slot 0 10 and slot 1 10 (the same, 8 or more), releases 10 and 10; pairs more than 0.5 s apart 0|+OWNER: both pads ON before the start|-TextEdit open exit"
  "two no-second|--go|input|1|+T0 FAIL: slots that sent packets: 1|+T1 FAIL|+T5 FAIL|+TWO FAIL"
  "two xbox-one|--go|input|1|+T4 FAIL: pad slots without an Xbox button press 1|+T2 PASS|+T3 PASS|+TWO FAIL"
  "two rumble-one|--go|input|1|+T3 FAIL: pad slots without a Rumble click, its on and its off 1|+T4 PASS|+TWO FAIL"
  "two a-lost|--go|input|1|+T5 FAIL: read errors 0, short packets 0; A presses slot 0 10 and slot 1 9|+TWO FAIL"
  "two apart|--go|input|1|+T5 FAIL|+pairs more than 0.5 s apart 10|+TWO FAIL"
  "two read-error|--go|input|1|+T5 FAIL: read errors 1|+TWO FAIL"
  "two dry|--dry|input|0|+row: P2 0, P3 0, TextEdit first 0, two pads 1|-open -a TextEdit|calls:host==0"
)

want=" $* "
total=0; passed=0
for c in "${CASES[@]}"; do
  IFS='|' read -r -a f <<< "$c"
  name=${f[0]// /-} words=${f[0]} mode=${f[1]} holder=${f[2]} code=${f[3]}
  p2=0; case " $words " in *" p2 "*) p2=1 ;; esac
  p3=0; case " $words " in *" p3 "*) p3=1 ;; esac
  te=; case " $words " in *" game "*) te=0 ;; esac   # row 157: PV_TEXTEDIT=0
  two=0; case " $words " in *" two "*) two=1 ;; esac   # row 162: PV_TWO=1
  [ $# -gt 0 ] && case $want in *" $name "*) ;; *) continue ;; esac
  total=$((total + 1))
  d=$work/$name; mkdir -p "$d/out"; cp "$work/padview" "$work/padview-other" "$d/"; : > "$d/calls.log"
  if [ "$(PATH=$fake:$PATH command -v ssh)" != "$fake/ssh" ]; then echo "padview-fake-test: the fake ssh is not first on PATH; stopped" >&2; exit 2; fi
  out=$(PATH=$fake:$PATH FAKE_DIR=$d FAKE_CASE="$words" FAKE_HOLDER=$holder PV_P2=$p2 PV_P3=$p3 PV_TEXTEDIT=$te PV_TWO=$two FAKE_MD5=$fixture_md5 OSX360_DESK_SH=$fake/desk.sh \
        XBOX_TEST_OUT=$d/out PV_MD5=$fixture_md5 PV_LIVE_TIMEOUT=2 PV_REPLAY_TIMEOUT=2 PV_START_AT=$(date +%s) \
        timeout 120 "$runner" "$mode" 2>&1)
  rc=$?
  sleep 0.2   # the runner's tee
  [ -f "$(ls -d "$d"/out/pv-*/run.txt 2>/dev/null | head -1)" ] && out="$out
$(cat "$d"/out/pv-*/run.txt)"
  bad=""
  [ "$rc" = "$code" ] || bad="$bad exit $rc (want $code);"
  for chk in "${f[@]:4}"; do
    case $chk in
      +*) printf '%s\n' "$out" | grep -qF -- "${chk#+}" || bad="$bad missing '${chk#+}';" ;;
      -*) printf '%s\n' "$out" | grep -qF -- "${chk#-}" && bad="$bad printed '${chk#-}';" ;;
      calls:*)
        spec=${chk#calls:}; pat=${spec%=*}; n=${spec##*=}
        got=$(grep -cF -- "$pat" "$d/calls.log")
        [ "$got" = "$n" ] || bad="$bad calls '$pat' $got (want $n);" ;;
    esac
  done
  [ -n "${PV_FAKE_SHOW:-}" ] && printf '%s\n' "$out" | awk '!seen[$0]++' | sed 's/^/    | /'
  if [ -z "$bad" ]; then passed=$((passed + 1)); echo "case $name: PASS (exit $rc, $(wc -l < "$d/calls.log") ssh calls)"
  else echo "case $name: FAIL:$bad"; printf '%s\n' "$out" | awk '!seen[$0]++' | sed 's/^/    | /' | tail -30; fi
done
echo "padview-fake-test: $passed of $total cases passed"
[ "$passed" = "$total" ]
