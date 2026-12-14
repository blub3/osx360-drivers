#!/bin/bash
# i2-run.sh: the `input` thread's step I2 on the Xbox (docs/input-controller-study.md sections 7 and 7.1; the queue's
# row I2). `padread` opens the console's receiver for the wireless pads (045e:02aa), sets its configuration (the first
# write to it under Tiger), reads the pad slots for I2_SECONDS while the owner uses a pad, and puts everything back;
# the device's state in the I/O Registry is taken before and after, then the health check runs.
#
#   i2-run.sh --dry            print what --go would do; contacts neither the Xbox nor the G5
#   i2-run.sh --go             the row; refused unless the `input` thread holds the Xbox (`desk.sh check input`)
#   i2-run.sh --print NAME     print one remote script (state, kexts, copy, run, after, hang, clean)
#
# Steps of --go:
#   0  the desk; padread fetched from the G5 (~/osx360-build/input/padread), its md5 pinned (I2_MD5)
#   1  before: as I1 (the device's node, its interfaces, the user clients, crash logs, system.log's length), and the
#      kexts whose plists name vendor 1118 (recorded)
#   2  padread copied to /tmp/osx360-input on the Xbox (ssh without -n), its md5 checked there
#   3  a line for the owner, then padread I2_SECONDS (180) under `timeout` (I2_SECONDS + 60 here), 5 s later or at
#      I2_START_AT (seconds since 1970), a time told to the owner beforehand
#   4  after: as 1, and system.log's new lines that contain "usb"
#   5  /tmp/osx360-input removed; tools/host/xbox-health.sh --no-gpu-suite --crashes N
#   6  the criteria, written before the run (the queue's row I2):
#      C1  padread exits 0; its own state check after equals before ("state after: interfaces N (before N)"), so
#          every put-back step returned ok
#      C2  at least one join (08 80) on a slot; the time of the first is recorded
#      C3  on the slot with reports: all 15 named buttons seen ("buttons 15 of 15")
#      C4  on that slot: each of the four stick axes reached -30000 or less and 30000 or more; both triggers 255
#      C5  a leave (08 00) on that slot after its join (the pad switched off)
#      C6  the device's node, its number of interfaces and the user clients the same before and after, no padread
#          process left; no new system.log line with "usb" (that part not judged when system.log cannot be read)
#      C7  /tmp/osx360-input removed, the crash-log count unchanged, HEALTH PASS
#   I2 PASS: C1 to C7. Recorded, not judged: the LED command's result and the owner's words on the pad's quadrant,
#   the kind of start (the owner's: Aurora or the eject button), the packet counts per slot.
#   Exit 0 PASS, 1 FAIL or not run, 2 usage or setup.
#
# If padread gives no answer in I2_SECONDS + 60 s: the host's timeout ends ssh, which ends padread's reading (SIGHUP
# or SIGPIPE) and starts its put-back; the hang step looks, waits up to 20 s for that, and only then sends one
# `killall -9`. The clean step and the health check still run; the row is FAIL; no second run, no SetConfiguration
# from anything else: a configuration left set stays until the next restart, in a sitting (study section 7.1).
#
# What it changes on the Xbox: the receiver is configured for the length of the reading and unconfigured after it;
# /tmp/osx360-input/padread for the length of the row. Nothing is sent to the system controller.
#
# Output: ${XBOX_TEST_OUT:-$HOME/xbox-test-logs}/i2-<date>-<time>/ (run.txt, padread.txt, health.txt). Every line
# with "serial" in it is dropped, on the Xbox and here; the Xbox's host and account names become <host> and <user>.
#
# Test without the Xbox: XenonInput/tools/i2-fake-test.sh (a fake ssh and a fake desk).
set -u

VID=${I2_VID:-1118}   # 0x045e
PID=${I2_PID:-682}    # 0x02aa
MD5=${I2_MD5:-1760de03315c1025645196b3d2c58e7a}   # padread as built on the G5 on 2026-12-14
SECONDS_READ=${I2_SECONDS:-180}
RUN_TIMEOUT=${I2_RUN_TIMEOUT:-$(( SECONDS_READ + 60 ))}
DIR=${I2_DIR:-/tmp/osx360-input}   # another folder only for a rehearsal elsewhere

# --- the remote scripts (one ssh call each; the first line names the step) -------------------------------------
RED='h=$(hostname -s 2>/dev/null); u=$(id -un 2>/dev/null)
red() { awk -v h="$h" -v u="$u" '"'"'{ if (length(h) >= 3) gsub(h, "<host>"); if (length(u) >= 3) gsub(u, "<user>"); print }'"'"' | grep -v -i serial; }'

