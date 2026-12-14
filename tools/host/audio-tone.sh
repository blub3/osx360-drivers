#!/bin/bash
# The tone test for the owner's ear (audio thread). Needs audio's claim and the owner in the room.
# Makes sound: about 50 s of tones plus spoken part numbers, about 2 minutes in all, at the set
# volume (the volume is not changed). Loads nothing, changes nothing; writes ~/osx360-audio/tone.
# Usage: TONE_DIR=... audio-tone.sh [--dry]   (--dry: no desk, no ssh, no scp; prints what it would do)
# TONE_DIR: a folder with tone-play (built from tone/tone-play.c on the G5, d0a0351c) and files/
# (made by tone/gen-tones.py). The desk: the first coordination/xbox/desk.sh above this script (or $DESK).
T=${TONE_DIR:?set TONE_DIR to the folder with tone-play and files/}
find_desk() {
  local d; d=$(cd "$(dirname "$0")" && pwd)
  while [ "$d" != / ]; do [ -x "$d/coordination/xbox/desk.sh" ] && { echo "$d/coordination/xbox/desk.sh"; return; }; d=$(dirname "$d"); done
}
DESK=${DESK:-$(find_desk)}
DRY=0; [ "$1" = "--dry" ] && DRY=1
LOG=$T/tone-$(date +%H%M%S)$([ $DRY = 1 ] && echo -dry).txt
FILES="p1-48.wav p2-48.wav p3-48.wav p4-48.wav p5-48.wav p1-44.wav p3-44.wav z48.wav"
log() { echo "$(date +%T) $*" | tee -a "$LOG"; }
x()   { if [ $DRY = 1 ]; then echo "[ssh] $1" >&2; echo "0"; else ssh -o IgnoreUnknown=UseKeychain xbox "$1"; fi; }
if [ $DRY = 0 ]; then [ -x "$DESK" ] || { echo "no desk.sh found (set DESK)"; exit 4; }; "$DESK" status | grep -q "thread=audio" || { echo "REFUSED: not claimed by audio"; exit 4; }; fi
log "tone test start (log $LOG)"
# 1. The host's files are the checked ones.
(cd $T && md5sum tone-play $(for f in $FILES; do echo files/$f; done)) > $T/host.md5
grep -q '^d0a0351c25509c55c04cd4516f0a8309  tone-play$' $T/host.md5 || { log "ABORT: tone-play is not d0a0351c"; exit 3; }
# 2. Nothing else plays.
eng() { x 'ioreg -w0 -c XenonAudioEngine | grep -E "\"IOAudioEngineState\"|NumActiveUserClients" | tr -s " " | tr "\n" " "'; }
log "players: $(x 'ps -axco command | grep -E "^(iTunes|QuickTime Player|DVD Player|say|Front Row|Quake3|Quake 3)" | tr "\n" " "')"
for i in $(seq 1 20); do e=$(eng); echo "$e" | grep -q '"IOAudioEngineState" = 0' && break; [ $DRY = 1 ] && break; sleep 1; done
log "engine: $e"
if [ $DRY = 0 ] && ! echo "$e" | grep -q '"IOAudioEngineState" = 0'; then log "ABORT: engine not stopped"; exit 2; fi
# 3. Copy and compare.
x 'mkdir -p ~/osx360-audio/tone' >/dev/null
if [ $DRY = 1 ]; then echo "[scp] tone-play and $FILES -> xbox:osx360-audio/tone/" >&2
else (cd $T && scp -q -o IgnoreUnknown=UseKeychain tone-play $(for f in $FILES; do echo files/$f; done) xbox:osx360-audio/tone/); fi
x 'chmod 755 ~/osx360-audio/tone/tone-play' >/dev/null
remote=$(x "cd ~/osx360-audio/tone && for f in tone-play $FILES; do echo \"\$(md5 -q \$f)  \$f\"; done")
if [ $DRY = 0 ] && [ "$(echo "$remote" | sort)" != "$(sed 's#files/##' $T/host.md5 | sort)" ]; then log "ABORT: copies differ"; echo "$remote"; exit 3; fi
log "copies: $(echo "$remote" | wc -l) files match the host"
# 4. The player on Tiger, silent: 2 s of digital zeros.
log "silent try: $(x 'cd ~/osx360-audio/tone && ./tone-play z48.wav 2>&1; echo "exit $?"' | tr '\n' ' ')"
if [ $DRY = 0 ] && ! x 'cd ~/osx360-audio/tone && ./tone-play z48.wav >/dev/null 2>&1 && echo ok' | grep -q ok; then log "ABORT: the player does not run on Tiger"; exit 2; fi
n0=$(x 'grep -c "" /var/log/system.log'); tb0=$(x 'grep -c "Time base from the audio clock" /var/log/system.log')
log "system.log lines $n0, time-base lines $tb0"
clips() { x "tail -n +$(( $1 + 1 )) /var/log/system.log | grep -c 'clipIfNecessary() - Error'"; }
# 5. The parts, each announced by voice.
log "SOUND IN 5 s"; sleep 5
part() {   # part NUMBER WORD FILES...
  local num=$1 word=$2; shift 2
  local n; n=$(x 'grep -c "" /var/log/system.log')
  x "say \"Part $word.\"" >/dev/null 2>&1
  log "part $num: $(x "cd ~/osx360-audio/tone && ./tone-play $* 2>&1; echo \"exit \$?\"" | tr '\n' ' ')clip errors $(clips "$n")"
  sleep 1
}
part 1 one   p1-48.wav
part 2 two   p2-48.wav
part 3 three p3-48.wav
part 4 four  p4-48.wav
part 5 five  p5-48.wav
part 6 six   p1-44.wav p3-44.wav
x 'say "The quick brown fox jumps over the lazy dog. End of the tone test."' >/dev/null 2>&1
log "SOUND END"
sleep 3
log "clip errors in all: $(clips "$n0")"
log "new XenonAudio lines:"; x "tail -n +$(( n0 + 1 )) /var/log/system.log | grep -E 'XenonAudio|Time base'" | tee -a "$LOG"
log "after: $(x 'ps -axco command | grep -cE "^(WindowServer|Finder|Dock)$"') of WindowServer, Finder, Dock; $(x uptime)"
cat <<'Q' | tee -a "$LOG"
Questions for the owner, one answer per part ("clean", or what was heard: click, crackle, buzz,
late or soft start, wrong side, other pitch, a gap):
  1. silence, then a steady 1 kHz tone: did it start full at once, and stay steady?
  2. a low tone, then a high tone: low on the LEFT only, high on the RIGHT only?
  3. a whistle rising for 10 s: smooth, without buzz, roughness or warble?
  4. tone, one second of silence, tone: was the second tone whole from its start?
  5. a faint tone: clean, no hiss or crackle around it?
  6. parts 1 and 3 again from the 44.1 kHz files: same pitch, equally clean?
  7. the last sentence: whole and clean?
Q
log "tone test end"
