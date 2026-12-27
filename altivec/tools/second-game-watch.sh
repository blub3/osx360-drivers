#!/bin/bash
# second-game-watch.sh (2026-12-26, the lead's order of 23:35): looks only, once a second, while the owner starts the
# second game on the Xbox by a double click. It loads nothing, kills nothing, starts nothing and writes nothing on
# the Xbox; it reads ps, vm_stat, sysctl, ioreg, the logs and the crash-log folders.
#   second-game-watch.sh [--dry] [SECONDS]     default 2700; ends earlier 120 s after the game's last process has gone
#   KW_GAME   the game's folder on the Xbox; KW_PROC the first word of its process name as ps shows it. Both must be
#             set for a run (the run sheet or a local file outside git); --dry uses fake ones
#   KW_OUT    the output folder (default gpu-work/second-game-first-start/<date>-<time> in the osx360 folder; never committed)
#   touch $out/STOP to end it early. It ends by itself if a desk claim says quiet=yes, or when the ssh session ends.
# Lines it writes (raw.txt; samples.tsv has the S lines, events.txt the others), times are the Xbox's epoch seconds:
#   S t free inactive wired pageins pageouts load1 ws_cpu game_n game_cpu game_rss_kb game_vsz_kb
#   P t start|end pid name           a game process appeared or ended (its first word is KW_PROC)
#   C t line                         a new console.log line of the game: its name or pid, or a line without an
#                                    application prefix while the game runs (raw output)
#   L t line                         a new system.log line of the kernel, the game, WindowServer or the crash reporter
#   K t new|grown name size          a crash log in the console user's or the system's CrashReporter folder
#   D t props CKSUM pid              the framebuffer's properties (ioreg, every 5 s), printed when they change
#   G t start|end names              the game folder's top-level names (ls, no sizes, no owners; nothing opened)
#   I t ...                          once: hw.vectorunit, hw.memsize, hw.ncpu, which logs were found
#   W t ...                          from this computer: no line for 10 s or more, the desk, the end
# The console user's name and home are kept on the Xbox and replaced by USER and ~ in every line.
set -u
export LC_ALL=C
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
SECS=${1:-2700}
if [ $DRY = 1 ]; then GAME=${KW_GAME:-/Applications/Second Game}; PROC=${KW_PROC:-Second}
else
  GAME=${KW_GAME:-}; PROC=${KW_PROC:-}
  [ -n "$GAME" ] && [ -n "$PROC" ] || { echo "second-game-watch: set KW_GAME (the game's folder on the Xbox) and KW_PROC (the first word of its process name): the run sheet or a local file outside git"; exit 1; }
fi
case "$GAME$PROC" in *"'"*) echo "second-game-watch: a quote in KW_GAME or KW_PROC"; exit 1;; esac
here=$(cd "$(dirname "$0")" && pwd)
top=${KW_TOP:-}
if [ -z "$top" ]; then d=$here; while [ "$d" != / ]; do [ -x "$d/coordination/xbox/desk.sh" ] && { top=$d; break; }; d=$(dirname "$d"); done; fi
[ $DRY = 1 ] || [ -n "$top" ] || { echo "second-game-watch: the osx360 folder (coordination/xbox/desk.sh) not found; set KW_TOP"; exit 1; }
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ServerAliveInterval=5 -o ServerAliveCountMax=3"

desk_quiet() { [ $DRY = 1 ] && return 1; "$top/coordination/xbox/desk.sh" status 2>/dev/null | grep -q 'quiet=yes'; }

# A frozen copy: bash reads a script as it runs, so the run is made from a copy in the output folder.
if [ -z "${KW_FROZEN:-}" ]; then
  if [ $DRY = 1 ]; then out=${KW_OUT:-$(mktemp -d)}; else out=${KW_OUT:-$top/gpu-work/second-game-first-start/$(date +%Y%m%d-%H%M%S)}; fi
  mkdir -p "$out" || exit 1
  [ -e "$out/raw.txt" ] && { echo "second-game-watch: $out has a run already"; exit 1; }
  cp "$0" "$out/second-game-watch.sh" || exit 1
  if [ $DRY = 1 ]; then exec env KW_FROZEN=1 KW_OUT="$out" KW_TOP="${top:-}" bash "$out/second-game-watch.sh" --dry "$SECS"
  else exec env KW_FROZEN=1 KW_OUT="$out" KW_TOP="$top" bash "$out/second-game-watch.sh" "$SECS"; fi
