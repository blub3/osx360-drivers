#!/bin/bash
# xbox-slot.sh: the stats thread's next slot on the Xbox (LOG.md, task 4: criteria S0 to S13).
# Prepared 2026-12-06; run only by the stats thread while it holds the Xbox. No restart, no boot
# stick, nothing loaded, nothing sent to the system controller (the registry is only read).
#
#   xbox-slot.sh start           S1 to S10 (about 3 minutes), then S11: prints the hour's end time
#                                first, starts XenonStats with `open`, and leaves a recorder on the
#                                Xbox that writes `ps` of it every 5 minutes. Then it returns.
#   xbox-slot.sh shot            S12: a screen capture, after the owner has clicked the status item.
#   xbox-slot.sh recheck         S5, S7 to S10 once more, inside the hour.
#   xbox-slot.sh finish [--early]  S13, at or after the end time (--early: before it; S11 then fails):
#                                the hour's readings judged, XenonStats quit, health after.
#
# S0: every command refuses (exit 1) unless `desk.sh check stats` passes, before it contacts any
# machine. Output: tools/stats/build/xbox-slot-<time>-<host>/ on this PC (outside git); results.txt
# holds one line per criterion. The release stays with the thread (`desk.sh release stats ...`).
#
# Environment:
#   XS_SLOT_HOST=g5   a trial against the G5, for the script's own test: no claim and no health
#                     check (both are the Xbox's), the remote folders in ~/osx360-build/stats/,
#                     and no screen capture (10.5 gives none over SSH).
#   XS_SLOT_HOUR, XS_SLOT_STEP   the hour and the recorder's step, in seconds (3600 and 300).
#   XS_SLOT_DESK, XS_SLOT_HEALTH the desk script and xbox-health.sh, if not found by themselves.
set -u
export LC_ALL=C   # decimal points, not commas, in every awk and printf

HERE=$(cd "$(dirname "$0")" && pwd)
HOST=${XS_SLOT_HOST:-xbox}
HOUR=${XS_SLOT_HOUR:-3600}
STEP=${XS_SLOT_STEP:-300}
SSH="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
SCP="scp -q -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
BUILD_APP=osx360-build/stats/src/build/XenonStats.app     # on the G5, from g5-build.sh
DOMAIN=io.github.blub3.osx360.XenonStats

case $HOST in
  xbox) APPDIR=osx360-stats;                  R_TMP=/tmp/osx360-stats-slot ;;
  g5)   APPDIR=osx360-build/stats/slot-trial; R_TMP=osx360-build/stats/slot-trial/tmp ;;
  *)    echo "xbox-slot: XS_SLOT_HOST is xbox or g5" >&2; exit 1 ;;
esac
X=$APPDIR/XenonStats.app/Contents/MacOS/XenonStats          # relative to the remote home

die() { echo "xbox-slot: $*" >&2; exit 1; }
find_up() {   # the first $1 in this folder or one above it
  local d=$HERE
  while [ "$d" != / ]; do [ -e "$d/$1" ] && { echo "$d/$1"; return 0; }; d=$(dirname "$d"); done
  return 1
}
DESK=${XS_SLOT_DESK:-$(find_up coordination/xbox/desk.sh)}
HEALTH=${XS_SLOT_HEALTH:-$(find_up osx360-drivers/tools/host/xbox-health.sh)}

# S0: the claim, before anything else.
need_claim() {
  [ "$HOST" = xbox ] || return 0
  [ -n "$DESK" ] && [ -x "$DESK" ] || die "refused: the desk (coordination/xbox/desk.sh) was not found"
  "$DESK" check stats || die "refused: the stats thread does not hold the Xbox (desk.sh claim stats \"...\" first)"
}

say() { echo "$*" | tee -a "$OUT/slot.txt"; }
result() { printf '%s %s: %s\n' "$1" "$2" "$3" | tee -a "$OUT/slot.txt" "$OUT/results.txt"; }
r() { $SSH -n "$HOST" "$@"; }                       # one remote command
remote() { $SSH "$HOST" bash -s -- "$@"; }          # a remote script on stdin, with arguments
within() { awk -v a="$1" -v b="$2" -v d="$3" 'BEGIN { x = a - b; if (x < 0) x = -x; exit !(x <= d) }'; }
num() { [ -n "$1" ] && [ -z "$(printf '%s' "$1" | tr -d '0-9.')" ]; }
clock() { date '+%H:%M:%S'; }

# --- start --------------------------------------------------------------------------------------

