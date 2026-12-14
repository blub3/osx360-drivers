#!/bin/bash
# b01-run.sh: the checks of the kernel build "b01" (roadmap B-01 screen surface, E-01 (c) cursor test, E-05 dumps),
# criteria in docs/gpu-driver-plan.md (log entry "B-01 prepared"). Never reboots, never restarts the GUI, never unloads.
# BUILD=b02 b01-run.sh ...: the same for a later build, staged as /Library/OSX360Dev/xenos-$BUILD (results in
# ../gpu-work/$BUILD); the tools stay in ~/b01. b02: the desktop present with point sampling (log "b02 prepared").
#
#   b01-run.sh stage            any time: copies the G5's build into /Library/OSX360Dev/xenos-b01 (its Info.plist with
#                               XenosGPUScreenTest, XenosGPUCursorTest and XenosGPUScreen added; the last lets B-03's
#                               direct GLD attach from WindowServer), xenos-test and xenos-gpu into ~/b01;
#                               checks every MD5. Touches nothing that is loaded.
#   b01-run.sh STEP...          after a fresh boot, in this order (each stops the run at its first failure):
#     load      no XenosGPU loaded yet: load xenos-b01 once; markers PASS, GPU running, heap empty, "dump at load"
#     health    tools/host/xbox-health.sh (31 runs of the regression suite: software mode unchanged)
#     dumps     the E-05 dumps "at load" and "after 100 presents" are in the kernel log (copied to gpu-work/b01)
#     cursor    E-01 (c): xenos-gpu cursor-test confirm (the owner watches the screen centre for 8 s), then health
#     short     xenos-test screen 20: shown, no refusal, detached, status 0; then health
#     keep      xenos-test screen 10 keep: the client exits attached; status 0 within 1 s; then health
#     kill      10 times: screen 60 in the background, shown, kill -9, status 0 within 1,000 ms; then health
#     long      xenos-test screen 660: at least 36,000 presents, no refusal, no frame over 1 s; then health
#     seed      (b02) screen-compare: the surface's seed and an exact upload read back equal to Tiger's framebuffer
#     paced     (b05, B-09) xenos-test screen 20 paced: every frame after XenosGPU's screen wait, each wait done in its
#               window, none late, no timeout; then health
#     sweep     (b04 on, B-02's first form) pointer-sweep 1000 60: every check 0 pixels; then health
#     drawn     (b06, B-02's second form) pointer-sweep 1000 60 stale: XenosGPU agrees, every sweep check within 2, the 20
#               fills under the pointer within 2; kernel: "pointer drawn by XenosGPU" and its end with 0 late; then health
#     vblank    (b07, B-09) xenos-test screen 20 vblank: the wait for the blank no longer keeps the first present from its
#               flip (b06: "did not flip within 100 ms" after 7 frames): PASS, no such kernel line; then health
#     hold      (b07, b06-4's fault) pointer-under hold: every framebuffer write held by XenosGPU; after the moves 0 pixels
#               unlike, the pointer drawn before and after every move; kernel "pointer holds" line; then health. Moves
#               the pointer and writes into the visible framebuffer for about 15 s: nobody at the mouse.
# G5OUT=osx360-build/tools-out/b05 (b05 on): where stage takes xenos-test and xenos-gpu from (default tools-out/b01), and
# pointer-sweep if it is there. CACHED=1 (b06): the stage also sets XenosGPUCachedReadbackWindowServer (h5's opt-in: the
# WindowServer GLD may have a cached readback target; the GLD uses it for surface reads in "lazy" mode only).
# KEYS="XenosGPUXeGInitFirst ..." (b17): the stage also sets these personality keys to true.
# Every step's output goes to ../gpu-work/b01/STEP.out.
case " $* " in *" --dry "*) ;; *) "$(dirname "$0")/../gpu/one-cpu.sh" --cpu-only || exit 1;; esac   # 2026-12-14: the default has three processors; this script loads XenosGPU by hand
set -u
BUILD=${BUILD:-b01}; [[ "$BUILD" =~ ^b[0-9][0-9]$ ]] || { echo "BUILD must look like b02"; exit 2; }
here=$(cd "$(dirname "$0")/../.." && pwd); work=$here/../gpu-work/$BUILD; mkdir -p "$work"
S="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=15"
K=/Library/OSX360Dev/xenos-$BUILD/XenosGPU.kext
G5OUT=${G5OUT:-osx360-build/tools-out/b01}
crashes=
stop() { echo "$BUILD: STOPPED at $1"; exit 1; }
health() {
  "$here/tools/host/xbox-health.sh" ${crashes:+--crashes $crashes} "$work/health-$1.out" | tail -1
  grep -q 'HEALTH PASS' "$work/health-$1.out" || stop "health after $1"
}

