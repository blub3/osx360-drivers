#!/bin/bash
# xbox-temps.sh: XenonStats' temperature lines on a boot with XenonSMC's sensor poll on
# (LOG.md, 2026-12-07, task 5: criteria T0 to T9). Run only by the stats thread while it holds the
# Xbox. Looks (ioreg, kextstat, ps, md5) and the thread's own program only: no restart, no boot
# stick, nothing loaded, nothing sent to the system controller (its values are read from the
# registry, where XenonSMC publishes them).
#
#   xbox-temps.sh check [--leave]   T1 to T9, about 6 minutes. --leave: XenonStats stays running in
#                                   the menu bar at the end (only on the lead's word, for the owner).
#   xbox-temps.sh judge DIR         T3, T5, T6, T7 again from a run's files in DIR; contacts no
#                                   machine and needs no claim.
#
# T0: `check` refuses (exit 1) unless `desk.sh check stats` passes, before it contacts any machine.
# T2 stops before anything is copied or started unless the XenonSMC node shows the poll on;
# T3 stops there too if the driver's values are not sound.
# Output: tools/stats/build/xbox-temps-<time>-<host>/ on this PC (outside git); results.txt holds
# one line per criterion. Exit 0 only when no criterion failed. The release stays with the thread.
#
# Environment:
#   XS_TEMPS_HOST=g5   a trial against the G5, for the script's own test: no XenonSMC there, so the
#                      no-driver path; no claim, no health, no capture; remote folders in
#                      ~/osx360-build/stats/temps-trial/.
#   XS_TEMPS_COUNT     T7's lines (12).
#   XS_TEMPS_DESK, XS_TEMPS_HEALTH   the desk script and xbox-health.sh, if not found by themselves.
set -u
export LC_ALL=C   # decimal points and bytes, the same in every awk and sed

HERE=$(cd "$(dirname "$0")" && pwd)
HOST=${XS_TEMPS_HOST:-xbox}
COUNT=${XS_TEMPS_COUNT:-12}
TRIES=6
SSH="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
SCP="scp -q -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
BUILD_APP=osx360-build/stats/src/build/XenonStats.app     # on the G5, from g5-build.sh
DEG=$(printf '\302\260')                                  # the degree sign in UTF-8

case $HOST in
  xbox) APPDIR=osx360-stats;                   R_TMP=/tmp/osx360-stats-temps ;;
  g5)   APPDIR=osx360-build/stats/temps-trial; R_TMP=osx360-build/stats/temps-trial/tmp ;;
  *)    echo "xbox-temps: XS_TEMPS_HOST is xbox or g5" >&2; exit 1 ;;
esac
X=$APPDIR/XenonStats.app/Contents/MacOS/XenonStats          # relative to the remote home

die() { echo "xbox-temps: $*" >&2; exit 1; }
find_up() {   # the first $1 in this folder or one above it
  local d=$HERE
  while [ "$d" != / ]; do [ -e "$d/$1" ] && { echo "$d/$1"; return 0; }; d=$(dirname "$d"); done
  return 1
}
DESK=${XS_TEMPS_DESK:-$(find_up coordination/xbox/desk.sh)}
HEALTH=${XS_TEMPS_HEALTH:-$(find_up osx360-drivers/tools/host/xbox-health.sh)}

# T0: the claim, before anything else.
need_claim() {
  [ "$HOST" = xbox ] || return 0
  [ -n "$DESK" ] && [ -x "$DESK" ] || die "refused: the desk (coordination/xbox/desk.sh) was not found"
  "$DESK" check stats || die "refused: the stats thread does not hold the Xbox (desk.sh claim stats \"...\" first)"
}

say() { echo "$*" | tee -a "$OUT/temps.txt"; }
result() { printf '%s %s: %s\n' "$1" "$2" "$3" | tee -a "$OUT/temps.txt" "$OUT/results.txt"; }
r() { $SSH -n "$HOST" "$@"; }                       # one remote command
remote() { $SSH "$HOST" bash -s -- "$@"; }          # a remote script on stdin, with arguments
clock() { date '+%H:%M:%S'; }

# --- reading the files (no machine) -------------------------------------------------------------

# The lines of one part "== NAME" of a remote output.
part() { awk -v s="== $1" '$0 == s { p = 1; next } /^== / { p = 0 } p' "$2"; }

