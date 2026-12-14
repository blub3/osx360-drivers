#!/bin/bash
# i1-run.sh: the `input` thread's step I1 on the Xbox (docs/input-controller-study.md section 7; the queue's row I1).
# `usbdesc` reads the descriptors of the console's receiver for the wireless pads, 045e:02aa, read only; the device's
# state in the I/O Registry is taken before and after, then the health check runs.
#
#   i1-run.sh --dry            print what --go would do; contacts neither the Xbox nor the G5
#   i1-run.sh --go             the row; refused unless the `input` thread holds the Xbox (`desk.sh check input`)
#   i1-run.sh --print NAME     print one remote script (state, copy, run, after, hang, clean), for a check elsewhere
#
# Steps of --go:
#   0  the desk; usbdesc fetched from the G5 (~/osx360-build/input/usbdesc), its md5 pinned (I1_MD5)
#   1  before: the system, the device's node in the USB plane (address, location, sessionID), its interfaces,
#      the user clients of USB devices, the crash-log count, system.log's length; and (recorded, not judged) the
#      kexts whose plists name vendor 1118, any of which could take an interface once I2 configures the receiver
#   2  usbdesc copied to /tmp/osx360-input on the Xbox (ssh without -n: the file is its input), its md5 checked there
#   3  usbdesc run once (its own watchdog: 10 s; ssh under `timeout` here: I1_RUN_TIMEOUT, 30 s), timed on the Xbox
#   4  after: as 1, and system.log's new lines that contain "usb"
#   5  /tmp/osx360-input removed; tools/host/xbox-health.sh --no-gpu-suite --crashes N
#   6  the criteria, written before the run (the queue's row I1):
#      C1  usbdesc exits 0 and takes at most I1_MAX_SECONDS (5) on the Xbox
#      C2  one device; every configuration walked to its wTotalLength ("check: ... ok" once per configuration)
#      C3  the device's node (USB address, locationID, sessionID) the same before and after; its interfaces the same
#          number before and after (0 expected: another number is reported); the user clients the same number; no
#          usbdesc process left
#      C4  no new line in system.log with "usb" in it (not judged when system.log cannot be read)
#      C5  /tmp/osx360-input removed, the crash-log count unchanged, HEALTH PASS
#   I1 PASS: C1, C2, C3, C5 pass and C4 passes or is not judged. Exit 0 PASS, 1 FAIL or not run, 2 usage or setup.
#
# If usbdesc gives no answer: the host's timeout ends ssh; one look at whether usbdesc still runs, one `killall -9`
# if it does, a second look; the clean step and the health check still run; the row is FAIL. No second run.
#
# What it changes on the Xbox: /tmp/osx360-input/usbdesc for the length of the row (removed in step 5). usbdesc does
# not open the device, set or read its configuration or send a device request (XenonInput/tools/usbdesc.c).
#
# Output: ${XBOX_TEST_OUT:-$HOME/xbox-test-logs}/i1-<date>-<time>/ (run.txt, usbdesc.txt, health.txt). Every line
# with "serial" in it is dropped, on the Xbox and here; the Xbox's host and account names become <host> and <user>.
#
# Test without the Xbox: XenonInput/tools/i1-fake-test.sh (a fake ssh and a fake desk).
set -u

VID=${I1_VID:-1118}   # 0x045e
PID=${I1_PID:-682}    # 0x02aa
MD5=${I1_MD5:-4d98c43159b540657e7ac5127ffca156}   # usbdesc as built on the G5 on 2026-12-14
RUN_TIMEOUT=${I1_RUN_TIMEOUT:-30}
MAX_SECONDS=${I1_MAX_SECONDS:-5}
DIR=${I1_DIR:-/tmp/osx360-input}   # another folder only for a rehearsal elsewhere

# --- the remote scripts (one ssh call each; the first line names the step) -------------------------------------
RED='h=$(hostname -s 2>/dev/null); u=$(id -un 2>/dev/null)
red() { awk -v h="$h" -v u="$u" '"'"'{ if (length(h) >= 3) gsub(h, "<host>"); if (length(u) >= 3) gsub(u, "<user>"); print }'"'"' | grep -v -i serial; }'