stage() {
  local tmp; tmp=$(mktemp -d)
  $S -n g5 "cd ~/osx360-build/gpu-build/XenosGPU/build_kext_tiger && tar cf - XenosGPU.kext" > "$tmp/kext.tar" || stop "kext from the G5"
  $S -n g5 "cd ~/$G5OUT && tar cf - xenos-test xenos-gpu \$(ls pointer-sweep pointer-under 2>/dev/null) && cd ~/osx360-build/tools-out/gld && tar cf - screen-compare" > "$tmp/tools.tar" || stop "tools from the G5"
  (cd "$tmp" && tar xf kext.tar && tar xif tools.tar)
  perl -0pi -e 's|(<key>IOMatchCategory</key>)|<key>XenosGPUCursorTest</key>\n\t\t\t<true/>\n\t\t\t<key>XenosGPUScreen</key>\n\t\t\t<true/>\n\t\t\t<key>XenosGPUScreenTest</key>\n\t\t\t<true/>\n\t\t\t$1|' \
    "$tmp/XenosGPU.kext/Contents/Info.plist"
  grep -c 'XenosGPUCursorTest\|XenosGPUScreen' "$tmp/XenosGPU.kext/Contents/Info.plist" | grep -qx 3 || stop "plist keys"
  if [ "${CACHED:-0}" = 1 ]; then
    perl -0pi -e 's|(<key>IOMatchCategory</key>)|<key>XenosGPUCachedReadbackWindowServer</key>\n\t\t\t<true/>\n\t\t\t$1|' \
      "$tmp/XenosGPU.kext/Contents/Info.plist"
    grep -c 'XenosGPUCachedReadbackWindowServer' "$tmp/XenosGPU.kext/Contents/Info.plist" | grep -qx 1 || stop "plist key CACHED"
  fi
  for key in ${KEYS:-}; do   # KEYS="NAME ..." (b17 on): more XenosGPU personality keys, each set to true
    [[ "$key" =~ ^XenosGPU[A-Za-z0-9]+$ ]] || stop "key name $key"
    perl -0pi -e "s|(<key>IOMatchCategory</key>)|<key>$key</key>\n\t\t\t<true/>\n\t\t\t\$1|" "$tmp/XenosGPU.kext/Contents/Info.plist"
    grep -c "<key>$key</key>" "$tmp/XenosGPU.kext/Contents/Info.plist" | grep -qx 1 || stop "plist key $key"
  done
  local extra=; [ -f "$tmp/pointer-sweep" ] && extra=pointer-sweep
  [ -f "$tmp/pointer-under" ] && extra="$extra pointer-under"
  local want; want=$(cd "$tmp" && md5sum XenosGPU.kext/Contents/MacOS/XenosGPU XenosGPU.kext/Contents/Info.plist xenos-test xenos-gpu screen-compare $extra | cut -c1-32 | tr '\n' ' ')
  (cd "$tmp" && tar cf - XenosGPU.kext) | $S xbox "sudo mkdir -p /Library/OSX360Dev/xenos-$BUILD && cd /Library/OSX360Dev/xenos-$BUILD &&
    sudo rm -rf XenosGPU.kext && sudo tar xmf - && sudo chown -R root:wheel XenosGPU.kext && sudo chmod -R go-w XenosGPU.kext" || stop "kext to the Xbox"
  (cd "$tmp" && tar cf - xenos-test xenos-gpu screen-compare $extra) | $S xbox "mkdir -p ~/b01 && cd ~/b01 && tar xf -" || stop "tools to the Xbox"
  local got; got=$($S -n xbox "md5 -q $K/Contents/MacOS/XenosGPU $K/Contents/Info.plist ~/b01/xenos-test ~/b01/xenos-gpu ~/b01/screen-compare $(for e in $extra; do printf '~/b01/%s ' $e; done)" | tr '\n' ' ')
  rm -rf "$tmp"
  echo "staged: binary, plist, xenos-test, xenos-gpu, screen-compare${extra:+, $extra} = $got"
  [ "$got" = "$want" ] || stop "MD5 on the Xbox ($want)"
}

