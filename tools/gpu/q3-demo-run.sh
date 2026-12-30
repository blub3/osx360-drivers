#!/bin/bash
# q3-demo-run.sh (gpu, 2026-12-27, the lead's order of 03:29; from q3-menu-check.sh): Quake 3's built-in timedemo (demo four)
# with an App GLD on the running boot, as the login user, started in a window and put on the whole screen by the GLD
# (`fullscreen 30`), unattended, under gpu's claim; the game quits itself after the demo (`+set nextdemo quit`). Only the AppG
# variant (on Apple's generic GLDriver): the file's name must end in AppG, and pfcheck must make a context with it in a renderer
# folder of its own before anything else is staged. Pictures 20, 50 and 80 are captured (to compare builds byte for byte).
# Only while nobody uses the console (the screen saver runs, or keyboard and mouse idle at least 600 s); a running screen
# saver is ended by saver-wake's pointer move (never a kill). The user's q3config.cfg is copied before and put back byte for
# byte; the App GLD, the conf and the helpers are removed afterwards. No GUI stop or restart.
#
#   q3-demo-run.sh [--dry] APP_ON_G5 APP_MD5 [SECONDS]      results in gpu-work/demo-<time>
# Q3_DEMO_MENU=N (the lead's decision 72): without +set nextdemo quit: after the demo the game goes back to its menu by itself
# (no input); the script waits N s (30 to 60) there, takes the picture and ends the game its own way (q3.sh's quit by
# AppleScript as the login user, then a kill of that pid only). Nothing is typed or clicked, whatever the picture shows.
set -u
DRY=0; [ "${1:-}" = --dry ] && { DRY=1; shift; }
here=$(cd "$(dirname "$0")" && pwd); top=$(cd "$here/../../.." && pwd)
APP=${1:-}; APP_MD5=${2:-}; SEC=${3:-240}
case $APP_MD5 in [0-9a-f]*) [ ${#APP_MD5} = 32 ] || { echo "APP_MD5: 32 hex digits"; exit 2; };; *) echo "usage: q3-demo-run.sh [--dry] APP_ON_G5 APP_MD5 [SECONDS]"; exit 2;; esac
case $APP in ""|*[!A-Za-z0-9_./-]*) echo "APP_ON_G5: letters, digits, _ . / -"; exit 2;; esac
case $APP in *AppG) ;; *) echo "APP_ON_G5 must be a GLDriverXenosAppG build (the generic variant): not $APP"; exit 2;; esac
case $SEC in [6-9][0-9]|[1-2][0-9][0-9]) ;; *) echo "SECONDS 60 to 299"; exit 2;; esac
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
# the lead's decision 91 (2026-12-28): the game runs as the login user only; q3.sh is called with Q3_ROOT=0 and stops a root game
[ "${Q3_ROOT:-0}" = 0 ] || { echo "Q3_ROOT must be 0 or unset: the demo runs as the login user only"; exit 2; }
MENU=${Q3_DEMO_MENU:-0}; EXTRA="+set nextdemo quit"; AFTER=3
if [ "$MENU" != 0 ]; then case $MENU in [3-5][0-9]|60) EXTRA=; AFTER=$MENU;; *) echo "Q3_DEMO_MENU 30 to 60"; exit 2;; esac; fi
# Q3_DEMO_GPU_SAMPLE=1 (gpusys's queue row 241, 2026-12-28; its control row 236 only on the lead's word): gpusys's xenos-gpu and
# fs-props (G5 paths and MD5s below; both only read) and q3-gpu-sample.sh copied to /tmp/gs; one read of each before the game
# and after it has quit, and from before its start to after its quit one sample a second "T N S" (time, the desktop's frames,
# XenosGPUDrainSubmits) in gpu-samples.txt; the desktop's presents a second over the span where the drain submits rise. All
# removed afterwards. The sampler opens a regular client once a second (xenos-gpu status; fs-props reads the registry only), in both rows alike.
GS=${Q3_DEMO_GPU_SAMPLE:-0}; case $GS in 0|1) ;; *) echo "Q3_DEMO_GPU_SAMPLE 0 or 1"; exit 2;; esac
# Q3_DEMO_PROFILE=N (the lead's yes of 22:1x on 2026-12-28): q3-profile.sh copied to /tmp/qp and started before the game: it
# waits for Quake3's pid, then N s (20 to 60), then Tiger's /usr/bin/sample on it (sudo; only reads) for 10 s at 10 ms;
# the result copied here as sample.txt and /tmp/qp removed. sample stops the game briefly at each sample, so the round's own
# speed numbers do not count; the stacks say where the game thread's time goes.
PROF=${Q3_DEMO_PROFILE:-0}; case $PROF in 0|[2-5][0-9]|60) ;; *) echo "Q3_DEMO_PROFILE 0 or 20 to 60"; exit 2;; esac
# Q3_DEMO_PROFILE_FROM=attach (2026-12-29, after row 273): the N s count from the kernel's "full screen test attached" line
# (q3-profile.sh's second word); its time is printed as "seen". Default start: from Quake3's pid, as before.
PFROM=${Q3_DEMO_PROFILE_FROM:-start}; case $PFROM in start|attach) ;; *) echo "Q3_DEMO_PROFILE_FROM start or attach"; exit 2;; esac
XG=osx360-build/gpusys/r64t2/xenos-gpu; XGMD5=6ac90631268025295f352e4197119b67
FP=osx360-build/gpusys/fo11/tools/fs-props; FPMD5=00463bb14df774d866d32faa9da6d800
[ $DRY = 1 ] || "$top/coordination/xbox/desk.sh" status | grep -q '^ *thread=gpu$' || { echo "the desk is not held by gpu; nothing done"; exit 1; }
OUT=demo-$(date +%m%d-%H%M); out=$top/gpu-work/$OUT; [ $DRY = 1 ] && out=$(mktemp -d)
mkdir -p "$out"; log() { echo "== $(date +%H:%M:%S) $*" | tee -a "$out/check.txt"; }
xbox() { if [ $DRY = 1 ]; then echo "DRY xbox: $1" | cut -c1-240; else timeout 120 ssh $S -n xbox "$1"; fi; }
copy() { if [ $DRY = 1 ]; then echo "DRY copy g5:$1 to xbox:$2 ($3)"; return 0; fi
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $1" | timeout 60 ssh $S xbox "cat > $2 && chmod 755 $2 && [ \$(md5 -q $2) = $3 ]") || { log "the copy of $1 failed or its md5 differs: stopped"; exit 1; }; }
CFG='$HOME/Library/Application Support/Quake3/baseq3/q3config.cfg'
CONF="depth gpu;rows top;enter 2;textures on;zscale 1073741824;homogeneous on;background last;mipmaps gpu;border gpu;programs shared;constants keep;uploads once;convert tile;copy block;cache 32;margin 8;copiers 3;submit kernel;count on;lod gpu;present thread;raster pair;begin draw;depth part;hide window;fullscreen 30;capture 20;capture 50;capture 80"
# the menu row: a fourth picture at frame 1400 (the demo ends near frame 1300; the menu draws about 4 frames a second)
if [ "$MENU" != 0 ]; then CONF="$CONF;capture 1400"; fi
# Q3_DEMO_ENTER=1 (2026-12-29, decision 128 (3), replacing row 283's play): the conf's `enter 1` in place of `enter 2`, as
# q3-play-install.sh's ENTER word: the frames Apple draws after a refusal before the GPU's next try
case ${Q3_DEMO_ENTER:-2} in 2) ;; 1) CONF=$(echo "$CONF" | sed 's/;enter 2;/;enter 1;/'); case $CONF in *";enter 1;"*) ;; *) echo "Q3_DEMO_ENTER: no enter 2 in the conf"; exit 2;; esac;;
  *) echo "Q3_DEMO_ENTER 1 or 2"; exit 2;; esac