fi
out=$KW_OUT
desk_quiet && { echo "second-game-watch: a claim says quiet=yes; nothing done"; exit 1; }

# The Xbox side, sent to sh -s: it prints tagged lines until its end time.
{
  printf "SECS=%s\nGAME='%s'\nPROC='%s'\nGRACE=%s\n" "$SECS" "$GAME" "$PROC" "${KW_GRACE:-120}"
  cat <<'REMOTE'
R=${R:-}
now() { date +%s; }
END=$(( $(now) + SECS ))
U=$(stat -f %Su /dev/console 2>/dev/null); [ -n "$U" ] || U=no-console-user
UID_C=$(stat -f %u /dev/console 2>/dev/null)
H=${HOVR:-$(eval echo ~"$U")}
ME=$(id -un)
filt() { sed -e "s#$H#~#g" -e "s#$U#USER#g" -e "s#$ME#USER#g"; }
sz() { s=$(stat -f %z "$1" 2>/dev/null); echo ${s:-0}; }
CL=$R/Library/Logs/Console/$UID_C/console.log; [ -r "$CL" ] || CL=$R/Library/Logs/Console/$U/console.log
SL=$R/var/log/system.log
CR1=$H/Library/Logs/CrashReporter
CR2=$R/Library/Logs/CrashReporter
t=$(now)
cl_ok=no; [ -r "$CL" ] && cl_ok=yes
sl_ok=no; [ -r "$SL" ] && sl_ok=yes
echo "I $t hw.vectorunit=$(sysctl -n hw.vectorunit 2>/dev/null) hw.memsize=$(sysctl -n hw.memsize 2>/dev/null) hw.ncpu=$(sysctl -n hw.ncpu 2>/dev/null) console.log=$cl_ok system.log=$sl_ok crash_user=$([ -d "$CR1" ] && echo yes || echo no) crash_sys=$([ -d "$CR2" ] && echo yes || echo no)"
if [ -d "$R$GAME" ]; then echo "G $t start $(ls "$R$GAME" | tr '\n' '|')" | filt; else echo "G $t start (the folder is not there)"; fi
# new bytes of a log since the last look, at most 32 KiB a second (the rest the next second)
clo=$(sz "$CL"); slo=$(sz "$SL")
chunk() { f=$1; o=$2; s=$(sz "$f"); [ "$s" -lt "$o" ] && o=0; n=$((s - o)); [ $n -gt 32768 ] && n=32768
  if [ $n -gt 0 ]; then dd if="$f" bs=1 skip=$o count=$n 2>/dev/null; fi; echo "#OFF $((o + n))"; }
crashes() { for d in "$CR1" "$CR2"; do [ -d "$d" ] && ls "$d" | while read -r f; do echo "$(sz "$d/$f") $f"; done; done; }
cr0=$(crashes)
mode0=
pids0=
seen=0; gone=0; i=0
while [ "$(now)" -lt "$END" ]; do
  t=$(now)
  pl=$(ps -axo pid,pcpu,rss,vsz,ucomm)
  g=$(printf "%s\n" "$pl" | awk -v pr="$PROC" 'index($5, pr) == 1 {n++; c+=$2; r+=$3; v+=$4; p=p (p==""?"":",") $1} END {printf "%d %.1f %d %d %s", n, c, r, v, (p==""?"-":p)}')
  ws=$(printf "%s\n" "$pl" | awk '$5=="WindowServer" {c+=$2} END {printf "%.1f", c}')
  vm=$(vm_stat | awk '/^Pages free/ {f=$3} /^Pages inactive/ {i=$3} /^Pages wired/ {w=$4} /^Pageins/ {pi=$2} /^Pageouts/ {po=$2} END {print f, i, w, pi, po}' | tr -d .)
  ld=$(sysctl -n vm.loadavg | awk '{print $2}')
  set -- $g; gn=$1; gc=$2; gr=$3; gv=$4; gp=$5
  echo "S $t $vm $ld $ws $gn $gc $gr $gv"
  # processes that started or ended
  for p in $(echo "$gp" | tr , ' '); do [ "$p" = - ] && continue; case ",$pids0," in *",$p,"*) ;; *) echo "P $t start $p $(printf "%s\n" "$pl" | awk -v p=$p '$1==p {for (k=5; k<=NF; k++) printf "%s%s", $k, (k<NF?" ":"")}')";; esac; done
  for p in $(echo "$pids0" | tr , ' '); do [ "$p" = - ] && continue; case ",$gp," in *",$p,"*) ;; *) echo "P $t end $p";; esac; done
  pids0=$gp
  [ "$gn" -gt 0 ] && { seen=1; gone=0; }
  [ "$gn" -eq 0 ] && [ $seen = 1 ] && gone=$((gone + 1))
  # the game's console lines
  if [ $cl_ok = yes ]; then
    c=$(chunk "$CL" "$clo"); clo=$(printf "%s\n" "$c" | awk '/^#OFF / {o=$2} END {print o}')
    printf "%s\n" "$c" | grep -v '^#OFF ' | awk -v g="$gn" -v pids="$gp" -v t=$t -v pr="$PROC" '
      BEGIN {np=split(pids, P, ",")}
      { own=0; if (index($0, pr)) own=1; for (k=1; k<=np; k++) if (index($0, "[" P[k] "]")) own=1
        prefixed=($0 ~ /^[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9] [0-9:.]+ [^[]+\[[0-9]+\]/)
        if (own || (g > 0 && !prefixed && $0 != "")) print "C " t " " $0 }' | filt
  fi
  if [ $sl_ok = yes ]; then
    c=$(chunk "$SL" "$slo"); slo=$(printf "%s\n" "$c" | awk '/^#OFF / {o=$2} END {print o}')
    printf "%s\n" "$c" | grep -v '^#OFF ' | grep -E " kernel\\[0\\]: |$PROC|WindowServer|crashdump|CrashReporter" | sed "s/^/L $t /" | filt
  fi
  # crash logs and the display mode, every 5 s
  if [ $((i % 5)) -eq 0 ]; then
    cr=$(crashes)
    printf "%s\n" "$cr" | while read -r s f; do [ -z "$f" ] && continue
      o=$(printf "%s\n" "$cr0" | awk -v f="$f" '{s=$1; $1=""; sub(/^ /, ""); if ($0 == f) print s}')
      if [ -z "$o" ]; then echo "K $t new $f $s"; elif [ "$s" != "$o" ]; then echo "K $t grown $f $s"; fi; done | filt
    cr0=$cr
    # the framebuffer publishes its modes (IOFBConfig: 100 = 1920x1080, 101 = 1280x720) but no current mode: a change of
    # any of its properties is shown, with the screen owner's pid; a failed switch is the kernel's L line
    fb=$(ioreg -w0 -c XenonFramebufferTest | grep -v -e '+-o' -e 'IOGeneralInterest' -e 'IODisplayParameters')
    m="props $(printf "%s\n" "$fb" | cksum | awk '{print $1}') $(printf "%s\n" "$fb" | grep -o -E '"XenosWindowServerFramebufferPID" = [0-9]+' | tr -d '"')"
    [ "$m" != "$mode0" ] && echo "D $t $m"
    mode0=$m
  fi
  [ $seen = 1 ] && [ $gone -ge $GRACE ] && { echo "W $t the game has been gone for $GRACE s"; break; }
  i=$((i + 1))
  sleep 1
done
t=$(now)
if [ -d "$R$GAME" ]; then echo "G $t end $(ls "$R$GAME" | tr '\n' '|')" | filt; else echo "G $t end (the folder is not there)"; fi
echo "W $t the Xbox side ended"
REMOTE
} > "$out/remote.sh"