load() {
  $S -n xbox 'kextstat | grep -q XenosGPU' && stop "load: a XenosGPU is already loaded on this boot (one start per boot)"
  # The kind of boot (osx360/CLAUDE.md, section 12): BootXCacheHits 0xc2 = driver cache, 0x6081 = drivers one by one.
  $S -n xbox 'echo "boot: $(sysctl -n kern.boottime | sed "s/^.*} //"), $(ioreg -p IODeviceTree -w0 -n chosen | grep -o "BootXCacheHits\" = <[0-9a-f]*>" | tr -d "\\\"")"' | tee "$work/boot.out"
  # b21 (decision 9, term 3): the kernel buffer is saved 1 s and 5 s after the load (dmesg), because syslogd lost
  # the start's lines on both starts of 12-07; the start's lines are taken from system.log and both captures, once
  # each (the "[again at frame 50]" copies count as the same line).
  $S xbox "bash -s -- '$K'" > "$work/load.out" 2>&1 <<'EOF'
K=$1
n=$(sudo wc -l < /var/log/system.log); echo $n > /tmp/b01-log-start
sudo kextload "$K" 2>&1 | tail -2
sleep 1; dmesg > /tmp/b01-dmesg-1s; sleep 4; dmesg > /tmp/b01-dmesg-5s
{ sudo tail -n +$((n + 1)) /var/log/system.log; cat /tmp/b01-dmesg-1s /tmp/b01-dmesg-5s; } | grep -a 'XenosGPU: ' |
  grep -av 'XenosGPU: regs \|edram' | sed 's/^.*XenosGPU: //; s/^\[again at frame 50\] //' | awk '!seen[$0]++' |
  sed 's/^/XenosGPU: /' | head -30
cd ~/b01 && ./xenos-test status | head -1; ./xenos-gpu mem | head -3
echo "RDERR check: $(sudo ./xenos-gpu read 0ed4) $(sudo ./xenos-gpu read 0ecc)"
EOF
  for t in 1s 5s; do $S -n xbox "cat /tmp/b01-dmesg-$t" > "$work/dmesg-$t.txt"; done
  cat "$work/load.out"
  [ "$(grep -c 'PASS' "$work/load.out")" -ge 4 ] && grep -q 'GPU running' "$work/load.out" && grep -q ', 0 allocations' "$work/load.out" ||
    stop "load (markers, GPU running, heap)"
}

dumps() {
  $S -n xbox 'sudo tail -n +$(( $(cat /tmp/b01-log-start) + 1 )) /var/log/system.log | grep "XenosGPU: regs "; cat /tmp/b01-dmesg-1s /tmp/b01-dmesg-5s 2>/dev/null | grep -a "XenosGPU: regs "' > "$work/dumps.out"   # b21: and the kernel buffer
  grep -q 'regs at load' "$work/dumps.out" && grep -q 'regs after 100 presents' "$work/dumps.out" || stop "dumps (at load, after 100 presents)"
  echo "dumps: at load and after 100 presents ($(wc -l < "$work/dumps.out") lines)"
}

cursor() {
  $S -n xbox 'say "Cursor test. Please watch the middle of the screen."'
  $S -n xbox 'cd ~/b01 && sudo ./xenos-gpu cursor-test confirm' > "$work/cursor.out" 2>&1
  cat "$work/cursor.out"
  grep -q 'PASS' "$work/cursor.out" || stop "cursor"
  health cursor
}

screen_short() {
  $S -n xbox 'say "Screen surface test, 20 seconds."'
  $S -n xbox 'cd ~/b01 && sudo ./xenos-test screen 20' > "$work/short.out" 2>&1
  cat "$work/short.out"
  grep -q 'screen: PASS' "$work/short.out" || stop "short"
  health short
}

screen_paced() {
  $S -n xbox 'say "Paced screen surface test, 20 seconds."'
  $S -n xbox 'cd ~/b01 && sudo ./xenos-test screen 20 paced' > "$work/paced.out" 2>&1
  cat "$work/paced.out"
  grep -q 'screen: PASS' "$work/paced.out" || stop "paced"
  health paced
}

screen_keep() {
  $S -n xbox 'cd ~/b01 && sudo ./xenos-test screen 10 keep; ./xenos-test screen-status 1000' > "$work/keep.out" 2>&1
  cat "$work/keep.out"
  grep -q 'shown after' "$work/keep.out" && grep -q 'screen-status: 0 after' "$work/keep.out" || stop "keep"
  health keep
}

screen_kill() {
  local i ms worst=0
  : > "$work/kill.out"
  for i in 1 2 3 4 5 6 7 8 9 10; do
    $S -n xbox 'cd ~/b01 && (sudo ./xenos-test screen 60 > /tmp/b01-kill.out 2>&1 &) ; sleep 4; ./xenos-test screen-status;
      sudo killall -9 xenos-test; ./xenos-test screen-status 1000; cat /tmp/b01-kill.out | head -4' >> "$work/kill.out" 2>&1
    ms=$(grep 'screen-status: 0 after' "$work/kill.out" | tail -1 | sed 's/.* after \([0-9]*\) ms.*/\1/')
    [ -n "$ms" ] && [ "$ms" -le 1000 ] || { tail -8 "$work/kill.out"; stop "kill $i"; }
    [ "$ms" -gt "$worst" ] && worst=$ms
    echo "kill $i: desktop back after $ms ms"
  done
  [ "$(grep -c 'screen-status: 2 after' "$work/kill.out")" = 10 ] || stop "kill: not shown before every kill"
  echo "kill: 10 of 10, worst $worst ms"
  health kill
}

