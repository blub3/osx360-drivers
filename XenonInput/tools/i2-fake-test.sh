#!/bin/bash
# i2-fake-test.sh: runs i2-run.sh in 17 cases behind a fake ssh and a fake desk. Neither the Xbox nor the G5 is
# contacted: the fake ssh is first on PATH (checked before each case) and answers from stubs; the fake desk answers
# holder, check and state. Each case names the runner's exit code, lines it must print and the calls it must (or must
# not) make; the fake ssh treats -n as the real one does (no input), so a copy sent with -n arrives empty.
#
#   i2-fake-test.sh            all cases; exit 0 when every case passes
#   i2-fake-test.sh CASE...    only these
#   I2_FAKE_SHOW=1 i2-fake-test.sh ...   also print what the runner printed
set -u
here=$(cd "$(dirname "$0")" && pwd)
runner=${I2_RUNNER:-$here/i2-run.sh}   # another runner only to show that the cases catch a fault
work=$(mktemp -d) || exit 2
trap 'rm -rf "$work"' EXIT
fake=$work/bin
mkdir -p "$fake"

# The fixture that stands for padread, and a wrong one for the G5 case.
printf 'fake padread for i2-fake-test\n' > "$work/padread"
printf 'another build\n' > "$work/padread-other"
fixture_md5=$(md5sum < "$work/padread" | cut -d' ' -f1)

cat > "$fake/ssh" <<'EOF'
#!/bin/bash
# fake ssh: logs each call, answers from stubs by the remote script's first line or the command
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
  echo "time 2026-12-14 21:00:00"
  echo "system Mac OS X 10.4.11; processors running 3"
  echo "21:00  up 10:31, 2 users, load averages: 0.40 0.30 0.20"
  if ! has no-device; then
    if [ "$1" = after ] && has node-changed; then
      echo 'node: "sessionID" = 99 "locationID" = 88080384 "USB Address" = 2'
    else
      echo 'node: "sessionID" = 42 "locationID" = 88080384 "USB Address" = 2'
    fi
  fi
  if [ "$1" = after ] && has putback-fail; then echo "interfaces 4"; else echo "interfaces 0"; fi
  echo "user clients 1"
  echo "crash logs 3"
  if has syslog-unreadable; then echo "system.log unreadable"; else echo "system.log lines 500"; fi
  echo "padread processes 0"
}

if [ "$host" = g5 ]; then
  case $cmd in
    "cat osx360-build/input/padread") if has g5-md5; then cat "$FAKE_DIR/padread-other"; else cat "$FAKE_DIR/padread"; fi; exit 0 ;;
  esac
  echo "UNEXPECTED g5: $first" >> "$FAKE_DIR/calls.log"; exit 97
fi