# Q3_DEMO_CAPTURE=N (2026-12-28, after row 251 (a): its picture 50 was a dropped frame): a fourth picture at frame N (1 to
# 9999), e.g. the first frame drawn after an attach on dropped frames; not with the menu's capture (the GLD takes four)
case ${Q3_DEMO_CAPTURE:-} in "") ;; [1-9]|[1-9][0-9]|[1-9][0-9][0-9]|[1-9][0-9][0-9][0-9])
  [ "$MENU" != 0 ] && { echo "Q3_DEMO_CAPTURE not with the menu's capture"; exit 2; }; CONF="$CONF;capture $Q3_DEMO_CAPTURE";;
  *) echo "Q3_DEMO_CAPTURE 1 to 9999"; exit 2;; esac
# Q3_DEMO_STREAMS=1: the conf word `streams shared` (App GLD r50d; off by default). Only this word can be added.
case ${Q3_DEMO_STREAMS:-0} in 0) ;; 1) CONF="$CONF;streams shared";; *) echo "Q3_DEMO_STREAMS 0 or 1"; exit 2;; esac
# Q3_DEMO_QUEUE=same (App GLD r51a, gpu/queue-same): the conf word `queue same` (a drawing with the last queued drawing's
# state goes without it; off by default); full: the word `queue full` written out
# Q3_DEMO_FSDROP=on|N (r53, decision 104's night): the conf word `fsdrop`: dropped frames count toward the attach; N (1000 to
# 15360) also caps the words at N while not attached, so the demo's frames drop before the attach as the map's do.
case ${Q3_DEMO_FSDROP:-} in "") ;; on) CONF="$CONF;fsdrop on";; [1-9][0-9][0-9][0-9]|1[0-5][0-9][0-9][0-9]) CONF="$CONF;fsdrop $Q3_DEMO_FSDROP";; *) echo "Q3_DEMO_FSDROP on or 1000 to 15360"; exit 2;; esac
case ${Q3_DEMO_QUEUE:-} in "") ;; same) CONF="$CONF;queue same";; full) CONF="$CONF;queue full";; *) echo "Q3_DEMO_QUEUE same or full"; exit 2;; esac
# Q3_DEMO_DEPTHFREE=1 (GLD r53e): the conf word `depthfree on`: a depth test no stored depth fails (writes off; GL_ALWAYS, or
# GL_LEQUAL at window depth 0) is dropped where the frame has no depth clear, instead of refusing the frame
case ${Q3_DEMO_DEPTHFREE:-0} in 0) ;; 1) CONF="$CONF;depthfree on";; *) echo "Q3_DEMO_DEPTHFREE 0 or 1"; exit 2;; esac
# Q3_DEMO_INFLIGHT=2 (2026-12-29, GLD r56): the conf's `inflight 2`, a frame on the whole screen built while the frame before
# is in flight (an AppG before r56 takes the word as a bad line: give it only with r56 or later)
# Q3_DEMO_HIDE=0 (2026-12-30, row 326): the conf without `hide window`, as the owner's play has it (a click could reach the
# desktop under a hidden window); `cover` (GLD r58b): hidden, with a window of the game's own in its place; row 184 measured 16 to 19 ms a frame in Apple's swap for a window in sight
case ${Q3_DEMO_HIDE:-1} in 1) ;; 0) CONF=$(printf '%s' "$CONF" | sed 's/;hide window;/;/');; cover) CONF=$(printf '%s' "$CONF" | sed 's/;hide window;/;hide cover;/');; *) echo "Q3_DEMO_HIDE 0, 1 or cover"; exit 2;; esac
case ${Q3_DEMO_INFLIGHT:-1} in 1) ;; 2) CONF="$CONF;inflight 2";; *) echo "Q3_DEMO_INFLIGHT 1 or 2"; exit 2;; esac
# Q3_DEMO_PROBE=N (2026-12-30, GLD r56c only, decision 135 (4)): the conf's test word `probe N` (1 to 8): N small submissions
# right after each frame handed over, to force a submit over a busy ring. It looks for a stop: only with the owner there.
case ${Q3_DEMO_PROBE:-0} in 0) ;; [1-8]) CONF="$CONF;probe $Q3_DEMO_PROBE";; *) echo "Q3_DEMO_PROBE 0 to 8"; exit 2;; esac
# Q3_DEMO_SPLIT=N (r50f, the lead's order received after 05:55): the conf word `split N` (500 to 7680 words; off by default).
case ${Q3_DEMO_SPLIT:-0} in 0) ;; [5-9][0-9][0-9]|[1-7][0-9][0-9][0-9]) CONF="$CONF;split $Q3_DEMO_SPLIT";; *) echo "Q3_DEMO_SPLIT 500 to 7999"; exit 2;; esac
# Q3_DEMO_TIMES=1 (row 230, decision 81): the conf word `times on` (the GLD's game-thread times a frame) and the game's
# `+set com_speeds 1` (its own times a frame in the console log). Q3_DEMO_MAP=NAME (row 230; the owner allowed the first map
# by script without playing, 08:46:54): no demo; q3.sh's menu mode with `+map NAME` for SECONDS, the pictures at frames 20,
# 50 and 80 of the map, then the game ended as in the menu row; nothing typed.
case ${Q3_DEMO_TIMES:-0} in 0) ;; 1) CONF="$CONF;times on"; EXTRA="$EXTRA +set com_speeds 1";; *) echo "Q3_DEMO_TIMES 0 or 1"; exit 2;; esac
MODE=timedemo; MAP=${Q3_DEMO_MAP:-}
case $MAP in "") ;; q3dm[0-9]|q3dm1[0-7]) [ "$MENU" = 0 ] || { echo "Q3_DEMO_MAP and Q3_DEMO_MENU: one of them"; exit 2; }; MODE=menu; EXTRA="+map $MAP${EXTRA#+set nextdemo quit}"; AFTER=3;; *) echo "Q3_DEMO_MAP q3dm0 to q3dm17"; exit 2;; esac
# Q3_DEMO_MAP_AFTER=N and Q3_DEMO_MAP_QUIT=N (decision 104, 12-28): the map entered after the attach, as a play from the
# menu enters it: the game's own `wait N` (N of its frames, the menu drawn meanwhile) before `map`, so the GLD's
# `fullscreen 30` attaches on the menu's frames; and `wait N` after `map`, then the game's own `quit` (no kill). Both 0 = as
# before. Command-line words only: no file of the game is changed.
WA=${Q3_DEMO_MAP_AFTER:-0}; WQ=${Q3_DEMO_MAP_QUIT:-0}
case $WA$WQ in *[!0-9]*) echo "Q3_DEMO_MAP_AFTER and Q3_DEMO_MAP_QUIT: numbers"; exit 2;; esac
if [ "$WA" != 0 ] || [ "$WQ" != 0 ]; then
  [ -n "$MAP" ] || { echo "Q3_DEMO_MAP_AFTER and Q3_DEMO_MAP_QUIT need Q3_DEMO_MAP"; exit 2; }
  [ "$WA" -ge 30 ] && [ "$WA" -le 3000 ] && [ "$WQ" -ge 100 ] && [ "$WQ" -le 20000 ] || { echo "Q3_DEMO_MAP_AFTER 30 to 3000, Q3_DEMO_MAP_QUIT 100 to 20000"; exit 2; }
  EXTRA="+wait $WA $EXTRA +wait $WQ +quit"
