#!/bin/sh
# Build checks B1 to B4 of LOG.md. Runs on the G5, called by "make check".
#
#   check-build.sh build
#
# B1  every stub word computed from instructions.tsv equals the word that the
#     assembler produces for the mnemonic
# B2  the disassembler names every stub word with the list's mnemonic
# B3  the program's Mach-O header says CPU subtype ALL, and it needs only
#     libSystem
# B4  the compiled C code holds no AltiVec instruction, and in the linked
#     program such instructions are only in the harness and the stubs
# and the words of the linked program are the words of the list.

B=${1:-build}
fail=0

n=`wc -l < $B/enccheck.words | tr -d ' '`
echo "check-build: `as -v 2>&1 < /dev/null | head -1`"

# B1
as -arch ppc -force_cpusubtype_ALL -o $B/enccheck.o $B/enccheck.s || fail=1
otool -t $B/enccheck.o | tail -n +3 | cut -d' ' -f2- | tr ' ' '\n' | grep -v '^$' > $B/enccheck.got
got=`wc -l < $B/enccheck.got | tr -d ' '`
if [ "$got" != "$n" ]; then
    echo "B1 FAIL: $n stubs, the assembler gave $got words"
    fail=1
elif cmp -s $B/enccheck.words $B/enccheck.got; then
    echo "B1 pass: $n of $n stub words equal the assembler's"
else
    echo "B1 FAIL: words differ (line: list, assembler)"
    paste $B/enccheck.mnem $B/enccheck.words $B/enccheck.got | awk '$2 != $3' | head -20
    fail=1
fi

# B2
otool -tv $B/enccheck.o | tail -n +3 | cut -f2 > $B/enccheck.dis
if cmp -s $B/enccheck.mnem $B/enccheck.dis; then
    echo "B2 pass: $n of $n stub words are named with the list's mnemonic by otool"
else
    echo "B2 FAIL: mnemonics differ (list, otool)"
    paste $B/enccheck.mnem $B/enccheck.dis | awk '$1 != $2' | head -20
    fail=1
fi

# The words of the linked program.
$B/avtest -list | awk '{print $NF}' > $B/list.words
if cmp -s $B/enccheck.words $B/list.words; then
    echo "   pass: avtest -list gives the same $n words"
else
    echo "   FAIL: avtest -list differs from the list's words"
    fail=1
fi

# B3
hdr=`otool -h $B/avtest | tail -1 | awk '{print $2, $3}'`
libs=`otool -L $B/avtest | tail -n +2 | awk '{print $1}' | tr '\n' ' '`
if [ "$hdr" = "18 0" ] && [ "$libs" = "/usr/lib/libSystem.B.dylib " ]; then
    echo "B3 pass: cputype 18, cpusubtype 0; needs only $libs"
else
    echo "B3 FAIL: cputype and cpusubtype '$hdr', libraries '$libs'"
    fail=1
fi

# B4
sort -u $B/enccheck.mnem > $B/mnem.uniq
otool -tv $B/avtest.o | tail -n +3 | cut -f2 | sort -u > $B/c.mnem
c=`comm -12 $B/mnem.uniq $B/c.mnem | wc -l | tr -d ' '`
if [ "$c" = "0" ]; then
    echo "B4 pass: avtest.o holds 0 mnemonics of the list (`wc -l < $B/c.mnem | tr -d ' '` distinct mnemonics)"
else
    echo "B4 FAIL: avtest.o holds AltiVec mnemonics: `comm -12 $B/mnem.uniq $B/c.mnem | tr '\n' ' '`"
    fail=1
fi

# In the linked program the AltiVec instructions sit only in the harness,
# in its small routines and in the stubs.
where=`otool -tV $B/avtest | awk -F'\t' 'NR==FNR{m[$1]=1;next} /^[_a-zA-Z].*:$/{sym=$0;next} ($2 in m){c[sym]=1} END{for(s in c)print s}' $B/mnem.uniq - | grep -v '^_av_run:$' | grep -v '^_av_pre_[a-z]*:$' | grep -v '^_av_stubs:$' | tr '\n' ' '`
if [ -z "$where" ]; then
    echo "   pass: in avtest, AltiVec instructions are only in _av_run, _av_pre_* and _av_stubs"
else
    echo "   FAIL: AltiVec instructions also in: $where"
    fail=1
fi

exit $fail
