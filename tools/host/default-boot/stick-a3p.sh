#!/bin/bash
# stick-a3p.sh as used on 2026-12-13 by the lead thread; not re-run from this place. It needs the lead's folder layout (coordination/xbox/desk.sh, menus/, firmware-builds/).
# One line differs from the file as used: MKESRC's default, a path to a scratch folder, is now empty (set MKESRC to the archive). See docs/default-boot.md.
# stick-a3p.sh (2026-12-13): made from stick-lgp1.sh by sed for queue 83 (the default's drivers with PIR 0, 2, 4 started in the boot): A3P.ELF + XA3P.MKE, entry a3p. The comments below are stick-au11.sh's.
# stick-a3p.sh: the lead's stick work for audio's profile a3p (queue 59, prepared 2026-12-11; every writing step needs the owner's go):
# a3p = the default rfsen with only XenonAudio changed (5b64665b…, audio/a3p-clock 3dc5603: the audio clock as the only source of the time base; plist as au9: SampleSwap 1, GainTop 20, KeepRunning 1, IdleSignal 4, TimerWrap 1);
# the archive XA3P.MKE b2068277… by audio from XRSN.MKE, and the default's firmware named for it (A3P.ELF (see A3P_MD5), starts by eject).
# Made from stick-au9.sh by replacement.
#
# Every step that writes needs the owner's go for the stick.
#   stick-a3p.sh push      copies A3P.ELF, XA3P.MKE and the 22-entry boot menu into the lead's folder on the Xbox
#                          (~/osx360-lead/a3p); the stick is not touched
#   stick-a3p.sh check     read only: the stick as it is (21 entries, default=rfsen), the sources on the Xbox,
#                          their names free on the stick
#   stick-a3p.sh stage     WRITES the stick: the two files and kboot.conf.before-a3p.bak (the 21-entry file);
#                          kboot.conf is not touched
#   stick-a3p.sh default   WRITES kboot.conf: the 22-entry file, default=a3p
#   stick-a3p.sh restore   WRITES kboot.conf: the 21-entry file again (from the .bak on the stick)
# push, stage, default and restore refuse unless the lead holds the desk. Lists and comparisons: ../2026-12-06-threads-sitting/stick.sh.
set -u
B=$(cd "$(dirname "$0")" && pwd); DESK=$B/../../coordination/xbox/desk.sh; MENUS=$B/menus
ELFSRC=${ELFSRC:-$B/../../firmware-builds/a3p-b0d742c-local/for-a3p-profile/A3P.ELF}
MKESRC=${MKESRC:-}   # the archive (it holds Apple's IOGraphicsFamily, so it is not in the repository): set it in the environment
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
x() { timeout "${XT:-120}" ssh $S -n xbox "$@"; }
V=${V:-/Volumes/OSX360BOOT}; STAGE='~/osx360-lead/a3p'   # V=<a folder on the Xbox's disk> rehearses every step without the stick
REH=""; [ "$V" = /Volumes/OSX360BOOT ] || REH="REHEARSAL in $V, NOT the stick: "
KBOOT21=7cc608c9f2327de0e5f44feb9c53bb86      # the stick's kboot.conf since 2026-12-07 11:03 (21 entries, default=rfsen)
KBOOT22=9b9ba164da7b2b82221271178974d6f2      # the 21 plus a3p, default=a3p
RFSEN=19ec648b2fcb7919ab3e8bcc776dc8c6; XRSN=92025222f2581801b7bb043fd36d4149   # the default's two files
A3P_MD5=82e8daf99946cde450a0423301f6c1e0; XA3P_MD5=67243c9d80c3f878a064cfe7ca071bad    # a3p (audio's archive 2026-12-13 00:35 = XRSN.MKE with only XenonAudio and its five keys, read back by the lead 06:5x; firmware's ELF 06:47, read back by the lead)
MENU=kboot.conf.22-default-a3p; BAK=kboot.conf.before-a3p.bak
holder() { bash "$DESK" check lead || { echo "REFUSED: the lead does not hold the desk"; exit 3; }; }
pc() { md5sum "$1" 2>/dev/null | cut -c1-32; }
pc_ok() {   # every file on the PC is the one its checksum names
  [ "$(pc "$ELFSRC")" = $A3P_MD5 ] || { echo "STOP: A3P.ELF on the PC is not the named one"; return 1; }
  [ "$(pc "$MKESRC")" = $XA3P_MD5 ] || { echo "STOP: XA3P.MKE on the PC is not the named one"; return 1; }
  [ "$(pc "$MENUS/$MENU")" = $KBOOT22 ] || { echo "STOP: the menu on the PC is not the named one"; return 1; }
}
case "${1:-}" in
push)
  holder; pc_ok || exit 1
  x "mkdir -p $STAGE" || exit 1
  timeout 300 scp -q $S "$ELFSRC" "$MKESRC" "$MENUS/$MENU" "xbox:osx360-lead/a3p/" || { echo "STOP: copy failed"; exit 1; }
  x "cd $STAGE && md5 -r A3P.ELF XA3P.MKE $MENU"
  ;;