fi
# Q3_DEMO_KILLS=N (2026-12-30; the owner on row 321's hitch: "It was when I died and I respawned"): in a scripted map the
# game's own `kill` N times (1 to 8), spread over Q3_DEMO_MAP_QUIT's wait, and `g_forcerespawn 2`, so the player comes back
# after 2 s without a key. Needs Q3_DEMO_MAP and its wait. Command-line words only (id's code takes 32 of them; 27 here at most).
KILLS=${Q3_DEMO_KILLS:-0}; case $KILLS in 0) ;; [1-8]) [ -n "$MAP" ] && [ "$WQ" != 0 ] || { echo "Q3_DEMO_KILLS needs Q3_DEMO_MAP and Q3_DEMO_MAP_QUIT"; exit 2; }
  EXTRA=${EXTRA% +wait $WQ +quit}; EXTRA="+set g_forcerespawn 2 $EXTRA"; k=0; while [ $k -lt $KILLS ]; do EXTRA="$EXTRA +wait $((WQ / (KILLS + 1))) +kill"; k=$((k + 1)); done
  EXTRA="$EXTRA +wait $((WQ / (KILLS + 1))) +quit";; *) echo "Q3_DEMO_KILLS 0 to 8"; exit 2;; esac
# Q3_DEMO_BOTS=N (2026-12-30, after row 321: a play spends 28 ms between its frames, a scripted map 7): N computer players (1 to
# 5) by the game's own `addbot NAME 3`, right after `map`. Not `bot_minplayers`: the game appends its own addbot commands
# behind this line's `wait`, so in row 322 they ran only just before `quit`. No frag or time limit (the map would end), and
# the dead player comes back after 2 s. Only with Q3_DEMO_MAP. Command-line words: q3config is put back as always.
BOTS=${Q3_DEMO_BOTS:-0}; case $BOTS in 0) ;; [1-5]) [ -n "$MAP" ] || { echo "Q3_DEMO_BOTS needs Q3_DEMO_MAP"; exit 2; }
  k=0; add=; for b in sarge grunt major visor doom; do [ $k -lt $BOTS ] && add="$add +addbot $b 3"; k=$((k + 1)); done
  case $EXTRA in *"+map $MAP "*) EXTRA="${EXTRA%%+map $MAP *}+map $MAP +wait 100$add ${EXTRA#*+map $MAP }";; *) EXTRA="$EXTRA +wait 100$add";; esac
  EXTRA="+set fraglimit 0 +set timelimit 0 $EXTRA"; [ "$KILLS" != 0 ] || EXTRA="+set g_forcerespawn 2 $EXTRA";; *) echo "Q3_DEMO_BOTS 0 to 5"; exit 2;; esac
