#!/bin/bash
# padview-pic.sh: P1's picture test of padview's text on Tiger (docs/input-padview-plan.md; queue row 152). No device
# is touched: both windows are replays of tonight's I2 packets. Under the input thread's claim, nobody needed:
#   0  the fixed padview from the G5 (md5 pinned)
#   1  a look: no padview running, no screen saver, the console login, the receiver's interfaces
#   2  the fix copied to ~/osx360-input/test and made into test/padview.app (padview-bundle.sh)
#   A  the owner's app as it is (~/osx360-input/padview.app): a replay window for 12 s; at 8 s padview's own --shot,
#      at 9 s `screencapture -x` (the screen), cut on the Xbox to padview's window (the fix's --crop, the frame from
#      the log) and deleted there: only the window's rectangle leaves the Xbox (the lead's privacy condition)
#   B  the same with test/padview.app (the fix)
#   3  the logs and the four pictures back here; the receiver's interfaces again; no padview left
#   --install (a later call, after the pictures were looked at): test/padview.app replaces the owner's app
# Usage: padview-pic.sh --dry | --go | --install
# Output: ${XBOX_TEST_OUT:-$HOME/xbox-test-logs}/pvpic-<date>-<time>/
set -u
MD5=${PV_MD5:-fe7a96026c62c354d6056c169ee9eb05}   # the fix (with --crop) as built on the G5 on 2026-12-14 (77,996 bytes)
H=${PV_HOST:-xbox}            # another host only for a rehearsal (the G5, with PV_PIC_DIR under ~/osx360-build/input)
DIRNAME=${PV_PIC_DIR:-osx360-input}   # under the home folder
X() { local t=$1; shift; timeout "$t" ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10 "$@"; }
here=$(cd "$(dirname "$0")" && pwd)
root=$(git -C "$here" rev-parse --show-toplevel) || exit 2
desk=${OSX360_DESK_SH:-$root/../../coordination/xbox/desk.sh}
[ -x "$desk" ] || desk=$root/../coordination/xbox/desk.sh

PRE='A="$HOME/'"$DIRNAME"'"; pv_n() { ps -axc -o command | grep -c "^padview\$"; }
ifaces() { ioreg -c IOUSBInterface -l -w0 | awk '"'"'function f() { if (c == "IOUSBInterface" && v == 1118 && p == 682) n++ } /\+-o / { f(); c = ""; v = -1; p = -1; if (match($0, /<class [A-Za-z0-9_]+/)) c = substr($0, RSTART + 7, RLENGTH - 7) } /"idVendor" = / { v = $NF + 0 } /"idProduct" = / { p = $NF + 0 } END { f(); print n + 0 }'"'"'; }'

look_script() { printf '# pic:look\n%s\n' "$PRE"; cat <<'EOF'
echo "padview processes $(pv_n)"
echo "screen saver $(ps -axc -o command | grep -c '^ScreenSaverEngine$')"
echo "console login $(who | awk '$2 == "console" { n++ } END { print (n ? "yes" : "no") }')"
echo "interfaces $(ifaces)"
echo "owner's app md5 $(md5 -q "$A/padview.app/Contents/MacOS/padview" 2>/dev/null)"
EOF
}

# $1 A or B: the app; one replay window, a screen picture at 8 s
win_script() {
  local app='$A/padview.app' d='$A/padview.args'
  [ "$1" = B ] && { app='$A/test/padview.app'; d='$A/test/padview.args'; }
  printf '# pic:%s\n%s\n' "$1" "$PRE"
  cat <<EOF
[ "\$(pv_n)" = 0 ] || { echo "padview runs: not started"; exit 7; }
mkdir -p "\$A/test"; rm -f "\$A/test/$1-"*
printf '%s\n' --replay "\$A/replay-i2.txt" --speed 4 --seconds 12 --shot "8:\$A/test/$1-shot.png" --log "\$A/test/$1.log" > "$d"
open "$app"; echo "open exit \$?"
sleep 9; screencapture -x "\$A/test/$1-screen.png"; echo "screencapture exit \$?"
# The screen picture never leaves the Xbox (it shows the desktop): cut to padview's window here, then deleted.
fr=\$(sed -n 's/.* frame \([0-9-]*\) \([0-9-]*\) \([0-9]*\) \([0-9]*\);.*/\1,\2,\3,\4/p' "\$A/test/$1.log" | head -1)
if [ -n "\$fr" ] && [ -s "\$A/test/$1-screen.png" ]; then "\$A/test/padview.app/Contents/MacOS/padview" --crop "\$A/test/$1-screen.png" "\$fr" "\$A/test/$1-window.png"; else echo "crop: no frame or no screen picture"; fi
rm -f "\$A/test/$1-screen.png"; echo "screen picture deleted: \$([ -e "\$A/test/$1-screen.png" ] && echo NO || echo yes)"
i=0; while [ \$i -lt 20 ] && [ "\$(pv_n)" -gt 0 ]; do sleep 1; i=\$((i + 1)); done
echo "padview processes \$(pv_n) after \$i s more"
[ "\$(pv_n)" = 0 ] || { kill -TERM \$(ps -axc -o pid,command | awk '\$2 == "padview" { print \$1 }'); sleep 3; echo "SIGTERM; padview processes \$(pv_n)"; }
rm -f "$d"
sed "s|\$HOME|~|g" "\$A/test/$1.log" | grep -E 'window:|quit|done'
EOF
}

