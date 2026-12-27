#!/bin/bash
# ondisk-run.sh OUTDIR (platform, 2026-12-27): ondisk.pl on CoreGraphics on the Xbox, judged against the G5's original.
#   Criteria R1 to R3 written before the run (docs/platform-log.md, entry "ondisk.pl's criterion"): R1 exit 0 and
#   pages 1125 bytes 4607756; R2 the disk's MD5 = the G5's 09c8641c... and primary0disk 0; R3 the cached MD5 = the
#   Xbox's md5 of the file just before, pagesdiffer <= primary0cache <= 41. Over 120 s: stopped, VOID.
#   Reads only on the Xbox; writes ondisk.pl and one OUT file into ~/osx360-platform/dcbz/. Needs platform's claim.
#   Exit 0 PASS, 1 FAIL (the disk holds rewrites), 4 VOID, 2 a start step failed, 3 no claim (no Xbox call).
# Dry run only: FILE G5MD5 SIZE PAGES DESK may be set (tools/host/dcbz/dry/run-dry-run.sh).
export LC_ALL=C; set -u
here=$(cd "$(dirname "$0")" && pwd); o=${1:?usage: ondisk-run.sh OUTDIR (new)}
[ -e "$o" ] && { echo "FAIL: $o exists; nothing done"; exit 2; }
DESK=${DESK:-$here/../../../../../coordination/xbox/desk.sh}
"$DESK" status 2>/dev/null | grep -q '^  thread=platform$' || { echo "FAIL: the desk is not held by platform; nothing done"; exit 3; }
F=${FILE:-/System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/CoreGraphics.framework/Versions/A/CoreGraphics}
G5MD5=${G5MD5:-09c8641c0b254d1c39b5bc5ed3317b19}; SIZE=${SIZE:-4607756}; PAGES=${PAGES:-1125}
# 2026-12-27 19:03, after the first run: the G5's original itself holds 41 words of the primary-0 form (and 41 dcbz words);
#   R2 and R3 count against ORIGP0 now (the first run's verdict FAIL came from criteria that assumed 0)
ORIGP0=${ORIGP0:-41}; ORIGDCBZ=${ORIGDCBZ:-41}
S="-o IgnoreUnknown=UseKeychain -o ConnectTimeout=5"; R=osx360-platform/dcbz; out=$R/CoreGraphics.disk-$(date +%H%M%S)-$$
mkdir -p "$o"; L=$o/ondisk.txt; say() { echo "$(date '+%F %T') $*" | tee -a "$L"; }
pm=$(md5sum < "$here/ondisk.pl" | cut -c1-32)
timeout 30 ssh $S xbox "mkdir -p $R" < /dev/null && timeout 30 scp -q -O $S "$here/ondisk.pl" "xbox:$R/ondisk.pl" \
  || { say "FAIL: the copy to the Xbox; nothing run"; exit 2; }
xm=$(timeout 30 ssh $S xbox "md5 -q $R/ondisk.pl" < /dev/null)
[ "$xm" = "$pm" ] || { say "FAIL: ondisk.pl on the Xbox is '$xm', want $pm; nothing run"; exit 2; }
say "START ondisk.pl $pm on '$F' -> $out"
t0=$(date +%s)
timeout 120 ssh $S xbox "cm=\$(md5 -q '$F'); dv=\$(df '$F' | tail -1 | awk '{print \$1}' | sed 's#^/dev/disk#/dev/rdisk#'); \
  echo \"CACHEMD5 \$cm\"; echo \"DEV \$dv\"; sudo perl $R/ondisk.pl '$F' \"\$dv\" $out 2>&1; echo \"EXIT \$?\"" < /dev/null >> "$L" 2>&1
rc=$?; secs=$(( $(date +%s) - t0 )); say "the call ended with $rc after $secs s"
[ $rc = 124 ] && { say "RESULT ONDISK VOID: over 120 s"; exit 4; }
line=$(grep '^ONDISK ' "$L" | tail -1); ex=$(grep '^EXIT ' "$L" | tail -1 | cut -d' ' -f2); cm=$(grep '^CACHEMD5 ' "$L" | tail -1 | cut -d' ' -f2)
v() { echo "$line" | awk -v k="$1" '{for(i=1;i<NF;i++) if($i==k){print $(i+1); exit}}'; }
r1=FAIL; [ "$ex" = 0 ] && [ "$(v pages)" = "$PAGES" ] && [ "$(v bytes)" = "$SIZE" ] && r1=PASS
r2=FAIL; [ "$(v disk)" = "$G5MD5" ] && [ "$(v primary0disk)" = "$ORIGP0" ] && r2=PASS
pd=$(v pagesdiffer); pc=$(v primary0cache); r3=FAIL
[ -n "$pd" ] && [ -n "$pc" ] && [ "$(v cached)" = "$cm" ] && [ "$pd" -le $((pc - ORIGP0)) ] && [ $((pc - ORIGP0)) -le "$ORIGDCBZ" ] && r3=PASS
say "R1 $r1 (exit $ex, pages $(v pages), bytes $(v bytes)); R2 $r2 (disk $(v disk), primary0disk $(v primary0disk)); R3 $r3 (cached $(v cached) against $cm, pagesdiffer $pd, primary0cache $pc)"
if [ $r1 = PASS ] && [ $r2 = PASS ] && [ $r3 = PASS ]; then say "RESULT ONDISK PASS: the disk holds the original; the rewrites are in memory only"; exit 0; fi
if [ $r1 = PASS ] && [ -n "$(v primary0disk)" ] && [ "$(v primary0disk)" -gt "$ORIGP0" ]; then say "RESULT ONDISK FAIL: $(( $(v primary0disk) - ORIGP0 )) rewritten words on the disk"; exit 1; fi
say "RESULT ONDISK VOID"; exit 4