case $first in
  "# i2:state") state before; exit 0 ;;
  "# i2:after")
    state after
    if ! has syslog-unreadable; then
      if has usb-log; then echo "new usb lines 1"; echo "  log: Dec 14 21:00:01 <host> kernel[0]: USBF: an error"; else echo "new usb lines 0"; fi
    fi
    exit 0 ;;
  "# i2:kexts") echo "kexts looked at: 412"; exit 0 ;;
  "# i2:copy")
    if has copy-bad; then cat > /dev/null; echo 00000000000000000000000000000000; else md5sum | cut -d' ' -f1; fi
    exit 0 ;;
  "# i2:run")
    if has hang; then sleep 10; exit 0; fi
    echo "padread: 045e:02aa, 180 s, pad interfaces 255/93/129; never a reset, nothing to the system controller"
    echo "   0.000 step: find the device"
    echo "   0.003   -> 0x00000000 ok"
    echo "state before: interfaces 0 (not configured); configuration value 1, 153 bytes, max power 260 mA"
    echo "   0.010 step: USBDeviceOpen"
    echo "   0.011   -> 0x00000000 ok"
    echo "   0.011 step: SetConfiguration(1): the first write"
    echo "   0.020   -> 0x00000000 ok"
    echo "         interface 0: class 255 subclass 93 protocol 129 -> pad slot"
    echo "         interface 1: class 255 subclass 93 protocol 130"
    echo "   0.030 reading 180 s on 4 slots: switch a pad on, press each button, move the sticks, pull the triggers, switch it off"
    if has leave-first; then echo "   3.000 slot 0 leave (08 00)"; fi
    if ! has no-join; then
      echo "   5.000 slot 0 join (08 80)"
      echo "   5.001 slot 0 LED command sent: 00 00 08 42, 0x00000000"
      echo "   5.010 slot 0 LED command: 0x00000000"
      echo "   5.020 slot 0 info packet, 29 bytes (not printed: it differs per pad)"
      echo "   6.000 slot 0 report: buttons up; lt 0 rt 0; left 0 0; right 0 0"
      has no-leave || has leave-first || echo "  60.000 slot 0 leave (08 00)"
    fi
    echo " 180.000 reading ended (the time)"
    echo " 180.000 put back: begin"
    echo " 180.400 step: SetConfiguration(0): back to not configured"
    if has putback-fail; then
      echo " 180.410   -> 0xe00002ed"
      echo "state after: interfaces 4 (before 0): NOT as found"
    else
      echo " 180.410   -> 0x00000000 ok"
      echo "state after: interfaces 0 (before 0)"
    fi
    if has no-join; then
      echo "summary slot 0 interface 0: joins 0 leaves 0 reports 0 info 0 status 0 other 0 short 0 errors 0"
    else
      b="15 of 15 (up down left right start back lstick rstick lb rb xbox a b x y)"
      has buttons-14 && b="14 of 15 (up down left right start back lstick rstick lb rb a b x y)"
      ry=32767; has stick-short && ry=29000
      echo "summary slot 0 interface 0: joins 1 leaves $(has no-leave && echo 0 || echo 1) reports 532 info 1 status 2 other 0 short 0 errors 0"
      echo "summary slot 0: buttons $b; lt max 255 rt max 255; left x -32768..32767 y -32768..32767; right x -32768..32767 y -32768..$ry"
    fi
    echo "summary slot 1 interface 2: joins 0 leaves 0 reports 0 info 0 status 0 other 0 short 0 errors 0"
    if has putback-fail; then echo "padread: done, exit 2"; echo "padread exit 2"; else echo "padread: done, exit 0"; echo "padread exit 0"; fi
    exit 0 ;;
  "# i2:hang") echo "still running: pid 4242 state S"; echo "padread processes after 3 s: 0"; echo "padread processes after the look 0"; exit 0 ;;
  "# i2:clean") echo "clean: removed"; exit 0 ;;
esac
case $cmd in
  "date; uptime") echo "Mon Dec 14 21:00:30 CET 2026"; echo "21:00  up 10:31, 2 users"; exit 0 ;;
  "ps -axc -o command") echo COMMAND; echo WindowServer; echo loginwindow; echo Finder; has health-fail || echo Dock; exit 0 ;;
  *CrashReporter*) echo 3; exit 0 ;;
  "ls /Library/Logs/panic.log") exit 1 ;;
  cat) cat; exit 0 ;;
  say*) exit 0 ;;
esac
echo "UNEXPECTED xbox: $first" >> "$FAKE_DIR/calls.log"; exit 97
EOF

cat > "$fake/desk.sh" <<'EOF'
#!/bin/bash
# fake desk: the holder is FAKE_HOLDER; with FAKE_CASE claim-lost the second check fails
case ${1:-} in
  holder) [ -n "$FAKE_HOLDER" ] && echo "$FAKE_HOLDER" || exit 1 ;;
  check)
    c=$(( $(cat "$FAKE_DIR/checks" 2>/dev/null || echo 0) + 1 )); echo $c > "$FAKE_DIR/checks"
    case " $FAKE_CASE " in *" claim-lost "*) [ $c -ge 2 ] && { echo "desk: the Xbox is free; '$2' has no claim" >&2; exit 1; } ;; esac
    [ "${2:-}" = "$FAKE_HOLDER" ] || { echo "desk: the Xbox is held by '$FAKE_HOLDER', not by '${2:-}'" >&2; exit 1; } ;;
  state) echo "booted 12-14 10:29:33; (fake desk)" ;;
  *) echo "fake desk: $*" >&2; exit 2 ;;
esac
EOF
chmod +x "$fake/ssh" "$fake/desk.sh"