if [ $DRY = 1 ]; then
  fk=$out/fake; mkdir -p "$fk/bin" "$fk/root/Library/Logs/Console/501" "$fk/root/var/log" "$fk/root/Library/Logs/CrashReporter" \
    "$fk/root/Users/tester/Library/Logs/CrashReporter" "$fk/root$GAME/data"
  echo "early line" > "$fk/root/Library/Logs/Console/501/console.log"; echo "Dec 26 23:00:00 xbox kernel[0]: old" > "$fk/root/var/log/system.log"
  echo 0 > "$fk/n"
  # the fake ssh: refuses -n (the script must come on stdin), runs the Xbox side here against the fake tree
  cat > "$fk/bin/ssh" <<EOF
#!/bin/bash
for a in "\$@"; do [ "\$a" = -n ] && { echo "fake ssh: -n would lose the script"; exit 2; }; done
exec env R="$fk/root" HOVR="$fk/root/Users/tester" PATH="$fk/bin:\$PATH" sh -s
EOF
  # ps: Tiger's layout (pid pcpu rss vsz ucomm, ucomm 16 characters); the game from look 3 to 8
  cat > "$fk/bin/ps" <<EOF
#!/bin/bash
n=\$(cat "$fk/n")
echo "  PID  %CPU    RSS      VSZ UCOMM"
echo "   75   7.5  20000   180000 WindowServer"
echo "  189   0.4  15584   160000 Finder"
[ \$n -ge 3 ] && [ \$n -le 8 ] && echo " 2345  95.0 \$((100000 + n * 20000)) \$((600000 + n * 1000)) $PROC Game"
exit 0
EOF
  # vm_stat: Tiger's layout; each call is one look and moves the fake on (log lines, a crash log, a mode change)
  cat > "$fk/bin/vm_stat" <<EOF