cmd_start() {
  local crashes=none want got n f

  need_claim
  [ "$HOST" != xbox ] || [ -x "${HEALTH:-}" ] || die "xbox-health.sh not found (XS_SLOT_HEALTH)"
  mkdir -p "$HERE/build" || die "no build folder"
  OUT=$HERE/build/xbox-slot-$(date +%Y%m%d-%H%M%S)-$HOST
  mkdir "$OUT" || die "cannot make $OUT"
  ln -sfn "$(basename "$OUT")" "$HERE/build/xbox-slot-latest-$HOST"
  : > "$OUT/results.txt"
  say "XenonStats slot on $HOST, start $(date '+%Y-%m-%d %H:%M:%S') (this PC's clock); output $OUT"

  # S2, S1: the state, health before.
  if [ "$HOST" = xbox ]; then
    "$DESK" state stats > "$OUT/state.txt" 2>&1
    result S2 RECORDED "$(cat "$OUT/state.txt")"
    "$HEALTH" --no-gpu-suite "$OUT/health-before.txt" > /dev/null 2>&1
    crashes=$(sed -n 's/^crash logs: //p' "$OUT/health-before.txt")
    if grep -qx 'HEALTH PASS' "$OUT/health-before.txt"; then
      result S1 PASS "health before, $(clock); crash logs $crashes"
    else
      result S1 FAIL "$(tail -1 "$OUT/health-before.txt"); the slot stops here"
      exit 1
    fi
  else
    result S1 SKIPPED "trial on $HOST: health is the Xbox's"
    result S2 SKIPPED "trial on $HOST"
  fi

  # S3: the build.
  n=$(r "ps -axc -o command | grep -c '^XenonStats\$'")
  [ "$n" = 0 ] || { result S3 FAIL "XenonStats runs on $HOST ($n); quit it first"; exit 1; }
  $SCP -r "g5:$BUILD_APP" "$OUT/" || { result S3 FAIL "no bundle on the G5 ($BUILD_APP)"; exit 1; }
  want=$(md5sum < "$OUT/XenonStats.app/Contents/MacOS/XenonStats" | cut -d' ' -f1)
  r "mkdir -p $APPDIR $R_TMP && rm -rf $APPDIR/XenonStats.app" || { result S3 FAIL "remote folders"; exit 1; }
  tar -C "$OUT" -cf - XenonStats.app | $SSH "$HOST" "tar -C $APPDIR -xf -" || { result S3 FAIL "copy to $HOST"; exit 1; }
  got=$(r "md5 -q $X")
  if [ "$want" = "$got" ]; then result S3 PASS "executable $got in ~/$APPDIR"; else result S3 FAIL "G5 $want, $HOST $got"; exit 1; fi
  printf 'HOST=%s\nCRASHES=%s\nMD5=%s\n' "$HOST" "$crashes" "$got" > "$OUT/slot.env"

  check_cpu_mem
  check_menu
  check_net
  check_disk
  start_hour
}

# S4: --sample beside top over the same 5 s, vm_stat right after.
check_cpu_mem() {
  local line busy ticks running top_busy ps a b c d free spec vw va vi vf ok=1 why=""

  remote "$X" "$R_TMP" > "$OUT/s4.txt" 2>&1 <<'EOF'
cd || exit 1
"$1" --sample --interval 5 --count 1 > "$2/s4-sample.txt" 2>&1 &
top -l 2 -s 5 > "$2/s4-top.txt" 2>&1
wait
vm_stat > "$2/s4-vmstat.txt"
cat "$2/s4-sample.txt"; echo "== top"; grep 'CPU usage' "$2/s4-top.txt"; echo "== vm_stat"; cat "$2/s4-vmstat.txt"
EOF
  line=$(grep ' cpu ' "$OUT/s4.txt" | head -1)
  busy=$(printf '%s' "$line" | sed -n 's/.* cpu ok \([0-9.]*\)% .*/\1/p')
  ticks=$(printf '%s' "$line" | sed -n 's/.*; \([0-9]*\) ticks; \([0-9]*\) of [0-9]* running).*/\1/p')
  running=$(printf '%s' "$line" | sed -n 's/.*; [0-9]* ticks; \([0-9]*\) of [0-9]* running).*/\1/p')
  top_busy=$(grep 'CPU usage' "$OUT/s4.txt" | sed -n 2p | sed -n 's/.*CPU usage: *\([0-9.]*\)% user, *\([0-9.]*\)% sys.*/\1 \2/p' | awk '{ print $1 + $2 }')
  read -r a b c d <<< "$(printf '%s' "$line" | sed -n 's/.*(wired \([0-9]*\), active \([0-9]*\), inactive \([0-9]*\), free \([0-9]*\)).*/\1 \2 \3 \4/p')"
  ps=$(sed -n 's/.*page size of \([0-9]*\) bytes.*/\1/p' "$OUT/s4.txt")
  vmp() { awk -F: -v k="$1" '$1 == k { gsub(/[ .]/, "", $2); print $2 }' "$OUT/s4.txt"; }
  mb() { awk -v p="$1" -v s="$ps" 'BEGIN { printf "%.1f", p * s / 1048576 }'; }
  spec=$(vmp "Pages speculative"); free=$(vmp "Pages free")
  vw=$(mb "$(vmp "Pages wired down")"); va=$(mb "$(vmp "Pages active")")
  vi=$(mb "$(vmp "Pages inactive")"); vf=$(mb "$(( ${free:-0} + ${spec:-0} ))")   # 10.5 counts speculative pages as free

  if ! num "$busy" || ! num "$top_busy" || ! num "$ticks" || ! num "$ps"; then
    result S4 FAIL "a figure was not read (busy '$busy', top '$top_busy', ticks '$ticks', page size '$ps')"
    return
  fi
  within "$busy" "$top_busy" 3 || { ok=0; why="$why busy"; }
  within "$ticks" "$(( 500 * ${running:-1} ))" "$(( 50 * ${running:-1} ))" || { ok=0; why="$why ticks"; }
  within "$a" "$vw" 2 || { ok=0; why="$why wired"; }
  within "$b" "$va" 2 || { ok=0; why="$why active"; }
  within "$c" "$vi" 2 || { ok=0; why="$why inactive"; }
  within "$d" "$vf" 2 || { ok=0; why="$why free"; }
  [ $ok = 1 ] && f=PASS || f=FAIL
  result S4 $f "busy $busy against top $top_busy; $ticks ticks in 5 s, $running running; MB wired $a/$vw, active $b/$va, inactive $c/$vi, free $d/$vf${why:+ (out of limit:$why)}"
}