# case: mode, holder, expected exit, then checks: +TEXT (printed), -TEXT (not printed), calls:PATTERN=N (lines in the
# call log matching PATTERN)
CASES=(
  "pass|--go|input|0|+I2 PASS|+OWNER: switch the pad on|+C1 PASS|+C2 PASS|+C3 PASS|+C4 PASS|+C5 PASS|+C6 PASS|+C7 PASS|+recorded: 1 LED command results: 0x00000000|calls:n=0 first=# i2:copy=1|calls:first=# i2:run=1|calls:first=# i2:kexts=1|calls:first=# i2:clean=1|calls:first=say=1|calls:UNEXPECTED=0"
  "dry|--dry|input|0|+--go would run|+# i2:run|+./padread 180|calls:host==0"
  "not-holder|--go|gpu|1|+refused|calls:host==0"
  "g5-md5|--go|input|1|+I2 NOT RUN: md5 differs from the pinned build|calls:host=xbox=0"
  "no-device|--go|input|1|+I2 NOT RUN: 0 devices|calls:first=# i2:copy=0|calls:first=# i2:run=0"
  "copy-bad|--go|input|1|+I2 NOT RUN: the copy's md5 differs|calls:first=# i2:run=0|calls:first=# i2:clean=1|calls:first=say=1"
  "claim-lost|--go|input|1|+I2 NOT RUN: the claim is gone|calls:first=# i2:run=0|calls:first=# i2:clean=1"
  "hang|--go|input|1|+HANG: no answer in 2 s|+C1 FAIL|+I2 FAIL|calls:first=# i2:hang=1|calls:first=# i2:clean=1|calls:first=say=1"
  "no-join|--go|input|1|+C2 FAIL|+C3 FAIL|+I2 FAIL|+no join (decision D5's question)|-I2 PASS"
  "putback-fail|--go|input|1|+C1 FAIL|+NOT as found|+C6 FAIL|+I2 FAIL"
  "buttons-14|--go|input|1|+C3 FAIL|+C4 PASS|+I2 FAIL"
  "stick-short|--go|input|1|+C3 PASS|+C4 FAIL|+I2 FAIL"
  "no-leave|--go|input|1|+C5 FAIL|+I2 FAIL"
  "leave-first|--go|input|1|+C5 FAIL|+I2 FAIL"
  "usb-log|--go|input|1|+C6 FAIL|+new usb lines 1|+I2 FAIL"
  "syslog-unreadable|--go|input|0|+C6 PASS|+not judged|+I2 PASS"
  "health-fail|--go|input|1|+HEALTH FAIL: Dock not running|+C7 FAIL|+I2 FAIL"
)

want=" $* "
total=0; passed=0
for c in "${CASES[@]}"; do
  IFS='|' read -r -a f <<< "$c"
  name=${f[0]} mode=${f[1]} holder=${f[2]} code=${f[3]}
  [ $# -gt 0 ] && case $want in *" $name "*) ;; *) continue ;; esac
  total=$((total + 1))
  d=$work/$name; mkdir -p "$d/out"; cp "$work/padread" "$work/padread-other" "$d/"; : > "$d/calls.log"
  if [ "$(PATH=$fake:$PATH command -v ssh)" != "$fake/ssh" ]; then echo "i2-fake-test: the fake ssh is not first on PATH; stopped" >&2; exit 2; fi
  out=$(PATH=$fake:$PATH FAKE_DIR=$d FAKE_CASE=$name FAKE_HOLDER=$holder OSX360_DESK_SH=$fake/desk.sh \
        XBOX_TEST_OUT=$d/out I2_MD5=$fixture_md5 I2_RUN_TIMEOUT=2 timeout 120 "$runner" "$mode" 2>&1)
  rc=$?
  sleep 0.2   # the runner's tee
  [ -f "$(ls -d "$d"/out/i2-*/run.txt 2>/dev/null | head -1)" ] && out="$out
$(cat "$d"/out/i2-*/run.txt)"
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
  [ -n "${I2_FAKE_SHOW:-}" ] && printf '%s\n' "$out" | awk '!seen[$0]++' | sed 's/^/    | /'
  if [ -z "$bad" ]; then passed=$((passed + 1)); echo "case $name: PASS (exit $rc, $(wc -l < "$d/calls.log") ssh calls)"
  else echo "case $name: FAIL:$bad"; printf '%s\n' "$out" | sed 's/^/    | /' | tail -25; fi
done
echo "i2-fake-test: $passed of $total cases passed"
[ "$passed" = "$total" ]