#!/bin/bash
n=\$(( \$(cat "$fk/n") + 1 )); echo \$n > "$fk/n"
[ \$n = 6 ] && [ -n "\${KW_FAKE_HANG:-}" ] && sleep 14   # a stall of the Xbox side (dry test of the gap line)
R="$fk/root"
[ \$n = 4 ] && { echo "2026-12-26 23:50:01.123 $PROC Game[2345] AGL: no full-screen format for $fk/root/Users/tester" >> "\$R/Library/Logs/Console/501/console.log"; echo "raw line from the game, user tester" >> "\$R/Library/Logs/Console/501/console.log"; echo "2026-12-26 23:50:01.200 Finder[189] other app" >> "\$R/Library/Logs/Console/501/console.log"; }
[ \$n = 5 ] && { echo "Dec 26 23:50:02 xbox kernel[0]: XenonFramebufferTest: native mode 102 failed" >> "\$R/var/log/system.log"; echo "Dec 26 23:50:02 xbox mDNSResponder: other" >> "\$R/var/log/system.log"; }
[ \$n = 7 ] && echo "crash" > "\$R/Users/tester/Library/Logs/CrashReporter/$PROC Game.crash.log"
echo "Mach Virtual Memory Statistics: (page size of 4096 bytes)"
echo "Pages free:                   \$((30000 - n * 1000))."
echo "Pages active:                   40000."
echo "Pages inactive:                 13000."
echo "Pages wired down:               10216."
echo "\"Translation faults\":        1000000."
echo "Pages copy-on-write:            20000."
echo "Pages zero filled:             500000."
echo "Pages reactivated:                 10."
echo "Pageins:                      \$((2000 + n * 10))."
echo "Pageouts:                         \$((n * 2))."
echo "Object cache: 100 hits of 200 lookups (50% hit rate)"
EOF
  cat > "$fk/bin/stat" <<EOF
#!/bin/bash
[ "\$1" = -f ] || exit 1
case "\$2" in %Su) echo tester;; %u) echo 501;; %z) /usr/bin/stat -c %s "\$3";; esac
EOF
  cat > "$fk/bin/sysctl" <<'EOF'