# Q3_DEMO_WALK=1 (2026-12-30, after row 324: opponents bring 6.9 ms between frames to 12, a play has 28; its player moves):
# the player walks, turns, jumps and shoots by the game's own words (`+forward` and so on; the command line cannot hold them,
# it splits at each +) from a small file, for Q3_DEMO_MAP_QUIT's frames. The file lies in /tmp/q3walk/baseq3, which the game
# reads as its second search folder (`fs_cdpath`; it writes nothing there); no key, no file of the game's folder. Removed after.
# 2: the player stands, and the game prints its place and direction (`viewpos`) every 100 waits (row 327).
WALK=${Q3_DEMO_WALK:-0}; case $WALK in 0) ;; 1|2) [ -n "$MAP" ] && [ "$WQ" != 0 ] && [ "$KILLS" = 0 ] || { echo "Q3_DEMO_WALK needs Q3_DEMO_MAP and Q3_DEMO_MAP_QUIT, not Q3_DEMO_KILLS"; exit 2; }
  EXTRA="+set fs_cdpath /tmp/q3walk ${EXTRA% +wait $WQ +quit} +exec osx360walk.cfg +quit"
  walk() { k=0; if [ $WALK = 2 ]; then while [ $k -lt $((WQ / 100)) ]; do printf 'viewpos\nwait 100\n'; k=$((k + 1)); done; return; fi; while [ $k -lt $((WQ / 400)) ]; do printf '+forward\nwait 70\n+left\nwait 25\n-left\n+attack\nwait 40\n-attack\nwait 45\n+moveup\nwait 10\n-moveup\n+moveright\nwait 40\n-moveright\n+right\nwait 45\n-right\n+attack\nwait 40\n-attack\n-forward\n+back\nwait 30\n-back\n+left\nwait 15\n-left\nwait 40\n'; k=$((k + 1)); done; };;
  *) echo "Q3_DEMO_WALK 0 to 2"; exit 2;; esac
# Q3_DEMO_POINTER=1 (row 327): q3-pointer.sh and pointer-try (built on the G5) in /tmp/qm move the pointer and click during
# the map; the result copied here as pointer.txt, /tmp/qm removed. Needs Q3_DEMO_WALK=2.
POINTER=${Q3_DEMO_POINTER:-0}; case $POINTER in 0) ;; 1) [ $WALK = 2 ] || { echo "Q3_DEMO_POINTER needs Q3_DEMO_WALK=2"; exit 2; };; *) echo "Q3_DEMO_POINTER 0 or 1"; exit 2;; esac
# Q3_DEMO_PRIMITIVES=0..3 (the lead's question of 18:2x on 12-27): the game's `+set r_primitives N` for this run, which
# decides how a surface reaches GL (in id's GPL renderer, R_DrawElements: 1 triangle strips by glArrayElement, 2 one
# glDrawElements per surface, 0 2 with compiled vertex arrays, else 1). The cvar is archived, so the game writes it into
# q3config.cfg at its quit; the script puts the file back byte for byte after it, as always.
# Q3_DEMO_RECORD=N (row 230's follow-up, the lead's decision 87): the conf word `record N`, the GLD's raster recording of
# frame N (version 3, with `lod`), for tools/gpu/raster-replay.c; copied here and removed from the Xbox after the game.
# (2026-12-28, row 262: up to 9999, so a frame of the menu after the demo can be recorded)
case ${Q3_DEMO_RECORD:-} in "") ;; [1-9]|[1-9][0-9]|[1-9][0-9][0-9]|[1-9][0-9][0-9][0-9]) CONF="$CONF;record $Q3_DEMO_RECORD";; *) echo "Q3_DEMO_RECORD 1 to 9999"; exit 2;; esac
# Q3_DEMO_WAIT=N (the lead's point (2) of 22:3x on 12-28: the attach again after a watchdog end, without the owner): the
# game's own `wait N` before `+set timedemo 1 +demo four`, so its main menu draws N of its frames first (the GLD may attach
# there, then the menu's Apple frames let the kernel's watchdog end it) and the demo's GPU frames must attach again.
# Timedemo mode only (not with Q3_DEMO_MENU or Q3_DEMO_MAP). Command-line words only: no file of the game is changed.
WAITF=${Q3_DEMO_WAIT:-0}; case $WAITF in *[!0-9]*) echo "Q3_DEMO_WAIT: a number"; exit 2;; esac
if [ "$WAITF" != 0 ]; then
  [ "$MENU" = 0 ] && [ -z "$MAP" ] || { echo "Q3_DEMO_WAIT only in timedemo mode"; exit 2; }
  [ "$WAITF" -ge 50 ] && [ "$WAITF" -le 3000 ] || { echo "Q3_DEMO_WAIT 50 to 3000"; exit 2; }
  EXTRA="$EXTRA +wait $WAITF"
fi
# Q3_DEMO_TWICE=N (after row 266: this conf's menu never attaches, so a menu first cannot end an attach): the demo, then
# the game's own `wait N` (counted from the first demo's start: its load and its 1,260 frames, then menu frames), then
# the demo again, all on the command line; no `nextdemo quit` (the game stays in its menu after the second demo and is
# ended as in Q3_DEMO_MENU: the quit, then a kill of its pid). The first demo attaches, the menu after it lets the
# watchdog end the attach (row 265), and the second demo's GPU frames must attach again. The pictures are the first
# demo's. 1300 to 4000.
TW=${Q3_DEMO_TWICE:-0}; case $TW in *[!0-9]*) echo "Q3_DEMO_TWICE: a number"; exit 2;; esac
if [ "$TW" != 0 ]; then
  [ "$MENU" = 0 ] && [ -z "$MAP" ] && [ "$WAITF" = 0 ] || { echo "Q3_DEMO_TWICE not with Q3_DEMO_MENU, Q3_DEMO_MAP or Q3_DEMO_WAIT"; exit 2; }
  [ "$TW" -ge 1300 ] && [ "$TW" -le 4000 ] || { echo "Q3_DEMO_TWICE 1300 to 4000"; exit 2; }
  # After row 267 (decision 112): the game's `wait` counts about two a frame (1,380 ran out near the first demo's frame
  # 658), so the first demo's load and 1,260 frames take about 2,600. Q3_DEMO_TWICE_QUIT=1 sets `nextdemo quit` just
  # before the second demo, so the game ends by its own quit after it (in the menu the quit by Apple Event does not end
  # it: queue 125, row 267); Q3_DEMO_TWICE_AFTER=N (60 to 240, default 90) is the wait after the first result line,
  # which must hold the menu, the second demo and the quit.
  TQ=${Q3_DEMO_TWICE_QUIT:-0}; TA=${Q3_DEMO_TWICE_AFTER:-90}
  case $TQ in 0) NQ=;; 1) NQ=" +set nextdemo quit";; *) echo "Q3_DEMO_TWICE_QUIT 0 or 1"; exit 2;; esac
  case $TA in *[!0-9]*|"") echo "Q3_DEMO_TWICE_AFTER: a number"; exit 2;; esac
  [ "$TA" -ge 60 ] && [ "$TA" -le 240 ] || { echo "Q3_DEMO_TWICE_AFTER 60 to 240 (q3.sh's Q3_AFTER limit)"; exit 2; }
  MODE=menu; AFTER=$TA; EXTRA="${EXTRA#+set nextdemo quit} +set timedemo 1 +demo four +wait $TW$NQ +demo four"
