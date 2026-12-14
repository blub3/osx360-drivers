#!/bin/bash
# i1-fake-test.sh: runs i1-run.sh in 13 cases behind a fake ssh and a fake desk. Neither the Xbox nor the G5 is
# contacted: the fake ssh is first on PATH (checked before each case) and answers from stubs; the fake desk answers
# holder, check and state. Each case names the runner's exit code, lines it must print and the calls it must (or must
# not) make; the fake ssh treats -n as the real one does (no input), so a copy sent with -n arrives empty.
#
#   i1-fake-test.sh            all cases; exit 0 when every case passes
#   i1-fake-test.sh CASE...    only these
#   I1_FAKE_SHOW=1 i1-fake-test.sh ...   also print what the runner printed
set -u
here=$(cd "$(dirname "$0")" && pwd)
runner=${I1_RUNNER:-$here/i1-run.sh}   # another runner only to show that the cases catch a fault
work=$(mktemp -d) || exit 2
trap 'rm -rf "$work"' EXIT
fake=$work/bin
mkdir -p "$fake"

# The fixture that stands for usbdesc, and a wrong one for the G5 case.
printf 'fake usbdesc for i1-fake-test\n' > "$work/usbdesc"
printf 'another build\n' > "$work/usbdesc-other"
fixture_md5=$(md5sum < "$work/usbdesc" | cut -d' ' -f1)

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
  echo "interfaces 0"
  echo "user clients 1"
  echo "crash logs 3"
  if has syslog-unreadable; then echo "system.log unreadable"; else echo "system.log lines 500"; fi
  echo "usbdesc processes 0"
}

if [ "$host" = g5 ]; then
  case $cmd in
    "cat osx360-build/input/usbdesc") if has g5-md5; then cat "$FAKE_DIR/usbdesc-other"; else cat "$FAKE_DIR/usbdesc"; fi; exit 0 ;;
  esac
  echo "UNEXPECTED g5: $first" >> "$FAKE_DIR/calls.log"; exit 97
fi