#!/bin/bash
case "$2" in hw.vectorunit) echo 0;; hw.memsize) echo 285212672;; hw.ncpu) echo 3;; vm.loadavg) echo "{ 1.20 0.80 0.50 }";; esac
EOF
  cat > "$fk/bin/ioreg" <<EOF
#!/bin/bash
n=\$(cat "$fk/n")
if [ \$n -ge 6 ]; then echo '  | "IOFBConfig" = {"IOFBModes"=(1)}, "XenosWindowServerFramebufferPID" = 75'; else echo '  | "IOFBConfig" = {"IOFBModes"=(2)}, "XenosWindowServerFramebufferPID" = 74'; fi
echo "+-o XenonFramebufferTest  <class XenonFramebufferTest>"
EOF
  cat > "$fk/bin/id" <<'EOF'
#!/bin/bash
echo tester
EOF
  chmod 755 "$fk/bin/"*
  SSH=$fk/bin/ssh
else
  SSH=ssh
fi

echo "second-game-watch: $SECS s, the game folder '$GAME', into $out"
touch "$out/raw.txt"
# from this computer: a gap of 10 s without a line, the desk's quiet, a STOP file
(
  gap=0; k=0
  while :; do
    sleep 5; k=$((k + 5))
    [ -e "$out/ENDED" ] && exit 0
    age=$(( $(date +%s) - $(stat -c %Y "$out/raw.txt") ))
    if [ $age -ge 10 ]; then [ $gap = 0 ] && echo "W $(date +%s) no line from the Xbox for $age s ($(date +%T) here)" >> "$out/raw.txt"; gap=1; sleep 1; else gap=0; fi
    if [ $((k % 30)) = 0 ] && desk_quiet; then echo "W $(date +%s) a claim says quiet=yes: ended" >> "$out/raw.txt"; touch "$out/STOP"; fi
    [ -e "$out/STOP" ] && { pkill -f "second-game-watch-ssh-$$" 2>/dev/null; exit 0; }
  done
) &
wd=$!
# the ssh session (its command line carries a tag so the STOP above finds only this one)
$SSH $S xbox "sh -s # second-game-watch-ssh-$$" < "$out/remote.sh" 2>> "$out/ssh-err.txt" | while IFS= read -r line; do printf '%s\n' "$line" >> "$out/raw.txt"; done
rc=${PIPESTATUS[0]}
echo "W $(date +%s) ssh ended, rc $rc ($(date +%T) here)" >> "$out/raw.txt"
touch "$out/ENDED"; kill $wd 2>/dev/null; wait $wd 2>/dev/null

grep '^S ' "$out/raw.txt" | cut -c3- | tr ' ' '\t' > "$out/samples.tsv"
grep -v '^S ' "$out/raw.txt" > "$out/events.txt"
awk '
  $1=="S" {n++; if (t0=="") t0=$2; t1=$2; fi_=$3+$4; if (minfi=="" || fi_<minfi) minfi=fi_; if (po0=="") {po0=$7; pi0=$6}; po=$7; pi=$6
           ws+=$9; if ($10>0) {gs++; gc+=$11; if ($12>rss) rss=$12; if ($13>vsz) vsz=$13; if (gfirst=="") gfirst=$2; glast=$2}}
  $1=="C" {c++} $1=="L" {l++} $1=="K" {k++; kl=kl " " $0} $1=="D" {d++} $1=="P" {p++} $1=="W" && /no line/ {w++}
  END {printf "samples %d over %s s; the game in %d of them (%s to %s)\n", n, t1-t0, gs, gfirst, glast
       printf "game: mean cpu %.1f %%, max rss %.1f MiB, max vsz %.1f MiB\n", (gs?gc/gs:0), rss/1024, vsz/1024
       printf "memory: min free+inactive %.1f MiB; pageins +%d, pageouts +%d; WindowServer mean cpu %.1f %%\n", minfi*4/1024, pi-pi0, po-po0, (n?ws/n:0)
       printf "lines: process %d, console %d, system %d, crash logs %d, display %d, gaps %d\n", p, c, l, k, d, w}' "$out/raw.txt" | tee "$out/summary.txt"