fi
case ${Q3_DEMO_PRIMITIVES:-} in "") ;; [0-3]) EXTRA="$EXTRA +set r_primitives $Q3_DEMO_PRIMITIVES";; *) echo "Q3_DEMO_PRIMITIVES 0 to 3"; exit 2;; esac
# Q3_DEMO_PURE=0 (2026-12-29, the lead's map 3 of the owner's four): the game's `+set sv_pure 0`, so a local map's client may
# load the native cgame (id's cl_cgame.c: a client connected to a pure server loads only qvms; sv_init.c registers sv_pure
# "1", CVAR_SYSTEMINFO, not archived, so the settings file does not keep it). Read from the GPL source, not the Mac binary.
case ${Q3_DEMO_PURE:-} in "") ;; 0) EXTRA="$EXTRA +set sv_pure 0";; *) echo "Q3_DEMO_PURE 0 or unset"; exit 2;; esac
# Q3_MENU_OWNER (as in q3-menu-check.sh): an attended run. The owner watches and says what the menu looked like; the
# owner's words and their time go here (logged); the idle condition is not asked, and the start is announced, then 5 s.
OWNER=${Q3_MENU_OWNER:-}
FLOOR=${Q3_DEMO_FREE_FLOOR:-20000}; case $FLOOR in ""|*[!0-9]*) echo "Q3_DEMO_FREE_FLOOR: a number of pages"; exit 2;; esac
if [ -n "$OWNER" ]; then log "1) attended: the owner's word: $OWNER"
else
log "1) nobody at the console?"
# 2026-12-28 (the lead's question after row 244): step 3 makes its own pointer move when the screen saver could start
# during the run (idle 900 s or more; Tiger starts it at 1,200 s whatever the setting) and writes its time and the idle
# before it to /var/tmp/q3-demo-move. The idle check also passes when there was no input since that move ("own move"),
# and the move came after at least 600 s of idle: the console's idle since then is the script's, not a person's.
idle=$(xbox 'ss=$(ps -axco command | grep -c "^ScreenSaverEngine$"); i=$(ioreg -c IOHIDSystem | awk "/HIDIdleTime/ {print int(\$NF/1000000000); exit}"); echo "$ss $i $(date +%s) $(cat /var/tmp/q3-demo-move 2>/dev/null)"'); echo "screen saver, idle s, now, own move, idle before it: $idle" | tee -a "$out/check.txt"
if [ $DRY = 0 ]; then set -- $idle
  own=0; [ -n "${4:-}" ] && [ "${5:-0}" -ge 600 ] && [ "${2:-0}" -ge $(( ${3:-0} - ${4:-0} - 2 )) ] && own=1
  [ "${1:-0}" -ge 1 ] || [ "${2:-0}" -ge 600 ] || [ $own = 1 ] || { log "the console is in use: nothing done"; exit 1; }
  [ $own = 1 ] && [ "${2:-0}" -lt 600 ] && log "no input since this script's own move $(( ${3:-0} - ${4:-0} )) s ago (after ${5:-0} s of idle)"
fi
fi
log "2) helpers, the settings file's copy"
xbox "mkdir -p /tmp/q3 /tmp/sw && ps -axco command | grep -qx Quake3 && { echo 'Quake3 runs: stopped'; exit 1; }; [ -f \"$CFG\" ] && cp -p \"$CFG\" /tmp/q3/q3config.before && md5 -q /tmp/q3/q3config.before | sed 's/^/q3config before: /'" | tee -a "$out/check.txt"
# 2026-12-29 (decision 133 (3)): the copy above lived only in /tmp/q3, and a restart empties /tmp: after the silence of
# 15:23 (row 309's map 4) the owner's file could not be put back. So a second copy goes to a durable folder of the login
# user's, outside the game's folder, under a dated name, and is checked there against the live file before anything else;
# without it the run stops here. The put-back below still uses /tmp's copy; the durable copies stay as the record.
dur=$(xbox "D=\"\$HOME/Library/Application Support/OSX360/q3config-saves\"; mkdir -p \"\$D\" && n=\"\$D/q3config.cfg.before-\$(date +%Y%m%d-%H%M%S)\" && cp -p \"$CFG\" \"\$n\" && sync && a=\$(md5 -q \"$CFG\") && b=\$(md5 -q \"\$n\") && [ \"\$a\" = \"\$b\" ] && echo \"q3config durable copy: \${n##*/} \$b\"")
echo "$dur" | tee -a "$out/check.txt"
[ $DRY = 1 ] || echo "$dur" | grep -q '^q3config durable copy: q3config.cfg.before-[0-9-]* [0-9a-f]\{32\}$' || { log "the durable copy of q3config failed: nothing staged, stopped"; xbox "rm -rf /tmp/q3/q3config.before /tmp/sw"; exit 1; }
copy osx360-build/gpu/q3/pfcheck /tmp/q3/pfcheck befef6fa79614b20d23cb8da67d76c95
copy osx360-build/gpu/wake/saver-wake /tmp/sw/saver-wake 310a660e6e441394530be4fbfd6ec07c
log "2b) the pixel-format check with this GLD in a renderer folder of its own (nothing else staged before it)"
xbox "rm -rf /tmp/q3/f-chk && mkdir -p /tmp/q3/f-chk/GLDriverXenosApp.bundle && for b in /System/Library/Frameworks/OpenGL.framework/Resources/*.bundle; do n=\`basename \$b\`; case \$n in GLDriver.bundle|GLDriverXenos*.bundle) ;; *) ln -s \"\$b\" /tmp/q3/f-chk/\$n;; esac; done && echo folder" | tee -a "$out/check.txt"
if [ $DRY = 1 ]; then echo "DRY copy g5:$APP to xbox:/tmp/q3/f-chk/GLDriverXenosApp.bundle/GLDriverXenosApp ($APP_MD5)"; else
  (set -o pipefail; timeout 60 ssh $S -n g5 "cat $APP" | timeout 60 ssh $S xbox "cat > /tmp/q3/f-chk/GLDriverXenosApp.bundle/GLDriverXenosApp && [ \$(md5 -q /tmp/q3/f-chk/GLDriverXenosApp.bundle/GLDriverXenosApp) = $APP_MD5 ]") || { log "the GLD's copy failed or its md5 differs: stopped"; xbox "rm -rf /tmp/q3/f-chk"; exit 1; }
