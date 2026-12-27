#!/bin/bash
# XenonStats: the AltiVec scan (DESIGN.md, 6). Runs on the G5.
#
# usage: check-altivec.sh none|some FILE
#   Disassembles FILE's text section (otool -tv) and counts AltiVec
#   instructions: every mnemonic that begins with "v" (no base PowerPC
#   mnemonic does), the vector loads and stores, the data stream
#   instructions, the VSCR moves, and any access to VRSAVE (SPR 256).
#   "none": pass when the count is 0. "some": pass when it is at least 1
#   (the control file, which shows that the scan can find them).
set -u

if [ $# -ne 2 ] || { [ "$1" != none ] && [ "$1" != some ]; }; then
  echo "usage: $0 none|some FILE" >&2
  exit 2
fi
expect="$1"
file="$2"

mnemonics='v[a-z0-9]+[.]?|lvx|lvxl|lvsl|lvsr|lvebx|lvehx|lvewx|stvx|stvxl|stvebx|stvehx|stvewx|dst|dstt|dstst|dststt|dss|dssall|mfvscr|mtvscr|mfvrsave|mtvrsave'
re="^[0-9a-f]+[[:space:]]+(${mnemonics})([[:space:]]|$)|^[0-9a-f]+[[:space:]]+m[ft]spr[[:space:]]+(256,|.*,256$)"

listing=$(otool -tv "$file") || { echo "altivec-scan: otool failed on $file" >&2; exit 2; }
# The other code sections of __TEXT that the linker may add (jumps into the libraries).
sections="__text"
for section in __symbol_stub1 __picsymbolstub1 __symbol_stub __picsymbol_stub; do
  if otool -l "$file" | grep -q "sectname $section\$"; then
    listing="$listing
$(otool -v -s __TEXT "$section" "$file")"
    sections="$sections $section"
  fi
done
total=$(printf '%s\n' "$listing" | grep -c -E '^[0-9a-f]+[[:space:]]')
hits=$(printf '%s\n' "$listing" | grep -E "$re")
count=$(printf '%s' "$hits" | grep -c .)

echo "altivec-scan: $file ($sections): $total instructions, $count AltiVec"
if [ "$count" -gt 0 ]; then
  printf '%s\n' "$hits" | head -10 | sed 's/^/  /'
fi

if [ "$expect" = none ] && [ "$count" -eq 0 ]; then
  echo "altivec-scan: PASS (none expected)"
  exit 0
fi
if [ "$expect" = some ] && [ "$count" -gt 0 ]; then
  echo "altivec-scan: PASS (some expected: the control)"
  exit 0
fi
echo "altivec-scan: FAIL ($expect expected)"
exit 1
