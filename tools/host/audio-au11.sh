#!/bin/bash
# au11: the default's sound as a candidate. XAU11.MKE is XRSN.MKE with only XenonAudio replaced:
# 5b64665b (audio/au10-clock 3dc5603, tested on au10) with au10's plist WITHOUT TestKnobs
# (SampleSwap 1, GainTop 20, KeepRunning 1, IdleSignal 4, TimerWrap 1): the plist a default would
# carry. Without TestKnobs the driver refuses every run-time switch and writes no "Timer:" lines, so
# only check, guard, runs, tb, ticks and health apply; to, set, timer and back do not. Criteria and
# run sheet: docs/audio-interrupt.md, "2026-12-13 00:3". Log: $D/audio-au11.log. Every step that
# plays sound or switches needs the desk's claim by audio; looks are refused while another
# holder's claim says quiet=yes.
#
#   audio-au11.sh check              looks: keys, the boot lines, engine, tool, load, screen saver
#   audio-au11.sh guard              no sound: "swap 0" must be refused at gain top 20
#   audio-au11.sh ticks              sound: CPU 0 ticks idle and playing, clip errors (audio-au1.sh)
#   audio-au11.sh say1 <label>       sound: one sentence
#   audio-au11.sh to new|old|ten     no sound: new = gain 20 swap 1 (the boot's), old = gain 255
#                                   swap 0 (the default's sound), ten = gain 10 swap 1
#   audio-au11.sh set <keep> <idle>  AU-1 switches, then the sentence "Warm up." and 12 s
#   audio-au11.sh timer <0|1>        no sound: the timer study's wrap mode, at the next tick
#   audio-au11.sh runs <label> [n]   sound: n runs (5) of 10 s silence and one sentence ending in
#                                   its run number; waits for load below 0.6 (LOAD_WAIT, 300 s);
#                                   then the driver's "Timer:" line of each engine run
#   audio-au11.sh tb                 looks: this boot's "Time base" lines (by delay, audio clock)
#   audio-au11.sh back               no sound: keep 1, idle 4, timer 1, gain 20, swap 1, as booted
#   audio-au11.sh health             sound: xbox-health.sh --no-gpu-suite
#
# DRY=1: every Xbox command is printed instead of run and answered by a model of the driver's
# switches (the same refusals as XenonAudioDevice::setProperties in b0d6248); sleeps are 0 s.
. "$(dirname "$0")/xbox-common.sh"
LOG=$D/audio-au11${DRY:+-dry}.log
TOOL='~/osx360-audio/xenon-audio-set-a8'
TOOL_MD5=439e23ffad1526465a450baf942ccfec
BOOT_STATE="20 1 1 4 1"
# The desk script: the first coordination/xbox/desk.sh in a folder above this script's (or $DESK).
find_desk() {
  local d; d=$(cd "$(dirname "$0")" && pwd)
  while [ "$d" != / ]; do [ -x "$d/coordination/xbox/desk.sh" ] && { echo "$d/coordination/xbox/desk.sh"; return; }; d=$(dirname "$d"); done
}
DESK=${DESK:-$(find_desk)}
SENTENCE='The quick brown fox jumps over the lazy dog, run'
LOAD_MAX=0.6