# S5, S9, S10: --menu between two registry reads of XenonSMC, then load, boot time, the clock.
check_menu() {
  local m title loads lav boot now up_m want_m tol node cpu gpu edram chassis fan mine mine_fan ok exp1 exp2 f

  remote "$X" "$R_TMP" "$DOMAIN" > "$OUT/s5.txt" 2>&1 <<'EOF'
cd || exit 1
smc() { ioreg -c XenonSMC -w0 | awk '/\+-o XenonSMC/ { p = 1; print; next } p && /\+-o / { exit } p'; }   # Tiger: no -r
smc > "$2/s9-ioreg1.txt" 2>&1
"$1" --menu --interval 2 > "$2/s5-menu.txt" 2>&1; echo "menu exit $?" >> "$2/s5-menu.txt"
echo "loadavg $(sysctl -n vm.loadavg)"
echo "boottime $(sysctl -n kern.boottime | tr '\n' ' ')"
echo "now $(date +%s)"
smc > "$2/s9-ioreg2.txt" 2>&1
if [ -e "Library/Preferences/$3.plist" ]; then echo "preference file: yes"; defaults read "$3"; else echo "preference file: no"; fi
echo "== menu"; cat "$2/s5-menu.txt"
echo "== ioreg1"; cat "$2/s9-ioreg1.txt"; echo "== ioreg2"; cat "$2/s9-ioreg2.txt"
EOF
  m=$OUT/s5.txt
  title=$(sed -n 's/^Menu bar: //p' "$m")

  # S5: load and uptime.
  loads=$(sed -n 's/.*running; load \([0-9.]*\), \([0-9.]*\), \([0-9.]*\)$/\1 \2 \3/p' "$m")
  lav=$(sed -n 's/^loadavg //p' "$m" | tr -d '{}')
  boot=$(sed -n 's/^boottime.*{ *sec = \([0-9]*\),.*/\1/p' "$m")
  [ -n "$boot" ] || boot=$(sed -n 's/^boottime //p' "$m" | awk '{ print $NF }' | tr -cd '0-9')
  now=$(sed -n 's/^now //p' "$m")
  up_m=$(grep '^Up ' "$m" | awk '{ x = 0; for (i = 2; i < NF; i++) { if ($(i+1) == "d") x += $i * 1440; else if ($(i+1) == "h") x += $i * 60; else if ($(i+1) == "min") x += $i } print x }')
  tol=1; grep -q '^Up .* d ' "$m" && tol=60
  ok=1
  if num "$boot" && num "$now" && num "$up_m"; then
    want_m=$(( (now - boot) / 60 ))
    within "$up_m" "$want_m" "$tol" || ok=0
  else
    ok=0; want_m=?
  fi
  set -- $loads $lav
  if [ $# = 6 ]; then
    within "$1" "$4" 0.05 && within "$2" "$5" 0.05 && within "$3" "$6" 0.05 || ok=0
  else
    ok=0
  fi
  [ $ok = 1 ] && f=PASS || f=FAIL
  result S5 $f "load $loads against vm.loadavg$lav; up $up_m min against $want_m min from kern.boottime"

  # S9: the program's path and values against the registry.
  node=no
  sed -n '/^== ioreg1$/,/^== ioreg2$/p' "$m" > "$OUT/s9-ioreg1.txt"
  sed -n '/^== ioreg2$/,$p' "$m" > "$OUT/s9-ioreg2.txt"
  grep -q '+-o XenonSMC' "$OUT/s9-ioreg1.txt" && node=yes
  key() { sed -n "s/.*\"$1\" = \([0-9]*\).*/\1/p" "$2" | head -1; }
  rounded() { [ -n "$1" ] && echo $(( ($1 + 50) / 100 )); }
  mine=$(sed -n 's/^Temperatures ([^)]*): CPU \([0-9-]*\), GPU \([0-9-]*\), eDRAM \([0-9-]*\), case \([0-9-]*\).*/\1 \2 \3 \4/p' "$m")
  mine_fan=$(sed -n 's/^Fan target: \([0-9-]*\) of 100.*/\1/p' "$m")
  if [ $node = no ]; then
    grep -q '^Temperatures: no sensor data (no XenonSMC driver on this machine)$' "$m" && f=PASS || f=FAIL
    result S9 $f "no XenonSMC node in the registry; the program: $(grep '^Temperatures' "$m")"
  elif [ -z "$(key SMCTempCPU "$OUT/s9-ioreg1.txt")$(key SMCTempCPU "$OUT/s9-ioreg2.txt")" ]; then
    f=FAIL
    grep -q "^Temperatures: no sensor data (XenonSMC's sensor poll is off)$" "$m" && \
      [ -z "$(printf '%s' "$title" | tr -d '\000-\177')" ] && f=PASS
    result S9 $f "the XenonSMC node without SMCTempCPU (poll off); the program: $(grep '^Temperatures' "$m"); menu bar \"$title\""
  else
    exp1="$(rounded "$(key SMCTempCPU "$OUT/s9-ioreg1.txt")") $(rounded "$(key SMCTempGPU "$OUT/s9-ioreg1.txt")") $(rounded "$(key SMCTempEDRAM "$OUT/s9-ioreg1.txt")") $(rounded "$(key SMCTempChassis "$OUT/s9-ioreg1.txt")")"
    exp2="$(rounded "$(key SMCTempCPU "$OUT/s9-ioreg2.txt")") $(rounded "$(key SMCTempGPU "$OUT/s9-ioreg2.txt")") $(rounded "$(key SMCTempEDRAM "$OUT/s9-ioreg2.txt")") $(rounded "$(key SMCTempChassis "$OUT/s9-ioreg2.txt")")"
    fan=$(key SMCFanTargetRaw "$OUT/s9-ioreg1.txt")
    f=FAIL
    { [ "$mine" = "$exp1" ] || [ "$mine" = "$exp2" ]; } && { [ -z "$fan" ] || [ "$mine_fan" = "$fan" ]; } && f=PASS
    result S9 $f "values in the registry (rounded) $exp1 / $exp2, fan $fan; the program $mine, fan $mine_fan"
  fi

  # S10: the text mode on this system.
  f=PASS
  grep -qx 'menu exit 0' "$m" || f=FAIL
  grep -qx 'Quit XenonStats' "$m" && grep -q '^Update every [0-9]* s >$' "$m" && grep -qx 'Show in the menu bar >' "$m" && \
    grep -q '^Network interface: .* >$' "$m" || f=FAIL
  if grep -qx 'preference file: no' "$m"; then
    [ "$(grep '^Preferences: ' "$m" | grep -o '(default)' | wc -l)" = 6 ] || f=FAIL
    result S10 $f "--menu: no preference file; $(awk '/^Preferences: /,/^Quit XenonStats$/' "$m" | grep -c .) lines from Preferences to Quit; $(grep '^Preferences: ' "$m" | cut -c1-80)..."
  else
    result S10 $f "--menu: a preference file exists (in s5.txt); $(grep '^Preferences: ' "$m")"
  fi
}

# S6: the interface, its counters against netstat, and a 20 MB transfer inside a 15 s interval.
check_net() {
  local mine theirs line cin cout nin nout t0 t1 rate before after diff f bytes

  mine=$(sed -n 's/^Network (\([a-z0-9]*\)).*/\1/p' "$OUT/s5.txt" | head -1)
  theirs=$(remote 2> /dev/null <<'EOF'
set -- $SSH_CONNECTION
ifconfig -a | awk -v ip="$3" '/^[a-z]/ { n = $1; sub(":", "", n) } ($1 == "inet" || $1 == "inet6") { a = $2; sub("%.*", "", a); if (a == ip) print n }' | head -1
EOF
  )
  remote "$X" "$R_TMP" "$mine" > "$OUT/s6-counters.txt" 2>&1 <<'EOF'
cd || exit 1
"$1" --sample --interval 2 --count 1 --interface "$3" > "$2/s6-sample.txt" 2>&1
netstat -ib > "$2/s6-netstat.txt"
cat "$2/s6-sample.txt"; echo "== netstat"; cat "$2/s6-netstat.txt"
EOF
  line=$(grep ' net ' "$OUT/s6-counters.txt" | head -1)
  read -r cin cout <<< "$(printf '%s' "$line" | sed -n 's/.* net [a-z]* [a-z0-9]* in [0-9]* B\/s out [0-9]* B\/s (counters \([0-9]*\) \([0-9]*\)).*/\1 \2/p')"
  read -r nin nout <<< "$(awk -v i="$mine" '$1 == i && $3 ~ /^<Link/ { print $(NF-4), $(NF-1) }' "$OUT/s6-counters.txt")"
  f=PASS
  [ -n "$mine" ] && [ "$mine" = "$theirs" ] || f=FAIL
  if num "$cin" && num "$nin"; then
    within "$cin" "$nin" 65536 && within "$cout" "$nout" 65536 || f=FAIL
  else
    f=FAIL
  fi
  result S6 $f "interface $mine (the SSH address is on ${theirs:-?}); counters in $cin/$nin, out $cout/$nout (program/netstat)"

  # The rate: netstat before, a 15 s interval, 20 MB sent from this PC 3 s into it, netstat after.
  remote "$X" "$R_TMP" "$mine" > "$OUT/s6-rate-start.txt" 2>&1 <<'EOF'
cd || exit 1
netstat -ib > "$2/s6-before.txt"
(trap '' HUP; exec "$1" --sample --interval 15 --count 1 --interface "$3") > "$2/s6-rate.txt" 2>&1 < /dev/null &
echo started
EOF
  t0=$(date +%s.%N); sleep 3
  head -c 20971520 /dev/urandom | $SSH "$HOST" 'cat > /dev/null'
  t1=$(date +%s.%N)
  sleep "$(awk -v a="$t0" -v b="$(date +%s.%N)" 'BEGIN { s = 17 - (b - a); print (s > 0) ? s : 0 }')"
  r "cd; netstat -ib > $R_TMP/s6-after.txt; cat $R_TMP/s6-rate.txt; echo '== before'; cat $R_TMP/s6-before.txt; echo '== after'; cat $R_TMP/s6-after.txt" > "$OUT/s6-rate.txt" 2>&1
  rate=$(sed -n 's/.* net ok [a-z0-9]* in \([0-9]*\) B\/s .*/\1/p' "$OUT/s6-rate.txt" | head -1)
  before=$(sed -n '/^== before$/,/^== after$/p' "$OUT/s6-rate.txt" | awk -v i="$mine" '$1 == i && $3 ~ /^<Link/ { print $(NF-4) }')
  after=$(sed -n '/^== after$/,$p' "$OUT/s6-rate.txt" | awk -v i="$mine" '$1 == i && $3 ~ /^<Link/ { print $(NF-4) }')
  f=FAIL; diff=?; bytes=?
  if num "$rate" && num "$before" && num "$after"; then
    diff=$(( (after - before + 4294967296) % 4294967296 ))   # the 32-bit counter may wrap
    bytes=$(( rate * 15 ))
    awk -v t="$(awk -v a="$t0" -v b="$t1" 'BEGIN { print b - a }')" 'BEGIN { exit !(t < 13) }' && \
      within "$bytes" "$diff" "$(( diff / 10 ))" && f=PASS
  fi
  result S6 $f "20 MB sent in $(awk -v a="$t0" -v b="$t1" 'BEGIN { printf "%.1f", b - a - 3 }') s: in $rate B/s x 15 s = $bytes bytes against netstat's $diff around it"
}

# S7, S8: space against df; the Statistics of the disk under / against ioreg; a 32 MB write.
check_disk() {
  local line dev free total dkb akb rst rr rw whole drv f before after wbps diff

  remote "$X" "$R_TMP" > "$OUT/s7.txt" 2>&1 <<'EOF'
cd || exit 1
"$1" --sample --interval 2 --count 1 > "$2/s7-sample.txt" 2>&1
# Tiger's ioreg has no -r, and -l stops at an object whose properties it cannot read: one class at a
# time. A whole disk's media is the object right after its driver; out come blocks for the parser.
drivers() {
  ioreg -c IOMedia -w0 | awk '/\+-o / { k++ } /"BSD Name" = "disk[0-9]+"/ { s = $0; sub(/.*"BSD Name" = "/, "", s); sub(/".*/, "", s); print k, s }' > "$1/s8-media.txt"
  ioreg -c IOBlockStorageDriver -w0 | awk '/\+-o / { k++ } /"Statistics" = / { print k, $0 }' > "$1/s8-stat.txt"
  awk 'NR == FNR { st[$1] = $0; next } { print "+-o IOBlockStorageDriver "; if (($1 - 1) in st) { x = st[$1 - 1]; sub(/^[0-9]+ /, "", x); print x } print "\"BSD Name\" = \"" $2 "\"" }' "$1/s8-stat.txt" "$1/s8-media.txt"
}
drivers "$2" > "$2/s8-ioreg.txt" 2>&1
df -k / > "$2/s7-df.txt"
cat "$2/s7-sample.txt"; echo "== df"; cat "$2/s7-df.txt"; echo "== ioreg"; cat "$2/s8-ioreg.txt"
EOF
  line=$(grep ' disk ' "$OUT/s7.txt" | head -1)
  read -r dev free total <<< "$(printf '%s' "$line" | sed -n 's/.* disk ok \([a-z0-9]*\) free \([0-9]*\) MB used [0-9]* MB of \([0-9]*\) MB;.*/\1 \2 \3/p')"
  read -r dkb akb <<< "$(sed -n '/^== df$/,/^== ioreg$/p' "$OUT/s7.txt" | awk '$NF == "/" { print $2, $4 }')"
  f=FAIL
  if num "$free" && num "$dkb"; then
    within "$total" "$(( dkb / 1024 ))" 102 && within "$free" "$(( akb / 1024 ))" 102 && f=PASS
  fi
  result S7 $f "disk $dev: total $total MB against df $(( ${dkb:-0} / 1024 )) MB, free $free MB against $(( ${akb:-0} / 1024 )) MB"

  # The drivers in ioreg: "<whole disk> <read> <write>", or "<whole disk> none".
  sed -n '/^== ioreg$/,$p' "$OUT/s7.txt" | awk '
    function out() { if (!n) return; rd = "none"; wr = "";
      if (st != "" && match(st, /"Bytes \(Read\)"=[0-9]+/)) { rd = substr(st, RSTART, RLENGTH); sub(/.*=/, "", rd) }
      if (st != "" && match(st, /"Bytes \(Write\)"=[0-9]+/)) { wr = substr(st, RSTART, RLENGTH); sub(/.*=/, "", wr) }
      print (bsd == "" ? "?" : bsd), rd, wr }
    /\+-o IO[A-Za-z]*BlockStorageDriver / { out(); n = 1; bsd = ""; st = ""; next }
    n && bsd == "" && /"BSD Name" = "/ { s = $0; sub(/.*"BSD Name" = "/, "", s); sub(/".*/, "", s); bsd = s }
    n && st == "" && /"Statistics" = / { st = $0 }
    END { out() }' > "$OUT/s8-drivers.txt"
  whole=${dev%s[0-9]*}
  drv=$(awk -v w="$whole" '$1 == w' "$OUT/s8-drivers.txt" | head -1)
  read -r rst rr rw <<< "$(printf '%s' "$line" | sed -n 's/.*; rate \([a-z]*\) read [0-9]* B\/s write [0-9]* B\/s (counters \([0-9]*\) \([0-9]*\)).*/\1 \2 \3/p')"
  if [ -z "$drv" ]; then
    result S8 FAIL "the driver of $whole was not found in ioreg (drivers: $(tr '\n' ';' < "$OUT/s8-drivers.txt"))"
    return
  fi
  set -- $drv
  if [ "$rst" = missing ]; then
    [ "$2" = none ] && f=PASS || f=FAIL
    result S8 $f "(b) $whole publishes no Statistics: the program says missing, ioreg says $2"
    return
  fi
  f=FAIL
  num "$rr" && num "$2" && within "$rr" "$2" 1048576 && within "$rw" "$3" 1048576 && f=PASS
  result S8 $f "(a) $whole publishes Statistics: counters read $rr/$2, write $rw/$3 (program/ioreg)"

  remote "$X" "$R_TMP" "$whole" > "$OUT/s8-write.txt" 2>&1 <<'EOF'
cd || exit 1
# Tiger's ioreg has no -r, and -l stops at an object whose properties it cannot read: one class at a
# time. A whole disk's media is the object right after its driver; out come blocks for the parser.
drivers() {
  ioreg -c IOMedia -w0 | awk '/\+-o / { k++ } /"BSD Name" = "disk[0-9]+"/ { s = $0; sub(/.*"BSD Name" = "/, "", s); sub(/".*/, "", s); print k, s }' > "$1/s8-media.txt"
  ioreg -c IOBlockStorageDriver -w0 | awk '/\+-o / { k++ } /"Statistics" = / { print k, $0 }' > "$1/s8-stat.txt"
  awk 'NR == FNR { st[$1] = $0; next } { print "+-o IOBlockStorageDriver "; if (($1 - 1) in st) { x = st[$1 - 1]; sub(/^[0-9]+ /, "", x); print x } print "\"BSD Name\" = \"" $2 "\"" }' "$1/s8-stat.txt" "$1/s8-media.txt"
}
stats() { drivers "$2" | awk -v w="$1" '/\+-o / { st = "" } /"Statistics" = / { st = $0 } /"BSD Name" = / { if (index($0, "\"" w "\"")) { print st; exit } }'; }
echo "before $(stats "$3" | sed -n 's/.*"Bytes (Write)"=\([0-9]*\).*/\1/p')"
"$1" --sample --interval 10 --count 1 > "$2/s8-sample.txt" 2>&1 &
sleep 2
dd if=/dev/zero of="$2/s8-write.bin" bs=1048576 count=32 2> /dev/null; sync
wait
echo "after $(stats "$3" | sed -n 's/.*"Bytes (Write)"=\([0-9]*\).*/\1/p')"
rm -f "$2/s8-write.bin"
cat "$2/s8-sample.txt"
EOF
  before=$(sed -n 's/^before //p' "$OUT/s8-write.txt"); after=$(sed -n 's/^after //p' "$OUT/s8-write.txt")
  wbps=$(sed -n 's/.*; rate ok read [0-9]* B\/s write \([0-9]*\) B\/s .*/\1/p' "$OUT/s8-write.txt" | head -1)
  f=FAIL; diff=?
  if num "$before" && num "$after" && num "$wbps"; then
    diff=$(( after - before ))
    [ "$diff" -ge 33554432 ] && within "$(( wbps * 10 ))" "$diff" "$(( diff / 10 ))" && f=PASS
  fi
  result S8 $f "(a) 32 MB written with sync: write $wbps B/s x 10 s = $(( ${wbps:-0} * 10 )) bytes against ioreg's $diff around it"
}

# S11: the end time first, then XenonStats with open, a capture, the recorder.
# (No nohup: on 10.5 it can refuse without a terminal; the jobs ignore SIGHUP themselves.)
start_hour() {
  local end pid n recpid

  end=$(( $(date +%s) + HOUR + 20 ))
  say "S11: the hour runs to $(date -d "@$end" '+%H:%M:%S') (this PC's clock; ${HOUR} s and the start); after that: $0 finish"
  r "cd; open $APPDIR/XenonStats.app" || { result S11 FAIL "open failed"; return; }
  sleep 8
  pid=$(r "ps -axc -o pid,command | awk '\$2 == \"XenonStats\" { print \$1 }'")
  n=$(printf '%s\n' "$pid" | grep -c '[0-9]')
  [ "$n" = 1 ] || { result S11 FAIL "XenonStats processes after open: $n"; return; }
  if [ "$HOST" = xbox ]; then
    r "screencapture -x $R_TMP/s11-shot.png" && $SCP "$HOST:$R_TMP/s11-shot.png" "$OUT/" && r "rm -f $R_TMP/s11-shot.png"
    crop "$OUT/s11-shot.png" "$OUT/s11-menubar.png" 0 0 1.0 24
  fi
  recpid=$(r "sh -c 'trap \"\" HUP; i=0; while [ \$i -le $(( HOUR / STEP )) ]; do date \"+%Y-%m-%d %H:%M:%S\"; ps -o pid,time,rss,vsz -p $pid | tail -1; i=\$((i + 1)); [ \$i -le $(( HOUR / STEP )) ] && sleep $STEP; done > $R_TMP/s11-hour.txt 2>&1' < /dev/null > /dev/null 2>&1 & echo \$!")
  printf 'PID=%s\nRECPID=%s\nEND=%s\n' "$pid" "$recpid" "$end" >> "$OUT/slot.env"
  say "S11: XenonStats pid $pid runs since $(clock); recorder pid $recpid, every $STEP s into $R_TMP/s11-hour.txt"
  say "S12: for the owner: click the menu bar text once to open its menu, then: $0 shot"
  say "Checks so far:"; cat "$OUT/results.txt"
}

# A crop of a capture: x0 y0 (pixels), width as a share of the picture, height in pixels.
crop() {
  [ -f "$1" ] || return 0
  python3 - "$1" "$2" "$3" "$4" "$5" "$6" <<'EOF' 2>/dev/null && rm -f "$1"
import sys
from PIL import Image
src, dst, x0, y0, share, h = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]), float(sys.argv[5]), int(sys.argv[6])
im = Image.open(src)
im.crop((x0, y0, x0 + int(im.size[0] * share), y0 + h)).save(dst)
EOF
}