fi
pf=$(xbox "GL_RESOURCES=/tmp/q3/f-chk/ /tmp/q3/pfcheck 2>&1 | head -6; rm -rf /tmp/q3/f-chk"); echo "$pf" | tee -a "$out/check.txt"
[ $DRY = 1 ] || echo "$pf" | grep -q '^context made' || { log "pfcheck with this GLD made no context: nothing staged, stopped"; xbox "rm -rf /tmp/q3/pfcheck /tmp/q3/q3config.before /tmp/sw"; exit 1; }
log "3) the screen saver ended by a pointer move, if it runs or could start during the run (idle 900 s or more)"
xbox 'b=$(ioreg -c IOHIDSystem | awk "/HIDIdleTime/ {print int(\$NF/1000000000); exit}"); if ps -axco command | grep -qx ScreenSaverEngine || [ "$b" -ge 900 ]; then /tmp/sw/saver-wake; for i in 1 2 3 4 5 6 7 8 9 10; do sleep 1; ps -axco command | grep -qx ScreenSaverEngine || break; done; echo "$(date +%s) $b" > /var/tmp/q3-demo-move; echo "own pointer move (idle was $b s)"; fi; echo "screen saver now: $(ps -axco command | grep -c "^ScreenSaverEngine$")"' | tee -a "$out/check.txt"
if [ $WALK != 0 ]; then w5=$(walk | md5sum | cut -c1-32)
  if [ $DRY = 1 ]; then echo "DRY the walk ($(walk | wc -c) bytes, $w5) to xbox:/tmp/q3walk/baseq3/osx360walk.cfg"; else
    (set -o pipefail; walk | timeout 60 ssh $S xbox "rm -rf /tmp/q3walk && mkdir -p /tmp/q3walk/baseq3 && cat > /tmp/q3walk/baseq3/osx360walk.cfg && [ \$(md5 -q /tmp/q3walk/baseq3/osx360walk.cfg) = $w5 ]") || { log "the walk's copy failed: nothing started, stopped"; xbox "rm -rf /tmp/q3walk /tmp/q3/pfcheck /tmp/q3/q3config.before /tmp/sw"; exit 1; }
    log "the walk staged in /tmp/q3walk ($w5)"; fi; fi
xbox "ls /var/tmp/xenos-capture.*.raw 2>/dev/null | sort > /tmp/q3/caps-before; echo captures before: \$(wc -l < /tmp/q3/caps-before); ls /var/tmp/xenos-record.*.bin 2>/dev/null | sort > /tmp/q3/recs-before; echo records before: \$(wc -l < /tmp/q3/recs-before)" | tee -a "$out/check.txt"
# 2026-12-28 (the lead's decision 96, point 4): the free pages at the run's start. Below Q3_DEMO_FREE_FLOOR (20,000 pages
# of 4 KiB by default: row 236's slow judged run began at 15,671, the four others of that boot at 24,893 to 35,538) the
# start waits up to 120 s for them, then runs anyway and is marked. No run is dropped or repeated for it.
# floor-begin
log "3c) the free pages at the start (floor $FLOOR pages)"
if [ $DRY = 1 ]; then xbox "vm_stat"; else
  freeNow() { xbox "vm_stat" | awk '/Pages free/ {print $3+0}'; }
  f=$(freeNow); waited=0
  while [ "${f:-0}" -lt $FLOOR ] && [ $waited -lt 120 ]; do sleep 10; waited=$((waited + 10)); f=$(freeNow); done
  if [ "${f:-0}" -ge $FLOOR ]; then echo "free pages at the start: $f (floor $FLOOR, waited $waited s)"
  else echo "free pages at the start: ${f:-unread} BELOW THE FLOOR $FLOOR after $waited s: run anyway, MARKED"; fi | tee -a "$out/check.txt"
fi
# floor-end
# 2026-12-28 (decision 97): this run's XenosGPU kernel lines, kept in kernel-xenos.txt at the end: the kernel lines of
# system.log counted now (read by sudo grep "kernel\[0\]" only), the lines after them taken at step 6
if [ $DRY = 1 ]; then xbox 'sudo grep -c "kernel\[0\]" /var/log/system.log'; kb=0; else
  kb=$(xbox 'sudo grep -c "kernel\[0\]" /var/log/system.log'); case $kb in ""|*[!0-9]*) kb=unread;; esac
  echo "kernel lines before: $kb" | tee -a "$out/check.txt"
fi
if [ $GS = 1 ]; then
  log "3b) gpusys's two reads before the game; the sampler started (once a second: time, frames, drain submits)"
  xbox "mkdir -p /tmp/gs && rm -f /tmp/gs/stop /tmp/gs/samples.txt /tmp/gs/pid && echo gs folder" | tee -a "$out/check.txt"
  copy $XG /tmp/gs/xenos-gpu $XGMD5
  copy $FP /tmp/gs/fs-props $FPMD5
  SMD5=$(md5sum "$here/q3-gpu-sample.sh" | cut -c1-32)
  if [ $DRY = 1 ]; then echo "DRY copy q3-gpu-sample.sh to xbox:/tmp/gs/sample.sh ($SMD5)"; else
    (set -o pipefail; timeout 60 ssh $S xbox "cat > /tmp/gs/sample.sh && chmod 755 /tmp/gs/sample.sh && [ \$(md5 -q /tmp/gs/sample.sh) = $SMD5 ]") < "$here/q3-gpu-sample.sh" || { log "the sampler's copy failed or its md5 differs: stopped"; xbox "rm -rf /tmp/gs"; exit 1; }
  fi
  xbox "cd /tmp/gs && ./xenos-gpu status; ./fs-props XenosGPUDrainSubmits XenosGPUPriorityPresents" | sed 's/^/gpu before: /' | tee -a "$out/check.txt"
  xbox "cd /tmp/gs && (nohup sh sample.sh > /dev/null 2>&1 < /dev/null &); sleep 2; echo sampler pid \$(cat pid 2>/dev/null), samples \$(wc -l < samples.txt 2>/dev/null)" | tee -a "$out/check.txt"