if [ -n "$DRY" ]; then
  M=$D/audio-au11-dry.state
  { [ "$1" = check ] || [ ! -f "$M" ]; } && echo "$BOOT_STATE" > "$M"   # gain swap keep idle timer, as the plist sets them
  pause() { :; }
  x() {
    local c="$*" g s k i w v
    read -r g s k i w < "$M"
    echo "[dry] $c" >> "$LOG"
    case "$c" in
      *"md5 -q"*) echo "$TOOL_MD5" ;;
      *"wc -l < /var/log/system.log"*) echo 1000 ;;
      *clipIfNecessary*) echo 0 ;;
      *uptime*) echo "0.41 0.47 0.52" ;;
      *ScreenSaverEngine*) echo 0 ;;
      *"ioreg -w0 -c XenonAudioDevice"*) echo '"XenonAudioGainTop" = 20 "XenonAudioIdleSignal" = 4 "XenonAudioKeepRunning" = 1 "XenonAudioSampleSwap" = 1 "XenonAudioTimerWrap" = 1' ;;
      *"ioreg -w0 -c XenonAudioEngine"*) echo "state=0 clients=0" ;;
      *IOAudioLevelControl*) echo '"IOAudioControlValue" = 99' ;;
      *"AU-3 candidate"*) echo "initHardware(): AU-3 candidate: volume table with full volume at -20 dB" ;;
      *"Byte-order candidate"*) echo "initHardware(): Byte-order candidate: samples stored little-endian" ;;
      *"grep -h 'Time base'"*) printf '%s\n' "measureTimeBase(): Time base by delay, try 1: 681327000 ticks/s (logged only)" "measureTimeBase(): Time base by delay, try 2: 50513000 ticks/s (logged only)" "learnTimeBase(): Time base from the audio clock: 49851000 ticks/s (run 1, 11 wraps, mean period 17015896 ticks, longest tick gap 453387); the boot's delay figures 681327000 and 50513000 ticks/s" ;;
      *"AU-1 candidates"*) echo "initHardware(): AU-1 candidates: keep running 1, idle signal 4 LSB, time base from the audio clock" ;;
      *"Timer study"*) echo "initHardware(): Timer study: wrap mode 1, time base from the audio clock" ;;
      *"by delay"*) echo "measureTimeBase(): Time base by delay, try 2: 50513000 ticks/s (logged only)" ;;
      *"audio clock"*) echo "learnTimeBase(): Time base from the audio clock: 49851000 ticks/s (run 1, 11 wraps, mean period 17015896 ticks, longest tick gap 453387); the boot's delay figures 681327000 and 50513000 ticks/s" ;;
      *logTimerDiag*) echo "Timer: 31000 ticks in 6400 ms, longest gap 415000 time base ticks (8300 us), wraps stamped 18, lost 0, wrap mode $w" ;;
      *"Test switches"*) echo "setProperties(): Test switches: ... keep running $k, idle signal $i, aligned starts 0, gain top $g, sample swap $s, timer wrap $w" ;;
      *"awk -v t="*) echo 900 ;;
      *"kern.boottime"*) echo "{ sec = 1765450000, usec = 0 }" ;;
      *vm_page_bootstrap*) echo 900 ;;
      *xenon-audio-set-a8*)
        set -- ${c##*xenon-audio-set-a8 }; v=$2
        local cur=$g; [ "$g" -gt 60 ] && cur=50
        case $1 in
          swap) if [ "$cur" -lt 50 ]; then echo "swap = $v: 0xe00002c2"; return 1; fi; s=$v ;;
          gain) if [ "$v" != 255 ] && { [ $((v + 10)) -lt "$cur" ] || { [ "$v" -lt 50 ] && [ "$s" = 0 ]; }; }; then
                  echo "gain = $v: 0xe00002c2"; return 1; fi; g=$v ;;
          keep) k=$v ;;
          idle) i=$v ;;
          timer) [ "$v" -gt 1 ] && { echo "timer = $v: 0xe00002c2"; return 1; }; w=$v ;;
        esac
        echo "$g $s $k $i $w" > "$M"; echo "$1 = $v: 0x0" ;;
      *) : ;;
    esac
    return 0
  }
else
  pause() { sleep "$1"; }
fi

# The desk: sound and switches only under audio's claim; looks not under another's quiet claim.
desk() {
  [ -n "$DRY" ] && return 0
  [ -x "$DESK" ] || { echo "no desk script found (set DESK)" >&2; exit 4; }
  local st; st=$("$DESK" status 2>/dev/null)
  if [ "$1" = claim ]; then
    echo "$st" | grep -q "thread=audio" || { echo "the desk is not held by audio: claim first" >&2; exit 4; }
  else
    echo "$st" | grep -q "thread=audio" && return 0
    echo "$st" | grep -q "quiet=yes" && { echo "the holder's claim says quiet=yes: no looks" >&2; exit 4; }
  fi
  return 0
}

# The first line of this boot in system.log: the first line stamped at or after kern.boottime
# (plain seconds on Tiger, "{ sec = N, ... }" on Leopard). Not vm_page_bootstrap: on l3s and l3t
# the boot's first kernel lines are lost, so that line would name an older boot. The year's turn
# is handled (a month more than 6 away counts as the other year); no line of this boot yet gives
# the line after the last.
BOOTLINE_CMD='b=$(sysctl -n kern.boottime | tail -1 | sed -n "s/^[^0-9]*\([0-9][0-9]*\).*/\1/p"); t=$(date -r "$b" "+%m %d %H:%M:%S"); awk -v t="$t" "BEGIN{split(\"Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec\",m,\" \"); for(i=1;i<=12;i++) n[m[i]]=i; bm=substr(t,1,2)+0} {mo=n[\$1]; if(!mo) next; if(mo<bm-6) mo+=12; if(mo>bm+6) mo-=12; k=sprintf(\"%02d %02d %s\",mo,\$2,\$3); if(k>=t){print NR; f=1; exit}} END{if(!f) print NR+1}" /var/log/system.log'
bootline() { x "$BOOTLINE_CMD" | tr -d ' '; }

