#!/bin/bash
# Scenario test of cg-config.sh on a copy of the file, on the G5 (GPU plan step 4.2c). Needs the original
# Configuration.plist (md5 in the tool) as an argument; never touches /System.
#   test-cg-config.sh ORIGINAL_FILE [TOOL]        TOOL: a (broken) copy of cg-config.sh to test instead
set -u
ORIG=${1:?usage: test-cg-config.sh ORIGINAL_FILE [TOOL]}
TOOL=${2:-$(cd "$(dirname "$0")" && pwd)/cg-config.sh}
SSH="ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes"
D=/tmp/cg-config-test.$$; F=$D/Configuration.plist
export CG_CONFIG_LOCAL=$(mktemp -d)/cglocal
fails=0; n=0
ORIGSUM=a98e6de15419bf9d3b2df3fe58b86197; EDITSUM=88859988d2cf76d52a0c2a6fd92bf276
g5() { $SSH g5 "$1"; }
rc=0
tool() { "$TOOL" --host g5 --file $F --test "$@" > /tmp/cgt-out.$$ 2>&1; rc=$?; }
put() { $SSH g5 "cat > $F" < "$1"; }
fresh() { $SSH g5 "rm -rf $D; mkdir -p $D"; rm -rf "$CG_CONFIG_LOCAL"; put "$ORIG"; }
sum() { g5 "md5 -q $F 2>/dev/null"; }
check() { n=$((n+1)); if ! eval "$2"; then fails=$((fails+1)); echo "FAIL $1: $(head -1 /tmp/cgt-out.$$)"; fi; }
is() { [ "$(sum)" = "$1" ]; }

fresh
tool verify; check "original verifies" '[ $rc = 0 ]'
tool edit; check "edit without any backup is refused" '[ $rc != 0 ] && is $ORIGSUM'
tool backup; check "backup" '[ $rc = 0 ] && [ "$(g5 "md5 -q $F.backup")" = $ORIGSUM ] && [ "$(md5sum < "$CG_CONFIG_LOCAL/Configuration.plist" | cut -d" " -f1)" = $ORIGSUM ]'
rm -f "$CG_CONFIG_LOCAL/Configuration.plist"
tool edit; check "edit without the local copy is refused" '[ $rc != 0 ] && is $ORIGSUM'
tool backup; g5 "touch -t 200908141200 $F.backup"
check "backup again makes the local copy" '[ $rc = 0 ] && [ -f "$CG_CONFIG_LOCAL/Configuration.plist" ]'
g5 "rm $F.backup"
tool edit; check "edit without the host backup is refused" '[ $rc != 0 ] && is $ORIGSUM'
tool backup; tool edit; check "edit" '[ $rc = 0 ] && is $EDITSUM'
check "edit changes exactly one line, 16 to 8" '[ "$(g5 "diff $F.backup $F | grep -c ^[\<\>]")" = 2 ] && [ "$(g5 "diff $F.backup $F | grep -c \"integer>8<\"")" = 1 ]'
check "edit leaves only the file and the backup" '[ "$(g5 "ls $D | wc -l" | tr -d " ")" = 2 ]'
check "only Tiger-readable plist" 'g5 "plutil -lint $F" | grep -q OK'
tool verify; check "verify refuses the edited file" '[ $rc != 0 ]'
tool edit; check "edit of the edited file is refused" '[ $rc != 0 ] && is $EDITSUM'
tool backup; check "backup of the edited file is refused" '[ $rc != 0 ] && [ "$(g5 "md5 -q $F.backup")" = $ORIGSUM ]'
tool restore; check "restore" '[ $rc = 0 ] && is $ORIGSUM'
check "restore keeps the date of the backup" '[ "$(g5 "stat -f %m $F")" = "$(g5 "stat -f %m $F.backup")" ]'
tool restore; check "restore again" '[ $rc = 0 ] && is $ORIGSUM'
tool verify; check "original after the restore" '[ $rc = 0 ]'
check "no leftovers" '[ "$(g5 "ls $D | wc -l" | tr -d " ")" = 2 ]'

# Wrong files.
g5 "printf x >> $F"; tool edit; check "edit of a changed file is refused" '[ $rc != 0 ]'
tool restore; check "restore of a changed file" '[ $rc = 0 ] && is $ORIGSUM'
g5 "echo garbage > $F"; tool restore; check "restore of garbage" '[ $rc = 0 ] && is $ORIGSUM'
g5 "rm $F"; tool restore; check "restore of a missing file" '[ $rc = 0 ] && is $ORIGSUM'

# Broken backups.
g5 "printf x >> $F.backup"; tool edit; check "edit with a broken host backup is refused" '[ $rc != 0 ] && is $ORIGSUM'
g5 "echo garbage > $F"; tool restore; check "restore with a broken host backup uses the local copy" '[ $rc = 0 ] && is $ORIGSUM'
printf x >> "$CG_CONFIG_LOCAL/Configuration.plist"
g5 "echo garbage > $F"; tool restore; check "restore with both broken is refused" '[ $rc != 0 ] && [ "$(g5 "cat $F")" = garbage ]'
fresh; tool backup; printf x >> "$CG_CONFIG_LOCAL/Configuration.plist"
tool backup; check "backup with a broken local copy is refused" '[ $rc != 0 ]'
tool edit; check "edit with a broken local copy is refused" '[ $rc != 0 ] && is $ORIGSUM'
fresh; g5 "echo garbage > $F.backup"; tool backup; check "a broken existing host backup is not overwritten" '[ $rc != 0 ] && [ "$(g5 "cat $F.backup")" = garbage ]'

# The key.
fresh; tool backup; g5 "perl -pi -e 's/MinimumVRAM</MinimumVRAX</' $F; cp $F $F.x"; tool edit; check "edit without the key is refused" '[ $rc != 0 ]'
g5 "rm -rf $D"; rm -rf "$(dirname "$CG_CONFIG_LOCAL")" /tmp/cgt-out.$$
echo "$([ $fails = 0 ] && echo PASS || echo FAIL) cg-config: $n checks, $fails failures"
[ $fails = 0 ]
