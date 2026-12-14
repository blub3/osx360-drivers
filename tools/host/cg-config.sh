#!/bin/bash
# CoreGraphics' Configuration.plist on the Xbox (GPU plan step 4.2c, docs/gpu-driver-plan.md): back it up, change
# exactly one number (GLCompositorMinimumVRAM 16 to 8), put the original back, check it. WindowServer reads the
# file at its start, so every change needs a GUI restart (tools/host/xbox-gui.sh), which this tool does not do.
#
#   cg-config.sh [--host HOST --file PATH --test] status | backup | edit | restore | verify
#
#   status    md5, owner, mode and the number in the file
#   backup    copies the original (md5 known) to ~/cg-config-backup on the host and to a folder on this computer
#             outside the repository; checks both md5s; keeps an existing good backup
#   edit      needs both backups; the file must be the original; writes the edited file next to it, checks that
#             exactly one line differs and that plutil accepts it, then moves it into place (owner and mode kept)
#   restore   puts the backup on the host (or, without one, the copy on this computer) back, whatever the file is
#             now; refuses if that backup is not the original; owner root:wheel and mode 644; checks it
#   verify    the file is the original, root:wheel, 644
#
#   --test    for the G5: no sudo, owner not checked, file and backups wherever --file points
# Apple's file is never in the repository: only its md5 is here.
set -u
S="-o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=10"
HOST=xbox; TEST=0; RESTORE_FROM=
FILE=/System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/CoreGraphics.framework/Resources/Configuration.plist
ORIGINAL=a98e6de15419bf9d3b2df3fe58b86197
EDITED=88859988d2cf76d52a0c2a6fd92bf276
LOCAL=${CG_CONFIG_LOCAL:-$(cd "$(dirname "$0")/../../.." && pwd)/cg-config-backup}   # beside the repository
while :; do
  case "${1:-}" in
    --host) HOST=$2; shift 2;;
    --file) FILE=$2; shift 2;;
    --test) TEST=1; shift;;
    *) break;;
  esac
done
CMD=${1:-}
case "$CMD" in status|backup|edit|restore|verify) ;; *) sed -n '2,24p' "$0"; exit 2;; esac

