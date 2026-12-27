#!/bin/sh
# Builds avtest on the G5 from clean, runs it three times and once with a
# swapped stub, fetches the outputs into out/ and runs every check.
# Run it on the Linux computer, from anywhere:
#
#   altivec/tools/g5-run.sh
#
# On the G5 it uses only ~/osx360-build/altivec/ and copies without deletion.
set -e
cd "$(dirname "$0")/.."
SSH="ssh -o IgnoreUnknown=UseKeychain"
DIR=osx360-build/altivec/src-tree

echo "== G5: $($SSH g5 uptime)"
rsync -a -e "$SSH" --exclude build --exclude out ./ g5:$DIR/
$SSH g5 "cd $DIR && nice make clean all && mkdir -p out && rm -f out/*.txt \
  && for i in 1 2 3; do nice build/avtest > out/run\$i.txt; done \
  && nice build/avtest -swap vaddubm vaddubs > out/swap.txt \
  && echo '== SHA-1 on the G5' && openssl sha1 out/run1.txt out/run2.txt out/run3.txt"
mkdir -p out
rm -f out/*.txt
scp -q -o IgnoreUnknown=UseKeychain "g5:$DIR/out/*.txt" out/
echo "== SHA-1 and SHA-256 here"
sha1sum out/run1.txt out/run2.txt out/run3.txt
sha256sum out/run1.txt out/run2.txt out/run3.txt
echo "== avcheck (R1 to R4)"
python3 tools/avcheck.py instructions.tsv out/run1.txt
echo "== avmodel (the harness against a second description)"
python3 tools/avmodel.py out/run1.txt
echo "== prove (P2 to P4)"
python3 tools/prove.py out/run1.txt out/run2.txt out/swap.txt
if [ -f reference/g5.txt ]; then
    echo "== this run against the stored reference"
    python3 tools/avcompare.py reference/g5.txt out/run1.txt
fi