# The driver's state from this boot's last "Test switches" line, else the plist's: "gain swap keep idle timer".
state() {
  local b l; b=$(bootline)
  l=$(x "tail -n +${b:-1} /var/log/system.log | grep -h 'Test switches: ack' | tail -1")
  if [ -z "$l" ]; then echo "$BOOT_STATE"; return; fi
  echo "$l" | sed -E 's/.*keep running ([0-9]+), idle signal ([0-9]+),.*gain top ([0-9]+), sample swap ([0-9]+), timer wrap ([0-9]+).*/\3 \4 \1 \2 \5/'
}

sw() {
  local out rc
  out=$(x "sudo $TOOL $1 $2" 2>&1); rc=$?
  log "  $1 $2: $out"
  [ $rc -eq 0 ] || return 1
}

# Wait until the one-minute load is below LOAD_MAX (5 min at most); refuse while the screen saver runs.
quiet_box() {
  local t=0 l ss
  while :; do
    l=$(x 'uptime | sed "s/.*averages: //"' | awk '{print $1}')
    ss=$(x 'ps -axco command | grep -c "^ScreenSaverEngine$"')
    if [ "${ss:-1}" != 0 ]; then log "  the screen saver is running: ask the owner to move the mouse"; return 1; fi
    if LC_ALL=C awk -v a="$l" -v b="$LOAD_MAX" 'BEGIN{exit !(a < b)}'; then log "  load $l, screen saver 0"; return 0; fi
    if [ $t -ge ${LOAD_WAIT:-300} ]; then log "  load $l after $t s (not below $LOAD_MAX): counted with the load named"; return 0; fi
    pause 15; t=$((t + 15))
  done
}

clips_since() { x "tail -n +$(( $1 + 1 )) /var/log/system.log | grep -c 'clipIfNecessary() - Error'"; }

case "$1" in
check)
  desk look
  log "== check"
  log "  keys: $(x 'ioreg -w0 -c XenonAudioDevice | grep -E "\"XenonAudio(GainTop|SampleSwap|KeepRunning|IdleSignal|TestKnobs|TimerWrap)\"" | sed "s/^[ |]*//" | tr "\n" " "')"
  log "  boot: $(x 'sysctl kern.boottime')"
  b=$(bootline); log "  this boot starts at line $b of system.log"
  for p in "AU-3 candidate" "Byte-order candidate" "AU-1 candidates" "Timer study" "by delay" "audio clock"; do
    log "  boot line: $(x "tail -n +${b:-1} /var/log/system.log | grep -h '$p' | tail -1 | sed 's/^.*XenonAudioDevice:://'")"
  done
  log "  engine: $(x 'ioreg -w0 -c XenonAudioEngine | awk -F"= " "/IOAudioEngineState/{s=\$2} /IOAudioEngineNumActiveUserClients/{c=\$2} END{print \"state=\" s \" clients=\" c}"')"
  log "  volume: $(x 'ioreg -w0 -c IOAudioLevelControl | grep "\"IOAudioControlValue\"" | sed "s/^[ |]*//" | head -1')"
  m=$(x "md5 -q $TOOL"); [ "$m" = "$TOOL_MD5" ] && log "  tool $m (as built)" || fail "tool $m, expected $TOOL_MD5"
  log "  load: $(x 'uptime | sed "s/.*averages: //"'), screen saver: $(x 'ps -axco command | grep -c "^ScreenSaverEngine$"')"
  log "  state (gain swap keep idle timer): $(state)"
  ;;
guard)
  desk claim
  log "== guard: swap 0 at gain top 20 must be refused (no sound)"
  if sw swap 0; then fail "swap 0 accepted at gain top 20"; else log "  refused, as written"; fi
  log "  driver: $(x "tail -n +$(bootline) /var/log/system.log | grep -h 'Test switches' | tail -1 | sed 's/^.*XenonAudioDevice:://'")"
  log "  state: $(state)"
  ;;