# Runs a script on the host: variables FILE, TEST, ORIGINAL, EDITED, CMD are set there.
host() {
  { printf 'FILE=%q; TEST=%q; ORIGINAL=%q; EDITED=%q; CMD=%q; RESTORE_FROM=%q\n' "$FILE" "$TEST" "$ORIGINAL" "$EDITED" "$CMD" "$RESTORE_FROM"
    cat <<'R'
BACKUP=$HOME/cg-config-backup/Configuration.plist
[ "$TEST" = 1 ] && BACKUP=$FILE.backup
as() { if [ "$TEST" = 1 ]; then "$@"; else sudo "$@"; fi; }
sum() { md5 -q "$1" 2>/dev/null; }
owner() { stat -f '%Su:%Sg %Lp' "$1"; }
number() { perl -0ne 'my @m = /<key>GLCompositorMinimumVRAM<\/key>\s*<integer>(\d+)<\/integer>/g; print scalar(@m), " ", join(",", @m), "\n"' "$1"; }
fail() { echo "FAIL $*"; exit 1; }
wantowner="root:wheel 644"; [ "$TEST" = 1 ] && wantowner=""

status() {
  echo "file $FILE"
  echo "md5 `sum "$FILE"` `owner "$FILE"` number `number "$FILE"`"
  case "`sum "$FILE"`" in "$ORIGINAL") echo "this is the original";; "$EDITED") echo "this is the edited file";; *) echo "this is NEITHER the original NOR the edited file";; esac
  [ -f "$BACKUP" ] && echo "backup md5 `sum "$BACKUP"`" || echo "no backup on the host"
}
verify() {
  [ "`sum "$FILE"`" = "$ORIGINAL" ] || fail "verify: md5 `sum "$FILE"`"
  [ -z "$wantowner" ] || [ "`owner "$FILE"`" = "$wantowner" ] || fail "verify: owner and mode `owner "$FILE"`"
  echo "verify: original, `owner "$FILE"`"
}
backup() {
  [ "`sum "$FILE"`" = "$ORIGINAL" ] || fail "backup: the file is not the original (`sum "$FILE"`)"
  if [ -f "$BACKUP" ]; then
    [ "`sum "$BACKUP"`" = "$ORIGINAL" ] || fail "backup: the existing backup is not the original"
    echo "backup: exists, original"
  else
    mkdir -p "`dirname "$BACKUP"`" && cp -p "$FILE" "$BACKUP" || fail "backup: copy"
    [ "`sum "$BACKUP"`" = "$ORIGINAL" ] || fail "backup: md5 of the copy"
    echo "backup: made"
  fi
}
edit() {
  [ -f "$BACKUP" ] && [ "`sum "$BACKUP"`" = "$ORIGINAL" ] || fail "edit: no good backup on the host"
  [ "`sum "$FILE"`" = "$ORIGINAL" ] || fail "edit: the file is not the original (`sum "$FILE"`)"
  [ "`number "$FILE"`" = "1 16" ] || fail "edit: the key is not there exactly once with 16 (`number "$FILE"`)"
  work=/tmp/cg-config-edit.$$; trap 'rm -f "$work"' EXIT
  perl -0pe 's|(<key>GLCompositorMinimumVRAM</key>\s*<integer>)16(</integer>)|${1}8${2}|' "$FILE" > "$work" || fail "edit: perl"
  [ "`number "$work"`" = "1 8" ] || fail "edit: result (`number "$work"`)"
  [ "`diff "$FILE" "$work" | grep -c '^[<>]'`" = 2 ] || fail "edit: more than one line differs"
  plutil -lint "$work" > /dev/null || fail "edit: plutil"
  [ "`sum "$work"`" = "$EDITED" ] || fail "edit: md5 `sum "$work"` is not the expected one"
  new="$FILE.osx360-new"
  as cp "$work" "$new" || fail "edit: copy next to the file"
  if [ "$TEST" = 0 ]; then as chown root:wheel "$new" && as chmod 644 "$new" || { as rm -f "$new"; fail "edit: owner and mode"; }; fi
  [ "`sum "$new"`" = "`sum "$work"`" ] || { as rm -f "$new"; fail "edit: md5 next to the file"; }
  as mv -f "$new" "$FILE" || { as rm -f "$new"; fail "edit: move into place"; }
  [ "`sum "$FILE"`" = "`sum "$work"`" ] || fail "edit: md5 in place"
  echo "edited: md5 `sum "$FILE"` `owner "$FILE"` number `number "$FILE"`"
}
putback() { # source
  [ "`sum "$1"`" = "$ORIGINAL" ] || fail "restore: the backup is not the original (`sum "$1"`)"
  new="$FILE.osx360-new"
  as cp -p "$1" "$new" || fail "restore: copy next to the file"
  if [ "$TEST" = 0 ]; then as chown root:wheel "$new" && as chmod 644 "$new" || { as rm -f "$new"; fail "restore: owner and mode"; }; fi
  [ "`sum "$new"`" = "$ORIGINAL" ] || { as rm -f "$new"; fail "restore: md5 next to the file"; }
  as mv -f "$new" "$FILE" || { as rm -f "$new"; fail "restore: move into place"; }
  verify
}
case "$CMD" in
  status) status;;
  verify) verify;;
  backup) backup;;
  edit) edit;;
  restore) putback "${RESTORE_FROM:-$BACKUP}";;
esac
R
  } | { if [ "$HOST" = local ]; then bash -s; else ssh $S "$HOST" bash -s; fi; }
}

case "$CMD" in
  backup)
    host || exit 1
    mkdir -p "$LOCAL"
    if [ -f "$LOCAL/Configuration.plist" ]; then
      [ "$(md5sum < "$LOCAL/Configuration.plist" | cut -d' ' -f1)" = "$ORIGINAL" ] || { echo "FAIL the copy on this computer is not the original"; exit 1; }
      echo "copy on this computer: exists, original"
    else
      if [ "$HOST" = local ]; then cat "$FILE"; else ssh $S "$HOST" "cat '$FILE'" < /dev/null; fi > "$LOCAL/Configuration.plist"
      [ "$(md5sum < "$LOCAL/Configuration.plist" | cut -d' ' -f1)" = "$ORIGINAL" ] || { rm -f "$LOCAL/Configuration.plist"; echo "FAIL copy on this computer"; exit 1; }
      echo "copy on this computer: made in $LOCAL"
    fi;;
  edit)
    [ -f "$LOCAL/Configuration.plist" ] && [ "$(md5sum < "$LOCAL/Configuration.plist" | cut -d' ' -f1)" = "$ORIGINAL" ] ||
      { echo "FAIL no good copy on this computer ($LOCAL)"; exit 1; }
    host;;
  restore)
    if host; then exit 0; fi
    # No good backup on the host: the copy on this computer.
    [ -f "$LOCAL/Configuration.plist" ] && [ "$(md5sum < "$LOCAL/Configuration.plist" | cut -d' ' -f1)" = "$ORIGINAL" ] ||
      { echo "FAIL no good copy on this computer either"; exit 1; }
    echo "restore: using the copy on this computer"
    if [ "$HOST" = local ]; then cp "$LOCAL/Configuration.plist" /tmp/cg-config-restore.plist
    else ssh $S "$HOST" 'cat > /tmp/cg-config-restore.plist' < "$LOCAL/Configuration.plist"; fi
    RESTORE_FROM=/tmp/cg-config-restore.plist
    host;;
  *) host;;
esac