fi
if [ $PROF != 0 ]; then
  log "3c) the sample watcher (q3-profile.sh): Quake3's pid$( [ $PFROM = attach ] && echo ", the kernel's attach line"), then $PROF s, then sample 10 s at 10 ms"
  PMD5=$(md5sum "$here/q3-profile.sh" | cut -c1-32)
  xbox "sudo rm -rf /tmp/qp; mkdir -p /tmp/qp && echo qp folder" | tee -a "$out/check.txt"
  if [ $DRY = 1 ]; then echo "DRY copy q3-profile.sh to xbox:/tmp/qp/profile.sh ($PMD5)"; else
    (set -o pipefail; timeout 60 ssh $S xbox "cat > /tmp/qp/profile.sh && chmod 755 /tmp/qp/profile.sh && [ \$(md5 -q /tmp/qp/profile.sh) = $PMD5 ]") < "$here/q3-profile.sh" || { log "the watcher's copy failed or its md5 differs: stopped"; xbox "sudo rm -rf /tmp/qp"; exit 1; }
  fi
  xbox "cd /tmp/qp && (nohup sh profile.sh $PROF $PFROM > /dev/null 2>&1 < /dev/null &); sleep 1; echo watcher started" | tee -a "$out/check.txt"
fi
if [ $POINTER = 1 ]; then
  xbox "rm -rf /tmp/qm; mkdir -p /tmp/qm && echo pointer folder" | tee -a "$out/check.txt"
  copy osx360-build/gpu/wake/pointer-try2 /tmp/qm/pointer-try a688a7ef1392d82aa2f633e97b77e4f3
  QM5=$(md5sum "$here/q3-pointer.sh" | cut -c1-32)
  if [ $DRY = 1 ]; then echo "DRY copy q3-pointer.sh to xbox:/tmp/qm/pointer.sh ($QM5)"; else
    (set -o pipefail; timeout 60 ssh $S xbox "cat > /tmp/qm/pointer.sh && [ \$(md5 -q /tmp/qm/pointer.sh) = $QM5 ]") < "$here/q3-pointer.sh" || { log "the pointer script's copy failed: nothing started, stopped"; xbox "rm -rf /tmp/qm /tmp/q3walk /tmp/q3/pfcheck /tmp/q3/q3config.before /tmp/sw"; exit 1; }; fi
  xbox "cd /tmp/qm && (nohup sh pointer.sh > /dev/null 2>&1 < /dev/null &); sleep 1; echo pointer script started" | tee -a "$out/check.txt"
fi
log "4) q3.sh timedemo for at most $SEC s (started windowed; the GLD puts it on the whole screen)"
[ -n "$OWNER" ] && { log "ANNOUNCED: Quake 3's demo starts in 5 s, on the whole screen; please touch nothing until it has quit"; [ $DRY = 1 ] || sleep 5; }
if [ $DRY = 1 ]; then echo "DRY q3.sh Q3_MODE=$MODE Q3_EXTRA=$EXTRA Q3_AFTER=$AFTER Q3_SECONDS=$SEC Q3_OUT=$OUT Q3_APP=$APP Q3_CONF=$CONF" | cut -c1-240
  # since row 271 (its first try was void by q3.sh's own Q3_AFTER check, which this dry run never reached): q3.sh's dry
  # mode runs here too (it makes no ssh call and writes no file), so its checks count in every dry run
  qd=$(Q3_ROOT=0 Q3_MODE=$MODE Q3_EXTRA="$EXTRA" Q3_AFTER=$AFTER Q3_SECONDS=$SEC Q3_OUT=$OUT Q3_APP=$APP Q3_APP_MD5=$APP_MD5 Q3_CONF="$CONF" "$here/q3.sh" --dry 2>&1) || { echo "$qd" | tail -1; echo "q3.sh's dry run refused: stopped"; exit 2; }
  echo "q3.sh's dry run: accepted"
else Q3_ROOT=0 Q3_MODE=$MODE Q3_EXTRA="$EXTRA" Q3_AFTER=$AFTER Q3_SECONDS=$SEC Q3_OUT=$OUT Q3_APP=$APP Q3_APP_MD5=$APP_MD5 Q3_CONF="$CONF" "$here/q3.sh" 2>&1 | tee -a "$out/check.txt"; fi
if [ $POINTER = 1 ]; then
  if [ $DRY = 1 ]; then echo "DRY copy xbox:/tmp/qm/out.txt"; : > "$out/pointer.txt"; else timeout 60 ssh $S -n xbox "cat /tmp/qm/out.txt" > "$out/pointer.txt"; fi
  xbox "rm -rf /tmp/qm; [ ! -e /tmp/qm ] && echo pointer folder removed: 1" | tee -a "$out/check.txt"; sed 's/^/pointer: /' "$out/pointer.txt"
fi
if [ $PROF != 0 ]; then
  log "4p) the sample copied here; /tmp/qp removed"
  xbox "cd /tmp/qp; i=0; while [ \$i -lt 90 ]; do i=\$((i + 1)); [ \$(wc -l < at 2>/dev/null || echo 0) -ge 2 ] && break; grep -q Quake3 at 2>/dev/null && break; sleep 1; done; echo sample pid \$(cat pid 2>/dev/null), seen \$(cat seen 2>/dev/null || echo -), at \$(cat at 2>/dev/null | tr '\\n' ' '), lines \$(wc -l < sample.txt 2>/dev/null); tail -2 out 2>/dev/null" | tee -a "$out/check.txt"
  if [ $DRY = 1 ]; then echo "DRY copy xbox:/tmp/qp/sample.txt"; : > "$out/sample.txt"; else timeout 60 ssh $S -n xbox "sudo cat /tmp/qp/sample.txt" > "$out/sample.txt"; fi
  xbox "sudo rm -rf /tmp/qp; ls -d /tmp/qp 2>&1 | grep -c 'No such' | sed 's/^/sample folder removed: /'" | tee -a "$out/check.txt"