tb)
  desk look
  b=$(bootline)
  log "== tb: $(x "tail -n +${b:-1} /var/log/system.log | grep -h 'Time base' | sed 's/^.*XenonAudioDevice:://'" | tr '\n' ';')"
  ;;
ticks)
  desk claim
  if [ -n "$DRY" ]; then log "== ticks: [dry] audio-au1.sh timer (10 s idle, 10 s playing)"; else "$(dirname "$0")/audio-au1.sh" timer; fi
  ;;
timer)
  desk claim
  log "== timer wrap $2 (no sound)"
  sw timer "$2" || { fail "timer $2"; exit 1; }
  log "  state $(state)"
  ;;
say1)
  desk claim
  n=$(x 'wc -l < /var/log/system.log' | tr -d ' ')
  t0=$(now); x 'say "The quick brown fox jumps over the lazy dog."' >/dev/null 2>&1; t1=$(now)
  log "== say1 $2: state $(state), say $(secs "$t0" "$t1") s, clip errors $(clips_since "$n")"
  ;;
to)
  desk claim
  read -r g s k i w <<< "$(state)"
  log "== to $2 (no sound), from $g $s $k $i $w"
  case "$2" in
    new) if [ "$s" = 1 ]; then                       # the swap stays; quieter in one step, louder by 10 dB
           seq_=""; [ "$g" -gt 60 ] && g=50
           if [ "$g" -lt 20 ]; then seq_="gain:20"; else while [ "$g" -gt 20 ]; do g=$((g - 10)); [ "$g" -lt 20 ] && g=20; seq_="$seq_ gain:$g"; done; fi
         else seq_="swap:1 gain:50 gain:40 gain:30 gain:20"; fi   # the swap only at gain 50 or above
         want="20 1" ;;
    old) seq_="gain:50 swap:0 gain:255"; want="255 0" ;;
    ten) seq_="gain:10"; want="10 1" ;;
    *) echo "to new|old|ten" >&2; exit 2 ;;
  esac
  for s in $seq_; do sw "${s%%:*}" "${s##*:}" || { fail "to $2 stopped at ${s/:/ }"; exit 1; }; done
  got=$(state); [ "${got% * * *}" = "$want" ] && log "  state $got" || fail "state $got, expected gain and swap $want"
  ;;
set)
  desk claim
  log "== set keep $2 idle $3"
  sw keep "$2" && sw idle "$3" || { fail "set $2 $3"; exit 1; }
  x 'say "Warm up."' >/dev/null 2>&1
  pause 12
  log "  state $(state)"
  ;;
runs)
  desk claim
  label=$2; n=${3:-5}
  log "== runs $label: $n runs, 10 s without sound before each; state $(state)"
  quiet_box || { fail "runs $label not started"; exit 1; }
  first=$(x 'wc -l < /var/log/system.log' | tr -d ' ')
  for i in $(seq 1 "$n"); do
    pause 10
    before=$(x 'wc -l < /var/log/system.log' | tr -d ' ')
    t0=$(now); x "say \"$SENTENCE $i.\"" >/dev/null 2>&1; t1=$(now)
    log "  run $i: say $(secs "$t0" "$t1") s, clip errors $(clips_since "$before")"
  done
  pause 2
  log "  clip errors in $label: $(clips_since "$first")"
  x "tail -n +$(( first + 1 )) /var/log/system.log | grep 'logTimerDiag' | sed 's/^.*logTimerDiag(): //'" | while read -r l; do log "  $l"; done
  log "  ask the owner: for each run number, whole (from \"The quick\" to the number) or cut, and crackle or clean?"
  ;;
back)
  desk claim
  log "== back to the boot's state (no sound)"
  sw timer 1 && sw keep 1 && sw idle 4 || fail "timer, keep or idle"
  read -r g s k i w <<< "$(state)"
  if [ "$g $s" != "20 1" ]; then "$0" to new || exit 1; fi
  got=$(state); [ "$got" = "$BOOT_STATE" ] && log "  state $got (as booted)" || fail "state $got, expected $BOOT_STATE"
  ;;
health)
  desk claim
  f=$D/au11-health-$(date +%H%M).txt
  if [ -n "$DRY" ]; then log "== health: [dry] xbox-health.sh --no-gpu-suite $f"
  else "$(dirname "$0")/xbox-health.sh" --no-gpu-suite "$f"; log "== health: $(grep -E "PASS|FAIL" "$f" | tail -1)"; fi
  ;;
*)
  sed -n 2,28p "$0"; exit 2 ;;
esac