case $first in
  "# i1:state") state before; exit 0 ;;
  "# i1:after")
    state after
    if ! has syslog-unreadable; then
      if has usb-log; then echo "new usb lines 1"; echo "  log: Dec 14 21:00:01 <host> kernel[0]: USBF: an error"; else echo "new usb lines 0"; fi
    fi
    exit 0 ;;
  "# i1:kexts") echo "kexts looked at: 412"; exit 0 ;;
  "# i1:copy")
    if has copy-bad; then cat > /dev/null; echo 00000000000000000000000000000000; else md5sum | cut -d' ' -f1; fi
    exit 0 ;;
  "# i1:run")
    if has hang; then sleep 10; exit 0; fi
    echo "usbdesc: 045e:02aa; read only: no open, no configuration, no device request, no strings"
    echo "step: find the device in the I/O Registry"
    echo "device 1:"
    echo "device 045e:02aa release 0x0330 class 255 subclass 255 protocol 255 speed full address 2 location 0x05400000 bus power 500 mA configurations 1"
    if has walk-fail; then
      echo "walk: bad descriptor at offset 9 (length 0, 20 bytes left)"
      echo "check: walk -1 bytes against wTotalLength 29: FAIL"
      echo "usbdesc: done, 1 device, exit 2"; echo "usbdesc time 0.031 s"; echo "usbdesc exit 2"
    else
      echo "walk: 29 bytes; 1 interface, 2 endpoint and 0 other descriptors"
      echo "check: walk 29 bytes = wTotalLength 29: ok"
      echo "usbdesc: done, 1 device, exit 0"; echo "usbdesc time 0.031 s"; echo "usbdesc exit 0"
    fi
    exit 0 ;;
  "# i1:hang") echo "still running: pid 4242 state U"; echo "usbdesc processes after the look 0"; exit 0 ;;
  "# i1:clean") echo "clean: removed"; exit 0 ;;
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
  "pass|--go|input|0|+I1 PASS|+C1 PASS|+C4 PASS|+C5 PASS|calls:first=# i1:copy=1|calls:n=0 first=# i1:copy=1|calls:first=# i1:run=1|calls:first=# i1:clean=1|calls:first=say=1|calls:first=# i1:kexts=1|+kexts looked at: 412|calls:UNEXPECTED=0"
  "dry|--dry|input|0|+--go would run|+# i1:run|calls:host==0"
  "not-holder|--go|gpu|1|+refused|calls:host==0"
  "g5-md5|--go|input|1|+I1 NOT RUN: md5 differs from the pinned build|calls:host=xbox=0"
  "no-device|--go|input|1|+I1 NOT RUN: 0 devices|calls:first=# i1:copy=0|calls:first=# i1:run=0"
  "copy-bad|--go|input|1|+I1 NOT RUN: the copy's md5 differs|calls:first=# i1:run=0|calls:first=# i1:clean=1|calls:first=say=1"
  "claim-lost|--go|input|1|+I1 NOT RUN: the claim is gone|calls:first=# i1:run=0|calls:first=# i1:clean=1"
  "hang|--go|input|1|+HANG: no answer in 2 s|+C1 FAIL|+I1 FAIL|calls:first=# i1:hang=1|calls:first=# i1:clean=1|calls:first=say=1"
  "walk-fail|--go|input|1|+C1 FAIL|+C2 FAIL|+I1 FAIL|-I1 PASS"
  "node-changed|--go|input|1|+C3 FAIL|+DIFFERENT|+I1 FAIL"
  "usb-log|--go|input|1|+C4 FAIL: new system.log lines with usb: 1|+I1 FAIL"
  "syslog-unreadable|--go|input|0|+C4 NOT JUDGED|+I1 PASS"
  "health-fail|--go|input|1|+HEALTH FAIL: Dock not running|+C5 FAIL|+I1 FAIL"
)

want=" $* "
total=0; passed=0
for c in "${CASES[@]}"; do
  IFS='|' read -r -a f <<< "$c"
  name=${f[0]} mode=${f[1]} holder=${f[2]} code=${f[3]}
  [ $# -gt 0 ] && case $want in *" $name "*) ;; *) continue ;; esac
  total=$((total + 1))
  d=$work/$name; mkdir -p "$d/out"; cp "$work/usbdesc" "$work/usbdesc-other" "$d/"; : > "$d/calls.log"
  if [ "$(PATH=$fake:$PATH command -v ssh)" != "$fake/ssh" ]; then echo "i1-fake-test: the fake ssh is not first on PATH; stopped" >&2; exit 2; fi
  out=$(PATH=$fake:$PATH FAKE_DIR=$d FAKE_CASE=$name FAKE_HOLDER=$holder OSX360_DESK_SH=$fake/desk.sh \
        XBOX_TEST_OUT=$d/out I1_MD5=$fixture_md5 I1_RUN_TIMEOUT=2 timeout 120 "$runner" "$mode" 2>&1)
  rc=$?
  sleep 0.2   # the runner's tee
  [ -f "$(ls -d "$d"/out/i1-*/run.txt 2>/dev/null | head -1)" ] && out="$out
$(cat "$d"/out/i1-*/run.txt)"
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
  [ -n "${I1_FAKE_SHOW:-}" ] && printf '%s\n' "$out" | awk '!seen[$0]++' | sed 's/^/    | /'
  if [ -z "$bad" ]; then passed=$((passed + 1)); echo "case $name: PASS (exit $rc, $(wc -l < "$d/calls.log") ssh calls)"
  else echo "case $name: FAIL:$bad"; printf '%s\n' "$out" | sed 's/^/    | /' | tail -25; fi
done
echo "i1-fake-test: $passed of $total cases passed"
[ "$passed" = "$total" ]