fi
if [ $GS = 1 ]; then
  log "4a) the sampler stopped; gpusys's two reads after the game; the samples copied here"
  xbox "touch /tmp/gs/stop; sleep 2; p=\$(cat /tmp/gs/pid 2>/dev/null); [ -n \"\$p\" ] && kill \$p 2>/dev/null; cd /tmp/gs && ./xenos-gpu status; ./fs-props XenosGPUDrainSubmits XenosGPUPriorityPresents; echo samples \$(wc -l < samples.txt)" | sed 's/^/gpu after: /' | tee -a "$out/check.txt"
  if [ $DRY = 1 ]; then echo "DRY copy xbox:/tmp/gs/samples.txt"; : > "$out/gpu-samples.txt"; else timeout 60 ssh $S -n xbox "cat /tmp/gs/samples.txt" > "$out/gpu-samples.txt"; fi
  LC_ALL=C awk 'NF == 3 && $2 ~ /^[0-9]+$/ && $3 ~ /^[0-9]+$/ { n++; t[n] = $1; f[n] = $2; s[n] = $3 }
       END { a = 0; b = 0; for (i = 2; i <= n; i++) if (s[i] > s[i - 1]) { if (!a) a = i - 1; b = i }
             if (a && b && t[b] > t[a]) printf "gpu samples: %d rows; the span where the drain submits rise: %d s (rows %d to %d), frames %d, the desktop'"'"'s presents a second %.1f\n", n, t[b] - t[a], a, b, f[b] - f[a], (f[b] - f[a]) / (t[b] - t[a]);
             else printf "gpu samples: %d rows; no rise of the drain submits found\n", n }' "$out/gpu-samples.txt" | tee -a "$out/check.txt"
  xbox "rm -rf /tmp/gs; ls -d /tmp/gs 2>&1 | grep -c 'No such' | sed 's/^/sampler folder removed: /'" | tee -a "$out/check.txt"
fi
log "4b) the captured pictures (new since the start) copied here and removed from the Xbox"
[ $WALK != 0 ] && xbox "ls /tmp/q3walk/baseq3; rm -rf /tmp/q3walk; [ ! -e /tmp/q3walk ] && echo walk folder removed: 1" | tee -a "$out/check.txt"
caps=$(xbox "ls /var/tmp/xenos-capture.*.raw 2>/dev/null | sort | comm -13 /tmp/q3/caps-before - | tr '\\n' ' '")
for c in $caps; do case $c in /var/tmp/xenos-capture.[0-9]*.raw) ;; *) continue;; esac
  if [ $DRY = 1 ]; then echo "DRY copy xbox:$c"; else timeout 60 ssh $S -n xbox "cat $c" > "$out/$(basename "$c")" && xbox "rm -f $c"; fi; done
echo "captures: $caps" | tee -a "$out/check.txt"; [ $DRY = 1 ] || (cd "$out" && md5sum xenos-capture.*.raw 2>/dev/null | tee -a check.txt)
if [ -n "${Q3_DEMO_RECORD:-}" ]; then
  log "4c) the raster recordings (new since the start) copied here and removed from the Xbox"
  recs=$(xbox "ls /var/tmp/xenos-record.*.bin 2>/dev/null | sort | comm -13 /tmp/q3/recs-before - | tr '\\n' ' '")
  for c in $recs; do case $c in /var/tmp/xenos-record.[0-9]*.bin) ;; *) continue;; esac
    if [ $DRY = 1 ]; then echo "DRY copy xbox:$c"; else timeout 120 ssh $S -n xbox "cat $c" > "$out/$(basename "$c")" && xbox "rm -f $c"; fi; done
  echo "records: $recs" | tee -a "$out/check.txt"; [ $DRY = 1 ] || (cd "$out" && md5sum xenos-record.*.bin 2>/dev/null | tee -a check.txt)
fi
log "5) the settings file back, root's files, the install removed"
xbox "sleep 2; ps -axco command | grep -c -x Quake3 | sed 's/^/Quake3 running: /'; if [ -f /tmp/q3/q3config.before ]; then a=\$(md5 -q \"$CFG\"); echo \"q3config after the game: \$a\"; cmp -s /tmp/q3/q3config.before \"$CFG\" || cp -p /tmp/q3/q3config.before \"$CFG\"; cmp -s /tmp/q3/q3config.before \"$CFG\" && echo 'q3config equal to before' || echo 'q3config DIFFERS'; fi; echo \"root-owned in the game's folder: \$(find \"\$HOME/Library/Application Support/Quake3\" -user root 2>/dev/null | wc -l)\"; ls /Library/OSX360/XenosGLDApp.conf 2>&1 | grep -c 'No such' | sed 's/^/conf absent: /'; rm -rf /tmp/q3/f-app /tmp/q3/pfcheck /tmp/q3/q3config.before /tmp/q3/caps-before /tmp/sw; ls -d /tmp/q3/f-app 2>&1 | grep -c 'No such' | sed 's/^/App GLD removed: /'" | tee -a "$out/check.txt"
log "5b) this run's XenosGPU kernel lines (kernel-xenos.txt)"
if [ "$kb" = unread ]; then echo "kernel lines: the count before was not read: none kept" | tee -a "$out/check.txt"
else xbox "sudo grep 'kernel\[0\]' /var/log/system.log | tail -n +$((kb + 1)) | grep XenosGPU" > "$out/kernel-xenos.txt"
  echo "kernel XenosGPU lines of this run: $(wc -l < "$out/kernel-xenos.txt")" | tee -a "$out/check.txt"; fi
log "6) health, vm_stat"
if [ $DRY = 1 ]; then echo "DRY xbox-health.sh"; else "$top/osx360-drivers/tools/host/xbox-health.sh" "$out/health-after.txt" 2>&1 | tail -15 | tee -a "$out/check.txt"; fi
xbox "vm_stat" | awk '/Pages free/ {f=$3} /Pages inactive/ {i=$3} /Pages wired/ {w=$4} /^Pageins/ {pi=$2} /^Pageouts/ {po=$2} END {printf "after: vm_stat free %s inactive %s wired %s (pages of 4 KiB) pageins %s pageouts %s\n", f, i, w, pi, po}' | tr -d . | tee -a "$out/check.txt"
log "done: $out"
