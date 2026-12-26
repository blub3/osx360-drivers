#!/bin/bash
# stick-l3s.sh as used on 2026-12-14 by the lead thread; not re-run from this place. It needs the lead's folder layout (coordination/xbox/desk.sh, menus/, firmware-builds/).
# One line differs from the file as used: MKESRC's default, a path to a scratch folder, is now empty (set MKESRC to the archive). See docs/default-boot.md.
# stick-l3s.sh (2026-12-14 10:19): made from stick-l3p.sh by sed for the R1 candidate (queue row 104): L3S.ELF 1398ec6b + XL3S.MKE e50f827d (the default's archive XA3P.MKE plus exactly XenosGPU and XenosAccel: level 2, three processors, au11's sound), entry l3s. Both files checked by the lead (G5 lists; 2 bytes from L2B.ELF). Not pushed, not rehearsed yet.
# stick-l3s.sh (2026-12-14): made from stick-l2b.sh by sed for level 2 on three processors (decision 38): L3S.ELF + XL3S.MKE, entry l3s (XL2B.MKE with only a3p's XenonPE keys). The comments below are stick-l2b.sh's. Checksums filled in by the lead 07:27 on 2026-12-14 after its check (XL3S.MKE: 20 files as XL2B.MKE, only XenonPlatform's plist differs and it is a3p's tested one; L3S.ELF: 2 bytes from L2B.ELF, the archive name).
# stick-l3s.sh: the lead's stick work for gpu's corrected level 2 archive (queue 57; made 2026-12-12 evening from stick-l2a.sh by replacement; every writing step needs the owner's go):
# l3s = l2a with only XenosGPU's Info.plist replaced by the tested one (0855491e…: the key XenosGPUScreen and three more); XL3S.MKE 361bead6… by gpu (l3s-build.sh 1eff5ca),
# L3S.ELF = L2A.ELF's build with the archive name XL3S.MKE (firmware). The checksums below were checked by the lead on 2026-12-12 evening.
# Made from stick-au10.sh by replacement.
#
# Every step that writes needs the owner's go for the stick.
#   stick-l3s.sh push      copies L3S.ELF, XL3S.MKE and the 22-entry boot menu into the lead's folder on the Xbox
#                          (~/osx360-lead/l3s); the stick is not touched
#   stick-l3s.sh check     read only: the stick as it is (21 entries, default=rfsen), the sources on the Xbox,
#                          their names free on the stick
#   stick-l3s.sh stage     WRITES the stick: the two files and kboot.conf.before-l3s.bak (the 21-entry file);
#                          kboot.conf is not touched
#   stick-l3s.sh default   WRITES kboot.conf: the 22-entry file, default=l3s
#   stick-l3s.sh restore   WRITES kboot.conf: the 21-entry file again (from the .bak on the stick)
# push, stage, default and restore refuse unless the lead holds the desk. Lists and comparisons: ../2026-12-06-threads-sitting/stick.sh.
set -u
B=$(cd "$(dirname "$0")" && pwd); DESK=$B/../../coordination/xbox/desk.sh; MENUS=$B/menus
ELFSRC=${ELFSRC:-$B/../../firmware-builds/l3s-b0d742c-local/for-l3s-profile/L3S.ELF}
MKESRC=${MKESRC:-}   # the archive (it holds Apple's IOGraphicsFamily, so it is not in the repository): set it in the environment
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
x() { timeout "${XT:-120}" ssh $S -n xbox "$@"; }
V=${V:-/Volumes/OSX360BOOT}; STAGE='~/osx360-lead/l3s'   # V=<a folder on the Xbox's disk> rehearses every step without the stick
REH=""; [ "$V" = /Volumes/OSX360BOOT ] || REH="REHEARSAL in $V, NOT the stick: "
KBOOT21=7cc608c9f2327de0e5f44feb9c53bb86      # the stick's kboot.conf since 2026-12-07 11:03 (21 entries, default=rfsen)
KBOOT22=01f1f68ceeda4852851458cb94d865a6      # the 21 plus l3s, default=l3s
RFSEN=19ec648b2fcb7919ab3e8bcc776dc8c6; XRSN=92025222f2581801b7bb043fd36d4149   # the default's two files
L3S_MD5=1398ec6b3b76952c49ab079ef1d736d1; XL3S_MD5=e50f827d36f222f33f2ea49710ba7617    # l3s (firmware and platform 2026-12-14 07:23 to 07:26; both checked by the lead 07:27; L3S.ELF differs from L2B.ELF in 2 bytes)
MENU=kboot.conf.22-default-l3s; BAK=kboot.conf.before-l3s.bak
holder() { bash "$DESK" check lead || { echo "REFUSED: the lead does not hold the desk"; exit 3; }; }
pc() { md5sum "$1" 2>/dev/null | cut -c1-32; }
pc_ok() {   # every file on the PC is the one its checksum names
  [ "$(pc "$ELFSRC")" = $L3S_MD5 ] || { echo "STOP: L3S.ELF on the PC is not the named one"; return 1; }
  [ "$(pc "$MKESRC")" = $XL3S_MD5 ] || { echo "STOP: XL3S.MKE on the PC is not the named one"; return 1; }
  [ "$(pc "$MENUS/$MENU")" = $KBOOT22 ] || { echo "STOP: the menu on the PC is not the named one"; return 1; }
}
case "${1:-}" in
push)
  holder; pc_ok || exit 1
  x "mkdir -p $STAGE" || exit 1
  timeout 300 scp -q $S "$ELFSRC" "$MKESRC" "$MENUS/$MENU" "xbox:osx360-lead/l3s/" || { echo "STOP: copy failed"; exit 1; }
  x "cd $STAGE && md5 -r L3S.ELF XL3S.MKE $MENU"
  ;;