check)
  pc_ok || exit 1
  bad=0
  k=$(x "md5 -q $V/kboot.conf; md5 -q $V/RFSEN.ELF; md5 -q $V/XRSN.MKE; ls $V | grep -c -i '^updflash.bin\$'" | tr '\n' ' ')
  echo "stick: kboot.conf, RFSEN.ELF, XRSN.MKE, files named updflash.bin: $k"
  [ "$k" = "$KBOOT21 $RFSEN $XRSN 0 " ] || { echo "  NOT as expected ($KBOOT21 $RFSEN $XRSN 0)"; bad=1; }
  got=$(x "cd $STAGE 2>/dev/null && md5 -r A3P.ELF XA3P.MKE $MENU 2>&1")
  for pair in "A3P.ELF $A3P_MD5" "XA3P.MKE $XA3P_MD5" "$MENU $KBOOT22"; do
    set -- $pair
    g=$(echo "$got" | awk -v n="$1" '$2==n{print $1}'); [ "$g" = "$2" ] && ok=yes || { ok=NO; bad=1; }
    echo "$1: source $STAGE/ ${g:-missing} (expected $2): $ok"
  done
  free=$(x "for n in A3P.ELF XA3P.MKE $BAK; do test -e $V/\$n && echo \"\$n taken\" || echo \"\$n free\"; done; df -k $V | tail -1 | awk '{print \"free KiB on the stick: \" \$4}'")
  echo "$free" | sed 's/^/name on the stick: /'
  [ "$(echo "$free" | grep -c ' free$')" = 3 ] && [ "$(echo "$free" | grep -c ' taken$')" = 0 ] || bad=1
  [ $bad = 0 ] && echo "CHECK PASS" || { echo "CHECK FAIL"; exit 1; } ;;
stage)
  holder
  bash "$0" check || { echo "REFUSED: the check did not pass"; exit 1; }
  for pair in "A3P.ELF $A3P_MD5" "XA3P.MKE $XA3P_MD5"; do
    set -- $pair
    r=$(XT=300 x "cp $STAGE/$1 $V/$1 && sync && md5 -q $V/$1")
    echo "$1 on the stick: $r"; [ "$r" = "$2" ] || { echo "STOP: $1 read back wrong; kboot.conf not touched"; exit 1; }
  done
  r=$(x "cp $V/kboot.conf $V/$BAK && sync && md5 -q $V/$BAK")
  echo "$BAK: $r"; [ "$r" = "$KBOOT21" ] || { echo "STOP: backup wrong; kboot.conf not touched"; exit 1; }
  r=$(x "md5 -q $V/kboot.conf; grep '^default=' $V/kboot.conf" | tr '\n' ' ')
  echo "kboot.conf on the stick, not touched: $r"
  bash "$DESK" note lead "${REH}stick: A3P.ELF $A3P_MD5, XA3P.MKE $XA3P_MD5 and $BAK added; kboot.conf not touched ($KBOOT21, default=rfsen)" >/dev/null ;;
default)
  holder
  want=$(pc "$MENUS/$MENU"); [ "$want" = "$KBOOT22" ] || { echo "STOP: the menu on the PC is not the named one"; exit 1; }
  r=$(x "test \"\$(md5 -q $V/A3P.ELF 2>/dev/null)\" = $A3P_MD5 || { echo 'A3P.ELF on the stick missing or wrong'; exit 0; }
         test \"\$(md5 -q $V/XA3P.MKE 2>/dev/null)\" = $XA3P_MD5 || { echo 'XA3P.MKE on the stick missing or wrong'; exit 0; }
         test \"\$(md5 -q $V/RFSEN.ELF)\" = $RFSEN || { echo 'RFSEN.ELF on the stick wrong'; exit 0; }
         test \"\$(md5 -q $V/XRSN.MKE)\" = $XRSN || { echo 'XRSN.MKE on the stick wrong'; exit 0; }
         test \"\$(md5 -q $V/$BAK 2>/dev/null)\" = $KBOOT21 || { echo 'the backup on the stick missing or wrong'; exit 0; }
         test \"\$(md5 -q $V/kboot.conf)\" = $KBOOT21 || { echo 'kboot.conf on the stick is not the 21-entry file'; exit 0; }
         test \"\$(md5 -q $STAGE/$MENU)\" = $want || { echo 'copy on the Xbox wrong'; exit 0; }
         cp $STAGE/$MENU $V/kboot.conf && sync && echo \"\$(md5 -q $V/kboot.conf) \$(grep '^default=' $V/kboot.conf)\"")
  echo "kboot.conf on the stick: $r (prepared: $want default=a3p, starts A3P.ELF with XA3P.MKE)"
  [ "$r" = "$want default=a3p" ] || { echo "STOP: kboot.conf is not the prepared file"; exit 1; }
  bash "$DESK" note lead "${REH}stick: kboot.conf is now $want, default=a3p (22 entries: the 21 of before plus a3p)" >/dev/null ;;
restore)
  # the way back: the menu as it was before (the 21-entry file, default=rfsen); the two files stay on the stick
  holder
  r=$(x "test \"\$(md5 -q $V/$BAK)\" = $KBOOT21 || { echo 'the backup on the stick is wrong'; exit 0; }
         test \"\$(md5 -q $V/RFSEN.ELF)\" = $RFSEN || { echo 'RFSEN.ELF on the stick wrong'; exit 0; }
         test \"\$(md5 -q $V/XRSN.MKE)\" = $XRSN || { echo 'XRSN.MKE on the stick wrong'; exit 0; }
         cp $V/$BAK $V/kboot.conf && sync && echo \"\$(md5 -q $V/kboot.conf) \$(grep '^default=' $V/kboot.conf)\"")
  echo "kboot.conf on the stick: $r (the backup: $KBOOT21 default=rfsen, 21 entries)"
  [ "$r" = "$KBOOT21 default=rfsen" ] || { echo "STOP: kboot.conf is not the backup"; exit 1; }
  bash "$DESK" note lead "${REH}stick: kboot.conf is the 21-entry file again, $KBOOT21, default=rfsen (from $BAK; A3P.ELF and XA3P.MKE stay on the stick outside the menu)" >/dev/null ;;
*) sed -n '2,15p' "$0" ;;
esac