# An ioreg block of the XenonSMC node on stdin: "node cpu gpu edram chassis fan replies seconds
# requests failures", each "-" when absent; node is "yes" or "no".
regvals() {
  awk '/\+-o XenonSMC/ { node = 1 }
       /"SMC[A-Za-z]*" = [0-9]/ { k = $0; sub(/^[^"]*"/, "", k); sub(/".*$/, "", k)
                                  v = $0; sub(/^[^=]*= /, "", v); val[k] = v + 0; has[k] = 1 }
       function g(k) { return (k in has) ? val[k] : "-" }
       END { print (node ? "yes" : "no"), g("SMCTempCPU"), g("SMCTempGPU"), g("SMCTempEDRAM"), g("SMCTempChassis"),
                   g("SMCFanTargetRaw"), g("SMCSensorReplies"), g("SMCSensorSeconds"), g("SMCSensorRequests"),
                   g("SMCSensorWriteFailures") }'
}

# The text mode's --sample lines on stdin: "status reason cpu gpu edram chassis fan replies age every"
# per line (from "; smc ok reason 0 centi 6472 6093 5645 3750 fan 27 replies 32 age 0 every 10; title").
sampvals() {
  awk '{ i = index($0, "; smc "); if (i == 0) next; s = substr($0, i + 6); j = index(s, "; title"); if (j == 0) next
         n = split(substr(s, 1, j - 1), f, " "); if (n != 16) next
         print f[1], f[3], f[5], f[6], f[7], f[8], f[10], f[12], f[14], f[16] }'
}

rounded() { echo $(( ($1 + 50) / 100 )); }
in_range() { [ "$1" != - ] && [ "$1" -ge 2000 ] && [ "$1" -le 9500 ]; }   # 20.00 to 95.00 degrees

# T3: two reads SPAN seconds apart.
judge_t3() {
  local f=PASS a b lo hi grow k
  read -r -a a <<< "$(part a "$1/t3.txt" | regvals)"
  read -r -a b <<< "$(part b "$1/t3.txt" | regvals)"
  if [ "${a[6]}" = - ] || [ "${b[6]}" = - ] || [ "${a[7]}" = - ]; then
    result T3 FAIL "no SMCSensorReplies or SMCSensorSeconds (${a[*]} / ${b[*]})"; return
  fi
  lo=$(( 25 / a[7] )); hi=$(( lo + 1 )); grow=$(( b[6] - a[6] ))
  [ "$grow" -ge "$lo" ] && [ "$grow" -le "$hi" ] || f=FAIL
  [ "${a[9]}" = "${b[9]}" ] || f=FAIL
  for k in 1 2 3 4; do in_range "${a[$k]}" && in_range "${b[$k]}" || f=FAIL; done
  [ "${a[5]}" != - ] && [ "${a[5]}" -le 100 ] && [ "${b[5]}" != - ] && [ "${b[5]}" -le 100 ] || f=FAIL
  result T3 $f "replies ${a[6]} -> ${b[6]} in 25 s (+$grow, want $lo to $hi at ${a[7]} s); write failures ${a[9]} -> ${b[9]}; hundredths ${a[1]} ${a[2]} ${a[3]} ${a[4]} / ${b[1]} ${b[2]} ${b[3]} ${b[4]}; fan ${a[5]} / ${b[5]}"
}

# The first try of T5 or T6 whose two reads show the same SMCSensorReplies: its number, or nothing.
stable_try() {
  local i a b
  for i in $(seq 1 $TRIES); do
    grep -qx "== try $i a" "$1" || break
    a=$(part "try $i a" "$1" | regvals); b=$(part "try $i b" "$1" | regvals)
    [ "$(echo "$a" | cut -d' ' -f7)" = "$(echo "$b" | cut -d' ' -f7)" ] && { echo "$i"; return; }
  done
}

# T5: the sample line against the read, exactly.
judge_t5() {
  local f=FAIL i a p
  i=$(stable_try "$1/t5.txt")
  [ -n "$i" ] || { result T5 FAIL "no try without a new value in between ($TRIES tries)"; return; }
  read -r -a a <<< "$(part "try $i a" "$1/t5.txt" | regvals)"
  read -r -a p <<< "$(part "try $i program" "$1/t5.txt" | sampvals | tail -1)"
  if [ "${a[0]}" = no ]; then
    [ "${p[0]:-}" = missing ] && [ "${p[1]:-}" = 1 ] && f=PASS
    result T5 $f "try $i: no XenonSMC node; the program: smc ${p[0]:-?} reason ${p[1]:-?}"
    return
  fi
  [ "${p[0]:-}" = ok ] && [ "${p[1]:-}" = 0 ] && [ "${p[2]:-}" = "${a[1]}" ] && [ "${p[3]:-}" = "${a[2]}" ] && \
    [ "${p[4]:-}" = "${a[3]}" ] && [ "${p[5]:-}" = "${a[4]}" ] && [ "${p[6]:-}" = "${a[5]}" ] && \
    [ "${p[7]:-}" = "${a[6]}" ] && [ "${p[9]:-}" = "${a[7]}" ] && f=PASS
  result T5 $f "try $i: ioreg hundredths ${a[1]} ${a[2]} ${a[3]} ${a[4]} fan ${a[5]} replies ${a[6]} every ${a[7]}; the program: smc ${p[0]:-?} reason ${p[1]:-?} ${p[2]:-?} ${p[3]:-?} ${p[4]:-?} ${p[5]:-?} fan ${p[6]:-?} replies ${p[7]:-?} every ${p[9]:-?}"
}

# T6: the menu's lines against the read, rounded half up.
judge_t6() {
  local f=FAIL i a m want mine fan title
  i=$(stable_try "$1/t6.txt")
  [ -n "$i" ] || { result T6 FAIL "no try without a new value in between ($TRIES tries)"; return; }
  read -r -a a <<< "$(part "try $i a" "$1/t6.txt" | regvals)"
  m=$(part "try $i program" "$1/t6.txt")
  title=$(printf '%s\n' "$m" | sed -n 's/^Menu bar: //p')
  if [ "${a[0]}" = no ]; then
    printf '%s\n' "$m" | grep -qx 'Temperatures: no sensor data (no XenonSMC driver on this machine)' && \
      printf '%s\n' "$m" | grep -qx 'Fan target: --' && [ "${title#*$DEG}" = "$title" ] && f=PASS
    result T6 $f "try $i: no XenonSMC node; the program: $(printf '%s\n' "$m" | grep '^Temperatures'); menu bar \"$title\""
    return
  fi
  want="$(rounded "${a[1]}") $(rounded "${a[2]}") $(rounded "${a[3]}") $(rounded "${a[4]}")"
  mine=$(printf '%s\n' "$m" | sed -n 's/^Temperatures ([^)]*): CPU \([0-9]*\), GPU \([0-9]*\), eDRAM \([0-9]*\), case \([0-9]*\)$/\1 \2 \3 \4/p')
  fan=$(printf '%s\n' "$m" | sed -n 's/^Fan target: \([0-9]*\) of 100 (the controller.s own value); last reply \([0-9]*\) s ago, poll every \([0-9]*\) s$/\1 \2 \3/p')
  set -- $fan
  [ "$mine" = "$want" ] && [ $# = 3 ] && [ "$1" = "${a[5]}" ] && [ "$2" -le 3 ] && [ "$3" = "${a[7]}" ] && \
    [ "${title%  $(rounded "${a[1]}")$DEG}" != "$title" ] && \
    ! printf '%s\n' "$m" | grep -q -e 'no sensor data' -e 'poll is off' -e '(stale)' && f=PASS
  result T6 $f "try $i: ioreg rounded $want, fan ${a[5]}, every ${a[7]}; the program: $mine, fan/age/every ${fan:-?}; menu bar \"$title\""
}

# T7: the program follows the poll over COUNT lines, 10 s apart.
judge_t7() {
  local f=PASS a b lines n first last bad
  read -r -a a <<< "$(part a "$1/t7.txt" | regvals)"
  read -r -a b <<< "$(part b "$1/t7.txt" | regvals)"
  lines=$(part program "$1/t7.txt" | sampvals)
  n=$(printf '%s\n' "$lines" | grep -c .)
  if [ "${a[0]}" = no ]; then
    bad=$(printf '%s\n' "$lines" | awk '$1 != "missing" || $2 != 1' | grep -c .)
    [ "$n" = "$COUNT" ] && [ "$bad" = 0 ] || f=FAIL
    result T7 $f "no XenonSMC node; $n lines, $bad not \"missing, no driver\""
    return
  fi
  bad=$(printf '%s\n' "$lines" | awk -v want="$COUNT" '
    { k++; if ($1 != "ok" || $2 != 0) e = e " line " k " smc " $1 " reason " $2
      if ($9 > 21) e = e " line " k " age " $9
      if (k > 1 && $8 < r) e = e " line " k " replies fell"
      for (s = 3; s <= 6; s++) { if ($s < 2000 || $s > 9500) e = e " line " k " value " $s
                                 if (k > 1 && ($s - v[s] > 500 || v[s] - $s > 500)) e = e " line " k " step " v[s] "->" $s
                                 if (k > 1 && $s != v[s]) moved = 1; v[s] = $s }
      r = $8 }
    END { if (k != want) e = e " " k " lines"; if (!moved) e = e " no value moved"; print e }')
  first=$(printf '%s\n' "$lines" | head -1 | cut -d' ' -f8); last=$(printf '%s\n' "$lines" | tail -1 | cut -d' ' -f8)
  [ -z "$bad" ] || f=FAIL
  if [ -n "$first" ] && [ -n "$last" ] && [ "${a[6]}" != - ] && [ "${b[6]}" != - ]; then
    [ $(( last - first )) -ge 10 ] && [ $(( last - first )) -le 12 ] || f=FAIL
    [ "$last" -ge "${a[6]}" ] && [ "$last" -le "${b[6]}" ] || f=FAIL
    [ $(( b[6] - a[6] )) -ge 11 ] && [ $(( b[6] - a[6] )) -le 13 ] || f=FAIL
  else
    f=FAIL
  fi
  result T7 $f "$n lines; replies in the program ${first:-?} -> ${last:-?} (+$(( ${last:-0} - ${first:-0} ))), in ioreg ${a[6]} -> ${b[6]}; CPU hundredths $(printf '%s\n' "$lines" | cut -d' ' -f3 | sort -n | sed -n '1p;$p' | tr '\n' ' ')(min, max); largest age $(printf '%s\n' "$lines" | cut -d' ' -f9 | sort -n | tail -1) s${bad:+; problems:$bad}"
}

judge_all() { judge_t5 "$1"; judge_t6 "$1"; judge_t7 "$1"; }

# --- check ---------------------------------------------------------------------------------------

# The remote part of T5 and T6: tries until a try's two reads show the same SMCSensorReplies.
tries() {
  remote "$R_TMP" "$TRIES" "$X" "$@" <<'EOF'
cd || exit 1
smc() { ioreg -c XenonSMC -w0 | awk '/\+-o XenonSMC/ { p = 1; print; next } p && /\+-o / { exit } p'; }   # Tiger: no -r
rep() { grep '"SMCSensorReplies" = ' "$1"; }
R=$1; T=$2; P=$3; shift 3
i=1
while [ $i -le $T ]; do
  smc > "$R/a"; "$P" "$@" > "$R/p" 2>&1; echo "exit $?" >> "$R/p"; smc > "$R/b"
  echo "== try $i a"; cat "$R/a"; echo "== try $i program"; cat "$R/p"; echo "== try $i b"; cat "$R/b"
  [ "$(rep "$R/a")" = "$(rep "$R/b")" ] && break
  i=$((i + 1))
done
EOF
}

# The right part of a capture's top rows: share of the width from the right, height in pixels.
crop_right() {
  [ -f "$1" ] || return 0
  python3 - "$1" "$2" "$3" "$4" <<'EOF' 2>/dev/null && rm -f "$1"
import sys
from PIL import Image
src, dst, share, h = sys.argv[1], sys.argv[2], float(sys.argv[3]), int(sys.argv[4])
im = Image.open(src)
w = im.size[0]
im.crop((w - int(w * share), 0, w, h)).save(dst)
EOF
}

cmd_check() {
  local leave=${1:-} crashes=none want got n pid node f crashlogs h cpu

  need_claim
  [ "$HOST" != xbox ] || [ -x "${HEALTH:-}" ] || die "xbox-health.sh not found (XS_TEMPS_HEALTH)"
  mkdir -p "$HERE/build" || die "no build folder"
  OUT=$HERE/build/xbox-temps-$(date +%Y%m%d-%H%M%S)-$HOST
  mkdir "$OUT" || die "cannot make $OUT"
  ln -sfn "$(basename "$OUT")" "$HERE/build/xbox-temps-latest-$HOST"
  : > "$OUT/results.txt"
  say "XenonStats temperatures on $HOST, start $(date '+%Y-%m-%d %H:%M:%S') (this PC's clock); output $OUT"

  # T1: health before.
  if [ "$HOST" = xbox ]; then
    "$HEALTH" --no-gpu-suite "$OUT/health-before.txt" > /dev/null 2>&1
    crashes=$(sed -n 's/^crash logs: //p' "$OUT/health-before.txt")
    if grep -qx 'HEALTH PASS' "$OUT/health-before.txt"; then
      result T1 PASS "health before, $(clock); crash logs $crashes"
    else
      result T1 FAIL "$(tail -1 "$OUT/health-before.txt"); stopped here"; exit 1
    fi
  else
    result T1 SKIPPED "trial on $HOST: health is the Xbox's"
  fi

  # T2: the state, and the poll on.
  [ "$HOST" = xbox ] && "$DESK" state stats > "$OUT/t2-state.txt" 2>&1
  r "kextstat | grep -i xenonsmc; ioreg -c XenonSMC -w0 | awk '/\+-o XenonSMC/ { p = 1; print; next } p && /\+-o / { exit } p'" > "$OUT/t2-node.txt" 2>&1
  read -r -a node <<< "$(regvals < "$OUT/t2-node.txt")"
  if [ "${node[0]}" = yes ] && [ "${node[7]}" != - ] && [ "${node[6]}" != - ] && [ "${node[6]}" -ge 1 ]; then
    result T2 PASS "$(grep -o 'XenonSMC ([^)]*)' "$OUT/t2-node.txt" | head -1); poll every ${node[7]} s, replies ${node[6]}; state in t2-state.txt"
  elif [ "$HOST" != xbox ] && [ "${node[0]}" = no ]; then
    result T2 SKIPPED "trial on $HOST: no XenonSMC node, the no-driver path"
  else
    result T2 FAIL "not a boot with the poll on: node ${node[0]}, SMCSensorSeconds ${node[7]}, SMCSensorReplies ${node[6]}; nothing copied or started"
    exit 1
  fi

  # T3: the source.
  if [ "${node[0]}" = yes ]; then
    remote <<'EOF' > "$OUT/t3.txt" 2>&1
smc() { ioreg -c XenonSMC -w0 | awk '/\+-o XenonSMC/ { p = 1; print; next } p && /\+-o / { exit } p'; }
echo "== a"; smc; sleep 25; echo "== b"; smc
EOF
    judge_t3 "$OUT"
    grep -q '^T3 PASS' "$OUT/results.txt" || { say "stopped: the source is not sound; nothing copied or started"; exit 1; }
  else
    result T3 SKIPPED "no XenonSMC node"
  fi

  # T4: the build.
  n=$(r "ps -axc -o command | grep -c '^XenonStats\$'")
  [ "$n" = 0 ] || { result T4 FAIL "XenonStats runs on $HOST ($n); quit it first"; exit 1; }
  want=$(ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -n g5 "md5 -q $BUILD_APP/Contents/MacOS/XenonStats") || { result T4 FAIL "no bundle on the G5"; exit 1; }
  got=$(r "md5 -q $X 2> /dev/null")
  if [ "$want" != "$got" ]; then
    $SCP -r "g5:$BUILD_APP" "$OUT/" || { result T4 FAIL "copy from the G5"; exit 1; }
    r "mkdir -p $APPDIR && rm -rf $APPDIR/XenonStats.app" || { result T4 FAIL "remote folder"; exit 1; }
    tar -C "$OUT" -cf - XenonStats.app | $SSH "$HOST" "tar -C $APPDIR -xf -" || { result T4 FAIL "copy to $HOST"; exit 1; }
    rm -rf "$OUT/XenonStats.app"
    got=$(r "md5 -q $X")
  fi
  r "mkdir -p $R_TMP" || { result T4 FAIL "remote temporary folder"; exit 1; }
  [ "$want" = "$got" ] && f=PASS || f=FAIL
  result T4 $f "the G5's build $want, on $HOST $got"
  [ $f = PASS ] || exit 1

  # T5, T6, T7: the text mode against the registry.
  tries --sample --interval 1 --count 1 > "$OUT/t5.txt" 2>&1
  tries --menu --interval 2 > "$OUT/t6.txt" 2>&1
  say "T7: $COUNT lines 10 s apart, to about $(date -d "@$(( $(date +%s) + COUNT * 10 + 5 ))" '+%H:%M:%S')"
  remote "$X" "$COUNT" <<'EOF' > "$OUT/t7.txt" 2>&1
cd || exit 1
smc() { ioreg -c XenonSMC -w0 | awk '/\+-o XenonSMC/ { p = 1; print; next } p && /\+-o / { exit } p'; }
echo "== a"; smc; echo "== program"; "$1" --sample --interval 10 --count "$2"; echo "exit $?"; echo "== b"; smc
EOF
  judge_all "$OUT"

  # T8: the program itself, in the menu bar.
  r "cd; open $APPDIR/XenonStats.app" || result T8 FAIL "open failed"
  sleep 8
  pid=$(r "ps -axc -o pid,command | awk '\$2 == \"XenonStats\" { print \$1 }'")
  n=$(printf '%s\n' "$pid" | grep -c '[0-9]')
  if [ "$n" != 1 ]; then
    result T8 FAIL "XenonStats processes after open: $n"
  elif [ "$HOST" = xbox ]; then
    sleep 25
    r "screencapture -x $R_TMP/t8.png; ioreg -c XenonSMC -w0 | grep '\"SMCTemp[A-Za-z]*\" = '" > "$OUT/t8-ioreg.txt" 2>&1
    $SCP "$HOST:$R_TMP/t8.png" "$OUT/t8-full.png" && r "rm -f $R_TMP/t8.png"
    crop_right "$OUT/t8-full.png" "$OUT/t8-menubar.png" 0.5 22
    [ -f "$OUT/t8-full.png" ] && rm -f "$OUT/t8-full.png"   # never keep the whole screen
    cpu=$(sed -n 's/.*"SMCTempCPU" = \([0-9][0-9]*\).*/\1/p' "$OUT/t8-ioreg.txt" | head -1)
    result T8 RECORDED "pid $pid; capture at $(clock): $OUT/t8-menubar.png; SMCTempCPU at the capture ${cpu:-?}, rounded $([ -n "$cpu" ] && rounded "$cpu"); judged by eye in LOG.md"
  else
    result T8 SKIPPED "trial on $HOST: no capture over SSH; pid $pid ran"
  fi

  # T9: quit (unless --leave), crash logs, health after, the temporary folder.
  if [ "$leave" = --leave ]; then
    n=$(r "ps -axc -o command | grep -c '^XenonStats\$'")
    [ "$n" = 1 ] && f=PASS || f=FAIL
  else
    r "killall XenonStats 2> /dev/null"; sleep 5
    n=$(r "ps -axc -o command | grep -c '^XenonStats\$'")
    [ "$n" = 0 ] && f=PASS || f=FAIL
  fi
  crashlogs=$(r "ls ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter 2> /dev/null | grep -c -i xenonstats")
  [ "$crashlogs" = 0 ] || f=FAIL
  r "rm -rf $R_TMP"
  if [ "$HOST" = xbox ]; then
    "$HEALTH" --no-gpu-suite --crashes "$crashes" "$OUT/health-after.txt" > /dev/null 2>&1
    grep -qx 'HEALTH PASS' "$OUT/health-after.txt" && h="HEALTH PASS" || { h="$(tail -1 "$OUT/health-after.txt")"; f=FAIL; }
  else
    h="health skipped (trial on $HOST)"
  fi
  result T9 $f "XenonStats processes now $n (${leave:-quit}); its crash logs $crashlogs; $h; $R_TMP removed; ~/$APPDIR/XenonStats.app ($got) stays"
  say "All results:"; cat "$OUT/results.txt"
  ! grep -q ' FAIL: ' "$OUT/results.txt"   # exit 0 only when no criterion failed
}

cmd_judge() {
  [ -n "${1:-}" ] && [ -d "$1" ] || die "judge DIR: DIR holds a run's t5.txt, t6.txt, t7.txt"
  OUT=$(cd "$1" && pwd -P)
  : > "$OUT/rejudged.txt"
  result() { printf '%s %s: %s\n' "$1" "$2" "$3" | tee -a "$OUT/rejudged.txt"; }
  [ -f "$OUT/t3.txt" ] && judge_t3 "$OUT"
  judge_all "$OUT"
  ! grep -q ' FAIL: ' "$OUT/rejudged.txt"
}

case ${1:-} in
  check) cmd_check "${2:-}" ;;
  judge) cmd_judge "${2:-}" ;;
  *)     sed -n '2,24p' "$0" | sed 's/^# \{0,1\}//'; exit 2 ;;
esac