state_script() {
  cat <<EOF
# i1:state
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
ioreg -c IOUSBInterface -l -w0 | awk -v V=$VID -v P=$PID '
  function flush() { if (c == "IOUSBInterface" && v == V && p == P) n++ }
  /\+-o / { flush(); c = ""; v = -1; p = -1; if (match(\$0, /<class [A-Za-z0-9_]+/)) c = substr(\$0, RSTART + 7, RLENGTH - 7) }
  /"idVendor" = / { v = \$NF + 0 }
  /"idProduct" = / { p = \$NF + 0 }
  END { flush(); print "interfaces " n + 0 }'
ioreg -c IOUSBDeviceUserClient -w0 | awk '/\+-o / && /<class IOUSBDeviceUserClient/ { n++ } END { print "user clients " n + 0 }'
echo "crash logs \$(ls ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter 2>/dev/null | grep -c crash)"
if [ -r /var/log/system.log ]; then echo "system.log lines \$(wc -l < /var/log/system.log | tr -d ' ')"; else echo "system.log unreadable"; fi
echo "usbdesc processes \$(ps -axc -o command | grep -c '^usbdesc\$')"
EOF
}

# The kexts whose plists name vendor 1118 (Microsoft): one of them could take an interface once I2 configures the
# receiver. Recorded, not judged.
kexts_script() {
  cat <<'EOF'
# i1:kexts
for f in /System/Library/Extensions/*.kext/Contents/Info.plist /System/Library/Extensions/*.kext/Contents/PlugIns/*.kext/Contents/Info.plist /Library/Extensions/*.kext/Contents/Info.plist; do
  [ -f "$f" ] || continue
  grep -q '<integer>1118</integer>' "$f" || continue
  k=${f%/Contents/Info.plist}; k=${k##*/}
  if grep -q '<integer>682</integer>' "$f"; then echo "kext naming vendor 1118 and product 682: $k"; else echo "kext naming vendor 1118: $k"; fi
done
echo "kexts looked at: $(ls -d /System/Library/Extensions/*.kext /System/Library/Extensions/*.kext/Contents/PlugIns/*.kext /Library/Extensions/*.kext 2>/dev/null | wc -l | tr -d ' ')"
EOF
}

copy_script() {
  cat <<EOF
# i1:copy
mkdir -p $DIR && cat > $DIR/usbdesc && chmod 755 $DIR/usbdesc && md5 -q $DIR/usbdesc
EOF
}

run_script() {
  printf '# i1:run\ncd %s || exit 9\n' "$DIR"
  printf "TIMEFORMAT='usbdesc time %%R s'\n"
  printf '{ time ./usbdesc 0x%04x 0x%04x; rc=$?; } 2>&1\necho "usbdesc exit $rc"\n' "$VID" "$PID"
}

