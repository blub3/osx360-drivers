#!/bin/sh
# AV-4: builds the emulator test on the G5 from clean, runs it twice in full
# and four times as a self-test, fetches the outputs into out/emu/ and checks
# them against the pass criteria of LOG.md. Run it on the Linux computer:
#
#   altivec/tools/g5-emu.sh
#
# On the G5 it uses only ~/osx360-build/altivec/ and copies without deletion.
set -e
cd "$(dirname "$0")/.."
SSH="ssh -o IgnoreUnknown=UseKeychain"
DIR=osx360-build/altivec/src-tree
echo "== G5: $($SSH g5 uptime)"
rsync -a -e "$SSH" --exclude build --exclude out ./ g5:$DIR/
$SSH g5 "cd $DIR/emu && nice make clean all > build.log 2>&1; s=\$?; cat build.log; [ \$s = 0 ] \
  && mkdir -p out && rm -f out/*.txt && cp build.log out/build.txt \
  && (nice build/emutest > out/run1.txt; echo \"run1 exit \$?\") \
  && (nice build/emutest > out/run2.txt; echo \"run2 exit \$?\") \
  && (nice build/emutest -scale 64 -plant-bit vmsumshs 1000 > out/plant-bit.txt; echo \"plant-bit exit \$?\") \
  && (nice build/emutest -scale 64 -plant-sat vsum4ubs 2000 > out/plant-sat.txt; echo \"plant-sat exit \$?\") \
  && (nice build/emutest -scale 64 -swap vmhraddshs vmhaddshs > out/swap-round.txt; echo \"swap-round exit \$?\") \
  && (nice build/emutest -scale 64 -swap vmsumuhs vmsumuhm > out/swap-sat.txt; echo \"swap-sat exit \$?\") \
  && echo '== SHA-1 on the G5' && openssl sha1 out/run1.txt out/run2.txt"
mkdir -p out/emu
rm -f out/emu/*.txt
scp -q -o IgnoreUnknown=UseKeychain "g5:$DIR/emu/out/*.txt" out/emu/
echo "== SHA-1 here"
sha1sum out/emu/run1.txt out/emu/run2.txt
python3 tools/emucheck.py out/emu
