#!/bin/bash
# run-dry.sh (platform, 2026-12-27): ondisk.pl on this PC with a fake volume.
#   orig  : a made-up file of 7 pages plus 100 bytes, with dcbz words 0x7C0007EC at known places
#   cache : the same file with each dcbz rewritten as XenonPE does (& 0x03FFFFFF): what a read on the Xbox returns
#   vol   : a fake device with the original's pages scattered at 512-aligned offsets (map.txt), noise elsewhere
#   Case clean: ondisk.pl reads cache through the map from vol: disk MD5 = orig's, cached MD5 = cache's.
#   Case changed: one page on vol carries the rewritten words: disk MD5 differs from orig's, primary0disk > 0.
#   Case refusals: OUT exists; a map line missing; a device offset not 512-aligned.
set -u; K=$(cd "$(dirname "$0")" && pwd); P=$K/../ondisk.pl; W=${1:?usage: run-dry.sh WORKDIR (new)}
[ -e "$W" ] && { echo "$W exists"; exit 2; }; mkdir -p "$W"; cd "$W" || exit 2
python3 -I - <<'EOF'
import random, struct
random.seed(27)
size = 7 * 4096 + 100
b = bytearray(random.getrandbits(8) for _ in range(size))
for i in range(0, size - 3, 4):                      # no accidental primary-0 or dcbz form in the noise
    w = struct.unpack_from('>I', b, i)[0]
    if (w & 0xFF0007FF) in (0x000007EC, 0x7C0007EC): b[i + 3] ^= 0x10
spots = [8, 4096 + 40, 4096 + 44, 3 * 4096 + 1000, 6 * 4096 + 4000, 7 * 4096 + 96]
for s in spots:
    struct.pack_into('>I', b, s, 0x7C0007EC | (random.getrandbits(10) << 11) & 0x03FFF800)
orig = bytes(b)
c = bytearray(orig)
for s in spots:
    w = struct.unpack_from('>I', c, s)[0]; struct.pack_into('>I', c, s, w & 0x03FFFFFF)
open('orig', 'wb').write(orig); open('cache', 'wb').write(bytes(c))
pages = (size + 4095) // 4096
places = random.sample(range(4, 60), pages)          # in 4 KiB units, so 512-aligned
vol = bytearray(random.getrandbits(8) for _ in range(64 * 4096))
with open('map.txt', 'w') as m:
    for p in range(pages):
        d = places[p] * 4096 + 512 * (p % 3)       # some pages at 512 but not 4096 alignment
        chunk = orig[p * 4096:(p + 1) * 4096]
        vol[d:d + len(chunk)] = chunk
        m.write('%d %d\n' % (p * 4096, d))
open('vol', 'wb').write(bytes(vol))
v2 = bytearray(vol); d = places[1] * 4096 + 512 * 1
for s in (40, 44):
    w = struct.unpack_from('>I', v2, d + s)[0]; struct.pack_into('>I', v2, d + s, w & 0x03FFFFFF)
open('vol-changed', 'wb').write(bytes(v2))
EOF
om=$(md5sum < orig | cut -c1-32); cm=$(md5sum < cache | cut -c1-32); ok=0; bad=0
chk() { if eval "$2"; then echo "ok   $1"; ok=$((ok+1)); else echo "FAIL $1"; bad=$((bad+1)); fi; }
r=$(ONDISK_MAP=map.txt perl "$P" cache vol out-clean 2>&1); echo "clean: $r"
chk "clean: disk MD5 = the original's" '[ "$(md5sum < out-clean | cut -c1-32)" = "$om" ] && echo "$r" | grep -q " disk $om "'
chk "clean: cached MD5 = the cached file's" 'echo "$r" | grep -q " cached $cm "'
chk "clean: 5 pages differ, 6 primary-0 words cached, 0 on disk" 'echo "$r" | grep -q "pages 8 bytes 28772 .* pagesdiffer 5 primary0cache 6 primary0disk 0$"'
r=$(ONDISK_MAP=map.txt perl "$P" cache vol-changed out-changed 2>&1); echo "changed: $r"
chk "changed: disk MD5 differs from the original's" '[ "$(md5sum < out-changed | cut -c1-32)" != "$om" ]'
chk "changed: 2 primary-0 words on disk" 'echo "$r" | grep -q "primary0disk 2$"'
r=$(ONDISK_MAP=map.txt perl "$P" cache vol out-clean 2>&1); chk "refused: OUT exists" 'echo "$r" | grep -q "^STOP: out-clean exists"'
head -3 map.txt > map-short.txt; r=$(ONDISK_MAP=map-short.txt perl "$P" cache vol out-short 2>&1)
chk "refused: a map line missing" 'echo "$r" | grep -q "^STOP: no map line for 12288"'
awk 'NR==2{$2=$2+7}1' map.txt > map-odd.txt; r=$(ONDISK_MAP=map-odd.txt perl "$P" cache vol out-odd 2>&1)
chk "refused: an offset not 512-aligned" 'echo "$r" | grep -q "not 512-aligned"'
echo "DRY $( [ $bad = 0 ] && echo PASS || echo FAIL ): $ok ok, $bad failed"; [ $bad = 0 ]