state_script() {
  cat <<EOF
# i2:state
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
echo "padread processes \$(ps -axc -o command | grep -c '^padread\$')"
EOF
}

# The kexts whose plists name vendor 1118 (Microsoft): one of them could take an interface once I2 configures the
# receiver. Recorded, not judged.
kexts_script() {
  cat <<'EOF'
# i2:kexts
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
# i2:copy
mkdir -p $DIR && cat > $DIR/padread && chmod 755 $DIR/padread && md5 -q $DIR/padread
EOF
}

run_script() {
  printf '# i2:run\ncd %s || exit 9\n' "$DIR"
  printf './padread %d\necho "padread exit $?"\n' "$SECONDS_READ"
}

# $1: system.log's length before (a number, or empty when it could not be read)
after_script() {
  local from
  state_script | sed 's/^# i2:state$/# i2:after/'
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
# i2:hang
ps -axc -o pid,stat,command | awk '$3 == "padread" { print "still running: pid " $1 " state " $2 }'
i=0
while [ $i -lt 20 ] && [ "$(ps -axc -o command | grep -c '^padread$')" -gt 0 ]; do sleep 1; i=$((i + 1)); done
n=$(ps -axc -o command | grep -c '^padread$')
echo "padread processes after $i s: $n"
if [ "$n" -gt 0 ]; then killall -9 padread 2>&1; sleep 2; fi
echo "padread processes after the look $(ps -axc -o command | grep -c '^padread$')"
EOF
}

