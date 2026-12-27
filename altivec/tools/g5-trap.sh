#!/bin/sh
# AV-5, host part: AV-4's emulator on a trap, in user mode on the G5 (LOG.md,
# "AV-5, host part", criteria T0 to T4). Builds avtest from clean, runs it
# once plain, once with each emulated form forced to trap, twice with all of
# them at once, and once as the control without write-back; fetches all into
# out/trap/ and checks them with tools/trapcheck.py. Run it on the Linux
# computer:
#
#   altivec/tools/g5-trap.sh
#
# On the G5 it uses only ~/osx360-build/altivec/ and copies without deletion.
set -e
cd "$(dirname "$0")/.."
SSH="ssh -o IgnoreUnknown=UseKeychain"
DIR=osx360-build/altivec/src-tree
OUT=out/trap
log=$(mktemp)

echo "== G5: $($SSH g5 uptime)"
rsync -a -e "$SSH" --exclude build --exclude out ./ g5:$DIR/
# run NAME OPTIONS...: one avtest run into $OUT/NAME.txt and .err, with the exit status.
$SSH g5 "cd $DIR && nice make clean all > trap-build.txt 2>&1; s=\$?; cat trap-build.txt; [ \$s = 0 ] || exit 1
  mkdir -p $OUT && rm -f $OUT/*.txt $OUT/*.err && cp trap-build.txt $OUT/build.txt
  run() { f=\$1; shift; nice build/avtest \"\$@\" > $OUT/\$f.txt 2> $OUT/\$f.err; echo \"exit \$?\" >> $OUT/\$f.err;
          echo \"\$f: \$(tail -2 $OUT/\$f.err | tr '\n' ' ')\"; }
  build/avtest -list-emu > $OUT/names.txt
  echo \"forms av_emu takes: \$(wc -l < $OUT/names.txt | tr -d ' ')\"
  t0=\$(date +%s); run plain; echo \"plain run: \$((\$(date +%s) - t0)) s\"
  for n in \$(cat $OUT/names.txt); do run one-\$n -trap \$n; done
  run all1 -trap-emu
  run all2 -trap-emu
  run nowrite -trap-emu -trap-nowrite
  uptime
  cd $OUT && tar cf ../trap.tar ." > "$log" 2>&1 || { cat "$log"; rm -f "$log"; exit 1; }
cat "$log"
rm -f "$log"
mkdir -p $OUT
rm -f $OUT/*.txt $OUT/*.err
$SSH g5 "cat $DIR/out/trap.tar" | tar xf - -C $OUT
python3 -I tools/trapcheck.py reference/g5.txt $OUT