check)
  pc_ok || exit 1
  bad=0
  k=$(x "md5 -q $V/kboot.conf; md5 -q $V/RFSEN.ELF; md5 -q $V/XRSN.MKE; ls $V | grep -c -i '^updflash.bin\$'" | tr '\n' ' ')
  echo "stick: kboot.conf, RFSEN.ELF, XRSN.MKE, files named updflash.bin: $k"
  [ "$k" = "$KBOOT21 $RFSEN $XRSN 0 " ] || { echo "  NOT as expected ($KBOOT21 $RFSEN $XRSN 0)"; bad=1; }
  got=$(x "cd $STAGE 2>/dev/null && md5 -r L3S.ELF XL3S.MKE $MENU 2>&1")
  for pair in "L3S.ELF $L3S_MD5" "XL3S.MKE $XL3S_MD5" "$MENU $KBOOT22"; do
    set -- $pair
    g=$(echo "$got" | awk -v n="$1" '$2==n{print $1}'); [ "$g" = "$2" ] && ok=yes || { ok=NO; bad=1; }
    echo "$1: source $STAGE/ ${g:-missing} (expected $2): $ok"
  done
  free=$(x "for n in L3S.ELF XL3S.MKE $BAK; do test -e $V/\$n && echo \"\$n taken\" || echo \"\$n free\"; done; df -k $V | tail -1 | awk '{print \"free KiB on the stick: \" \$4}'")
  echo "$free" | sed 's/^/name on the stick: /'
  [ "$(echo "$free" | grep -c ' free$')" = 3 ] && [ "$(echo "$free" | grep -c ' taken$')" = 0 ] || bad=1
  [ $bad = 0 ] && echo "CHECK PASS" || { echo "CHECK FAIL"; exit 1; } ;;
