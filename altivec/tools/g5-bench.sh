#!/bin/sh
# AV-5, host part: the speed table (emu/emubench.c) on the G5. Builds the
# emulator test and the benchmark from clean, checks the load, runs the
# benchmark twice and fetches both outputs into out/bench/. Run it on the
# Linux computer:
#
#   altivec/tools/g5-bench.sh
#
# On the G5 it uses only ~/osx360-build/altivec/ and copies without deletion.
set -e
cd "$(dirname "$0")/.."
SSH="ssh -o IgnoreUnknown=UseKeychain"
DIR=osx360-build/altivec/src-tree
rsync -a -e "$SSH" --exclude build --exclude out ./ g5:$DIR/
$SSH g5 "cd $DIR/emu && nice make clean all > bench-build.txt 2>&1 || { cat bench-build.txt; exit 1; }
  grep -E '^K[12]' bench-build.txt
  mkdir -p out && rm -f out/bench*.txt
  for i in 1 2; do
    echo \"run \$i, before: \$(uptime)\" > out/bench\$i.txt
    nice build/emubench >> out/bench\$i.txt; echo \"exit \$?\" >> out/bench\$i.txt
    echo \"after: \$(uptime)\" >> out/bench\$i.txt
  done"
mkdir -p out/bench
scp -q -o IgnoreUnknown=UseKeychain "g5:$DIR/emu/out/bench*.txt" out/bench/
cat out/bench/bench1.txt out/bench/bench2.txt