# --- shot, finish -------------------------------------------------------------------------------

load_slot() {
  OUT=$HERE/build/xbox-slot-latest-$HOST
  [ -f "$OUT/slot.env" ] || die "no slot started on $HOST ($OUT)"
  OUT=$(cd "$OUT" && pwd -P)
  . "$OUT/slot.env"
}

cmd_shot() {
  local name

  need_claim
  load_slot
  [ "$HOST" = xbox ] || die "no capture over SSH on $HOST"
  name=s12-shot-$(date +%H%M%S).png
  r "screencapture -x $R_TMP/$name" && $SCP "$HOST:$R_TMP/$name" "$OUT/" && r "rm -f $R_TMP/$name" || die "capture failed"
  crop "$OUT/$name" "$OUT/${name%.png}-menu.png" 960 0 0.5 720
  result S12 RECORDED "capture at $(clock): $OUT/${name%.png}-menu.png (the right half, top 720 pixels); what it shows is written in LOG.md"
}

cmd_finish() {
  local early=${1:-} now n crashlogs f h prefs

  need_claim
  load_slot
  now=$(date +%s)
  if [ "$now" -lt "${END:-0}" ] && [ "$early" != --early ]; then
    die "the hour ends at $(date -d "@$END" '+%H:%M:%S'); now $(clock) (or: finish --early)"
  fi
  say "finish at $(clock)"

  # S11: the readings.
  r "cat $R_TMP/s11-hour.txt" > "$OUT/s11-hour.txt" 2>&1
  awk -v hour="$HOUR" '
    function secs(t,  p, k) { k = split(t, p, ":"); return (k == 3) ? p[1] * 3600 + p[2] * 60 + p[3] : p[1] * 60 + p[2] }
    /^[0-9][0-9][0-9][0-9]-/ { split($2, c, ":"); when = c[1] * 3600 + c[2] * 60 + c[3]; next }
    $1 ~ /^[0-9]+$/ && NF == 4 { k++; t[k] = secs($2); rss[k] = $3; at[k] = when; if ($3 > max) max = $3; next }
    { gone++ }
    END {
      if (k < 2) { print "FAIL fewer than 2 readings"; exit }
      used = t[k] - t[1]; span = at[k] - at[1]; if (span < 0) span += 86400
      share = (span > 0) ? 100 * used / span : 0
      ok = (max <= 8192) && (rss[k] - rss[2] <= 256) && (share <= 0.20) && (gone == 0) && (span >= hour - 30)
      printf "%s %d readings over %d s; resident %d KB at 0, %d KB at the second, %d KB at the end, at most %d KB; own time %.2f s = %.3f %%%s\n",
        ok ? "PASS" : "FAIL", k, span, rss[1], rss[2], rss[k], max, used, share, gone ? "; the program was gone in " gone " readings" : ""
    }' "$OUT/s11-hour.txt" > "$OUT/s11-judged.txt"
  f=$(cut -d' ' -f1 "$OUT/s11-judged.txt")
  result S11 "${f:-FAIL}" "$(cut -d' ' -f2- "$OUT/s11-judged.txt")"

  # S13: quit, nothing left running, no crash log, health after, the temporary folder removed.
  r "kill -TERM $PID 2> /dev/null; ps -o command -p ${RECPID:-0} | grep -q osx360 && kill ${RECPID:-0}"
  sleep 5
  n=$(r "ps -axc -o command | grep -c '^XenonStats\$'")
  crashlogs=$(r "ls ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter 2> /dev/null | grep -c -i xenonstats")
  prefs=$(r "if [ -e Library/Preferences/$DOMAIN.plist ]; then echo present; defaults read $DOMAIN | tr '\n' ' '; else echo none; fi")
  r "rm -rf $R_TMP"
  f=PASS
  [ "$n" = 0 ] && [ "$crashlogs" = 0 ] || f=FAIL
  if [ "$HOST" = xbox ]; then
    "$HEALTH" --no-gpu-suite --crashes "$CRASHES" "$OUT/health-after.txt" > /dev/null 2>&1
    grep -qx 'HEALTH PASS' "$OUT/health-after.txt" && h="HEALTH PASS" || { h="$(tail -1 "$OUT/health-after.txt")"; f=FAIL; }
  else
    h="health skipped (trial on $HOST)"
  fi
  result S13 $f "XenonStats processes after quit $n, its crash logs $crashlogs; $h; preference file: $prefs; $R_TMP removed; ~/$APPDIR/XenonStats.app ($MD5) stays"
  say "All results:"; cat "$OUT/results.txt"
  if [ "$HOST" = xbox ]; then
    say "Release: desk.sh release stats \"XenonStats quit; ~/osx360-stats/XenonStats.app ($MD5) stays; nothing loaded, no restart\""
  fi
  ! grep -q ' FAIL: ' "$OUT/results.txt"   # exit 0 only when no criterion failed
}

# The checks S5, S7 to S10 once more, inside the hour (the running program is not touched).
cmd_recheck() {
  need_claim
  load_slot
  say "recheck at $(clock)"
  check_menu
  check_disk
}

case ${1:-} in
  start)  cmd_start ;;
  recheck) cmd_recheck ;;
  shot)   cmd_shot ;;
  finish) cmd_finish "${2:-}" ;;
  *)      sed -n '2,22p' "$0" | sed 's/^# \{0,1\}//'; exit 2 ;;
esac