clean_script() {
  cat <<EOF
# i2:clean
rm -f $DIR/padread; rmdir $DIR 2>/dev/null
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
  root=$(git -C "$(dirname "$0")" rev-parse --show-toplevel 2>/dev/null) || { echo "i2-run: not in the repository" >&2; return 2; }
  desk=${OSX360_DESK_SH:-}
  if [ -z "$desk" ]; then
    for d in "$root/../coordination/xbox/desk.sh" "$root/../../coordination/xbox/desk.sh"; do
      [ -x "$d" ] && { desk=$d; break; }
    done
  fi
  [ -n "$desk" ] && [ -x "$desk" ] || { echo "i2-run: desk.sh not found (set OSX360_DESK_SH)" >&2; return 2; }
  local health_src=$root/tools/host/xbox-health.sh
  [ -f "$health_src" ] || { echo "i2-run: $health_src missing" >&2; return 2; }

  if [ "$mode" = --dry ]; then
    local h
    h=$("$desk" holder 2>/dev/null) || h=""
    echo "i2-run --dry: the Xbox and the G5 are not contacted"
    echo "desk: ${h:-free}${h:+ holds the Xbox}; --go would $([ "$h" = input ] && echo run || echo "be refused (input does not hold the Xbox)")"
    echo "device ${VID}:${PID} (0x$(printf %04x "$VID"):0x$(printf %04x "$PID")); padread md5 $MD5; reading ${SECONDS_READ} s; run timeout ${RUN_TIMEOUT} s"
    echo "output: ${XBOX_TEST_OUT:-$HOME/xbox-test-logs}/i2-<date>-<time>/"
    echo "0 ssh -n g5 'cat osx360-build/input/padread' > OUT/padread (md5 checked)"
    echo "1 ssh -n xbox:"; state_script | sed 's/^/    /'
    echo "1b ssh -n xbox (recorded, not judged):"; kexts_script | sed 's/^/    /'
    echo "2 ssh xbox (stdin: OUT/padread, no -n):"; copy_script | sed 's/^/    /'
    echo "3 a line for the owner, 5 s, then timeout $RUN_TIMEOUT ssh -n xbox:"; run_script | sed 's/^/    /'
    echo "  if no answer: ssh -n xbox:"; hang_script | sed 's/^/    /'
    echo "4 ssh -n xbox (N = system.log's length from step 1):"; after_script N | sed 's/^/    /'
    echo "5 ssh -n xbox:"; clean_script | sed 's/^/    /'
    echo "  then: xbox-health.sh --no-gpu-suite --crashes <count from step 1> OUT/health.txt"
    return 0
  fi

  # --go
  "$desk" check input || { echo "i2-run: refused: the input thread does not hold the Xbox" >&2; return 1; }
  local out=${XBOX_TEST_OUT:-$HOME/xbox-test-logs}/i2-$(date +%Y%m%d-%H%M%S)
  mkdir -p "$out" || return 2
  cp "$health_src" "$out/xbox-health.sh" || return 2
  exec > >(tee -a "$out/run.txt") 2>&1
  local t0; t0=$(date +%s)
  echo "i2-run --go $(date '+%Y-%m-%d %H:%M:%S'); output $out"
  "$desk" state input 2>&1 | sed 's/^/desk state: /'

  echo "## 0 padread from the G5"
  if ! X 60 -n g5 'cat osx360-build/input/padread' > "$out/padread"; then
    echo "I2 NOT RUN: padread could not be fetched from the G5"; return 1
  fi
  local got; got=$(md5of "$out/padread")
  echo "padread md5 $got (pinned $MD5), $(wc -c < "$out/padread") bytes"
  [ "$got" = "$MD5" ] || { echo "I2 NOT RUN: md5 differs from the pinned build"; return 1; }

  echo "## 1 before"
  local before; before=$(X 60 -n xbox "$(state_script)" 2>&1 | grep -v -i serial)
  printf '%s\n' "$before"
  local nodes_b; nodes_b=$(printf '%s\n' "$before" | grep -c '^node:')
  if [ "$nodes_b" != 1 ]; then
    echo "I2 NOT RUN: $nodes_b devices ${VID}:${PID} in the USB plane before (1 expected)"; return 1
  fi
  local crash_b log_b
  crash_b=$(printf '%s\n' "$before" | val 'crash logs')
  log_b=$(printf '%s\n' "$before" | val 'system.log lines')
  case "$crash_b" in ''|*[!0-9]*) echo "I2 NOT RUN: crash-log count not read"; return 1 ;; esac
  echo "## 1b kexts that name vendor 1118 (recorded, not judged)"
  X 60 -n xbox "$(kexts_script)" 2>&1 | grep -v -i serial

  echo "## 2 copy"
  local copied
  copied=$(X 60 xbox "$(copy_script)" < "$out/padread" 2>&1 | tail -1)
  echo "md5 on the Xbox: $copied"
  local verdict="" note=""
  if [ "$copied" != "$MD5" ]; then
    echo "I2 NOT RUN: the copy's md5 differs"
    verdict="NOT RUN"
  fi

  local runout="" rrc=0 hung=0
  if [ -z "$verdict" ]; then
    "$desk" check input || { echo "I2 NOT RUN: the claim is gone"; verdict="NOT RUN"; }
  fi
  if [ -z "$verdict" ]; then
    # I2_START_AT (seconds since 1970): start then, for a time told to the owner beforehand; else 5 s from now.
    local wait=5
    [ -n "${I2_START_AT:-}" ] && wait=$(( I2_START_AT - $(date +%s) ))
    echo "## 3 run: padread reads ${SECONDS_READ} s from $(date -d "@$(( $(date +%s) + (wait > 0 ? wait : 0) ))" '+%H:%M:%S') (${wait} s from now)"
    echo "OWNER: switch the pad on; press up, down, left, right, start, back, left stick, right stick, LB, RB, A, B, X, Y,"
    echo "OWNER: then the Xbox button briefly; move both sticks to all four edges; pull both triggers fully; switch the pad off"
    if [ "$wait" -gt 0 ]; then sleep "$wait"; else echo "the start time passed $(( -wait )) s ago: starting now"; fi
    echo "## 3 run ($(date '+%H:%M:%S'))"
    runout=$(X "$RUN_TIMEOUT" -n xbox "$(run_script)" 2>&1 | grep -v -i serial; exit "${PIPESTATUS[0]}")
    rrc=$?
    printf '%s\n' "$runout" > "$out/padread.txt"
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
    echo "C7 clean: $clean; health exit $hrc"
    echo "I2 NOT RUN ($(( $(date +%s) - t0 )) s)"
    return 1
  fi
  local c1 c2 c3 c4 c5 c6 c7 ex st slot j1 line
  ex=$(printf '%s\n' "$runout" | val 'padread exit')
  st=$(printf '%s\n' "$runout" | grep '^state after: ' | head -1)
  if [ "$hung" = 0 ] && [ "$ex" = 0 ] && printf '%s\n' "$st" | grep -q '^state after: interfaces \([0-9-]*\) (before \1)$'; then
    c1=PASS; else c1=FAIL; fi
  echo "C1 $c1: padread exit ${ex:-none}; ${st:-no state line}$([ "$hung" = 1 ] && echo "; no answer in $RUN_TIMEOUT s")"

  j1=$(printf '%s\n' "$runout" | grep -m1 -E '^ *[0-9.]+ slot [0-9] join ')
  if [ -n "$j1" ]; then c2=PASS; else c2=FAIL; fi
  echo "C2 $c2: joins $(printf '%s\n' "$runout" | grep -c -E '^ *[0-9.]+ slot [0-9] join '); first: ${j1:-none}"

  # The slot with the most reports carries C3 to C5.
  slot=$(printf '%s\n' "$runout" | sed -n 's/^summary slot \([0-9]\) interface .* reports \([0-9]*\) .*/\2 \1/p' | sort -n | tail -1 | cut -d' ' -f2)
  line=""
  [ -n "$slot" ] && line=$(printf '%s\n' "$runout" | grep "^summary slot $slot: buttons ")
  if printf '%s\n' "$line" | grep -q 'buttons 15 of 15 '; then c3=PASS; else c3=FAIL; fi
  echo "C3 $c3: ${line:-no reports}"
  if [ -n "$line" ] && printf '%s\n' "$line" | awk '{
      if (!match($0, /lt max [0-9]+ rt max [0-9]+/)) exit 1
      split(substr($0, RSTART, RLENGTH), t, " "); if (t[3] != 255 || t[6] != 255) exit 1
      n = split($0, w, /[ ;.]+/); ok = 0
      for (i = 1; i <= n; i++) if (w[i] ~ /^-?[0-9]+$/ && w[i-1] ~ /^(x|y)$/) { lo = w[i] + 0; hi = w[i+1] + 0; if (lo > -30000 || hi < 30000) exit 1; ok++ }
      exit !(ok == 4) }'; then c4=PASS; else c4=FAIL; fi
  echo "C4 $c4: each stick axis to -30000 and 30000, both triggers 255 (the summary line above)"
  if [ -n "$slot" ] && printf '%s\n' "$runout" | awk -v s="$slot" '$2 == "slot" && $3 == s && $4 == "join" { j = 1 } $2 == "slot" && $3 == s && $4 == "leave" && j { l = 1 } END { exit !l }'; then
    c5=PASS; else c5=FAIL; fi
  echo "C5 $c5: a leave after the join on slot ${slot:-?}"

  local nb na ib ia ub ua pa newusb
  nb=$(printf '%s\n' "$before" | grep '^node:'); na=$(printf '%s\n' "$after" | grep '^node:')
  ib=$(printf '%s\n' "$before" | val interfaces); ia=$(printf '%s\n' "$after" | val interfaces)
  ub=$(printf '%s\n' "$before" | val 'user clients'); ua=$(printf '%s\n' "$after" | val 'user clients')
  pa=$(printf '%s\n' "$after" | val 'padread processes')
  newusb=$(printf '%s\n' "$after" | val 'new usb lines')
  if [ -n "$na" ] && [ "$nb" = "$na" ] && [ -n "$ia" ] && [ "$ib" = "$ia" ] && [ -n "$ua" ] && [ "$ub" = "$ua" ] && [ "$pa" = 0 ] &&
     { [ -z "$log_b" ] || [ -z "$newusb" ] || [ "$newusb" = 0 ]; }; then c6=PASS; else c6=FAIL; fi
  [ -z "$log_b" ] || [ -z "$newusb" ] && note=" (system.log not read: that part not judged)"
  echo "C6 $c6: node before/after $([ "$nb" = "$na" ] && echo same || echo "DIFFERENT (before:${nb#node:} / after:${na#node:})"); interfaces $ib / ${ia:-?}; user clients $ub / ${ua:-?}; padread processes after ${pa:-?}; new usb lines ${newusb:-?}$note"

  if [ "$clean" = "clean: removed" ] && [ "$hrc" = 0 ]; then c7=PASS; else c7=FAIL; fi
  echo "C7 $c7: $clean; health exit $hrc ($(tail -1 "$out/health.txt" 2>/dev/null))"
  echo "recorded: $(printf '%s\n' "$runout" | grep -c 'LED command: ') LED command results: $(printf '%s\n' "$runout" | sed -n 's/.*LED command: \(0x[0-9a-f]*\)$/\1/p' | tr '\n' ' ')"

  local secs_all=$(( $(date +%s) - t0 ))
  if [ $c1 = PASS ] && [ $c2 = PASS ] && [ $c3 = PASS ] && [ $c4 = PASS ] && [ $c5 = PASS ] && [ $c6 = PASS ] && [ $c7 = PASS ]; then
    echo "I2 PASS (${secs_all} s; $(date '+%H:%M:%S'))"; return 0
  fi
  echo "I2 FAIL (${secs_all} s; $(date '+%H:%M:%S'))$([ "$c2" = FAIL ] && echo ": no join (decision D5's question)")"; return 1
}

main "$@"; exit $?