stage)
  holder
  bash "$0" check || { echo "REFUSED: the check did not pass"; exit 1; }
  for pair in "L3S.ELF $L3S_MD5" "XL3S.MKE $XL3S_MD5"; do
    set -- $pair
    r=$(XT=300 x "cp $STAGE/$1 $V/$1 && sync && md5 -q $V/$1")
    echo "$1 on the stick: $r"; [ "$r" = "$2" ] || { echo "STOP: $1 read back wrong; kboot.conf not touched"; exit 1; }
  done
  r=$(x "cp $V/kboot.conf $V/$BAK && sync && md5 -q $V/$BAK")
  echo "$BAK: $r"; [ "$r" = "$KBOOT21" ] || { echo "STOP: backup wrong; kboot.conf not touched"; exit 1; }
  r=$(x "md5 -q $V/kboot.conf; grep '^default=' $V/kboot.conf" | tr '\n' ' ')
  echo "kboot.conf on the stick, not touched: $r"
  bash "$DESK" note lead "${REH}stick: L3S.ELF $L3S_MD5, XL3S.MKE $XL3S_MD5 and $BAK added; kboot.conf not touched ($KBOOT21, default=rfsen)" >/dev/null ;;
default)
  holder
  want=$(pc "$MENUS/$MENU"); [ "$want" = "$KBOOT22" ] || { echo "STOP: the menu on the PC is not the named one"; exit 1; }
  r=$(x "test \"\$(md5 -q $V/L3S.ELF 2>/dev/null)\" = $L3S_MD5 || { echo 'L3S.ELF on the stick missing or wrong'; exit 0; }
         test \"\$(md5 -q $V/XL3S.MKE 2>/dev/null)\" = $XL3S_MD5 || { echo 'XL3S.MKE on the stick missing or wrong'; exit 0; }
         test \"\$(md5 -q $V/RFSEN.ELF)\" = $RFSEN || { echo 'RFSEN.ELF on the stick wrong'; exit 0; }
         test \"\$(md5 -q $V/XRSN.MKE)\" = $XRSN || { echo 'XRSN.MKE on the stick wrong'; exit 0; }
         test \"\$(md5 -q $V/$BAK 2>/dev/null)\" = $KBOOT21 || { echo 'the backup on the stick missing or wrong'; exit 0; }
         test \"\$(md5 -q $V/kboot.conf)\" = $KBOOT21 || { echo 'kboot.conf on the stick is not the 21-entry file'; exit 0; }
         test \"\$(md5 -q $STAGE/$MENU)\" = $want || { echo 'copy on the Xbox wrong'; exit 0; }
         cp $STAGE/$MENU $V/kboot.conf && sync && echo \"\$(md5 -q $V/kboot.conf) \$(grep '^default=' $V/kboot.conf)\"")
  echo "kboot.conf on the stick: $r (prepared: $want default=l3s, starts L3S.ELF with XL3S.MKE)"
  [ "$r" = "$want default=l3s" ] || { echo "STOP: kboot.conf is not the prepared file"; exit 1; }
  bash "$DESK" note lead "${REH}stick: kboot.conf is now $want, default=l3s (22 entries: the 21 of before plus l3s)" >/dev/null ;;
restore)
  # the way back: the menu as it was before (the 21-entry file, default=rfsen); the two files stay on the stick
  holder
  r=$(x "test \"\$(md5 -q $V/$BAK)\" = $KBOOT21 || { echo 'the backup on the stick is wrong'; exit 0; }
         test \"\$(md5 -q $V/RFSEN.ELF)\" = $RFSEN || { echo 'RFSEN.ELF on the stick wrong'; exit 0; }
         test \"\$(md5 -q $V/XRSN.MKE)\" = $XRSN || { echo 'XRSN.MKE on the stick wrong'; exit 0; }
         cp $V/$BAK $V/kboot.conf && sync && echo \"\$(md5 -q $V/kboot.conf) \$(grep '^default=' $V/kboot.conf)\"")
  echo "kboot.conf on the stick: $r (the backup: $KBOOT21 default=rfsen, 21 entries)"
  [ "$r" = "$KBOOT21 default=rfsen" ] || { echo "STOP: kboot.conf is not the backup"; exit 1; }
  bash "$DESK" note lead "${REH}stick: kboot.conf is the 21-entry file again, $KBOOT21, default=rfsen (from $BAK; L3S.ELF and XL3S.MKE stay on the stick outside the menu)" >/dev/null ;;
*) sed -n '2,15p' "$0" ;;
esac