case ${1:-} in
  --dry)
    echo "padview-pic --dry: nothing contacted; desk holder: $("$desk" holder 2>/dev/null || echo none)"
    echo "0 ssh -n g5 'cat osx360-build/input/padview' (md5 $MD5)"
    echo "1 ssh -n xbox:"; look_script | sed 's/^/    /'
    echo "2 ssh xbox (stdin: padview, then padview-bundle.sh): cat > \$A/test/...; bash padview-bundle.sh padview test"
    for w in A B; do echo "$w ssh -n xbox:"; win_script $w | sed 's/^/    /'; done
    echo "3 ssh -n xbox: cat each picture back; the look again"
    echo "then: xbox-health.sh --no-gpu-suite OUT/health.txt"
    exit 0 ;;
  --go|--install) ;;
  *) echo "usage: $0 --dry | --go | --install" >&2; exit 2 ;;
esac
if [ "$H" = xbox ]; then "$desk" check input || { echo "padview-pic: refused: input does not hold the Xbox" >&2; exit 1; }; fi

if [ "$1" = --install ]; then
  X 60 -n "$H" "$PRE"'
[ "$(pv_n)" = 0 ] || { echo "padview runs: not installed"; exit 7; }
[ "$(md5 -q "$A/test/padview.app/Contents/MacOS/padview")" = '"$MD5"' ] || { echo "test app not the pinned build"; exit 8; }
rm -rf "$A/padview.app" && mv "$A/test/padview.app" "$A/padview.app" && rm -rf "$A/test"
echo "owner'"'"'s app md5 $(md5 -q "$A/padview.app/Contents/MacOS/padview"); kept: $(ls "$A" | tr "\n" " ")"'
  exit $?
fi

out=${XBOX_TEST_OUT:-$HOME/xbox-test-logs}/pvpic-$(date +%Y%m%d-%H%M%S)
mkdir -p "$out" && cp "$root/tools/host/xbox-health.sh" "$out/" || exit 2
exec > >(tee -a "$out/run.txt") 2>&1
echo "padview-pic --go $(date '+%Y-%m-%d %H:%M:%S'); output $(basename "$out")"
X 60 -n g5 'cat osx360-build/input/padview' > "$out/padview" || { echo "NOT RUN: no padview from the G5"; exit 1; }
got=$(md5sum < "$out/padview" | cut -d' ' -f1)
echo "padview md5 $got (pinned $MD5)"; [ "$got" = "$MD5" ] || { echo "NOT RUN: md5 differs"; exit 1; }
look=$(X 60 -n "$H" "$(look_script)" 2>&1); printf '%s\n' "$look"
printf '%s\n' "$look" | grep -q '^padview processes 0$' || { echo "NOT RUN: padview runs (the owner's?)"; exit 1; }
printf '%s\n' "$look" | grep -q '^screen saver 0$' || [ "$H" != xbox ] || { echo "NOT RUN: the screen saver runs"; exit 1; }
printf '%s\n' "$look" | grep -q '^console login yes$' || { echo "NOT RUN: no console login"; exit 1; }
c1=$(X 60 "$H" "$PRE"'; mkdir -p "$A/test" && cat > "$A/test/padview" && md5 -q "$A/test/padview"' < "$out/padview" | tail -1)
c2=$(X 60 "$H" "$PRE"'; cat > "$A/test/padview-bundle.sh" && cd "$A/test" && bash ./padview-bundle.sh ./padview . >/dev/null && rm -f padview padview-bundle.sh && md5 -q padview.app/Contents/MacOS/padview' < "$here/padview-bundle.sh" | tail -1)
echo "copied $c1; test app $c2"
[ "$c1" = "$MD5" ] && [ "$c2" = "$MD5" ] || { echo "NOT RUN: the copy or the bundle differs"; exit 1; }
for w in A B; do
  echo "## $w ($(date '+%H:%M:%S')): $([ $w = A ] && echo "the owner's app as it is" || echo "the fix")"
  X 90 -n "$H" "$(win_script $w)" 2>&1
  for f in shot window; do X 60 -n "$H" "$PRE"'; cat "$A/test/'"$w-$f"'.png"' > "$out/$w-$f.png" 2>/dev/null; done
  echo "pictures: $(cd "$out" && ls -l $w-*.png 2>/dev/null | awk '{print $NF " " $5}' | tr '\n' ' ')"
done
echo "## after"
X 60 -n "$H" "$(look_script)" 2>&1
X 60 -n "$H" "$PRE"'; rm -f "$A/test/"*.png "$A/test/"*.log; ls "$A/test" | tr "\n" " "; echo "(left in test: the fix, for --install)"'
[ "$H" = xbox ] && bash "$out/xbox-health.sh" --no-gpu-suite "$out/health.txt"
echo "padview-pic done ($(date '+%H:%M:%S')): look at the pictures in $(basename "$out")"