seed() {
  $S -n xbox 'cd ~/b01 && mkdir -p /tmp/b01-seed && sudo ./screen-compare /tmp/b01-seed; s=$?; rm -rf /tmp/b01-seed; ./xenos-test screen-status 1000; exit $s' > "$work/seed.out" 2>&1
  cat "$work/seed.out"
  grep -q '^seed .*: 0 pixels differ' "$work/seed.out" && grep -q '^upload .*: 0 pixels differ' "$work/seed.out" &&
    grep -q 'screen-status: 0 after' "$work/seed.out" || stop "seed (the surface's seed or upload differs from the framebuffer)"
  health seed
}

sweep() {
  $S -n xbox 'cd ~/b01 && sudo ./pointer-sweep 1000 60; ./xenos-test screen-status 1000' > "$work/sweep.out" 2>&1
  tail -4 "$work/sweep.out"
  grep -q '^pointer-sweep: PASS' "$work/sweep.out" && grep -q 'screen-status: 0 after' "$work/sweep.out" || stop "sweep"
  health sweep
}

drawn() {
  $S -n xbox 'n=$(sudo wc -l < /var/log/system.log); cd ~/b01 && sudo ./pointer-sweep 1000 60 stale; ./xenos-test screen-status 1000;
    sleep 2; sudo tail -n +$((n + 1)) /var/log/system.log | grep "XenosGPU" | grep -v "regs "' > "$work/drawn.out" 2>&1
  grep 'pointer-sweep\|drawn pointer\|pointer drawn' "$work/drawn.out" | tail -8
  grep -q '^pointer-sweep: PASS' "$work/drawn.out" && grep -q 'screen-status: 0 after' "$work/drawn.out" &&
    grep -q 'pointer drawn by XenosGPU' "$work/drawn.out" && grep -q 'drawn pointer ended.* 0 late' "$work/drawn.out" || stop "drawn"
  health drawn
}

screen_vblank() {
  $S -n xbox 'say "Screen surface test, waiting for the blank, 20 seconds."'
  $S -n xbox 'n=$(sudo wc -l < /var/log/system.log); cd ~/b01 && sudo ./xenos-test screen 20 vblank; sleep 2;
    sudo tail -n +$((n + 1)) /var/log/system.log | grep "XenosGPU" | grep -v "regs "' > "$work/vblank.out" 2>&1
  grep 'screen:\|did not flip\|shown' "$work/vblank.out" | tail -6
  grep -q 'screen: PASS' "$work/vblank.out" && ! grep -q 'did not flip' "$work/vblank.out" || stop "vblank"
  health vblank
}

hold() {
  $S -n xbox 'n=$(sudo wc -l < /var/log/system.log); cd ~/b01 && sudo ./pointer-under hold; ./xenos-test screen-status 1000; sleep 2;
    sudo tail -n +$((n + 1)) /var/log/system.log | grep "XenosGPU" | grep -v "regs "' > "$work/hold.out" 2>&1
  grep 'pointer-under:\|pointer holds' "$work/hold.out" | tail -8
  grep -q '^pointer-under: hold: PASS' "$work/hold.out" && grep -q 'screen-status: 0 after' "$work/hold.out" &&
    grep -q 'pointer holds (its client closed)' "$work/hold.out" || stop "hold"
  health hold
}

screen_long() {
  $S -n xbox 'say "Screen surface endurance, eleven minutes."'
  $S -n xbox 'cd ~/b01 && sudo ./xenos-test screen 660' > "$work/long.out" 2>&1
  tail -4 "$work/long.out"
  local frames; frames=$(grep -o 'screen: [0-9]* frames in' "$work/long.out" | grep -o '[0-9]*')
  grep -q 'screen: PASS' "$work/long.out" && [ "${frames:-0}" -ge 36000 ] || stop "long ($frames presents)"
  grep -q 'worst frame [0-9]\{4,\}' "$work/long.out" && stop "long (a frame over 1 s)"
  health long
}

[ $# -ge 1 ] || { sed -n 2,36p "$0"; exit 2; }
crashes=$($S -n xbox 'ls ~/Library/Logs/CrashReporter /Library/Logs/CrashReporter 2>/dev/null | grep -c crash')
for step in "$@"; do
  echo "== $step ($(date +%H:%M:%S))"
  case $step in
    stage) stage ;; load) load ;; health) health health ;; dumps) dumps ;; cursor) cursor ;;
    short) screen_short ;; keep) screen_keep ;; kill) screen_kill ;; long) screen_long ;; seed) seed ;; paced) screen_paced ;;
    sweep) sweep ;; drawn) drawn ;; vblank) screen_vblank ;; hold) hold ;;
    *) echo "unknown step $step"; exit 2 ;;
  esac
done
echo "$BUILD: all steps passed ($*)"
