#!/bin/bash
# q3-native-fetch.sh (gpu, 2026-12-29; the owner's "Yes, fetch them", desk log 08:21:43): fetches exactly the files of
# tools/gpu/q3-native-manifest.txt (id's GPL source of Quake 3 at one commit) file by file from raw.githubusercontent.com
# into gpu-work/dl-q3-gpl-<commit 8>/ and nowhere else. No archive, no clone, nothing run. Each file's git blob id
# (git hash-object) must equal the manifest's; a file that differs is deleted and reported, not used.
# Usage: q3-native-fetch.sh [--dry]
set -u
here=$(cd "$(dirname "$0")" && pwd); top=$(cd "$here/../../.." && pwd)
man=$here/q3-native-manifest.txt
commit=$(sed -n 's/^# id-Software\/Quake-III-Arena at commit \([0-9a-f]\{40\}\) .*/\1/p' "$man")
[ ${#commit} = 40 ] || { echo "no commit in the manifest"; exit 2; }
dest=$top/gpu-work/dl-q3-gpl-${commit:0:8}
base=https://raw.githubusercontent.com/id-Software/Quake-III-Arena/$commit
DRY=0; [ "${1:-}" = --dry ] && DRY=1
n=0; ok=0; bad=0; bytes=0
mkdir -p "$dest"
while read -r path size blob mod; do
  case $path in ''|'#'*) continue;; esac
  case $path in *..*|/*) echo "refused path: $path"; exit 2;; esac
  n=$((n + 1))
  if [ $DRY = 1 ]; then echo "DRY fetch $base/$path ($size bytes, $blob)"; continue; fi
  mkdir -p "$dest/$(dirname "$path")"
  if ! curl -sf --max-time 60 -o "$dest/$path" "$base/$path"; then echo "FETCH FAILED: $path"; rm -f "$dest/$path"; bad=$((bad + 1)); continue; fi
  got=$(git hash-object "$dest/$path"); s=$(stat -c %s "$dest/$path")
  if [ "$got" = "$blob" ] && [ "$s" = "$size" ]; then ok=$((ok + 1)); bytes=$((bytes + s))
  else echo "MISMATCH, deleted: $path (blob $got, $s bytes; the manifest: $blob, $size)"; rm -f "$dest/$path"; bad=$((bad + 1)); fi
done < "$man"
echo "files in the manifest $n; fetched and equal $ok ($bytes bytes); mismatched or failed $bad; into ${dest#$top/}"
[ $bad = 0 ]