# $1: system.log's length before (a number, or empty when it could not be read)
after_script() {
  local from
  state_script | sed 's/^# i1:state$/# i1:after/'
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

hang_script() {
  cat <<'EOF'
# i1:hang
ps -axc -o pid,stat,command | awk '$3 == "usbdesc" { print "still running: pid " $1 " state " $2 }'
n=$(ps -axc -o command | grep -c '^usbdesc$')
if [ "$n" -gt 0 ]; then killall -9 usbdesc 2>&1; sleep 2; fi
echo "usbdesc processes after the look $(ps -axc -o command | grep -c '^usbdesc$')"
EOF
}

clean_script() {
  cat <<EOF
# i1:clean
rm -f $DIR/usbdesc; rmdir $DIR 2>/dev/null
if [ -e $DIR ]; then echo "clean: $DIR left"; else echo "clean: removed"; fi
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
        state) state_script ;; kexts) kexts_script ;; copy) copy_script ;; run) run_script ;; after) after_script "${3:-100}" ;;
        hang) hang_script ;; clean) clean_script ;;
        *) echo "usage: $0 --print state|kexts|copy|run|after [LINES]|hang|clean" >&2; return 2 ;;
      esac
      return 0 ;;
    *) echo "usage: $0 --dry | --go | --print NAME" >&2; return 2 ;;
  esac

  local root desk d
  root=$(git -C "$(dirname "$0")" rev-parse --show-toplevel 2>/dev/null) || { echo "i1-run: not in the repository" >&2; return 2; }
  desk=${OSX360_DESK_SH:-}
  if [ -z "$desk" ]; then
    for d in "$root/../coordination/xbox/desk.sh" "$root/../../coordination/xbox/desk.sh"; do
      [ -x "$d" ] && { desk=$d; break; }
    done
  fi
  [ -n "$desk" ] && [ -x "$desk" ] || { echo "i1-run: desk.sh not found (set OSX360_DESK_SH)" >&2; return 2; }
  local health_src=$root/tools/host/xbox-health.sh
  [ -f "$health_src" ] || { echo "i1-run: $health_src missing" >&2; return 2; }

  if [ "$mode" = --dry ]; then
    local h
    h=$("$desk" holder 2>/dev/null) || h=""
    echo "i1-run --dry: the Xbox and the G5 are not contacted"
    echo "desk: ${h:-free}${h:+ holds the Xbox}; --go would $([ "$h" = input ] && echo run || echo "be refused (input does not hold the Xbox)")"
    echo "device ${VID}:${PID} (0x$(printf %04x "$VID"):0x$(printf %04x "$PID")); usbdesc md5 $MD5; run timeout ${RUN_TIMEOUT} s; C1 at most ${MAX_SECONDS} s"
    echo "output: ${XBOX_TEST_OUT:-$HOME/xbox-test-logs}/i1-<date>-<time>/"
    echo "0 ssh -n g5 'cat osx360-build/input/usbdesc' > OUT/usbdesc (md5 checked)"
    echo "1 ssh -n xbox:"; state_script | sed 's/^/    /'
    echo "1b ssh -n xbox (recorded, not judged):"; kexts_script | sed 's/^/    /'
    echo "2 ssh xbox (stdin: OUT/usbdesc, no -n):"; copy_script | sed 's/^/    /'
    echo "3 timeout $RUN_TIMEOUT ssh -n xbox:"; run_script | sed 's/^/    /'
    echo "  if no answer: ssh -n xbox:"; hang_script | sed 's/^/    /'
    echo "4 ssh -n xbox (N = system.log's length from step 1):"; after_script N | sed 's/^/    /'
    echo "5 ssh -n xbox:"; clean_script | sed 's/^/    /'
    echo "  then: xbox-health.sh --no-gpu-suite --crashes <count from step 1> OUT/health.txt"
    return 0
  fi

  # --go
  "$desk" check input || { echo "i1-run: refused: the input thread does not hold the Xbox" >&2; return 1; }
  local out=${XBOX_TEST_OUT:-$HOME/xbox-test-logs}/i1-$(date +%Y%m%d-%H%M%S)
  mkdir -p "$out" || return 2
  cp "$health_src" "$out/xbox-health.sh" || return 2
  exec > >(tee -a "$out/run.txt") 2>&1
  local t0; t0=$(date +%s)
  echo "i1-run --go $(date '+%Y-%m-%d %H:%M:%S'); output $out"
  "$desk" state input 2>&1 | sed 's/^/desk state: /'

  echo "## 0 usbdesc from the G5"
  if ! X 60 -n g5 'cat osx360-build/input/usbdesc' > "$out/usbdesc"; then
    echo "I1 NOT RUN: usbdesc could not be fetched from the G5"; return 1
  fi
  local got; got=$(md5of "$out/usbdesc")
  echo "usbdesc md5 $got (pinned $MD5), $(wc -c < "$out/usbdesc") bytes"
  [ "$got" = "$MD5" ] || { echo "I1 NOT RUN: md5 differs from the pinned build"; return 1; }

  echo "## 1 before"
  local before; before=$(X 60 -n xbox "$(state_script)" 2>&1 | grep -v -i serial)
  printf '%s\n' "$before"
  local nodes_b; nodes_b=$(printf '%s\n' "$before" | grep -c '^node:')
  if [ "$nodes_b" != 1 ]; then
    echo "I1 NOT RUN: $nodes_b devices ${VID}:${PID} in the USB plane before (1 expected)"; return 1
  fi
  local crash_b log_b
  crash_b=$(printf '%s\n' "$before" | val 'crash logs')
  log_b=$(printf '%s\n' "$before" | val 'system.log lines')
  case "$crash_b" in ''|*[!0-9]*) echo "I1 NOT RUN: crash-log count not read"; return 1 ;; esac
  echo "## 1b kexts that name vendor 1118 (recorded, not judged)"
  X 60 -n xbox "$(kexts_script)" 2>&1 | grep -v -i serial

  echo "## 2 copy"
  local copied
  copied=$(X 60 xbox "$(copy_script)" < "$out/usbdesc" 2>&1 | tail -1)
  echo "md5 on the Xbox: $copied"
  local verdict="" note=""
  if [ "$copied" != "$MD5" ]; then
    echo "I1 NOT RUN: the copy's md5 differs"
    verdict="NOT RUN"
  fi

  local runout="" rrc=0 hung=0
  if [ -z "$verdict" ]; then
    "$desk" check input || { echo "I1 NOT RUN: the claim is gone"; verdict="NOT RUN"; }
  fi
  if [ -z "$verdict" ]; then
    echo "## 3 run ($(date '+%H:%M:%S'))"
    runout=$(X "$RUN_TIMEOUT" -n xbox "$(run_script)" 2>&1 | grep -v -i serial; exit "${PIPESTATUS[0]}")
    rrc=$?
    printf '%s\n' "$runout" > "$out/usbdesc.txt"
    printf '%s\n' "$runout"
    if [ "$rrc" = 124 ]; then
      hung=1
      echo "HANG: no answer in $RUN_TIMEOUT s ($(date '+%H:%M:%S'))"
      X 60 -n xbox "$(hang_script)" 2>&1 | grep -v -i serial
    fi
  fi

  local after=""
  if [ -z "$verdict" ]; then
    echo "## 4 after"
    after=$(X 60 -n xbox "$(after_script "$log_b")" 2>&1 | grep -v -i serial)
    printf '%s\n' "$after"
  fi

  echo "## 5 clean and health"
  local clean; clean=$(X 60 -n xbox "$(clean_script)" 2>&1 | tail -1)
  echo "$clean"
  bash "$out/xbox-health.sh" --no-gpu-suite --crashes "$crash_b" "$out/health.txt"
  local hrc=$?

  echo "## 6 criteria"
  if [ "$verdict" = "NOT RUN" ]; then
    echo "C5 clean: $clean; health exit $hrc"
    echo "I1 NOT RUN ($(( $(date +%s) - t0 )) s)"
    return 1
  fi
  local c1 c2 c3 c4 c5 secs ex ncfg nok nfail ndev
  ex=$(printf '%s\n' "$runout" | val 'usbdesc exit')
  secs=$(printf '%s\n' "$runout" | sed -n 's/^usbdesc time \([0-9.]*\) s$/\1/p' | head -1)
  if [ "$hung" = 0 ] && [ "$ex" = 0 ] && [ -n "$secs" ] && awk -v s="$secs" -v m="$MAX_SECONDS" 'BEGIN { exit !(s <= m) }'; then
    c1=PASS; else c1=FAIL; fi
  echo "C1 $c1: exit ${ex:-none}, ${secs:-?} s on the Xbox (at most $MAX_SECONDS)$([ "$hung" = 1 ] && echo ", no answer in $RUN_TIMEOUT s")"

  ndev=$(printf '%s\n' "$runout" | grep -c '^device [0-9]*:$')
  ncfg=$(printf '%s\n' "$runout" | sed -n 's/^device .* configurations \([0-9]*\)$/\1/p' | head -1)
  nok=$(printf '%s\n' "$runout" | grep -c '^check: walk .*: ok$')
  nfail=$(printf '%s\n' "$runout" | grep -c '^check: .*FAIL$')
  if [ "$ndev" = 1 ] && [ -n "$ncfg" ] && [ "$ncfg" -ge 1 ] && [ "$nok" = "$ncfg" ] && [ "$nfail" = 0 ]; then
    c2=PASS; else c2=FAIL; fi
  echo "C2 $c2: devices $ndev, configurations ${ncfg:-?}, walks ok $nok, walks failed $nfail"

  local nb na ib ia ub ua pa
  nb=$(printf '%s\n' "$before" | grep '^node:'); na=$(printf '%s\n' "$after" | grep '^node:')
  ib=$(printf '%s\n' "$before" | val interfaces); ia=$(printf '%s\n' "$after" | val interfaces)
  ub=$(printf '%s\n' "$before" | val 'user clients'); ua=$(printf '%s\n' "$after" | val 'user clients')
  pa=$(printf '%s\n' "$after" | val 'usbdesc processes')
  if [ -n "$na" ] && [ "$nb" = "$na" ] && [ -n "$ia" ] && [ "$ib" = "$ia" ] && [ -n "$ua" ] && [ "$ub" = "$ua" ] && [ "$pa" = 0 ]; then
    c3=PASS; else c3=FAIL; fi
  echo "C3 $c3: node before/after $([ "$nb" = "$na" ] && echo same || echo "DIFFERENT (before:${nb#node:} / after:${na#node:})"); interfaces $ib / ${ia:-?}$([ "$ib" != 0 ] && echo " (0 expected)"); user clients $ub / ${ua:-?}; usbdesc processes after ${pa:-?}"

  local newusb; newusb=$(printf '%s\n' "$after" | val 'new usb lines')
  if [ -z "$log_b" ] || [ -z "$newusb" ]; then c4="NOT JUDGED"; note=" (system.log not read)"
  elif [ "$newusb" = 0 ]; then c4=PASS; else c4=FAIL; fi
  echo "C4 $c4: new system.log lines with usb: ${newusb:-?}$note"

  if [ "$clean" = "clean: removed" ] && [ "$hrc" = 0 ]; then c5=PASS; else c5=FAIL; fi
  echo "C5 $c5: $clean; health exit $hrc ($(tail -1 "$out/health.txt" 2>/dev/null))"

  local secs_all=$(( $(date +%s) - t0 ))
  if [ $c1 = PASS ] && [ $c2 = PASS ] && [ $c3 = PASS ] && [ $c5 = PASS ] && [ "$c4" != FAIL ]; then
    echo "I1 PASS (${secs_all} s; $(date '+%H:%M:%S'))"; return 0
  fi
  echo "I1 FAIL (${secs_all} s; $(date '+%H:%M:%S'))"; return 1
}

main "$@"; exit $?
